// CircuitDrive.h (1.95.0): the MODULAR chassis's circuit maths setting how hard a NAM capture is driven.
//
// A capture is an amp at one setting: its gain staging is baked in, so on its own a Gain knob in front of it
// can only turn the level up or down. A module (PreampModules.h) knows what its knobs really do on the way
// to the tube that clips first: how much signal reaches that grid, against how much that grid can take, and
// what the network in between (bright caps, coupling caps, an interstage tone stack) does to the tone. With
// CIRCUIT DRIVE on (the AMP's HYBRID + PREAMP placement), the capture plays the amp from that clipping grid
// on, and the module's circuit supplies everything before it:
//
//   input -> tilt (low + high shelf) -> drive -> capture -> make-up -> the lab's tone stack + power amp
//
// All of it is relative to the module at its default knobs: there it does nothing, and the capture sounds
// as it was made. Away from them:
//   * drive: the change in (signal at the clipping grid) / (that grid's headroom), at 1 kHz. This is what
//     turning the knob changes on a real amp, and the taper is the circuit's own (BRIT 100 gains 4 dB from
//     noon to full, HG SIX 62 dB in its first quarter turn).
//   * tilt: the change in that grid's response at 100 Hz and 4 kHz against 1 kHz (a gain pot's bright cap
//     thins the sound at low settings and fades out at full).
//   * make-up: half of the drive's dB back after the capture, as the modules do in the Tube Lab (TubeStage,
//     kModuleDriveRef), so turning Gain down doesn't take the amp to silence.
//   * feel: with the lab's Shared B+ (or the Variac), the preamp's supply moves; the module, solved again at
//     a lower rail, says how its drive follows the supply (drive ~ rail^exponent), and the capture's input
//     follows the lab's preamp supply as it sags (one block behind: the supply is the power amp's, after it).
//
// How it's measured (Measure): the module's real circuit (ModuleChain), run on a tiny three-tone signal
// (100 Hz, 1 kHz, 4 kHz at 10 uV, so every tube stays linear; a Newton step per sample is then an exact
// linearisation), from rest. Per stage, the grid-to-cathode swing per input volt at each tone (Goertzel), and
// the grid's headroom from its operating point: to grid conduction (0 V) or to cutoff (where the tube's
// cathode current falls to 1% of its resting current, from the same triode tables), whichever is nearer.
// The stage with the most swing per volt of headroom is where the amp clips first; the capture's grid is the
// most driven one from the Gain pot on (Staging::captureStage).
//
// Threads: a solve takes tens of milliseconds, so a worker thread does it. The audio thread posts the module
// and knobs (wait-free) and reads the latest answer (wait-free); the worker sleeps on an atomic until a knob
// moves, so an idle CircuitDrive costs nothing. Everything glides (30 ms), so a new answer never clicks.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>

#include "PreampModules.h"

namespace circuitdrive
{
// What a module's circuit does to the signal on the way to each stage's grid, at small signal. The capture
// stands for the amp from one grid on (`captureStage` at the module's default knobs), and CircuitDrive follows
// that grid at every setting. It is the most driven grid from the Gain pot on, not simply the first to clip:
// in a clean amp nothing clips at its default knobs, and V1 (before the Volume pot, so never moved by it)
// would otherwise win.
struct Staging
{
  static constexpr int kMax = tube::module::kMaxStages;
  bool valid = false;
  int numStages = 0;
  int clipStage = -1; // The stage (0 = V1) that clips first: the most drive
  int captureStage = -1; // Of the stages from the one holding the Gain pot on, the one with the most drive
  double drive[kMax] = {}; // The grid's swing per input volt at 1 kHz / its headroom (1/V: 1 / onset volts)
  double tiltLowDB[kMax] = {}, tiltHighDB[kMax] = {}; // The grid's response at 100 Hz and 4 kHz, re 1 kHz
  double railExponent[kMax] = {}; // drive ~ (supply scale)^railExponent around rest
};

namespace detail
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kFs = 48000.0;
constexpr double kAmp = 1e-5; // Volts at the jack, per tone
constexpr double kHz[3] = {1000.0, 100.0, 4000.0};

struct Probe
{
  int numStages = 0;
  double swing[tube::module::kMaxStages][3] = {}; // Grid-cathode volts per input volt, per tone
  double headroom[tube::module::kMaxStages] = {}; // Volts
  int gainStage = 0; // The first stage whose network holds the Gain pot (0 if none does)
};

// The grid's headroom at its operating point (vgk, vpk): to grid conduction or to cutoff, the nearer.
inline double Headroom(int tubeType, double vgk, double vpk)
{
  const auto& tables = tube::TriodeTables::For(tubeType);
  const double ikRest = tube::Triode(tables, vgk, vpk).ik;
  const double toConduction = std::max(-vgk, 0.05);
  if (!(ikRest > 0.0))
    return toConduction;
  double lo = vgk - 60.0, hi = vgk; // ik(lo) ~ 0, ik(hi) = rest
  for (int i = 0; i < 40; i++)
  {
    const double mid = 0.5 * (lo + hi);
    (tube::Triode(tables, mid, vpk).ik < 0.01 * ikRest ? lo : hi) = mid;
  }
  return std::max(std::min(toConduction, vgk - hi), 0.05);
}

inline Probe Run(const tube::module::ModuleDef& def, const double* knobs, double rail)
{
  tube::module::ModuleChain chain;
  chain.Reset(def, kFs, knobs);
  chain.SetRailScale(rail);
  Probe p;
  p.numStages = chain.NumStages();
  for (int k = p.numStages - 1; k >= 0; k--)
    if (chain.Stage(k).UsesKnob(tube::module::kKnobGain))
      p.gainStage = k;
  // A moved rail starts the circuit away from its new rest: let it get there before the tones start.
  const int settleDC = rail == 1.0 ? 0 : (int)(1.0 * kFs);
  for (int i = 0; i < settleDC; i++)
    chain.Process(0.0);
  // Tones on, then measure over 0.1 s (a whole number of cycles of each).
  const int settle = (int)(0.3 * kFs), meas = (int)(0.1 * kFs);
  double w[3];
  for (int t = 0; t < 3; t++)
    w[t] = 2.0 * kPi * kHz[t] / kFs;
  double re[tube::module::kMaxStages][3] = {}, im[tube::module::kMaxStages][3] = {};
  double vgkSum[tube::module::kMaxStages] = {}, vpkSum[tube::module::kMaxStages] = {};
  for (int i = 0; i < settle + meas; i++)
  {
    double x = 0.0;
    for (int t = 0; t < 3; t++)
      x += kAmp * std::sin(w[t] * i);
    chain.Process(x);
    if (i < settle)
      continue;
    for (int k = 0; k < p.numStages; k++)
    {
      const auto& st = chain.Stage(k);
      const double vgk = st.GridCathodeVoltage();
      vgkSum[k] += vgk;
      vpkSum[k] += st.PlateVoltage() - st.CathodeVoltage();
      for (int t = 0; t < 3; t++)
      {
        re[k][t] += vgk * std::cos(w[t] * i);
        im[k][t] += vgk * std::sin(w[t] * i);
      }
    }
  }
  for (int k = 0; k < p.numStages; k++)
  {
    for (int t = 0; t < 3; t++)
      p.swing[k][t] = 2.0 * std::sqrt(re[k][t] * re[k][t] + im[k][t] * im[k][t]) / meas / kAmp;
    p.headroom[k] = Headroom(def.stage[k].tube, vgkSum[k] / meas, vpkSum[k] / meas);
  }
  return p;
}

inline double DB(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }
} // namespace detail

// Solves `def` at `knobs` (kNumKnobs values 0..1). Not real-time: tens of milliseconds.
inline Staging Measure(const tube::module::ModuleDef& def, const double* knobs)
{
  using namespace detail;
  Staging s;
  const Probe p = Run(def, knobs, 1.0);
  // Feel: the same circuit at a 10% lower supply.
  constexpr double kRail = 0.9;
  const Probe q = Run(def, knobs, kRail);
  s.numStages = p.numStages;
  bool finite = true;
  for (int k = 0; k < p.numStages; k++)
  {
    // A stage turned all the way down (its gain pot at zero) has no swing: floor it rather than divide by 0.
    const double one = std::max(p.swing[k][0], 1e-12);
    s.drive[k] = one / p.headroom[k];
    s.tiltLowDB[k] = std::clamp(DB(p.swing[k][1] / one), -60.0, 60.0);
    s.tiltHighDB[k] = std::clamp(DB(p.swing[k][2] / one), -60.0, 60.0);
    const double dq = std::max(q.swing[k][0], 1e-12) / q.headroom[k];
    s.railExponent[k] = std::clamp(std::log(dq / s.drive[k]) / std::log(kRail), -12.0, 12.0);
    finite = finite && std::isfinite(s.drive[k]) && std::isfinite(s.railExponent[k]);
    if (s.clipStage < 0 || s.drive[k] > s.drive[s.clipStage])
      s.clipStage = k;
    if (k >= p.gainStage && (s.captureStage < 0 || s.drive[k] > s.drive[s.captureStage]))
      s.captureStage = k;
  }
  s.valid = finite && s.captureStage >= 0;
  return s;
}

// The module's knobs at `knobs` against its defaults, solved off the audio thread.
class Solver
{
public:
  struct Answer
  {
    int module = 0;
    Staging now, ref; // At the knobs asked for; at the module's default knobs
  };

  Solver() = default;
  Solver(const Solver&) = delete;
  Solver& operator=(const Solver&) = delete;
  ~Solver() { Stop(); }

  // Not real-time (starts the thread once; later calls do nothing).
  void Start()
  {
    if (mThread.joinable())
      return;
    mQuit.store(false);
    mThread = std::thread([this] { _Loop(); });
  }
  void Stop()
  {
    if (!mThread.joinable())
      return;
    mQuit.store(true);
    mRequestSeq.fetch_add(1);
    mRequestSeq.notify_one();
    mThread.join();
  }

  // Audio thread, wait-free: asks for `module` at `knobs` (quantised; the same request again is ignored).
  void Request(int module, const double* knobs)
  {
    int q[tube::module::kNumKnobs];
    bool same = module == mPostedModule;
    for (int k = 0; k < tube::module::kNumKnobs; k++)
    {
      q[k] = (int)std::lround(std::clamp(knobs[k], 0.0, 1.0) * kKnobSteps);
      same = same && q[k] == mPosted[k];
    }
    if (same)
      return;
    mPostedModule = module;
    std::copy(q, q + tube::module::kNumKnobs, mPosted);
    mReqModule.store(module, std::memory_order_relaxed);
    for (int k = 0; k < tube::module::kNumKnobs; k++)
      mReqKnob[k].store(q[k], std::memory_order_relaxed);
    mRequestSeq.fetch_add(1, std::memory_order_release);
    mRequestSeq.notify_one();
  }

  // Audio thread, wait-free: the latest answer, if one is ready and not being written right now.
  bool Latest(Answer& out) const
  {
    const uint32_t s0 = mAnswerSeq.load(std::memory_order_acquire);
    if (s0 == 0 || (s0 & 1u))
      return false;
    Answer a;
    a.module = mAnswerModule.load(std::memory_order_relaxed);
    _Load(mAnswerNow, a.now);
    _Load(mAnswerRef, a.ref);
    std::atomic_thread_fence(std::memory_order_acquire);
    if (mAnswerSeq.load(std::memory_order_relaxed) != s0)
      return false;
    out = a;
    return true;
  }

private:
  static constexpr int kKnobSteps = 200;
  // A Staging as relaxed atomics (the seqlock around them says whether a read is whole).
  struct AtomicStaging
  {
    std::atomic<bool> valid{false};
    std::atomic<int> numStages{0}, clipStage{-1}, captureStage{-1};
    std::atomic<double> drive[Staging::kMax] = {}, tiltLowDB[Staging::kMax] = {}, tiltHighDB[Staging::kMax] = {},
                        railExponent[Staging::kMax] = {};
  };
  static void _Store(AtomicStaging& a, const Staging& s)
  {
    constexpr auto r = std::memory_order_relaxed;
    a.valid.store(s.valid, r);
    a.numStages.store(s.numStages, r);
    a.clipStage.store(s.clipStage, r);
    a.captureStage.store(s.captureStage, r);
    for (int k = 0; k < Staging::kMax; k++)
    {
      a.drive[k].store(s.drive[k], r);
      a.tiltLowDB[k].store(s.tiltLowDB[k], r);
      a.tiltHighDB[k].store(s.tiltHighDB[k], r);
      a.railExponent[k].store(s.railExponent[k], r);
    }
  }
  static void _Load(const AtomicStaging& a, Staging& s)
  {
    constexpr auto r = std::memory_order_relaxed;
    s.valid = a.valid.load(r);
    s.numStages = a.numStages.load(r);
    s.clipStage = a.clipStage.load(r);
    s.captureStage = a.captureStage.load(r);
    for (int k = 0; k < Staging::kMax; k++)
    {
      s.drive[k] = a.drive[k].load(r);
      s.tiltLowDB[k] = a.tiltLowDB[k].load(r);
      s.tiltHighDB[k] = a.tiltHighDB[k].load(r);
      s.railExponent[k] = a.railExponent[k].load(r);
    }
  }

  void _Loop()
  {
    uint32_t seen = 0;
    int refModule = -1;
    Staging ref;
    while (true)
    {
      mRequestSeq.wait(seen, std::memory_order_acquire);
      if (mQuit.load())
        return;
      seen = mRequestSeq.load(std::memory_order_acquire);
      const int module = std::clamp(mReqModule.load(std::memory_order_relaxed), 1, tube::module::kNumModules - 1);
      double knobs[tube::module::kNumKnobs];
      for (int k = 0; k < tube::module::kNumKnobs; k++)
        knobs[k] = mReqKnob[k].load(std::memory_order_relaxed) / (double)kKnobSteps;
      const auto& def = tube::module::GetModule(module);
      if (module != refModule)
      {
        ref = Measure(def, def.knobDefault);
        refModule = module;
      }
      const Staging now = Measure(def, knobs);
      if (mRequestSeq.load(std::memory_order_acquire) != seen)
        continue; // A knob moved while solving: solve the newer request first
      mAnswerSeq.fetch_add(1, std::memory_order_acq_rel); // Odd: being written
      std::atomic_thread_fence(std::memory_order_release);
      mAnswerModule.store(module, std::memory_order_relaxed);
      _Store(mAnswerNow, now);
      _Store(mAnswerRef, ref);
      mAnswerSeq.fetch_add(1, std::memory_order_release);
    }
  }

  std::thread mThread;
  std::atomic<bool> mQuit{false};
  // Request (audio thread -> worker).
  std::atomic<uint32_t> mRequestSeq{0};
  std::atomic<int> mReqModule{0};
  std::atomic<int> mReqKnob[tube::module::kNumKnobs] = {};
  int mPostedModule = -1; // The audio thread's own copy of what it last posted
  int mPosted[tube::module::kNumKnobs] = {};
  // Answer (worker -> audio thread), a seqlock: odd while being written.
  std::atomic<uint32_t> mAnswerSeq{0};
  std::atomic<int> mAnswerModule{0};
  AtomicStaging mAnswerNow, mAnswerRef;
};

// What the AMP popup's picture shows (CircuitDriveControls.h): a snapshot the audio thread publishes once per
// block and the UI reads, both wait-free. Fields may come from neighbouring blocks: it's only a picture.
struct View
{
  int module = 0; // What the lab asked for (0: no module, i.e. not on the MODULAR chassis)
  bool solved = false; // An answer for that module is in
  int numStages = 0, captureStage = -1, clipStage = -1;
  float onsetDBV[Staging::kMax] = {}; // Each grid's onset at the current knobs (jack volts, dB)
  float driveDB = 0.f, lowDB = 0.f, highDB = 0.f, feelDB = 0.f; // As applied now (gliding)
};

// The real-time half: from the latest answer, the tilt on the capture's input, the drive into it and the
// make-up after it, all gliding.
class CircuitDrive
{
public:
  struct Gains
  {
    double in = 1.0, out = 1.0; // Linear: into the capture (with the supply's feel), and after it
  };

  // Not real-time (starts the solver once).
  void Reset(double sampleRate)
  {
    mSolver.Start();
    mFs = sampleRate;
    Clear();
  }
  // Real-time: back to nothing applied, at once (for a signal that starts from silence).
  void Clear()
  {
    mDriveDB = mLowDB = mHighDB = 0.0;
    mCoefLowDB = mCoefHighDB = 1e9; // Coefficients made on first use
    for (auto& z : mZ)
      z[0] = z[1] = 0.0;
  }

  // Whether anything is still applied (after being switched off it glides back to nothing first).
  bool Active() const
  {
    return std::fabs(mDriveDB) > 1e-3 || std::fabs(mLowDB) > 1e-3 || std::fabs(mHighDB) > 1e-3;
  }

  // One block of the capture's (mono) input, filtered in place. `on`: with false it glides back to
  // nothing. `module` (a ModuleId, 0 = none) and `knobs`: the lab's playing module. `supplyScale`: the lab
  // preamp's supply re rest (1 without Shared B+ or the Variac). Returns the gains for this block.
  template <typename Sample>
  Gains Process(Sample* x, size_t n, bool on, int module, const double* knobs, double supplyScale)
  {
    double driveDB = 0.0, lowDB = 0.0, highDB = 0.0, railExp = 0.0;
    if (on && module > tube::module::kModuleLab && module < tube::module::kNumModules)
    {
      mSolver.Request(module, knobs);
      Solver::Answer a;
      if (mSolver.Latest(a))
        mAnswer = a;
      const Staging &now = mAnswer.now, &ref = mAnswer.ref;
      if (mAnswer.module == module && now.valid && ref.valid)
      {
        const int k = ref.captureStage; // The grid the capture stands for
        driveDB = std::clamp(detail::DB(now.drive[k] / ref.drive[k]), -kMaxCutDB, kMaxBoostDB);
        lowDB = std::clamp(now.tiltLowDB[k] - ref.tiltLowDB[k], -kMaxTiltDB, kMaxTiltDB);
        highDB = std::clamp(now.tiltHighDB[k] - ref.tiltHighDB[k], -kMaxTiltDB, kMaxTiltDB);
        railExp = now.railExponent[k];
      }
    }
    const double g = 1.0 - std::exp(-(double)n / (kGlideS * mFs));
    mDriveDB += g * (driveDB - mDriveDB);
    mLowDB += g * (lowDB - mLowDB);
    mHighDB += g * (highDB - mHighDB);
    if (!Active())
      mDriveDB = mLowDB = mHighDB = 0.0;
    _Tilt(x, n);
    Gains out;
    const double feelDB = std::clamp(railExp * detail::DB(std::clamp(supplyScale, 0.25, 2.0)), -kMaxFeelDB, kMaxFeelDB);
    out.in = std::pow(10.0, (mDriveDB + feelDB) / 20.0);
    out.out = std::pow(10.0, -0.5 * mDriveDB / 20.0);
    _Publish(on ? module : 0, feelDB);
    return out;
  }

  // UI thread, wait-free: the picture's snapshot.
  View Snapshot() const
  {
    constexpr auto r = std::memory_order_relaxed;
    View v;
    v.module = mView.module.load(r);
    v.solved = mView.solved.load(r);
    v.numStages = mView.numStages.load(r);
    v.captureStage = mView.captureStage.load(r);
    v.clipStage = mView.clipStage.load(r);
    for (int k = 0; k < Staging::kMax; k++)
      v.onsetDBV[k] = mView.onsetDBV[k].load(r);
    v.driveDB = mView.driveDB.load(r);
    v.lowDB = mView.lowDB.load(r);
    v.highDB = mView.highDB.load(r);
    v.feelDB = mView.feelDB.load(r);
    return v;
  }

private:
  static constexpr double kGlideS = 0.03;
  static constexpr double kMaxBoostDB = 36.0, kMaxCutDB = 48.0, kMaxTiltDB = 18.0, kMaxFeelDB = 12.0;
  static constexpr double kLowHz = 200.0, kHighHz = 2500.0;

  // A low shelf at kLowHz and a high shelf at kHighHz (RBJ, slope 1), remade when their gains move.
  template <typename Sample>
  void _Tilt(Sample* x, size_t n)
  {
    if (std::fabs(mLowDB - mCoefLowDB) > 0.01 || std::fabs(mHighDB - mCoefHighDB) > 0.01)
    {
      _Shelf(mB[0], mA[0], kLowHz, mLowDB, false);
      _Shelf(mB[1], mA[1], kHighHz, mHighDB, true);
      mCoefLowDB = mLowDB;
      mCoefHighDB = mHighDB;
    }
    for (int f = 0; f < 2; f++)
    {
      const double* b = mB[f];
      const double* a = mA[f];
      double z0 = mZ[f][0], z1 = mZ[f][1];
      for (size_t i = 0; i < n; i++) // Transposed direct form II
      {
        const double in = x[i];
        const double y = b[0] * in + z0;
        z0 = b[1] * in - a[0] * y + z1;
        z1 = b[2] * in - a[1] * y;
        x[i] = (Sample)y;
      }
      mZ[f][0] = z0;
      mZ[f][1] = z1;
    }
  }
  void _Shelf(double* b, double* a, double hz, double gainDB, bool high) const
  {
    const double A = std::pow(10.0, gainDB / 40.0), w0 = 2.0 * detail::kPi * hz / mFs;
    const double cw = std::cos(w0), alpha = std::sin(w0) / 2.0 * std::sqrt(2.0), sA = 2.0 * std::sqrt(A) * alpha;
    double b0, b1, b2, a0, a1, a2;
    if (high)
    {
      b0 = A * ((A + 1) + (A - 1) * cw + sA);
      b1 = -2 * A * ((A - 1) + (A + 1) * cw);
      b2 = A * ((A + 1) + (A - 1) * cw - sA);
      a0 = (A + 1) - (A - 1) * cw + sA;
      a1 = 2 * ((A - 1) - (A + 1) * cw);
      a2 = (A + 1) - (A - 1) * cw - sA;
    }
    else
    {
      b0 = A * ((A + 1) - (A - 1) * cw + sA);
      b1 = 2 * A * ((A - 1) - (A + 1) * cw);
      b2 = A * ((A + 1) - (A - 1) * cw - sA);
      a0 = (A + 1) + (A - 1) * cw + sA;
      a1 = -2 * ((A - 1) + (A + 1) * cw);
      a2 = (A + 1) + (A - 1) * cw - sA;
    }
    b[0] = b0 / a0;
    b[1] = b1 / a0;
    b[2] = b2 / a0;
    a[0] = a1 / a0;
    a[1] = a2 / a0;
  }

  void _Publish(int module, double feelDB)
  {
    constexpr auto r = std::memory_order_relaxed;
    const bool solved = module > 0 && mAnswer.module == module && mAnswer.now.valid && mAnswer.ref.valid;
    mView.module.store(module, r);
    mView.solved.store(solved, r);
    if (solved)
    {
      mView.numStages.store(mAnswer.now.numStages, r);
      mView.captureStage.store(mAnswer.ref.captureStage, r);
      mView.clipStage.store(mAnswer.now.clipStage, r);
      for (int k = 0; k < Staging::kMax; k++)
        mView.onsetDBV[k].store((float)-detail::DB(mAnswer.now.drive[k]), r);
    }
    mView.driveDB.store((float)mDriveDB, r);
    mView.lowDB.store((float)mLowDB, r);
    mView.highDB.store((float)mHighDB, r);
    mView.feelDB.store((float)feelDB, r);
  }

  struct AtomicView
  {
    std::atomic<int> module{0}, numStages{0}, captureStage{-1}, clipStage{-1};
    std::atomic<bool> solved{false};
    std::atomic<float> onsetDBV[Staging::kMax] = {};
    std::atomic<float> driveDB{0.f}, lowDB{0.f}, highDB{0.f}, feelDB{0.f};
  };
  AtomicView mView;
  Solver mSolver;
  Solver::Answer mAnswer; // The last whole answer read (kept while a newer one is being written)
  double mFs = 48000.0;
  double mDriveDB = 0.0, mLowDB = 0.0, mHighDB = 0.0; // Gliding
  double mCoefLowDB = 1e9, mCoefHighDB = 1e9;
  double mB[2][3] = {}, mA[2][2] = {};
  double mZ[2][2] = {};
};
} // namespace circuitdrive
