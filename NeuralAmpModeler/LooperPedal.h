#pragma once

// LOOPER (1.94.0): a phrase looper block for the grid, up to kMaxSeconds (60 s) long. Put it anywhere in the
// chain: after the CAB it loops your finished tone (change presets and play over it); before the AMP it
// loops the dry guitar, which the amp and everything after it then processes along with what you play.
//
// Four actions, each a footswitch (see Press):
//   REC/PLAY  empty: record. Recording: close the loop and play it. Playing: overdub. Overdubbing: play.
//             Stopped: play from the top.
//   STOP      stop (the loop fades out), or play from the top when stopped. Recording: close the loop and stop.
//   UNDO      take back the last overdub; press again to redo it.
//   CLEAR     erase the loop.
// Recording stops by itself at kMaxSeconds and the loop starts playing.
//
// Output = input + Level x loop, so the dry signal is never touched. Everything that starts or stops is
// ramped (kRampS) and the loop's seam is crossfaded with what you played just after closing it, so no
// action clicks. Memory is set aside by SetSampleRate (never on the audio thread): two stereo float
// buffers of kMaxSeconds (the loop and its undo copy), 46 MB at 48 kHz. Playback is a read and a
// multiply-add per sample; an empty or stopped loop costs a few branches per sample.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

#include "IPlugConstants.h"

namespace pedals
{
struct LooperParams
{
  bool engaged = true; // Off: the loop fades out (it keeps its place), recording closes, overdub ends
  double levelDB = 0.0; // the loop's playback level
  double feedback01 = 1.0; // how much of the loop each overdub pass keeps (1 = all, 0 = replace)
};

class Looper
{
public:
  static constexpr double kMaxSeconds = 60.0;
  static constexpr double kRampS = 0.005; // fades: playback, overdub punch in/out, the seam, undo
  static constexpr double kMinLoopS = 0.1; // a shorter loop is taken as a mistake and cleared

  enum State
  {
    kEmpty = 0,
    kRecording,
    kPlaying,
    kOverdubbing,
    kStopped
  };
  enum Action
  {
    kRecPlay = 0,
    kStop,
    kUndo,
    kClear,
    kNumActions
  };

  // Sets aside the buffers for this rate. A new rate clears the loop; the same rate keeps it (so an audio
  // restart or a buffer size change doesn't lose it). Not real-time safe: call it from OnReset.
  void SetSampleRate(double sampleRate, int maxBlockSize)
  {
    const int maxLen = std::max(1, (int)std::ceil(kMaxSeconds * sampleRate));
    for (int c = 0; c < 2; c++)
      if ((int)mOut[c].size() < maxBlockSize)
        mOut[c].resize(maxBlockSize);
    if (sampleRate == mSampleRate && maxLen == mMaxLen)
      return;
    mSampleRate = sampleRate;
    mMaxLen = maxLen;
    for (int c = 0; c < 2; c++)
    {
      mLoop[c].assign(maxLen, 0.f);
      mUndo[c].assign(maxLen, 0.f);
    }
    mRampStep = 1.0 / std::max(1.0, kRampS * sampleRate);
    _Erase();
    mPlayGain = mDubGain = 0.0;
    _Publish();
  }

  void SetParams(const LooperParams& p)
  {
    mParams = p;
    mLevelTarget = std::pow(10.0, std::clamp(p.levelDB, -60.0, 12.0) / 20.0);
  }

  // A footswitch press (audio thread, between Process calls).
  void Press(Action a)
  {
    if (mMaxLen <= 0)
      return;
    switch (a)
    {
      case kRecPlay:
        switch (mState)
        {
          case kEmpty: _StartRecording(); break;
          case kRecording: _Close(kPlaying); break;
          case kPlaying: _StartOverdub(); break;
          case kOverdubbing: mState = kPlaying; break;
          case kStopped:
            if (mClearPending) // Clear was still fading the old loop out: drop it now and record a new one
            {
              _Erase();
              _StartRecording();
            }
            else
              _Play();
            break;
        }
        break;
      case kStop:
        if (mState == kRecording)
          _Close(kStopped);
        else if (mState == kPlaying || mState == kOverdubbing)
          mState = kStopped;
        else if (mState == kStopped && !mClearPending)
          _Play();
        break;
      case kUndo:
        if (mState == kOverdubbing)
          mState = kPlaying;
        if ((mState == kPlaying || mState == kStopped) && mUndoCount > 0 && mSwapLeft == 0)
        {
          // The take's every sample is in its range, so stopping its writes at once leaves no step behind:
          // the swap puts the whole range back.
          mDubGain = 0.0;
          _StartUndoSwap();
        }
        break;
      case kClear:
        if (mState == kRecording || (mState == kStopped && mPlayGain == 0.0) || mState == kEmpty)
          _Erase();
        else
        {
          mState = kStopped; // fade out, then erase (see Process)
          mClearPending = true;
        }
        break;
      default: break;
    }
    _Publish();
  }

  // Erases the loop at once (no fade): for a sample-rate change or a fresh session.
  void Reset()
  {
    _Erase();
    mPlayGain = mDubGain = 0.0;
    _Publish();
  }

  iplug::sample** Process(iplug::sample** inputs, int numChannels, int numFrames)
  {
    numChannels = std::clamp(numChannels, 1, 2);
    for (int c = 0; c < numChannels; c++)
    {
      if ((int)mOut[c].size() < numFrames) // (only if the host sends a bigger block than it said)
        mOut[c].resize(numFrames);
      mPtr[c] = mOut[c].data();
    }
    if (mMaxLen <= 0)
    {
      for (int c = 0; c < numChannels; c++)
        std::copy(inputs[c], inputs[c] + numFrames, mPtr[c]);
      return mPtr;
    }
    if (!mParams.engaged)
    {
      if (mState == kRecording)
        _Close(kPlaying);
      else if (mState == kOverdubbing)
        mState = kPlaying;
    }

    const bool stereo = numChannels == 2;
    const iplug::sample* inL = inputs[0];
    const iplug::sample* inR = stereo ? inputs[1] : inputs[0];
    iplug::sample* outL = mPtr[0];
    iplug::sample* outR = stereo ? mPtr[1] : nullptr;
    float* loopL = mLoop[0].data();
    float* loopR = mLoop[1].data();
    float* undoL = mUndo[0].data();
    float* undoR = mUndo[1].data();
    const double levelFrom = mLevel < 0.0 ? mLevelTarget : mLevel;
    const double levelStep = (mLevelTarget - levelFrom) / std::max(1, numFrames);
    const double fbLoss = 1.0 - std::clamp(mParams.feedback01, 0.0, 1.0);

    _SwapChunk(); // an undo in progress: swap the next part, ahead of the play head

    for (int s = 0; s < numFrames; s++)
    {
      const double xl = inL[s], xr = inR[s];
      const bool sounding = mState == kPlaying || mState == kOverdubbing;
      const double playTarget = sounding && mParams.engaged ? 1.0 : 0.0;
      const double dubTarget = mState == kOverdubbing && mParams.engaged ? 1.0 : 0.0;
      mPlayGain = _Toward(mPlayGain, playTarget);
      mDubGain = _Toward(mDubGain, dubTarget);
      double yl = 0.0, yr = 0.0;

      if (mState == kRecording)
      {
        loopL[mPos] = (float)xl;
        loopR[mPos] = (float)xr;
        if (++mPos >= mMaxLen)
          _Close(kPlaying); // full: the loop is kMaxSeconds long, and plays from the next sample
      }
      else if (mLen > 0 && (sounding || mPlayGain > 0.0 || mDubGain > 0.0))
      {
        const int i = mPos;
        double l = loopL[i], r = loopR[i];
        if (mXfadeLeft > 0) // just undone: fade from what was playing (now in the undo buffer) to this
        {
          const double w = _Smooth(1.0 - (double)mXfadeLeft / mXfadeLen);
          const bool swapped = _InUndoRange(i);
          const double ol = swapped ? undoL[i] : l, orr = swapped ? undoR[i] : r;
          l = ol + (l - ol) * w;
          r = orr + (r - orr) * w;
          mXfadeLeft--;
        }
        yl = l * mPlayGain;
        yr = r * mPlayGain;
        if (mDubGain > 0.0)
        {
          // Keep what this pass overwrites, once, for UNDO (the overdub's samples run on from mUndoStart).
          if (mUndoCount < mLen && (mUndoStart + mUndoCount) % mLen == i)
          {
            undoL[i] = loopL[i];
            undoR[i] = loopR[i];
            mUndoCount++;
            mRedo = false;
          }
          const double keep = 1.0 - mDubGain * fbLoss;
          loopL[i] = (float)(loopL[i] * keep + xl * mDubGain);
          loopR[i] = (float)(loopR[i] * keep + xr * mDubGain);
        }
        if (++mPos >= mLen)
          mPos = 0;
        if (mState == kStopped && mPlayGain == 0.0 && mDubGain == 0.0)
        {
          mPos = 0; // faded out: the next play starts from the top
          if (mClearPending)
            _Erase();
        }
      }

      // The seam: the loop's first samples fade from what you played right after closing it (the natural
      // continuation of its last sample) back to what was recorded, so the wrap from end to start is smooth.
      // (After the playback read above, so this pass still plays what was recorded.)
      if (mSeamLeft > 0 && mLen > 0)
      {
        const int k = mSeamLen - mSeamLeft;
        const double w = _Smooth((double)k / mSeamLen);
        loopL[k] = (float)(xl + (loopL[k] - xl) * w);
        loopR[k] = (float)(xr + (loopR[k] - xr) * w);
        mSeamLeft--;
      }

      const double level = levelFrom + levelStep * (s + 1);
      if (stereo)
      {
        outL[s] = (iplug::sample)(xl + yl * level);
        outR[s] = (iplug::sample)(xr + yr * level);
      }
      else
        outL[s] = (iplug::sample)(xl + 0.5 * (yl + yr) * level);
    }
    mLevel = mLevelTarget;
    _Publish();
    return mPtr;
  }

  // For the popup (any thread): the state, where the play head is and how long the loop is (seconds), and
  // whether UNDO would undo (1) or redo (2) something (0: nothing to undo).
  std::atomic<int> uiState{kEmpty};
  std::atomic<float> uiPosS{0.f}, uiLenS{0.f};
  std::atomic<int> uiUndo{0};
  double MaxSeconds() const { return kMaxSeconds; }

private:
  double _Toward(double g, double target) const
  {
    return target > g ? std::min(target, g + mRampStep) : std::max(target, g - mRampStep);
  }
  static double _Smooth(double t) { return t * t * (3.0 - 2.0 * t); }
  bool _InUndoRange(int i) const
  {
    if (mUndoCount <= 0 || mLen <= 0)
      return false;
    return ((i - mUndoStart) % mLen + mLen) % mLen < mUndoCount;
  }

  void _Erase()
  {
    mState = kEmpty;
    mLen = mPos = 0;
    mUndoCount = mUndoStart = 0;
    mRedo = false;
    mSwapLeft = mXfadeLeft = mSeamLeft = 0;
    mClearPending = false;
  }
  void _StartRecording()
  {
    _Erase();
    mState = kRecording;
    mPlayGain = mDubGain = 0.0;
  }
  // Ends recording: the loop is what was recorded, and plays (or waits, stopped) from the top.
  void _Close(State next)
  {
    if (mPos < (int)(kMinLoopS * mSampleRate))
    {
      _Erase();
      return;
    }
    mLen = mPos;
    mPos = 0;
    mSeamLen = mSeamLeft = std::max(1, std::min((int)(kRampS * mSampleRate), mLen / 4));
    mState = next;
  }
  void _Play()
  {
    if (mPlayGain == 0.0)
      mPos = 0;
    mState = kPlaying;
  }
  void _StartOverdub()
  {
    _FinishSwap();
    mState = kOverdubbing;
    mUndoStart = mPos; // a new take: UNDO now takes back this overdub (the one before it is kept)
    mUndoCount = 0;
    mRedo = false;
  }

  // UNDO swaps the overdub's range between the loop and the undo buffer (so a second UNDO swaps it back:
  // redo), kSwapPerBlock samples per block starting at the play head, so it stays ahead of playback and no
  // block does it all at once. Playback crossfades into the swapped audio over kRampS.
  static constexpr int kSwapPerBlock = 65536; // a 60 s take swaps in ~44 blocks, far ahead of the play head
  void _StartUndoSwap()
  {
    int offset = ((mPos - mUndoStart) % mLen + mLen) % mLen;
    if (offset >= mUndoCount)
      offset = 0; // the play head is outside the range: its start is the next part it reaches
    mSwapOffset = offset;
    mSwapLeft = mUndoCount;
    mXfadeLen = mXfadeLeft = std::max(1, std::min((int)(kRampS * mSampleRate), mLen / 4));
    mRedo = !mRedo;
    _SwapChunk();
  }
  void _SwapChunk(int limit = kSwapPerBlock)
  {
    if (mSwapLeft <= 0 || mLen <= 0)
      return;
    const int n = std::min(limit, mSwapLeft);
    for (int k = 0; k < n; k++)
    {
      const int i = (mUndoStart + mSwapOffset) % mLen;
      std::swap(mLoop[0][i], mUndo[0][i]);
      std::swap(mLoop[1][i], mUndo[1][i]);
      if (++mSwapOffset >= mUndoCount)
        mSwapOffset = 0;
    }
    mSwapLeft -= n;
  }
  void _FinishSwap() { _SwapChunk(mSwapLeft); }

  void _Publish()
  {
    uiState.store(mClearPending ? (int)kEmpty : (int)mState, std::memory_order_relaxed);
    const double sr = mSampleRate > 0.0 ? mSampleRate : 48000.0;
    uiPosS.store((float)(mPos / sr), std::memory_order_relaxed);
    uiLenS.store((float)((mState == kRecording ? mPos : mLen) / sr), std::memory_order_relaxed);
    uiUndo.store(mUndoCount > 0 && !mClearPending ? (mRedo ? 2 : 1) : 0, std::memory_order_relaxed);
  }

  LooperParams mParams;
  double mSampleRate = 0.0, mRampStep = 1.0;
  int mMaxLen = 0;
  std::vector<float> mLoop[2], mUndo[2];
  std::vector<iplug::sample> mOut[2];
  iplug::sample* mPtr[2] = {nullptr, nullptr};

  State mState = kEmpty;
  int mLen = 0, mPos = 0;
  double mPlayGain = 0.0, mDubGain = 0.0;
  double mLevel = -1.0, mLevelTarget = 1.0;
  bool mClearPending = false;
  int mSeamLen = 1, mSeamLeft = 0;
  int mUndoStart = 0, mUndoCount = 0;
  bool mRedo = false; // the last UNDO undid the overdub (so the next one redoes it)
  int mSwapLeft = 0, mSwapOffset = 0;
  int mXfadeLen = 1, mXfadeLeft = 0;
};
} // namespace pedals
