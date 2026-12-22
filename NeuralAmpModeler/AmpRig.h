// AmpRig.h (1.86.0): the merged AMP. The AMP block is a NAM capture (CaptureAmp), a Tube Lab circuit
// (tube::TubeStage), or both in one of four placements:
//
//   Capture            capture -> gate -> EQ                                  (the AMP block as before)
//   Circuit            lab stage -> gate -> EQ
//   Hybrid, Preamp     capture -> gate -> EQ -> lab tone stack + power amp    (as TUBE LAB's AMP Capture)
//                      (1.95.0, CIRCUIT DRIVE: the lab's module sets the capture's drive and tilt: CircuitDrive.h)
//   Hybrid, Whole Amp  capture -> gate -> EQ -> FEEL (REAL FEEL's sag, squish, OT, coil, host rate)
//   Hybrid, After Pre  lab preamp -> capture -> gate -> EQ -> lab tone stack + power amp     (heavy)
//   Hybrid, Parallel   capture and lab stage side by side, delay-matched, Mix -> gate -> EQ (heavy)
//
// "Gate" and "EQ" are the AMP block's noise gate gain and Bass/Mid/Treble (Post, both optional).
// The rig decides once per block what runs: parts a setting doesn't use aren't called. A change of
// engine or placement fades the old setup out over one block and the new one in over kFadeS, and
// resets the lab stages the new setup starts using, so a switch never clicks.
//
// Mono in, mono out. The rig owns its buffers (sized by Reset), the FEEL processor and the Parallel
// delay; the captures, the lab stages (two: After Preamp needs a second one for the power amp), the
// gate and the EQ belong to the caller and are passed in per block.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "CaptureAmp.h"
#include "CircuitDrive.h"
#include "RealFeel.h"
#include "TubeStage.h"

namespace amprig
{
enum Engine
{
  kEngineCapture = 0,
  kEngineCircuit,
  kEngineHybrid,
  kNumEngines
};
enum Placement
{
  kPlacePreamp = 0,
  kPlaceWholeAmp, // + FEEL
  kPlaceAfterPreamp,
  kPlaceParallel,
  kNumPlacements
};

// What the rig runs, from the AMP's settings and the lab it borrows.
struct Setup
{
  int engine = kEngineCapture;
  int placement = kPlacePreamp;
  double mix = 0.5; // Parallel: 0 = the capture only .. 1 = the lab only
  int labIndex = -1; // Which lab's stages are passed in (a different lab is a different routing)
  // Linear gains into the capture: `feed` where the capture is the amp's input (Capture, Whole Amp,
  // Parallel: REAL FEEL's Shared B+ feed, 1 without it); `drive` where it replaces the lab's preamp
  // (Preamp: the lab's Drive, 12 dB = unity, as TUBE LAB's AMP Capture).
  double feed = 1.0, drive = 1.0;
  // 1.95.0: Preamp only. The lab's playing module (MODULAR chassis) drives the capture as its circuit would
  // (CircuitDrive.h), on top of `drive`. Without a module it does nothing.
  bool circuitDrive = false;
  tube::TubeParams lab; // The borrowed lab's settings, as that lab reads them
  realfeel::Params feel; // Whole Amp + FEEL (the lab's FEEL switches and Depth)

  bool UsesCapture() const { return engine != kEngineCircuit; }
  // Which lab stages run: 0 none, 1 the first, 2 both.
  int LabStages() const
  {
    if (engine == kEngineCapture || (engine == kEngineHybrid && placement == kPlaceWholeAmp))
      return 0;
    return engine == kEngineHybrid && placement == kPlaceAfterPreamp ? 2 : 1;
  }
  bool SameRouting(const Setup& o) const
  {
    return engine == o.engine && (engine != kEngineHybrid || placement == o.placement)
           && (engine == kEngineCapture || labIndex == o.labIndex);
  }
};

template <typename Sample>
class AmpRig
{
public:
  using Gate = dsp::noise_gate::Gain;
  using Stack = dsp::tone_stack::AbstractToneStack;
  using Post = typename CaptureAmp<Sample>::template Post<Gate, Stack>;

  void Reset(double sampleRate, size_t maxFrames)
  {
    mSampleRate = sampleRate;
    mMaxFrames = std::max<size_t>(maxFrames, 1);
    mCapture.Reset(mMaxFrames);
    for (auto& b : mBuf)
      b.assign(mMaxFrames, 0.0);
    mDelay.assign(kMaxDelay, 0.0);
    mDelayPos = 0;
    mFeel.Reset(sampleRate);
    mDrive.Reset(sampleRate);
    mDriveOut = 1.0;
    mFadeGain = 1.0;
    mHaveActive = false;
  }

  // One block. `in`: the AMP's mono input (not modified). `stages`: the borrowed lab's two stages.
  // Returns the mono result (a buffer of the rig's, a stage's, the gate's or the EQ's).
  template <typename Model>
  Sample** Process(Sample* const* in, size_t numFrames, const Setup& setup, Model* capture, Model* warming,
                   const Post& post, tube::TubeStage* stages)
  {
    if (numFrames > mMaxFrames) // (The host broke its block size: grow once, as the other buffers do)
    {
      mMaxFrames = numFrames;
      for (auto& b : mBuf)
        b.resize(numFrames);
    }
    if (!mHaveActive)
    {
      _Enter(setup, stages, -1);
      mActive = setup;
      mHaveActive = true;
    }
    Sample** y;
    if (!setup.SameRouting(mActive))
    {
      // Last block of the old routing, faded out; the next block starts the new one from silence.
      const bool sameLab = setup.labIndex == mActive.labIndex;
      if (sameLab || mActive.LabStages() == 0)
      {
        Setup old = setup;
        old.engine = mActive.engine;
        old.placement = mActive.placement;
        y = _Run(in, numFrames, old, capture, warming, post, stages);
      }
      else
      {
        // The old routing ran another lab's stages (not passed in): its capture alone fades out, or
        // with none, a short silence.
        Setup old = setup;
        old.engine = kEngineCapture;
        if (mActive.UsesCapture())
          y = _Run(in, numFrames, old, capture, warming, post, stages);
        else
        {
          std::fill(mBuf[1].begin(), mBuf[1].begin() + numFrames, 0.0);
          mOutPtr[0] = mBuf[1].data();
          y = mOutPtr;
        }
      }
      _Ramp(y[0], numFrames, mFadeGain, 0.0);
      const int oldStages = sameLab ? mActive.LabStages() : -1;
      mActive = setup;
      _Enter(setup, stages, oldStages);
      mFadeGain = 0.0;
      return y;
    }
    mActive = setup;
    y = _Run(in, numFrames, setup, capture, warming, post, stages);
    if (mFadeGain < 1.0)
    {
      const double to = std::min(1.0, mFadeGain + (double)numFrames / (kFadeS * mSampleRate));
      _Ramp(y[0], numFrames, mFadeGain, to);
      mFadeGain = to;
    }
    return y;
  }

  // The rig's delay for `setup`, in samples, given the capture's and the stages' own.
  static int Latency(const Setup& setup, int captureLatency, const tube::TubeStage* stages)
  {
    const int s0 = stages[0].GetLatency(), s1 = stages[1].GetLatency();
    switch (setup.engine)
    {
      case kEngineCapture: return captureLatency;
      case kEngineCircuit: return s0;
      default: break;
    }
    switch (setup.placement)
    {
      case kPlacePreamp: return captureLatency + s0;
      case kPlaceWholeAmp: return captureLatency;
      case kPlaceAfterPreamp: return s0 + captureLatency + s1;
      default: return std::max(captureLatency, s0); // Parallel: the shorter path is delayed to match
    }
  }

  // REAL FEEL's sag on the capture's input in Whole Amp + FEEL (for the chassis/UI: not needed to run).
  double FeelPreampGain() const { return mFeel.PreampGain(); }
  // 1.95.0: CIRCUIT DRIVE's picture (any thread, wait-free; see circuitdrive::View).
  circuitdrive::View CircuitDriveView() const { return mDrive.Snapshot(); }

private:
  static constexpr double kFadeS = 0.02;
  static constexpr int kMaxDelay = 1 << 14; // Parallel alignment, samples (a capture's resampler is far less)

  template <typename Model>
  Sample** _Run(Sample* const* in, size_t n, const Setup& s, Model* capture, Model* warming, const Post& post,
                tube::TubeStage* stages)
  {
    Sample* buf0 = mBuf[0].data();
    if (s.engine == kEngineCapture)
      return mCapture.Process(in, 1, n, buf0, s.feed, capture, warming, post);
    if (s.engine == kEngineCircuit)
    {
      stages[0].SetParams(s.lab);
      return _Post(stages[0].Process(const_cast<Sample**>(in), 1, n), n, post);
    }
    switch (s.placement)
    {
      case kPlacePreamp:
      {
        Sample** c;
        // CIRCUIT DRIVE (switched off, it glides back to nothing, then this is skipped: as before, bit for bit).
        if (s.circuitDrive || mDrive.Active())
        {
          Sample* x = mBuf[2].data();
          std::copy(in[0], in[0] + n, x);
          const auto g = mDrive.Process(x, n, s.circuitDrive, s.lab.module, s.lab.moduleKnobs,
                                        stages[0].PreampSupplyScale());
          Sample* const tilted[1] = {x};
          c = mCapture.Process(tilted, 1, n, buf0, s.drive * g.in, capture, warming, post);
          _Ramp(c[0], n, mDriveOut, g.out); // Make-up
          mDriveOut = g.out;
        }
        else
          c = mCapture.Process(in, 1, n, buf0, s.drive, capture, warming, post);
        stages[0].SetParams(_CaptureAsPreamp(s.lab));
        return stages[0].Process(c, 1, n);
      }
      case kPlaceWholeAmp:
      {
        const double sag = s.feel.sharedSupply ? mFeel.PreampGain() : 1.0;
        Sample** c = mCapture.Process(in, 1, n, buf0, s.feed * sag, capture, warming, post);
        realfeel::Params f = s.feel;
        f.engaged = true;
        f.mix = 1.0;
        mFeel.SetParams(f);
        Sample* out[1] = {mBuf[1].data()};
        mFeel.Process(c, out, 1, (int)n);
        mOutPtr[0] = mBuf[1].data();
        return mOutPtr;
      }
      case kPlaceAfterPreamp:
      {
        stages[0].SetParams(_PreampOnly(s.lab));
        Sample** p = stages[0].Process(const_cast<Sample**>(in), 1, n);
        Sample** c = mCapture.Process(p, 1, n, buf0, 1.0, capture, warming, post);
        stages[1].SetParams(_CaptureAsPreamp(s.lab));
        return stages[1].Process(c, 1, n);
      }
      default: // Parallel
      {
        Sample** c = mCapture.Process(in, 1, n, buf0, s.feed, capture, warming, Post());
        stages[0].SetParams(s.lab);
        Sample** l = stages[0].Process(const_cast<Sample**>(in), 1, n);
        // Delay the earlier path by the difference, so the two line up.
        const int lc = capture != nullptr ? capture->GetLatency() : 0;
        const int d = std::clamp(stages[0].GetLatency() - lc, -(kMaxDelay - 1), kMaxDelay - 1);
        Sample* out = mBuf[1].data();
        const double m = std::clamp(s.mix, 0.0, 1.0);
        for (size_t i = 0; i < n; i++)
        {
          const Sample early = d >= 0 ? c[0][i] : l[0][i];
          mDelay[mDelayPos] = early;
          const Sample delayed = mDelay[(mDelayPos - std::abs(d) + kMaxDelay) & (kMaxDelay - 1)];
          mDelayPos = (mDelayPos + 1) & (kMaxDelay - 1);
          const Sample cap = d >= 0 ? delayed : c[0][i];
          const Sample lab = d >= 0 ? l[0][i] : delayed;
          out[i] = (1.0 - m) * cap + m * lab;
        }
        mOutPtr[0] = out;
        return _Post(mOutPtr, n, post);
      }
    }
  }

  Sample** _Post(Sample** y, size_t n, const Post& post)
  {
    if (post.gate != nullptr)
      y = post.gate->Process(y, 1, n);
    if (post.toneStack != nullptr)
      y = post.toneStack->Process(y, 1, (int)n);
    return y;
  }

  // The lab with the capture as its preamp (as TUBE LAB's AMP Capture: circuit engine).
  static tube::TubeParams _CaptureAsPreamp(tube::TubeParams p)
  {
    p.circuit = true;
    p.capture = true;
    return p;
  }
  // The lab's preamp only, into the capture: no tone stack (the second stage has it), no power amp,
  // and its Mix and Output left to the second stage.
  static tube::TubeParams _PreampOnly(tube::TubeParams p)
  {
    p.capture = false;
    p.powerAmp = false;
    p.toneStack = 0;
    p.mix = 1.0;
    p.outputDB = 0.0;
    p.ripple = false;
    return p;
  }

  // Stages the new routing uses that the old one didn't start from rest (old = -1: nothing ran).
  void _Enter(const Setup& s, tube::TubeStage* stages, int oldStages)
  {
    const int want = s.LabStages();
    for (int k = std::max(oldStages, 0); k < want; k++)
      stages[k].Reset(mSampleRate, (int)mMaxFrames);
    if (s.engine == kEngineHybrid && s.placement == kPlaceWholeAmp)
      mFeel.Reset(mSampleRate);
    mDrive.Clear(); // (A new routing starts from silence: CIRCUIT DRIVE starts from nothing too)
    mDriveOut = 1.0;
    std::fill(mDelay.begin(), mDelay.end(), 0.0);
  }

  static void _Ramp(Sample* y, size_t n, double from, double to)
  {
    for (size_t i = 0; i < n; i++)
      y[i] *= from + (to - from) * (double)(i + 1) / (double)n;
  }

  CaptureAmp<Sample> mCapture;
  realfeel::RealFeel mFeel;
  circuitdrive::CircuitDrive mDrive;
  double mDriveOut = 1.0; // CIRCUIT DRIVE's make-up last block
  std::vector<Sample> mBuf[3]; // [2]: CIRCUIT DRIVE's tilted input
  std::vector<Sample> mDelay;
  int mDelayPos = 0;
  Sample* mOutPtr[1] = {};
  Setup mActive;
  bool mHaveActive = false;
  double mFadeGain = 1.0;
  double mSampleRate = 48000.0;
  size_t mMaxFrames = 1;
};
} // namespace amprig
