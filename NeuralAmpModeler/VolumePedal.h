#pragma once

// VOLUME (1.88.0): a volume pedal block for the grid. Position (heel 0 .. toe 100 %) is meant for an
// expression pedal (MIDI learn). Before the amp it acts like the guitar's volume knob (less drive);
// after it, a master volume for swells. Heel sets the level at full heel (its minimum, -60 dB = silent);
// Taper is Audio (gain follows Position squared, like most volume pedals and the app's MIDI volume) or
// Linear. The gain glides across each block (no zipper noise when the pedal moves); at a steady
// position it's one multiply per sample.

#include <algorithm>
#include <cmath>
#include <vector>

#include "IPlugConstants.h"

namespace pedals
{
struct VolumeParams
{
  double position01 = 1.0; // heel 0 .. toe 1
  double heelDB = -60.0; // the level at full heel; -60 and below = silent
  int taper = 0; // kAudio or kLinear
};

class Volume
{
public:
  enum Taper
  {
    kAudio = 0,
    kLinear,
    kNumTapers
  };

  // The gain for a setting: 0 (silent) .. 1 (unity at full toe).
  static double Gain(const VolumeParams& p)
  {
    const double t = std::clamp(p.position01, 0.0, 1.0);
    const double floor = p.heelDB <= -60.0 ? 0.0 : std::pow(10.0, std::min(0.0, p.heelDB) / 20.0);
    const double shaped = p.taper == kLinear ? t : t * t;
    return floor + (1.0 - floor) * shaped;
  }

  void SetParams(const VolumeParams& p) { mTarget = Gain(p); }
  void Reset() { mGain = -1.0; }

  iplug::sample** Process(iplug::sample** inputs, int numChannels, int numFrames)
  {
    if ((int)mBuf.size() < numChannels)
      mBuf.resize(numChannels);
    mPtr.resize(numChannels);
    for (int c = 0; c < numChannels; c++)
    {
      if ((int)mBuf[c].size() < numFrames)
        mBuf[c].resize(numFrames);
      mPtr[c] = mBuf[c].data();
    }
    if (mGain < 0.0) // First block: start where the pedal is
      mGain = mTarget;
    const double from = mGain, step = numFrames > 0 ? (mTarget - from) / numFrames : 0.0;
    for (int c = 0; c < numChannels; c++)
    {
      const iplug::sample* in = inputs[c];
      iplug::sample* out = mPtr[c];
      if (step == 0.0)
        for (int s = 0; s < numFrames; s++)
          out[s] = in[s] * from;
      else
        for (int s = 0; s < numFrames; s++)
          out[s] = in[s] * (from + step * (s + 1));
    }
    mGain = mTarget;
    return mPtr.data();
  }

private:
  double mTarget = 1.0, mGain = -1.0;
  std::vector<std::vector<iplug::sample>> mBuf;
  std::vector<iplug::sample*> mPtr;
};
} // namespace pedals
