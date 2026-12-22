#pragma once

// Pedals added in 1.95.0. Each is modelled on how that kind of pedal behaves, not on any one circuit:
//   Fuzz   -- two transistor-style clipping stages and a starve control (Bias): Warm (round, and cleans up
//             when you play softly), Hard (brighter, flatter) or Octave (the signal is rectified between
//             the stages, which adds an octave up).
//   Vibe   -- four light-driven phase stages with uneven sweep ranges. The lamp glows up faster than it
//             cools, which makes the lopsided, throbbing sweep. Chorus (with the dry signal) or Vibrato.
//   Rotary -- a rotating speaker: a horn and a drum, each with its own Doppler shift, loudness swing and
//             spin-up time, heard by two microphones (stereo). Slow / Fast, and Brake.
//   Freeze -- holds what you just played as an endless, even drone (overlapping grains from a short
//             snapshot) to play over. Stack layers each new snapshot on top of the old.
// Same call convention as Pedals.h: Process(inputs, numChannels, numFrames) returns the pedal's own output
// buffers (at most two channels); knobs glide (pedals::Glide).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "NewPedals.h"

namespace pedals
{

// tanh with first-order antiderivative anti-aliasing, like AdaaTanh, but it keeps F(previous input), so
// each sample costs one log(cosh) instead of two.
struct AdaaTanhCached
{
  double x1 = 0.0, f1 = 0.0;
  void Reset(double x0 = 0.0)
  {
    x1 = x0;
    f1 = AdaaTanh::F(x0);
  }
  double Process(double x)
  {
    const double d = x - x1;
    const double f = AdaaTanh::F(x);
    const double y = std::fabs(d) < 1e-5 ? std::tanh(0.5 * (x + x1)) : (f - f1) / d;
    x1 = x;
    f1 = f;
    return y;
  }
};

// A small, fast random number generator for the audio thread (xorshift32): uniform in [0, 1).
struct FastRandom
{
  uint32_t state = 0x9E3779B9u;
  double Next()
  {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return (state >> 8) * (1.0 / 16777216.0);
  }
};

// 2x up- and downsampling around a nonlinearity, with a two-path polyphase allpass halfband (12
// coefficients): flat (to 0.0001 dB) up to 0.45 of the host rate -- 21.6 kHz at 48k -- and -104 dB or more
// from 0.55 (26.4 kHz) up, so harmonics past the host Nyquist don't fold back. It's minimum phase: no
// latency to report, just a little phase shift near the top of the band. One channel.
class Halfband2x
{
public:
  void Reset() { mUpA = mUpB = mDownA = mDownB = Path(); mPrevOdd = 0.0; }
  // One host-rate sample in, two at twice the rate out (in time order).
  void Up(double x, double& even, double& odd)
  {
    even = mUpA.Process(x, kA);
    odd = mUpB.Process(x, kB);
  }
  // Two samples at twice the rate in (in time order), one host-rate sample out.
  double Down(double even, double odd)
  {
    const double y = 0.5 * (mDownA.Process(even, kA) + mDownB.Process(mPrevOdd, kB));
    mPrevOdd = odd;
    return y;
  }

private:
  static constexpr int kN = 6;
  static constexpr double kA[kN] = {0.036681502163648017, 0.2746317593794541, 0.56109896978791948,
                                    0.769741833862266,    0.8922608180038789, 0.962094548378084};
  static constexpr double kB[kN] = {0.13654762463195771, 0.42313861743656667, 0.6775400499741616,
                                    0.839889624849638,   0.9315419599631839,  0.9878163707328971};
  // A chain of first-order allpasses, (c + z^-1) / (1 + c z^-1): one of the halfband's two paths.
  struct Path
  {
    double x1[kN] = {}, y1[kN] = {};
    double Process(double x, const double* c)
    {
      for (int k = 0; k < kN; k++)
      {
        const double y = c[k] * (x - y1[k]) + x1[k];
        x1[k] = x;
        y1[k] = y;
        x = y;
      }
      return x;
    }
  };
  Path mUpA, mUpB, mDownA, mDownB;
  double mPrevOdd = 0.0;
};

// ============================================================================================
// Fuzz: input coupling high-pass, stage 1 (a biased soft clip), [Octave: full-wave rectified and mixed in],
// a soft dead zone and an envelope sag that grow as Bias starves the circuit (gating, sputter), stage 2
// (a harder biased clip), then a tone control that blends a low-passed and a
// high-passed copy (the mids scoop in the middle of its travel) and Volume. Everything from stage 1 to the
// last clip runs at twice the host rate (Halfband2x): at full Fuzz the clipping makes harmonics far past
// the host Nyquist, and at the host rate they folded back as grit (aliasing -40 dB re the note on a
// 1.2 kHz sine; TIGHT DRIVE, with 20 dB less gain, measures -63).
struct FuzzParams
{
  int mode = 0; // Fuzz::Mode
  double fuzz01 = 0.6; // gain: 18 dB .. 60 dB in all
  double tone01 = 0.5; // dark .. bright
  double bias01 = 1.0; // 1 = fully fed; lower starves it (gated, sputtering, lopsided)
  double volumeDB = 0.0;
};

class Fuzz
{
public:
  enum Mode
  {
    kWarm,
    kHard,
    kOctave,
    kNumModes
  };

  void SetSampleRate(double sr)
  {
    mSampleRate = sr;
    for (int c = 0; c < 2; c++)
    {
      mPreLP[c].LowPass(2.0 * sr, 5000.0); // (inside the 2x section)
      mOver[c].Reset();
      mToneLP[c].LowPass(sr, 650.0);
      mToneHP[c].HighPass(sr, 1100.0);
      mPostLP[c].LowPass(sr, 7000.0);
      mDcHP[c].HighPass(sr, 15.0);
      for (Biquad* b : {&mInHP[c], &mMidHP[c], &mPreLP[c], &mToneLP[c], &mToneHP[c], &mPostLP[c], &mDcHP[c]})
        b->Reset();
      mEnv[c] = 0.0;
    }
    mMode = mNextMode;
    mModeSetUp = false;
    mDuck = 1.0;
  }

  void SetParams(const FuzzParams& p)
  {
    mNextMode = std::clamp(p.mode, 0, (int)kNumModes - 1);
    mGainDB.Set(18.0 + 42.0 * std::clamp(p.fuzz01, 0.0, 1.0));
    mTone.Set(std::clamp(p.tone01, 0.0, 1.0));
    mStarve.Set(1.0 - std::clamp(p.bias01, 0.0, 1.0));
    mVolume.Set(std::pow(10.0, std::clamp(p.volumeDB, -40.0, 20.0) / 20.0));
  }

  sample** Process(sample** inputs, int numChannels, int numFrames)
  {
    numChannels = std::min(numChannels, 2);
    mBuf.Ensure(numChannels, numFrames);
    const double sr = mSampleRate;
    if (!mModeSetUp)
      _SetUpMode();
    const double coef = GlideCoef(kKnobGlideS, sr);
    const double* gainDB = mGainDB.Fill(mG[0], numFrames, coef);
    const double* tone = mTone.Fill(mG[1], numFrames, coef);
    const double* starve = mStarve.Fill(mG[2], numFrames, coef);
    const double* volume = mVolume.Fill(mG[3], numFrames, coef);
    const double envA = GlideCoef(0.002, 2.0 * sr), envR = GlideCoef(0.08, 2.0 * sr); // (at the 2x rate)
    const double duckStep = 1.0 / (kDuckS * sr);
    for (int s = 0; s < numFrames; s++)
    {
      // A new mode: duck out, switch while silent, come back in (switching on the fly clicked).
      if (mNextMode != mMode)
      {
        mDuck -= duckStep;
        if (mDuck <= 0.0)
        {
          mDuck = 0.0;
          mMode = mNextMode;
          _SetUpMode();
        }
      }
      else if (mDuck < 1.0)
        mDuck = std::min(1.0, mDuck + duckStep);
      const double b1 = _Bias1(), tb1 = std::tanh(b1);
      // The gain is split over the two stages; Hard runs hotter. (pow only when it moves.)
      const double stageDB = gainDB[s] + (mMode == kHard ? 6.0 : 0.0);
      if (stageDB != mHalfForDB)
      {
        mHalf = std::pow(10.0, stageDB / 40.0);
        mHalfForDB = stageDB;
      }
      const double half = mHalf;
      const double st = starve[s];
      const double deadZone = 0.35 * st; // in stage 1's output units (it peaks at 1)
      const double b2 = kBias2 + 0.45 * st; // a starved stage 2 clips lopsided
      const double tb2 = std::tanh(b2);
      const double t = tone[s];
      // The clipping stages, at the 2x rate.
      auto clip = [&](int c, double x) {
        x = mClip1[c].Process(x * half + b1) - tb1;
        if (mMode == kOctave)
          x = 0.3 * x + std::fabs(x); // the rectifier: twice the frequency (its DC goes in mMidHP)
        x = mMidHP[c].Process(mPreLP[c].Process(x));
        // Starve: a dead zone around zero (soft, so it doesn't alias) gates the quiet end of each note,
        // and the stage's gain sags as the note gets louder (the supply droops).
        mEnv[c] += (std::fabs(x) > mEnv[c] ? envA : envR) * (std::fabs(x) - mEnv[c]);
        if (deadZone > 1e-4)
          x -= deadZone * std::tanh(x / deadZone);
        const double sag = 1.0 / (1.0 + 3.0 * st * mEnv[c]);
        x = mClip2[c].Process(x * half * sag + b2) - tb2;
        return x;
      };
      for (int c = 0; c < numChannels; c++)
      {
        double even, odd;
        mOver[c].Up(mInHP[c].Process(inputs[c][s]), even, odd);
        even = clip(c, even);
        odd = clip(c, odd);
        double x = mDcHP[c].Process(mOver[c].Down(even, odd));
        // Tone: dark end low-passed, bright end high-passed (with a little more level: it loses more).
        const double lo = mToneLP[c].Process(x), hi = mToneHP[c].Process(x);
        x = mPostLP[c].Process((1.0 - t) * lo + t * 1.4 * hi);
        mBuf.out[c][s] = static_cast<sample>(x * kOutputScale * volume[s] * mDuck);
      }
    }
    return mBuf.ptrs.data();
  }

private:
  // Stage 1's lopsidedness (even harmonics): Warm's is the strongest.
  double _Bias1() const { return mMode == kWarm ? 0.25 : 0.06; }
  // The current mode's filters, and its clipping stages at rest.
  void _SetUpMode()
  {
    const double sr = mSampleRate;
    for (int c = 0; c < 2; c++)
    {
      // Warm has the bigger input cap (more low end into the clipping); Octave's rectified signal needs its
      // DC taken out quickly, or every note thumps.
      mInHP[c].HighPass(sr, mMode == kWarm ? 70.0 : 130.0);
      mMidHP[c].HighPass(2.0 * sr, mMode == kOctave ? 90.0 : 30.0); // (inside the 2x section)
      mClip1[c].Reset(_Bias1());
      mClip2[c].Reset(kBias2);
    }
    mModeSetUp = true;
  }

  static constexpr double kBias2 = 0.1;
  static constexpr double kDuckS = 0.004;
  // A fuzz is a near-square wave, as loud played softly as hard: this puts Volume 0 dB a few dB over a
  // typical clean signal.
  static constexpr double kOutputScale = 0.12;
  double mSampleRate = 48000.0;
  int mMode = kWarm, mNextMode = kWarm;
  bool mModeSetUp = false;
  double mDuck = 1.0;
  double mHalf = 1.0, mHalfForDB = -1e9;
  Biquad mInHP[2], mMidHP[2], mPreLP[2], mToneLP[2], mToneHP[2], mPostLP[2], mDcHP[2];
  AdaaTanhCached mClip1[2], mClip2[2];
  Halfband2x mOver[2];
  double mEnv[2] = {};
  Glide mGainDB, mTone, mStarve, mVolume;
  std::vector<double> mG[4];
  PedalBuffers mBuf;
};

// ============================================================================================
// Vibe: four first-order allpass stages whose corner frequencies are set by light-dependent resistors
// lit by one lamp. The LFO drives the lamp, the lamp glows up quickly and cools slowly, and the resistance
// follows the light on a log scale -- so the sweep spends longer at one end and throbs. The stages have
// uneven ranges (different capacitors), which spreads the notches. Both channels share the one lamp.
struct VibeParams
{
  int mode = 0; // Vibe::Mode
  double speedHz = 3.0;
  double intensity01 = 0.7;
  double volumeDB = 0.0;
};

class Vibe
{
public:
  enum Mode
  {
    kChorus, // dry + phase-shifted: moving notches and the throb
    kVibrato, // phase-shifted only: a pitch wobble
    kNumModes
  };

  void SetSampleRate(double sr)
  {
    mSampleRate = sr;
    for (auto& st : mState)
      st = State();
    mPhase = 0.0;
    mLamp = 0.0;
  }

  void SetParams(const VibeParams& p)
  {
    mMode = std::clamp(p.mode, 0, (int)kNumModes - 1);
    mSpeed.Set(std::clamp(p.speedHz, 0.1, 12.0));
    mIntensity.Set(std::clamp(p.intensity01, 0.0, 1.0));
    mWet.Set(mMode == kVibrato ? 1.0 : 0.5);
    mVolume.Set(std::pow(10.0, std::clamp(p.volumeDB, -40.0, 20.0) / 20.0));
  }

  sample** Process(sample** inputs, int numChannels, int numFrames)
  {
    numChannels = std::min(numChannels, 2);
    mBuf.Ensure(numChannels, numFrames);
    const double sr = mSampleRate;
    const double coef = GlideCoef(kKnobGlideS, sr);
    const double* speed = mSpeed.Fill(mG[0], numFrames, coef);
    const double* intensity = mIntensity.Fill(mG[1], numFrames, coef);
    const double* wet = mWet.Fill(mG[2], numFrames, GlideCoef(0.05, sr));
    const double* volume = mVolume.Fill(mG[3], numFrames, coef);
    const double lampUp = GlideCoef(0.006, sr), lampDown = GlideCoef(0.035, sr);
    const double maxHz = 0.42 * sr;
    for (int s = 0; s < numFrames; s++)
    {
      const double drive = 0.5 - 0.5 * std::cos(mPhase);
      mLamp += (drive > mLamp ? lampUp : lampDown) * (drive - mLamp);
      mPhase += 2.0 * kPedalsPi * speed[s] / sr;
      if (mPhase > 2.0 * kPedalsPi)
        mPhase -= 2.0 * kPedalsPi;
      // Light up = resistance down = corner up, over kOctaves at full intensity.
      const double sweep = std::exp2(kOctaves * intensity[s] * mLamp * mLamp);
      double a[kStages];
      for (int k = 0; k < kStages; k++)
      {
        const double f = std::min(kBaseHz * kStageRatio[k] * sweep, maxHz);
        const double tn = std::tan(kPedalsPi * f / sr);
        a[k] = (tn - 1.0) / (tn + 1.0);
      }
      const double w = wet[s];
      // Even dry/wet costs about 3 dB in the notches; vibrato (all wet) costs nothing.
      const double makeup = 1.0 / std::sqrt((1.0 - w) * (1.0 - w) + w * w);
      for (int c = 0; c < numChannels; c++)
      {
        State& st = mState[c];
        const double in = inputs[c][s];
        double x = in;
        for (int k = 0; k < kStages; k++)
        {
          const double y = a[k] * x + st.x1[k] - a[k] * st.y1[k];
          st.x1[k] = x;
          st.y1[k] = y;
          x = y;
        }
        mBuf.out[c][s] = static_cast<sample>(((1.0 - w) * in + w * x) * makeup * volume[s]);
      }
    }
    return mBuf.ptrs.data();
  }

private:
  static constexpr int kStages = 4;
  static constexpr double kBaseHz = 80.0;
  static constexpr double kOctaves = 4.3;
  static constexpr double kStageRatio[kStages] = {1.0, 0.6, 2.4, 5.2};
  struct State
  {
    double x1[kStages] = {};
    double y1[kStages] = {};
  };
  double mSampleRate = 48000.0;
  int mMode = kChorus;
  State mState[2];
  double mPhase = 0.0, mLamp = 0.0;
  Glide mSpeed, mIntensity, mWet, mVolume;
  std::vector<double> mG[4];
  PedalBuffers mBuf;
};

// ============================================================================================
// Rotary: the input (summed to mono) through an optional overdriven preamp, split at 800 Hz (4th-order
// crossover that sums flat), then a spinning horn (highs) and drum (lows). Each band is read from a short
// delay line by two microphones; the rotor's angle relative to each mic sets the delay (Doppler: about
// +-0.4 ms for the horn, +-0.12 ms for the drum) and the loudness (the horn is directional, and darker when
// facing away). The rotors speed up and slow down at their own rates: the light horn in about a second, the
// heavy drum over several. Brake stops both. Always two channels out (the mics), whatever comes in.
struct RotaryParams
{
  bool fast = false;
  bool brake = false;
  double ramp01 = 0.5; // how quickly the rotors change speed (0 quick .. 1 slow)
  double drive01 = 0.0;
  double balance01 = 0.5; // 0 drum only .. 1 horn only
  double width01 = 0.8; // the mics' spread: 0 mono .. 1 opposite sides
  double mix01 = 1.0;
};

class Rotary
{
public:
  void SetSampleRate(double sr)
  {
    mSampleRate = sr;
    for (int k = 0; k < 2; k++)
    {
      mLP[k].LowPass(sr, kCrossoverHz);
      mLP[k].Reset();
      mHP[k].HighPass(sr, kCrossoverHz);
      mHP[k].Reset();
    }
    int n = 1;
    while (n < (int)(0.004 * sr) + 8)
      n <<= 1;
    for (auto* line : {&mHornLine, &mDrumLine})
      line->assign(n, 0.0);
    mMask = n - 1;
    mWrite = 0;
    mDrive.Reset();
    mHornFacing[0] = mHornFacing[1] = 0.0;
    // A rotor spinning at its slow speed from the start, not spinning up as the session opens.
    mHornHz = kHornSlowHz;
    mDrumHz = kDrumSlowHz;
    // At 1 kHz the one-pole that darkens the horn facing away; at 10 kHz facing a mic.
    mFarCoef = 1.0 - std::exp(-2.0 * kPedalsPi * 2500.0 / sr);
    mNearCoef = 1.0 - std::exp(-2.0 * kPedalsPi * std::min(12000.0, 0.45 * sr) / sr);
  }

  void SetParams(const RotaryParams& p)
  {
    mFast = p.fast;
    mBrake = p.brake;
    mRamp = std::clamp(p.ramp01, 0.0, 1.0);
    mDriveAmt.Set(std::clamp(p.drive01, 0.0, 1.0));
    mBalance.Set(std::clamp(p.balance01, 0.0, 1.0));
    mWidth.Set(std::clamp(p.width01, 0.0, 1.0));
    mMix.Set(std::clamp(p.mix01, 0.0, 1.0));
  }

  sample** Process(sample** inputs, int numChannels, int numFrames)
  {
    numChannels = std::min(numChannels, 2);
    mBuf.Ensure(2, numFrames);
    const double sr = mSampleRate;
    const double coef = GlideCoef(kKnobGlideS, sr);
    const double* drive = mDriveAmt.Fill(mG[0], numFrames, coef);
    const double* balance = mBalance.Fill(mG[1], numFrames, coef);
    const double* width = mWidth.Fill(mG[2], numFrames, coef);
    const double* mix = mMix.Fill(mG[3], numFrames, coef);
    // Rotor speed targets and how quickly they're reached (speeding up is quicker than coasting down).
    const double hornTarget = mBrake ? 0.0 : mFast ? kHornFastHz : kHornSlowHz;
    const double drumTarget = mBrake ? 0.0 : mFast ? kDrumFastHz : kDrumSlowHz;
    const double rampScale = 0.25 + 1.5 * mRamp;
    const double hornCoef = GlideCoef((hornTarget > mHornHz ? 0.8 : 1.2) * rampScale, sr);
    const double drumCoef = GlideCoef((drumTarget > mDrumHz ? 4.5 : 5.5) * rampScale, sr);
    const double hornBase = 0.0012 * sr, hornDepth = 0.0004 * sr;
    const double drumBase = 0.0012 * sr, drumDepth = 0.00012 * sr;
    for (int s = 0; s < numFrames; s++)
    {
      mHornHz += hornCoef * (hornTarget - mHornHz);
      mDrumHz += drumCoef * (drumTarget - mDrumHz);
      mHornAngle += 2.0 * kPedalsPi * mHornHz / sr;
      mDrumAngle += 2.0 * kPedalsPi * mDrumHz / sr;
      if (mHornAngle > 2.0 * kPedalsPi)
        mHornAngle -= 2.0 * kPedalsPi;
      if (mDrumAngle > 2.0 * kPedalsPi)
        mDrumAngle -= 2.0 * kPedalsPi;

      double in = 0.0;
      for (int c = 0; c < numChannels; c++)
        in += inputs[c][s];
      in /= numChannels;
      // The preamp: clean at 0 (the clip runs at half level, where tanh is nearly straight), driven above.
      const double g = 0.5 * (1.0 + 9.0 * drive[s] * drive[s]);
      const double pre = mDrive.Process(in * g) / g * (1.0 + drive[s]);
      const double lo = mLP[1].Process(mLP[0].Process(pre));
      const double hi = mHP[1].Process(mHP[0].Process(pre));
      mHornLine[mWrite] = hi;
      mDrumLine[mWrite] = lo;

      const double hornGain = std::min(1.0, 2.0 * balance[s]) / 0.62; // (the swing's average loudness)
      const double drumGain = std::min(1.0, 2.0 * (1.0 - balance[s])) / 0.78;
      const double micHalfAngle = 0.5 * kPedalsPi * width[s];
      double wet[2];
      for (int m = 0; m < 2; m++)
      {
        const double micAngle = m == 0 ? -micHalfAngle : micHalfAngle;
        const double hRel = mHornAngle - micAngle, dRel = mDrumAngle - micAngle;
        const double hFace = 0.5 + 0.5 * std::cos(hRel); // 1 facing this mic, 0 facing away
        double h = _Read(mHornLine, hornBase + hornDepth * std::sin(hRel));
        mHornFacing[m] += (mFarCoef + (mNearCoef - mFarCoef) * hFace) * (h - mHornFacing[m]);
        h = mHornFacing[m] * (0.25 + 0.75 * hFace);
        const double d = _Read(mDrumLine, drumBase + drumDepth * std::sin(dRel)) * (0.6 + 0.4 * (0.5 + 0.5 * std::cos(dRel)));
        wet[m] = hornGain * h + drumGain * d;
      }
      mWrite = (mWrite + 1) & mMask;
      for (int c = 0; c < 2; c++)
        mBuf.out[c][s] = static_cast<sample>((1.0 - mix[s]) * inputs[std::min(c, numChannels - 1)][s] + mix[s] * wet[c]);
    }
    return mBuf.ptrs.data();
  }

private:
  // delaySamples back from the newest sample, cubic (Hermite) interpolated.
  double _Read(const std::vector<double>& line, double delaySamples) const
  {
    const double pos = (double)mWrite - delaySamples;
    const double fl = std::floor(pos);
    const double f = pos - fl;
    const int i = (int)fl;
    const double ym1 = line[(i - 1) & mMask], y0 = line[i & mMask], y1 = line[(i + 1) & mMask],
                 y2 = line[(i + 2) & mMask];
    const double c1 = 0.5 * (y1 - ym1), c2 = ym1 - 2.5 * y0 + 2.0 * y1 - 0.5 * y2,
                 c3 = 0.5 * (y2 - ym1) + 1.5 * (y0 - y1);
    return ((c3 * f + c2) * f + c1) * f + y0;
  }

  static constexpr double kCrossoverHz = 800.0;
  static constexpr double kHornSlowHz = 0.83, kHornFastHz = 6.8;
  static constexpr double kDrumSlowHz = 0.7, kDrumFastHz = 5.9;
  double mSampleRate = 48000.0;
  bool mFast = false, mBrake = false;
  double mRamp = 0.5;
  Biquad mLP[2], mHP[2];
  std::vector<double> mHornLine, mDrumLine;
  int mMask = 0, mWrite = 0;
  AdaaTanhCached mDrive;
  double mHornHz = kHornSlowHz, mDrumHz = kDrumSlowHz, mHornAngle = 0.0, mDrumAngle = 1.3;
  double mHornFacing[2] = {};
  double mFarCoef = 0.3, mNearCoef = 0.8;
  Glide mDriveAmt, mBalance, mWidth, mMix;
  std::vector<double> mG[4];
  PedalBuffers mBuf;
};

// ============================================================================================
// Freeze: the input always runs into a short ring buffer. Switching Hold on takes a snapshot of the last
// kSnapshotS and plays it as a drone: kVoices overlapping Hann-windowed grains, each starting at a random
// place in the snapshot (all channels together, so the stereo image holds). Two drone slots crossfade, so a
// new snapshot never jumps; with Stack on, the new snapshot is layered on the old one. Hold off lets the
// drone fade over Fall, and so does switching the pedal off (the grid lets it ring out until it's silent).
// Only a press of Hold takes a snapshot: switching the pedal back on with Hold still on stays quiet (the ring
// didn't hear anything while the pedal was off) until Hold goes off and on again.
struct FreezeParams
{
  bool engaged = true; // the pedal's On switch
  bool hold = false;
  bool stack = false;
  double riseS = 0.3; // fade in (and the crossfade to a new snapshot)
  double fallS = 2.0; // fade out after Hold goes off
  double tone01 = 1.0; // the drone's top end: dark .. open
  double levelDB = 0.0; // the drone's level
  double dry01 = 1.0; // your live playing
};

class Freeze
{
public:
  // Sized for the rate (memory: 2 slots + the ring, (2 + 1) x kSnapshotS x 2 channels of float).
  void SetSampleRate(double sr)
  {
    mSampleRate = sr;
    mLen = std::max(64, (int)(kSnapshotS * sr));
    mGrainLen = std::max(32, (int)(kGrainS * sr));
    for (int c = 0; c < 2; c++)
    {
      mRing[c].assign(mLen, 0.0f);
      for (Slot& sl : mSlots)
        sl.buf[c].assign(mLen, 0.0f);
      mToneLP[c].Reset();
    }
    for (Slot& sl : mSlots)
      sl.gain = sl.target = 0.0;
    mRingPos = 0;
    mWasHoldSwitch = false;
    mLastTone = -1.0;
  }

  void SetParams(const FreezeParams& p)
  {
    mHoldSwitch = p.hold;
    mEngaged = p.engaged;
    mStack = p.stack;
    mRiseS = std::clamp(p.riseS, 0.005, 10.0);
    mFallS = std::clamp(p.fallS, 0.02, 30.0);
    mTone.Set(std::clamp(p.tone01, 0.0, 1.0));
    mLevel.Set(std::pow(10.0, std::clamp(p.levelDB, -40.0, 20.0) / 20.0));
    mDry.Set(std::clamp(p.dry01, 0.0, 1.0));
  }

  sample** Process(sample** inputs, int numChannels, int numFrames)
  {
    numChannels = std::min(numChannels, 2);
    mBuf.Ensure(numChannels, numFrames);
    const double sr = mSampleRate;
    const bool hold = mHoldSwitch && mEngaged;
    if (hold && !mWasHoldSwitch)
      _Capture(numChannels);
    else if (!hold)
      for (Slot& sl : mSlots)
        sl.target = 0.0;
    mWasHoldSwitch = mHoldSwitch;
    const double coef = GlideCoef(kKnobGlideS, sr);
    const double* level = mLevel.Fill(mG[0], numFrames, coef);
    const double* dry = mDry.Fill(mG[1], numFrames, coef);
    mTone.Fill(mG[2], numFrames, coef);
    const double tone = mTone.value;
    if (tone != mLastTone)
    {
      // 700 Hz .. 18 kHz, on a log scale (the filter is updated once a block; the knob glides).
      for (int c = 0; c < 2; c++)
        mToneLP[c].LowPass(sr, 700.0 * std::pow(18000.0 / 700.0, tone));
      mLastTone = tone;
    }
    const double riseStep = 1.0 / (mRiseS * sr), fallStep = 1.0 / (mFallS * sr);
    const double grainInc = 1.0 / mGrainLen;
    for (int s = 0; s < numFrames; s++)
    {
      for (int c = 0; c < numChannels; c++)
        mRing[c][mRingPos] = (float)inputs[c][s];
      mRingPos = mRingPos + 1 == mLen ? 0 : mRingPos + 1;

      double drone[2] = {0.0, 0.0};
      for (Slot& sl : mSlots)
      {
        if (sl.gain == 0.0 && sl.target == 0.0)
          continue;
        const double step = sl.target > sl.gain ? riseStep : (hold ? riseStep : fallStep);
        sl.gain = sl.target > sl.gain ? std::min(sl.target, sl.gain + step) : std::max(sl.target, sl.gain - step);
        const double g = std::sin(0.5 * kPedalsPi * sl.gain); // equal power: crossfades don't dip
        for (Voice& v : sl.voices)
        {
          const double win = 0.5 - 0.5 * std::cos(2.0 * kPedalsPi * v.phase);
          const int i = v.start + (int)(v.phase * mGrainLen);
          for (int c = 0; c < numChannels; c++)
            drone[c] += g * win * sl.buf[c][i];
          v.phase += grainInc;
          if (v.phase >= 1.0)
          {
            v.phase -= 1.0;
            v.start = _RandomStart();
          }
        }
      }
      for (int c = 0; c < numChannels; c++)
      {
        // kVoices Hann windows a quarter apart sum to 2.
        const double d = mToneLP[c].Process(drone[c] * (2.0 / kVoices));
        mBuf.out[c][s] = static_cast<sample>(dry[s] * inputs[c][s] + level[s] * d);
      }
    }
    return mBuf.ptrs.data();
  }

private:
  static constexpr double kSnapshotS = 0.45;
  static constexpr double kGrainS = 0.2;
  static constexpr int kVoices = 4;
  struct Voice
  {
    int start = 0;
    double phase = 0.0;
  };
  struct Slot
  {
    std::vector<float> buf[2];
    double gain = 0.0, target = 0.0;
    Voice voices[kVoices];
  };

  int _RandomStart() { return (int)(mRandom.Next() * (mLen - mGrainLen - 1)); }

  // Hold just went on: the last kSnapshotS into the quieter slot (with the louder one's drone under it, on
  // Stack), which fades in while the other fades out.
  void _Capture(int numChannels)
  {
    const int from = mSlots[0].gain >= mSlots[1].gain ? 0 : 1, to = 1 - from;
    Slot& src = mSlots[from];
    Slot& dst = mSlots[to];
    const bool layer = mStack && src.gain > 0.0;
    for (int c = 0; c < 2; c++)
    {
      const int ch = std::min(c, numChannels - 1);
      for (int i = 0; i < mLen; i++)
      {
        const float fresh = mRing[ch][(mRingPos + i) % mLen]; // oldest first
        dst.buf[c][i] = layer ? 0.7f * src.buf[c][i] + 0.85f * fresh : fresh;
      }
    }
    for (int v = 0; v < kVoices; v++)
    {
      dst.voices[v].phase = (double)v / kVoices;
      dst.voices[v].start = _RandomStart();
    }
    dst.target = 1.0;
    src.target = 0.0;
  }

  double mSampleRate = 48000.0;
  int mLen = 1, mGrainLen = 1, mRingPos = 0;
  std::vector<float> mRing[2];
  Slot mSlots[2];
  bool mHoldSwitch = false, mWasHoldSwitch = false, mEngaged = true, mStack = false;
  double mRiseS = 0.3, mFallS = 2.0, mLastTone = -1.0;
  Biquad mToneLP[2];
  FastRandom mRandom;
  Glide mTone, mLevel, mDry;
  std::vector<double> mG[3];
  PedalBuffers mBuf;
};

} // namespace pedals
