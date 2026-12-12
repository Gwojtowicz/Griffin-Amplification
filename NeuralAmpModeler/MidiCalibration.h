#pragma once
// MIDI pedal calibration (1.92.0). An expression pedal rarely sends the full 0..127: one reaches only
// 7 at the heel, another runs backwards. Each CC gets a range -- its raw value at the heel and at the
// toe -- and every continuous use of a CC (a mapped knob, the volume pedal) reads it through
// Normalize(), so heel is always 0 and toe always 1. Switches (toggles) don't use the range.
//
// Calibrating is a capture: while one runs, the audio thread reports every CC message to Observe(),
// and Best() says which CC moved the most, over what span, and whether it really sweeps or only
// sends on/off (0 and 127). FromCapture() turns that into a range.
//
// Threads: Normalize() and Observe() are real-time safe (audio thread). The rest is for the UI thread.
// Ranges are saved as "<cc> cal <heel> <toe>" lines in midimap.txt (see WriteLines / ReadLine); builds
// before 1.92.0 skip those lines.

#include <algorithm>
#include <atomic>
#include <istream>
#include <ostream>
#include <string>
#include <tuple>

class MidiCalibration
{
public:
  /// A CC's raw values at the heel and at the toe. heel > toe = the pedal runs backwards.
  struct Range
  {
    int heel = 0, toe = 127;
    bool IsDefault() const { return heel == 0 && toe == 127; }
  };

  /// What a capture saw on its liveliest CC.
  struct Capture
  {
    int cc = -1; // -1 = no CC message yet
    int lo = 0, hi = 0; // the lowest and highest value it sent
    int last = 0; // the value it sent last (where the pedal is resting)
    int messages = 0;
    bool sweeps = false; // it sent a value other than 0 and 127 (else it's a switch)
  };

  MidiCalibration()
  {
    ClearAll();
    _ResetCapture();
  }

  /// 0 (heel) .. 1 (toe) for a raw CC value. Values past either end clamp.
  double Normalize(int cc, int value) const
  {
    if (cc < 0 || cc > 127)
      return std::clamp(value / 127.0, 0.0, 1.0);
    const Range r = Get(cc);
    if (r.heel == r.toe)
      return value >= r.toe ? 1.0 : 0.0;
    return std::clamp(double(value - r.heel) / double(r.toe - r.heel), 0.0, 1.0);
  }

  Range Get(int cc) const
  {
    const int packed = mRange[cc & 127].load(std::memory_order_relaxed);
    return Range{packed & 0xff, (packed >> 8) & 0xff};
  }
  void Set(int cc, Range r)
  {
    if (cc < 0 || cc > 127)
      return;
    r.heel = std::clamp(r.heel, 0, 127);
    r.toe = std::clamp(r.toe, 0, 127);
    mRange[cc].store(r.heel | (r.toe << 8), std::memory_order_relaxed);
  }
  void Clear(int cc) { Set(cc, Range{}); }
  void ClearAll()
  {
    for (int cc = 0; cc < 128; cc++)
      Clear(cc);
  }

  /// The range for what a capture saw: the end the pedal was left resting nearest to is the heel.
  /// Each end comes in by one step on a wide sweep, so a pedal that wobbles by one at either end
  /// still reaches 0 and 1.
  static Range FromCapture(const Capture& c)
  {
    int lo = c.lo, hi = c.hi;
    if (hi - lo >= 32)
    {
      lo++;
      hi--;
    }
    const bool restingLow = (c.last - c.lo) <= (c.hi - c.last);
    return restingLow ? Range{lo, hi} : Range{hi, lo};
  }

  /// Starts (or restarts) a capture, forgetting what the last one saw.
  void BeginCapture()
  {
    mCapturing.store(false, std::memory_order_relaxed);
    _ResetCapture();
    mCapturing.store(true, std::memory_order_release);
  }
  void EndCapture() { mCapturing.store(false, std::memory_order_relaxed); }
  bool Capturing() const { return mCapturing.load(std::memory_order_relaxed); }

  /// Audio thread: every CC message. Does nothing unless a capture is running.
  void Observe(int cc, int value)
  {
    if (!mCapturing.load(std::memory_order_acquire) || cc < 0 || cc > 127)
      return;
    if (value < mLo[cc].load(std::memory_order_relaxed))
      mLo[cc].store(value, std::memory_order_relaxed);
    if (value > mHi[cc].load(std::memory_order_relaxed))
      mHi[cc].store(value, std::memory_order_relaxed);
    if (value != 0 && value != 127)
      mSweeps[cc].store(true, std::memory_order_relaxed);
    mLast[cc].store(value, std::memory_order_relaxed);
    mCount[cc].fetch_add(1, std::memory_order_relaxed);
  }

  /// The CC the capture saw move the most: one that sweeps beats one that only switches, then the
  /// wider span, then more messages. (So a footswitch tapped while rocking the pedal doesn't win.)
  Capture Best() const
  {
    Capture best;
    for (int cc = 0; cc < 128; cc++)
    {
      Capture c;
      c.messages = mCount[cc].load(std::memory_order_relaxed);
      if (c.messages == 0)
        continue;
      c.cc = cc;
      c.lo = mLo[cc].load(std::memory_order_relaxed);
      c.hi = std::max(c.lo, mHi[cc].load(std::memory_order_relaxed));
      c.last = mLast[cc].load(std::memory_order_relaxed);
      c.sweeps = mSweeps[cc].load(std::memory_order_relaxed);
      auto key = [](const Capture& x) { return std::make_tuple(x.sweeps, x.hi - x.lo, x.messages); };
      if (best.cc < 0 || key(c) > key(best))
        best = c;
    }
    return best;
  }

  /// midimap.txt lines for the calibrated CCs.
  void WriteLines(std::ostream& out) const
  {
    for (int cc = 0; cc < 128; cc++)
    {
      const Range r = Get(cc);
      if (!r.IsDefault())
        out << cc << " cal " << r.heel << " " << r.toe << "\n";
    }
  }

  /// Reads the rest of a midimap.txt line whose kind word was `kind`. False = not a calibration line.
  bool ReadLine(int cc, const std::string& kind, std::istream& rest)
  {
    if (kind != "cal")
      return false;
    Range r;
    if (rest >> r.heel >> r.toe)
      Set(cc, r);
    return true;
  }

private:
  void _ResetCapture()
  {
    for (int cc = 0; cc < 128; cc++)
    {
      mLo[cc].store(127, std::memory_order_relaxed);
      mHi[cc].store(0, std::memory_order_relaxed);
      mLast[cc].store(0, std::memory_order_relaxed);
      mCount[cc].store(0, std::memory_order_relaxed);
      mSweeps[cc].store(false, std::memory_order_relaxed);
    }
  }

  std::atomic<int> mRange[128]; // heel | toe << 8: one word, so the audio thread never sees half a change
  std::atomic<bool> mCapturing{false};
  std::atomic<int> mLo[128], mHi[128], mLast[128], mCount[128];
  std::atomic<bool> mSweeps[128];
};
