#pragma once

// Pedals added in 1.84.0:
//   Bend        -- an expression-pedal pitch shifter: the pedal (Position, mapped to an expression pedal
//                  with MIDI learn) sweeps the pitch between a heel and a toe interval. Bend modes are
//                  wet only (up or down an interval, a dive bomb), Harmony modes keep the dry note and
//                  move the harmony between two intervals, Detune doubles at a few cents, and Custom
//                  takes free Heel/Toe semitones and a Dry level. Ramp is a footswitch alternative to
//                  the expression pedal: on, the pitch rises to the toe over Rise; off, it falls back.
//   PitchShift  -- a fixed polyphonic shifter: two voices (+-2 octaves, detune, their own levels) and the
//                  dry signal: octaver, drop tuning, capo, twelve-string, fifths.
//   DualDelay   -- stereo delays: Ping-Pong (repeats bounce left-right), Dual (independent left and
//                  right times) and Multi-Tap (four taps in a rhythm pattern). Mod, Duck (repeats get
//                  out of the way while you play) and Lo-Fi (fewer bits, lower sample rate, band-limited).
//   AmbientDelay-- Reverse (each window played backwards), Shimmer (every repeat shifted again: it climbs),
//                  Reverse Shimmer and a plain Echo, with Swell (auto volume swells), Diffuse (smears the
//                  repeats into a wash), Duck and Lo-Fi.
// The shifters are the splicing kind PITCH RACK uses (two windowed read taps, each new splice placed
// where the waveform best lines up). Level-dependent parts (Duck, Swell, Lo-Fi's bits) work relative to
// a peak follower of the input, not absolute levels, so they act the same on quiet and hot inputs.
// Same call convention as the other pedals: Process(inputs, numChannels, numFrames) returns the pedal's
// own output buffers (PITCH SHIFT and the delays always stereo); the knobs glide.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "PitchRack.h"

namespace pedals
{

// ============================================================================================
// The splicing shifter on its own (PITCH RACK's Smart splice). Each tap moves through the memory at
// the new speed through a sin^2 window; the two are half a grain apart, so the windows sum to one. A
// tap whose grain ends jumps back to where the waveform best matches the other tap.
class SpliceShifter
{
public:
  void Reset(double sr, double maxSeconds)
  {
    mSr = sr;
    mIn.Resize((int)(maxSeconds * sr) + 64);
    ResetTaps();
  }
  void Clear()
  {
    mIn.Clear();
    ResetTaps();
  }
  void ResetTaps()
  {
    mTap[0] = {2.0, 0.0};
    mTap[1] = {2.0, 0.5};
  }
  // One sample in, one out. ratio: the pitch ratio; grainN: the grain in samples; reverse: play each
  // grain backwards (grainN is then the reverse window); lagRatio: the highest ratio expected before the
  // next splice (a tap starts far enough back for it), at least ratio.
  double Process(double x, double ratio, double grainN, bool reverse = false, double lagRatio = 0.0)
  {
    mIn.Push(x);
    grainN = std::max(16.0, grainN);
    const double inc = 1.0 / grainN;
    double y = 0.0;
    for (int i = 0; i < 2; i++)
    {
      Tap& t = mTap[i];
      t.phase += inc;
      t.d += reverse ? 1.0 + ratio : 1.0 - ratio;
      if (t.phase >= 1.0)
      {
        t.phase -= 1.0;
        _Reseat(i, std::max(ratio, lagRatio), reverse, grainN);
      }
      // (A ratio that rose faster than expected mid-grain: the tap can't read the future.)
      t.d = std::clamp(t.d, 1.0, (double)mIn.mask - 4.0);
      const double g = std::sin(kPedalsPi * t.phase);
      y += g * g * mIn.Read(t.d);
    }
    return y;
  }

private:
  struct Tap
  {
    double d = 2.0, phase = 0.0;
  };
  void _Reseat(int i, double ratio, bool reverse, double grainN)
  {
    Tap& t = mTap[i];
    if (reverse)
    {
      t.d = 2.0; // From the newest sound, back through the window
      return;
    }
    const double base = 2.0 + (ratio > 1.0 ? (ratio - 1.0) * grainN : 0.0);
    const Tap& o = mTap[1 - i];
    const int span = (int)(0.0125 * mSr); // one period of the lowest guitar note
    const int len = (int)(0.008 * mSr);
    const double frac = o.d - std::floor(o.d);
    const int od = (int)std::floor(o.d);
    const int b0 = (int)std::floor(base);
    if (b0 + span + len + 8 >= mIn.mask)
    {
      t.d = base;
      return;
    }
    const auto& buf = mIn.buf;
    const int pos = mIn.pos, mask = mIn.mask;
    double best = -1e300;
    int bestK = 0;
    for (int k = 0; k <= span; k += 2)
    {
      const int cd = b0 + k;
      double c = 0.0, e = 0.0;
      for (int j = 0; j < len; j += 2)
      {
        const double a = buf[(pos - od - j) & mask], b = buf[(pos - cd - j) & mask];
        c += a * b;
        e += b * b;
      }
      const double score = c / std::sqrt(e + 1e-20);
      if (score > best)
      {
        best = score;
        bestK = k;
      }
    }
    t.d = b0 + bestK + frac;
  }
  double mSr = 48000.0;
  HermiteDelay mIn;
  std::array<Tap, 2> mTap;
};

// A peak follower of the input and a slowly falling "hardest recent pick" reference, so that level
// decisions are relative to how hard you play (the input level differs a lot between rigs).
struct LevelRef
{
  double env = 0.0, ref = 1e-4, att = 0.0, rel = 0.0, refFall = 0.0;
  void Reset(double sr)
  {
    env = 0.0;
    ref = 1e-4;
    att = 1.0 - std::exp(-1.0 / (0.001 * sr));
    rel = std::exp(-1.0 / (0.15 * sr));
    refFall = std::exp(-1.0 / (6.0 * sr));
  }
  void Push(double absx)
  {
    env = absx > env ? env + att * (absx - env) : env * rel;
    ref = std::max({env, ref * refFall, 1e-5});
  }
};

// Duck: the repeats drop (up to 30 dB at 10) while the input is loud relative to your recent picking,
// and come back over ~350 ms as the note dies.
struct Ducker
{
  double gDB = 0.0, cAtt = 0.0, cRel = 0.0;
  void Reset(double sr)
  {
    gDB = 0.0;
    cAtt = 1.0 - std::exp(-1.0 / (0.008 * sr));
    cRel = 1.0 - std::exp(-1.0 / (0.35 * sr));
  }
  double Process(const LevelRef& lv, double depth01)
  {
    if (depth01 <= 0.0 && gDB > -1e-4)
    {
      gDB = 0.0;
      return 1.0;
    }
    const double k = std::clamp((lv.env / lv.ref - 0.04) / 0.3, 0.0, 1.0);
    const double target = -30.0 * depth01 * k;
    gDB += (target < gDB ? cAtt : cRel) * (target - gDB);
    return std::exp(gDB * (std::log(10.0) / 20.0));
  }
};

// Lo-Fi: a lower sample rate (24 kHz down to ~3.6 kHz, held samples), fewer bits (12 down to 3,
// relative to your picking level) and a narrowing band (the top comes down, the bottom goes up).
struct LoFi
{
  double phase = 1.0, hold[2] = {0.0, 0.0}, hp[2] = {0.0, 0.0}, lastK = -1.0;
  double inc = 1.0, hpC = 0.0;
  Biquad lp[2];
  double sr = 48000.0;
  void Reset(double sampleRate)
  {
    sr = sampleRate;
    phase = 1.0;
    hold[0] = hold[1] = hp[0] = hp[1] = 0.0;
    lastK = -1.0;
    for (auto& f : lp)
      f.Reset();
  }
  void Prepare(double k01)
  {
    if (k01 == lastK)
      return;
    lastK = k01;
    inc = std::min(1.0, 24000.0 * std::pow(0.15, k01) / sr);
    hpC = OnePoleCoef(60.0 + 640.0 * k01, sr);
    const double top = std::min(0.45 * sr, 12000.0 * std::pow(0.2, k01));
    for (auto& f : lp)
      f.LowPass(sr, top, 0.7071);
  }
  void Process(double& l, double& r, double k01, double ref)
  {
    if (k01 <= 0.0)
      return;
    phase += inc;
    const bool take = phase >= 1.0;
    if (take)
      phase -= 1.0;
    const double step = 2.0 * ref * std::exp2(-(12.0 - 9.0 * k01));
    double* xs[2] = {&l, &r};
    for (int c = 0; c < 2; c++)
    {
      double x = *xs[c];
      if (take)
        hold[c] = step * std::round(x / step);
      x = lp[c].Process(hold[c]);
      hp[c] += hpC * (x - hp[c]);
      *xs[c] = x - hp[c];
    }
  }
};

// Swell: after each new pick the level fades in from silence (an auto volume swell). A new pick is a
// fast rise well above the recent level; the previous swell dips out over 2 ms first (no click).
struct Swell
{
  double fast = 0.0, slow = 0.0, g = 1.0, t = 1.0, fa = 0.0, fr = 0.0, sc = 0.0, dip = 0.0, rest = 0.0;
  int cooldown = 0, cooldownN = 0;
  bool dipping = false;
  void Reset(double sr)
  {
    fast = slow = 0.0;
    g = 0.0; // closed: the first note swells in too (with Swell off it opens in 2 ms)
    t = 1.0;
    dipping = false;
    cooldown = 0;
    fa = 1.0 - std::exp(-1.0 / (0.0005 * sr));
    fr = std::exp(-1.0 / (0.02 * sr));
    sc = 1.0 - std::exp(-1.0 / (0.05 * sr));
    dip = 1.0 / (0.002 * sr);
    rest = 1.0 / (0.15 * sr);
    cooldownN = (int)(0.08 * sr);
  }
  double Process(double absx, double ref, double swell01, double sr)
  {
    fast = absx > fast ? fast + fa * (absx - fast) : fast * fr;
    slow += sc * (fast - slow);
    if (cooldown > 0)
      cooldown--;
    if (swell01 <= 0.0)
    {
      g = std::min(1.0, g + dip);
      t = 1.0;
      dipping = false;
      return g;
    }
    if (cooldown == 0 && fast > 2.2 * slow + 1e-9 && fast > 0.08 * ref)
    {
      cooldown = cooldownN;
      if (g < 0.05)
      {
        // Already closed (between notes): the swell starts at once, so no attack gets through.
        g = 0.0;
        t = 0.0;
      }
      else
        dipping = true;
    }
    if (dipping)
    {
      g -= dip;
      if (g <= 0.0)
      {
        g = 0.0;
        t = 0.0;
        dipping = false;
      }
      return g;
    }
    if (t < 1.0)
    {
      const double seconds = 0.03 * std::pow(80.0, swell01); // 30 ms .. 2.4 s
      t = std::min(1.0, t + 1.0 / (seconds * sr));
      const double s = std::sin(0.5 * kPedalsPi * t);
      g = s * s;
    }
    else if (fast < 0.015 * ref)
      g = std::max(0.0, g - rest); // the note has died away: close (over 150 ms), ready for the next swell
    else
      g = std::min(1.0, g + dip);
    return g;
  }
};

// A Schroeder allpass (Diffuse).
struct DiffuseAllpass
{
  std::vector<double> buf;
  int pos = 0;
  void Resize(int n)
  {
    buf.assign(std::max(1, n), 0.0);
    pos = 0;
  }
  double Process(double x, double g)
  {
    const double d = buf[pos];
    const double v = x + g * d;
    buf[pos] = v;
    pos = pos + 1 >= (int)buf.size() ? 0 : pos + 1;
    return d - g * v;
  }
};

inline double SoftLoop(double x) { return x / std::sqrt(1.0 + 0.25 * x * x); }

// ============================================================================================
// Bend.
struct BendParams
{
  int mode = 1;
  double position01 = 0.0;
  double heelSemi = 0.0, toeSemi = 12.0; // Custom
  double dry01 = 0.0; // Custom
  double detuneCents = 12.0; // Detune
  double glideMs = 20.0;
  bool ramp = false;
  double riseMs = 400.0;
  double levelDB = 0.0;
};

class Bend
{
public:
  enum Kind
  {
    kBendKind = 0, // wet only
    kHarmonyKind, // dry + wet
    kDetuneKind,
    kCustomKind
  };
  struct ModeDef
  {
    const char* name;
    double heel, toe;
    int kind;
  };
  static constexpr int kNumModes = 19;
  static const ModeDef& Mode(int m)
  {
    static const ModeDef kModes[kNumModes] = {
      {"Up 2 Oct", 0, 24, kBendKind},
      {"Up Oct", 0, 12, kBendKind},
      {"Up 5th", 0, 7, kBendKind},
      {"Up 4th", 0, 5, kBendKind},
      {"Down 2nd", 0, -2, kBendKind},
      {"Down 4th", 0, -5, kBendKind},
      {"Down 5th", 0, -7, kBendKind},
      {"Down Oct", 0, -12, kBendKind},
      {"Down 2 Oct", 0, -24, kBendKind},
      {"Dive Bomb", 0, -36, kBendKind},
      {"Harm Oct Dn/Up", -12, 12, kHarmonyKind},
      {"Harm 5th/6th", 7, 9, kHarmonyKind},
      {"Harm 4th/5th", 5, 7, kHarmonyKind},
      {"Harm 3rds", 3, 4, kHarmonyKind},
      {"Harm 2nd/3rd", 2, 4, kHarmonyKind},
      {"Harm Dn 4th/3rd", -5, -4, kHarmonyKind},
      {"Harm Dn 5th/4th", -7, -5, kHarmonyKind},
      {"Detune", 0, 0, kDetuneKind},
      {"Custom", 0, 12, kCustomKind},
    };
    return kModes[std::clamp(m, 0, kNumModes - 1)];
  }

  void SetSampleRate(double sr)
  {
    mSr = sr;
    mShift.Reset(sr, 0.6);
    mPos = -1.0;
    mRamp = 0.0;
    mModeGain = 1.0;
    mParamsSeen = false; // the next SetParams takes its mode at once (no fade)
  }
  void SetParams(const BendParams& p)
  {
    mP = p;
    mWantMode = std::clamp(p.mode, 0, kNumModes - 1);
    if (!mParamsSeen)
    {
      mMode = mWantMode;
      mModeGain = 1.0;
      mParamsSeen = true;
    }
    mLevel.Set(std::pow(10.0, std::clamp(p.levelDB, -24.0, 24.0) / 20.0));
    mDry.Set(std::clamp(p.dry01, 0.0, 1.0));
  }
  // Where the pedal is (after Ramp and Glide), 0..1: for the popup.
  double Position() const { return std::max(0.0, mPos); }

  sample** Process(sample** inputs, int numChannels, int numFrames)
  {
    mBuf.Ensure(numChannels, numFrames);
    const double sr = mSr;
    const double coef = GlideCoef(kKnobGlideS, sr);
    const double* level = mLevel.Fill(mG[0], numFrames, coef);
    const double* dryKnob = mDry.Fill(mG[1], numFrames, coef);
    const double posCoef = GlideCoef(std::max(0.005, mP.glideMs * 0.001), sr);
    const double rampStep = 1.0 / (std::max(0.02, mP.riseMs * 0.001) * sr);
    const double modeStep = 1.0 / (0.012 * sr);
    const double pos = std::clamp(mP.position01, 0.0, 1.0);
    for (int s = 0; s < numFrames; s++)
    {
      // A mode change: the wet fades out (12 ms), the taps start over, it fades back in.
      if (mWantMode != mMode)
      {
        mModeGain -= modeStep;
        if (mModeGain <= 0.0)
        {
          mModeGain = 0.0;
          mMode = mWantMode;
          mShift.ResetTaps();
        }
      }
      else
        mModeGain = std::min(1.0, mModeGain + modeStep);
      const ModeDef& m = Mode(mMode);
      const bool custom = m.kind == kCustomKind;
      const double heel = custom ? mP.heelSemi : m.heel, toe = custom ? mP.toeSemi : m.toe;
      mRamp = mP.ramp ? std::min(1.0, mRamp + rampStep) : std::max(0.0, mRamp - rampStep);
      const double want = pos + (1.0 - pos) * mRamp;
      if (mPos < 0.0)
        mPos = want;
      mPos += posCoef * (want - mPos);
      double semi, semiTo;
      if (m.kind == kDetuneKind)
        semi = semiTo = std::clamp(mP.detuneCents, 0.0, 50.0) / 100.0;
      else
      {
        semi = heel + (toe - heel) * mPos;
        semiTo = heel + (toe - heel) * want;
      }
      const double ratio = std::exp2(semi / 12.0);
      // The tap starts far enough back for where the pedal is heading, plus a little headroom.
      const double lagRatio = std::exp2(std::max(semi, semiTo) / 12.0) + 0.1;
      // Shorter grains going up keep that lag (about 20-30 ms at an octave or two up) small.
      const double grainS = lagRatio > 1.0 ? std::clamp(0.022 / (lagRatio - 1.0), 0.010, 0.045) : 0.045;
      double mono = inputs[0][s];
      if (numChannels > 1)
        mono = 0.5 * (mono + inputs[1][s]);
      const double wet = mShift.Process(mono, ratio, grainS * sr, false, lagRatio) * mModeGain;
      const double dryG = m.kind == kBendKind ? 0.0 : custom ? dryKnob[s] : 1.0;
      // In Bend modes the dry note is gone, so a mode change crossfades to dry instead of to silence.
      const double fillG = m.kind == kBendKind ? 1.0 - mModeGain : 0.0;
      for (int c = 0; c < numChannels; c++)
      {
        const double x = inputs[c][s];
        mBuf.out[c][s] = static_cast<sample>(level[s] * ((dryG + fillG) * x + wet));
      }
    }
    return mBuf.ptrs.data();
  }

private:
  double mSr = 48000.0;
  BendParams mP;
  int mMode = 1, mWantMode = 1;
  bool mParamsSeen = false;
  double mModeGain = 1.0, mPos = -1.0, mRamp = 0.0;
  SpliceShifter mShift;
  Glide mLevel, mDry;
  std::vector<double> mG[2];
  PedalBuffers mBuf;
};

// ============================================================================================
// PitchShift.
struct PitchShiftParams
{
  double semiA = -12.0, semiB = 12.0; // -24..24
  double levelA01 = 1.0, levelB01 = 0.0, dry01 = 1.0;
  double detuneCents = 0.0; // A up, B down
  int window = 1; // 0 Fast (less delay, rougher on low notes), 1 Smooth
  double toneHz = 15000.0;
  double width01 = 0.0; // 1 = A hard left, B hard right
};

struct PitchShiftPreset
{
  const char* name;
  PitchShiftParams p;
};
inline PitchShiftParams ShiftPreset(double a, double b, double la, double lb, double dry, double det, int win, double tone,
                                   double width)
{
  PitchShiftParams p;
  p.semiA = a;
  p.semiB = b;
  p.levelA01 = la;
  p.levelB01 = lb;
  p.dry01 = dry;
  p.detuneCents = det;
  p.window = win;
  p.toneHz = tone;
  p.width01 = width;
  return p;
}
static const PitchShiftPreset kPitchShiftPresets[] = {
  {"Octave Down", ShiftPreset(-12, 12, 1.0, 0.0, 1.0, 0, 1, 15000, 0.0)},
  {"Octave Up", ShiftPreset(12, -12, 0.8, 0.0, 1.0, 0, 0, 15000, 0.0)},
  {"Octaves Up + Down", ShiftPreset(-12, 12, 0.8, 0.6, 1.0, 0, 1, 15000, 0.4)},
  {"Sub Octaves", ShiftPreset(-12, -24, 0.9, 0.6, 1.0, 0, 1, 6000, 0.0)},
  {"Bass (Octave Down only)", ShiftPreset(-12, 12, 1.0, 0.0, 0.0, 0, 1, 8000, 0.0)},
  {"Drop Half Step", ShiftPreset(-1, 0, 1.0, 0.0, 0.0, 0, 1, 15000, 0.0)},
  {"Drop Whole Step", ShiftPreset(-2, 0, 1.0, 0.0, 0.0, 0, 1, 15000, 0.0)},
  {"Drop 4th (Baritone)", ShiftPreset(-5, 0, 1.0, 0.0, 0.0, 0, 1, 15000, 0.0)},
  {"Capo +2", ShiftPreset(2, 0, 1.0, 0.0, 0.0, 0, 0, 15000, 0.0)},
  {"Twelve String", ShiftPreset(12, 0, 0.45, 0.0, 1.0, 6, 0, 12000, 0.6)},
  {"Power Fifth", ShiftPreset(7, -12, 0.7, 0.35, 1.0, 0, 1, 15000, 0.3)},
  {"Fifth + Octave", ShiftPreset(7, 12, 0.6, 0.5, 1.0, 0, 1, 15000, 0.7)},
  {"Detune Doubler", ShiftPreset(0, 0, 0.7, 0.7, 1.0, 12, 1, 15000, 1.0)},
};
constexpr int kNumPitchShiftPresets = (int)(sizeof(kPitchShiftPresets) / sizeof(kPitchShiftPresets[0]));

class PitchShift
{
public:
  void SetSampleRate(double sr)
  {
    mSr = sr;
    for (auto& v : mVoice)
    {
      v.shift.Reset(sr, 0.8);
      v.started = false;
      for (auto& f : v.lp)
        f.Reset();
    }
    mToneSet = -1.0;
  }
  void SetParams(const PitchShiftParams& p)
  {
    mP = p;
    mLevel[0].Set(std::clamp(p.levelA01, 0.0, 1.0));
    mLevel[1].Set(std::clamp(p.levelB01, 0.0, 1.0));
    mDry.Set(std::clamp(p.dry01, 0.0, 1.0));
    mWidth.Set(std::clamp(p.width01, 0.0, 1.0));
  }
  sample** Process(sample** inputs, int numChannels, int numFrames)
  {
    mBuf.Ensure(2, numFrames);
    const double sr = mSr;
    const double coef = GlideCoef(kKnobGlideS, sr);
    const double* lvA = mLevel[0].Fill(mG[0], numFrames, coef);
    const double* lvB = mLevel[1].Fill(mG[1], numFrames, coef);
    const double* dry = mDry.Fill(mG[2], numFrames, coef);
    const double* width = mWidth.Fill(mG[3], numFrames, coef);
    const double tone = std::clamp(mP.toneHz, 1000.0, 15000.0);
    if (tone != mToneSet)
    {
      for (auto& v : mVoice)
      {
        v.lp[0].LowPass(sr, tone, 0.5412);
        v.lp[1].LowPass(sr, tone, 1.3066);
      }
      mToneSet = tone;
    }
    const double semiCoef = GlideCoef(0.012, sr);
    const double det = std::clamp(mP.detuneCents, 0.0, 50.0) / 100.0;
    const double want[2] = {std::clamp(mP.semiA, -24.0, 24.0) + det, std::clamp(mP.semiB, -24.0, 24.0) - det};
    for (int s = 0; s < numFrames; s++)
    {
      const double xL = inputs[0][s], xR = numChannels > 1 ? inputs[1][s] : xL;
      const double mono = 0.5 * (xL + xR);
      double wet[2];
      for (int k = 0; k < 2; k++)
      {
        Voice& v = mVoice[k];
        if (!v.started)
        {
          v.semi = want[k];
          v.started = true;
        }
        v.semi += semiCoef * (want[k] - v.semi);
        const double ratio = std::exp2(v.semi / 12.0);
        double grainS;
        if (mP.window == 0) // Fast: a short grain, so octave-up isn't far behind
          grainS = ratio > 1.0 ? std::clamp(0.025 / (ratio - 1.0), 0.015, 0.04) : 0.04;
        else // Smooth: long grains, the fewest splices (best on chords and low notes)
          grainS = ratio > 1.0 ? std::clamp(0.06 / (ratio - 1.0), 0.03, 0.07) : 0.07;
        const double y = v.shift.Process(mono, ratio, grainS * sr);
        wet[k] = v.lp[1].Process(v.lp[0].Process(y));
      }
      // Balance, not equal power: in the middle (Width 0) a voice is at unity on both sides, so a drop
      // tuning or capo comes out at the level it went in; Width 1 puts A only left, B only right.
      const double aL = 1.0, aR = 1.0 - width[s];
      const double a = lvA[s] * wet[0], b = lvB[s] * wet[1];
      mBuf.out[0][s] = static_cast<sample>(dry[s] * xL + aL * a + aR * b);
      mBuf.out[1][s] = static_cast<sample>(dry[s] * xR + aR * a + aL * b);
    }
    return mBuf.ptrs.data();
  }

private:
  struct Voice
  {
    SpliceShifter shift;
    Biquad lp[2];
    double semi = 0.0;
    bool started = false;
  };
  double mSr = 48000.0, mToneSet = -1.0;
  PitchShiftParams mP;
  std::array<Voice, 2> mVoice;
  Glide mLevel[2], mDry, mWidth;
  std::vector<double> mG[4];
  PedalBuffers mBuf;
};

// ============================================================================================
// DualDelay.
struct DualDelayParams
{
  int mode = 0; // Ping-Pong, Dual, Multi-Tap
  double timeLms = 375.0, timeRms = 500.0; // 20..2000
  double feedback01 = 0.35, mix01 = 0.35;
  double toneHz = 6000.0;
  double mod01 = 0.0, duck01 = 0.0, lofi01 = 0.0;
  int pattern = 0; // Multi-Tap: Quarters, Dotted 8ths, Triplets, Gallop, Swing
  double width01 = 1.0;
};

class DualDelay
{
public:
  enum Mode
  {
    kPingPong = 0,
    kDual,
    kMultiTap
  };
  static constexpr int kNumPatterns = 5;

  void SetSampleRate(double sr)
  {
    mSr = sr;
    for (auto& l : mLine)
      l.Resize((int)(8.2 * sr) + 64); // Multi-Tap's last tap: up to 4 x 2 s
    for (auto& f : mTone)
      f.Reset();
    mHp[0] = mHp[1] = 0.0;
    mToneSet = -1.0;
    mPhase = 0.0;
    mLevel.Reset(sr);
    mDuck.Reset(sr);
    mLoFi.Reset(sr);
    mModeGain = 1.0;
    mParamsSeen = false; // the next SetParams takes its mode at once (no fade)
    mTimeL.started = mTimeR.started = false;
  }
  void SetParams(const DualDelayParams& p)
  {
    mP = p;
    mWantMode = std::clamp(p.mode, 0, 2);
    if (!mParamsSeen)
    {
      mMode = mWantMode;
      mModeGain = 1.0;
      mParamsSeen = true;
    }
    mFeedback.Set(std::clamp(p.feedback01, 0.0, 1.0) * 0.98);
    mMix.Set(std::clamp(p.mix01, 0.0, 1.0));
    mWidth.Set(std::clamp(p.width01, 0.0, 1.0));
    mMod.Set(std::clamp(p.mod01, 0.0, 1.0));
    mTimeL.Set(std::clamp(p.timeLms, 20.0, 2000.0) * 0.001 * mSr);
    mTimeR.Set(std::clamp(p.timeRms, 20.0, 2000.0) * 0.001 * mSr);
  }

  sample** Process(sample** inputs, int numChannels, int numFrames)
  {
    mBuf.Ensure(2, numFrames);
    const double sr = mSr;
    const double coef = GlideCoef(kKnobGlideS, sr);
    const double* fb = mFeedback.Fill(mG[0], numFrames, coef);
    const double* mix = mMix.Fill(mG[1], numFrames, coef);
    const double* width = mWidth.Fill(mG[2], numFrames, coef);
    const double* mod = mMod.Fill(mG[3], numFrames, coef);
    // Times glide (a little pitch bend when you turn them, like an analog delay), never a click.
    const double* tL = mTimeL.Fill(mG[4], numFrames, GlideCoef(0.15, sr));
    const double* tR = mTimeR.Fill(mG[5], numFrames, GlideCoef(0.15, sr));
    const double tone = std::clamp(mP.toneHz, 800.0, 16000.0);
    if (tone != mToneSet)
    {
      for (auto& f : mTone)
        f.LowPass(sr, tone, 0.7071);
      mToneSet = tone;
    }
    const double hpC = OnePoleCoef(70.0, sr);
    const double lofi = std::clamp(mP.lofi01, 0.0, 1.0), duck = std::clamp(mP.duck01, 0.0, 1.0);
    mLoFi.Prepare(lofi);
    const double modeStep = 1.0 / (0.02 * sr);
    // Multi-Tap rhythms: where each of the four taps falls, in beats of Time, and its level.
    static const double kTaps[kNumPatterns][4] = {{1.0, 2.0, 3.0, 4.0},
                                                  {0.75, 1.5, 2.25, 3.0},
                                                  {2.0 / 3.0, 4.0 / 3.0, 2.0, 8.0 / 3.0},
                                                  {0.5, 0.75, 1.5, 1.75},
                                                  {2.0 / 3.0, 1.0, 5.0 / 3.0, 2.0}};
    static const double kTapGain[4] = {1.0, 0.8, 0.62, 0.48};
    const double* taps = kTaps[std::clamp(mP.pattern, 0, kNumPatterns - 1)];
    const double maxN = (double)mLine[0].mask - 8.0;
    for (int s = 0; s < numFrames; s++)
    {
      if (mWantMode != mMode)
      {
        mModeGain -= modeStep;
        if (mModeGain <= 0.0)
        {
          mModeGain = 0.0;
          mMode = mWantMode;
          for (auto& l : mLine)
            l.Clear();
        }
      }
      else
        mModeGain = std::min(1.0, mModeGain + modeStep);
      const double xL = inputs[0][s], xR = numChannels > 1 ? inputs[1][s] : xL;
      const double mono = 0.5 * (xL + xR);
      mLevel.Push(std::max(std::fabs(xL), std::fabs(xR)));
      mPhase += 0.45 / sr;
      if (mPhase >= 1.0)
        mPhase -= 1.0;
      const double depth = mod[s] * 0.003 * sr; // up to 3 ms of chorus on the repeats
      const double mL = depth * (0.5 + 0.5 * std::sin(2.0 * kPedalsPi * mPhase));
      const double mR = depth * (0.5 + 0.5 * std::sin(2.0 * kPedalsPi * (mPhase + 0.25)));
      auto loop = [&](int c, double y) {
        y = mTone[c].Process(y);
        mHp[c] += hpC * (y - mHp[c]);
        return y - mHp[c];
      };
      double wl = 0.0, wr = 0.0;
      switch (mMode)
      {
        case kPingPong:
        {
          const double rL = loop(0, mLine[0].Read(std::min(maxN, tL[s] + mL)));
          const double rR = loop(1, mLine[1].Read(std::min(maxN, tL[s] + mR)));
          mLine[0].Push(SoftLoop(mono + fb[s] * rR));
          mLine[1].Push(SoftLoop(fb[s] * rL));
          wl = rL;
          wr = rR;
          break;
        }
        case kDual:
        {
          const double rL = loop(0, mLine[0].Read(std::min(maxN, tL[s] + mL)));
          const double rR = loop(1, mLine[1].Read(std::min(maxN, tR[s] + mR)));
          mLine[0].Push(SoftLoop(xL + fb[s] * rL));
          mLine[1].Push(SoftLoop(xR + fb[s] * rR));
          wl = rL;
          wr = rR;
          break;
        }
        case kMultiTap:
        default:
        {
          double last = 0.0;
          for (int k = 0; k < 4; k++)
          {
            const double y = kTapGain[k] * mLine[0].Read(std::min(maxN, taps[k] * tL[s] + (k & 1 ? mR : mL)));
            if (k & 1)
              wr += y;
            else
              wl += y;
            last = y;
          }
          wl = mTone[0].Process(wl);
          wr = mTone[1].Process(wr);
          mHp[0] += hpC * (last - mHp[0]);
          mLine[0].Push(SoftLoop(mono + fb[s] * (last - mHp[0]) / kTapGain[3]));
          break;
        }
      }
      // Width: 0 folds the repeats to the middle.
      const double mid = 0.5 * (wl + wr), side = 0.5 * (wl - wr) * width[s];
      wl = mid + side;
      wr = mid - side;
      mLoFi.Process(wl, wr, lofi, mLevel.ref);
      const double g = mModeGain * mDuck.Process(mLevel, duck);
      const double wetG = std::min(1.0, 2.0 * mix[s]) * g, dryG = std::min(1.0, 2.0 * (1.0 - mix[s]));
      mBuf.out[0][s] = static_cast<sample>(dryG * xL + wetG * wl);
      mBuf.out[1][s] = static_cast<sample>(dryG * xR + wetG * wr);
    }
    return mBuf.ptrs.data();
  }

private:
  double mSr = 48000.0, mToneSet = -1.0, mPhase = 0.0, mModeGain = 1.0;
  int mMode = kPingPong, mWantMode = kPingPong;
  bool mParamsSeen = false;
  DualDelayParams mP;
  std::array<HermiteDelay, 2> mLine;
  Biquad mTone[2];
  double mHp[2] = {0.0, 0.0};
  LevelRef mLevel;
  Ducker mDuck;
  LoFi mLoFi;
  Glide mFeedback, mMix, mWidth, mMod, mTimeL, mTimeR;
  std::vector<double> mG[6];
  PedalBuffers mBuf;
};

// ============================================================================================
// AmbientDelay.
struct AmbientDelayParams
{
  int mode = 1; // Reverse, Shimmer, Rev Shimmer, Echo
  double timeMs = 600.0; // 50..2000
  double feedback01 = 0.5, mix01 = 0.4;
  int pitch = 0; // Shimmer interval (see AmbientDelay::kPitchSemis)
  double swell01 = 0.0, duck01 = 0.0, lofi01 = 0.0, diffuse01 = 0.5;
  double toneHz = 7000.0;
};

class AmbientDelay
{
public:
  enum Mode
  {
    kReverse = 0,
    kShimmer,
    kRevShimmer,
    kEcho
  };
  static constexpr int kNumPitches = 7;
  static double PitchSemis(int i)
  {
    static const double kSemis[kNumPitches] = {12.0, 7.0, 5.0, -12.0, -7.0, 24.0, 19.0};
    return kSemis[std::clamp(i, 0, kNumPitches - 1)];
  }

  void SetSampleRate(double sr)
  {
    mSr = sr;
    static const double kApMs[2][4] = {{4.7, 7.3, 11.1, 15.9}, {5.3, 8.1, 12.3, 17.1}};
    for (int c = 0; c < 2; c++)
    {
      Chan& ch = mCh[c];
      ch.line.Resize((int)(2.3 * sr) + 64);
      ch.rev.Reset(sr, 4.6); // a 2.1 s window read back at 2x
      ch.shim.Reset(sr, 0.6);
      for (int k = 0; k < 4; k++)
        ch.ap[k].Resize((int)(kApMs[c][k] * 0.001 * sr));
      ch.tone.Reset();
      ch.hp = ch.prev = 0.0;
    }
    mToneSet = -1.0;
    mLevel.Reset(sr);
    mDuck.Reset(sr);
    mLoFi.Reset(sr);
    mSwell.Reset(sr);
    mModeGain = 1.0;
    mParamsSeen = false; // the next SetParams takes its mode at once (no fade)
    mTime.started = false;
    mPhase = 0.0;
  }
  void SetParams(const AmbientDelayParams& p)
  {
    mP = p;
    mWantMode = std::clamp(p.mode, 0, 3);
    if (!mParamsSeen)
    {
      mMode = mWantMode;
      mModeGain = 1.0;
      mParamsSeen = true;
    }
    mFeedback.Set(std::clamp(p.feedback01, 0.0, 1.0) * 0.95);
    mMix.Set(std::clamp(p.mix01, 0.0, 1.0));
    mDiffuse.Set(std::clamp(p.diffuse01, 0.0, 1.0) * 0.7);
    mTime.Set(std::clamp(p.timeMs, 50.0, 2000.0) * 0.001 * mSr);
  }

  sample** Process(sample** inputs, int numChannels, int numFrames)
  {
    mBuf.Ensure(2, numFrames);
    const double sr = mSr;
    const double coef = GlideCoef(kKnobGlideS, sr);
    const double* fb = mFeedback.Fill(mG[0], numFrames, coef);
    const double* mix = mMix.Fill(mG[1], numFrames, coef);
    const double* diff = mDiffuse.Fill(mG[2], numFrames, coef);
    const double* T = mTime.Fill(mG[3], numFrames, GlideCoef(0.15, sr));
    const double tone = std::clamp(mP.toneHz, 800.0, 16000.0);
    if (tone != mToneSet)
    {
      for (auto& ch : mCh)
        ch.tone.LowPass(sr, tone, 0.7071);
      mToneSet = tone;
    }
    const double hpC = OnePoleCoef(mMode == kShimmer || mMode == kRevShimmer ? 150.0 : 70.0, sr);
    const double lofi = std::clamp(mP.lofi01, 0.0, 1.0), duck = std::clamp(mP.duck01, 0.0, 1.0);
    const double swell = std::clamp(mP.swell01, 0.0, 1.0);
    mLoFi.Prepare(lofi);
    const double ratio = std::exp2(PitchSemis(mP.pitch) / 12.0);
    const double shimGrain = (ratio > 1.0 ? std::clamp(0.04 / (ratio - 1.0), 0.02, 0.06) : 0.06) * sr;
    const double modeStep = 1.0 / (0.03 * sr);
    const double maxN = (double)mCh[0].line.mask - 8.0;
    for (int s = 0; s < numFrames; s++)
    {
      // A mode change fades the wet out (30 ms) and starts the repeats over.
      if (mWantMode != mMode)
      {
        mModeGain -= modeStep;
        if (mModeGain <= 0.0)
        {
          mModeGain = 0.0;
          mMode = mWantMode;
          for (auto& ch : mCh)
          {
            ch.line.Clear();
            ch.rev.Clear();
            ch.shim.Clear();
            ch.prev = 0.0;
          }
        }
      }
      else
        mModeGain = std::min(1.0, mModeGain + modeStep);
      const double inL = inputs[0][s], inR = numChannels > 1 ? inputs[1][s] : inL;
      const double peak = std::max(std::fabs(inL), std::fabs(inR));
      mLevel.Push(peak);
      const double sg = mSwell.Process(peak, mLevel.ref, swell, sr);
      const double x[2] = {inL * sg, inR * sg};
      mPhase += 0.3 / sr;
      if (mPhase >= 1.0)
        mPhase -= 1.0;
      const bool reverse = mMode == kReverse || mMode == kRevShimmer;
      const bool shimmer = mMode == kShimmer || mMode == kRevShimmer;
      double y[2];
      // A little cross-feed between the sides, so the repeats spread out.
      const double prev0 = mCh[0].prev, prev1 = mCh[1].prev;
      for (int c = 0; c < 2; c++)
      {
        Chan& ch = mCh[c];
        const double back = c == 0 ? 0.8 * prev0 + 0.2 * prev1 : 0.8 * prev1 + 0.2 * prev0;
        // The feedback path: shifted (Shimmer: each repeat climbs again), darkened, smeared.
        double f = shimmer ? ch.shim.Process(back, ratio, shimGrain) : back;
        f = ch.tone.Process(f);
        ch.hp += hpC * (f - ch.hp);
        f -= ch.hp;
        if (diff[s] > 1e-4)
          for (auto& a : ch.ap)
            f = a.Process(f, diff[s]);
        const double loopIn = SoftLoop(x[c] + fb[s] * f);
        const double win = T[s] * (c == 0 ? 1.0 : 1.05); // the right side a touch later: width
        if (reverse)
          y[c] = ch.rev.Process(loopIn, 1.0, win, true);
        else
        {
          const double wob = 0.0004 * sr * std::sin(2.0 * kPedalsPi * (mPhase + 0.3 * c));
          y[c] = ch.line.Read(std::min(maxN, win + wob));
          ch.line.Push(loopIn);
        }
      }
      // (Forward modes: the first repeat is the delay line's output; the loop already fed it back.)
      mCh[0].prev = y[0];
      mCh[1].prev = y[1];
      double wl = y[0], wr = y[1];
      mLoFi.Process(wl, wr, lofi, mLevel.ref);
      const double g = mModeGain * mDuck.Process(mLevel, duck);
      const double wetG = std::min(1.0, 2.0 * mix[s]) * g, dryG = std::min(1.0, 2.0 * (1.0 - mix[s]));
      mBuf.out[0][s] = static_cast<sample>(dryG * x[0] + wetG * wl);
      mBuf.out[1][s] = static_cast<sample>(dryG * x[1] + wetG * wr);
    }
    return mBuf.ptrs.data();
  }

private:
  struct Chan
  {
    HermiteDelay line;
    SpliceShifter rev, shim;
    std::array<DiffuseAllpass, 4> ap;
    Biquad tone;
    double hp = 0.0, prev = 0.0;
  };
  double mSr = 48000.0, mToneSet = -1.0, mModeGain = 1.0, mPhase = 0.0;
  int mMode = kShimmer, mWantMode = kShimmer;
  bool mParamsSeen = false;
  AmbientDelayParams mP;
  std::array<Chan, 2> mCh;
  LevelRef mLevel;
  Ducker mDuck;
  LoFi mLoFi;
  Swell mSwell;
  Glide mFeedback, mMix, mDiffuse, mTime;
  std::vector<double> mG[4];
  PedalBuffers mBuf;
};

} // namespace pedals
