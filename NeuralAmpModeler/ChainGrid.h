#pragma once

// The signal-chain grid (1.17.0): free placement. Blocks sit anywhere on a kRows x kCols
// grid and are wired with cables. Signal flows left to right: a cable always runs from a block to
// one in a later column, so the column order is the processing order. Blocks in the same column
// run in parallel (a split); a block fed by several cables gets their average (a merge).
//
// This header is plain C++ (no iPlug2), so the editing rules can be tested on their own. The
// plugin stores a Grid in params (see kGridCell0 / kGridIn0 / kGridOut) and rebuilds it from them
// on both the audio thread (to process) and the UI thread (to draw and edit).

#include <cstdint>
#include <cstdlib>

namespace chaingrid
{
// 1.81.0: cells are numbered on an 8 x 20 grid (row * kCols + col), the most EXTENDED DSP can show.
// How much of it is in use is up to the plugin (Grid::rows / cols): 4 x 14 normally, as before, and
// 6 x 20 with EXTENDED DSP on. States saved before 1.81.0 numbered cells on 4 x 14; FromLegacyCell
// converts them (see kGridLayoutV2 in the plugin).
constexpr int kRows = 8;
constexpr int kCols = 20;
constexpr int kNumCells = kRows * kCols;
constexpr int kLegacyCols = 14;
constexpr int kStandardRows = 4, kStandardCols = 14;
constexpr int kExtendedRows = 6, kExtendedCols = 20;
constexpr int FromLegacyCell(int c) { return c < 0 ? c : (c / kLegacyCols) * kCols + c % kLegacyCols; }

// Block ids. 0..kNumPedalBlocks-1 are the pedals (same indices as kPedals in the plugin), then the
// fixed blocks. CAB / SEND / RETURN deliberately match the plugin's kCabPedalIdx /
// kLoopSendPedalIdx / kLoopReturnPedalIdx, so a block id can go straight into applyPedal.
constexpr int kNumPedalBlocks = 11;
constexpr int kCab = kNumPedalBlocks;
constexpr int kLoopSend = kNumPedalBlocks + 1;
constexpr int kLoopReturn = kNumPedalBlocks + 2;
constexpr int kAmp = kNumPedalBlocks + 3;
// Cable endpoints that aren't blocks: Input is a source (bit kInput of a block's input mask),
// Output is a destination (its own mask, Grid::out). Input's id sits between the original blocks
// and the extra pedals, where 1.17 put it, so saved masks keep their meaning.
constexpr int kInput = kNumPedalBlocks + 4;
// Extra pedals (1.19.0): more copies of the effect pedals (the first kNumMultiPedalTypes in
// kPedals: Comp, OD, Chorus, Delay, Reverb, EQ, Tremolo), so the AMP NEST can hand out another
// Reverb after one is in the chain. Copy k (1..kExtraCopiesPerType) of type t has id
// ExtraPedalId(t, k).
constexpr int kNumMultiPedalTypes = 7;
constexpr int kExtraCopiesPerType = 2;
constexpr int kFirstExtraPedal = kInput + 1;
constexpr int kNumExtraPedals = kNumMultiPedalTypes * kExtraCopiesPerType;
// Pedals added after the extra copies (1.27.0: Flanger, 1.28.0: Phaser, 1.34.0: Real Feel, 1.36.0:
// CAB 2 and CAB 3), one
// copy each. Their ids come after every older id, so the ids (and the GridCell/GridIn names) in
// saved states keep their meaning. Each is its own pedal type, numbered by its id.
constexpr int kFirstLatePedal = kFirstExtraPedal + kNumExtraPedals;
constexpr int kFlanger = kFirstLatePedal;
constexpr int kPhaser = kFirstLatePedal + 1;
constexpr int kRealFeel = kFirstLatePedal + 2; // The Tube Lab's Real Feel, as a block (RealFeel.h)
constexpr int kCab2 = kFirstLatePedal + 3; // 1.36.0: extra cab IR blocks
constexpr int kCab3 = kFirstLatePedal + 4;
// 1.44.0: SKY VERB, FLANGE DBL, WAH, TIGHT DRIVE, HI-GAIN PRE (NewPedals.h).
constexpr int kSkyVerb = kFirstLatePedal + 5;
constexpr int kFlangerDoubler = kFirstLatePedal + 6;
constexpr int kWah = kFirstLatePedal + 7;
constexpr int kTightDrive = kFirstLatePedal + 8;
constexpr int kHiGainPreamp = kFirstLatePedal + 9;
// 1.46.0: PRO EQ (ProEQ.h), a parametric EQ with a live spectrum.
constexpr int kProEq = kFirstLatePedal + 10;
// 1.52.0: GATE and PRO COMP (Dynamics.h).
constexpr int kGate = kFirstLatePedal + 11;
constexpr int kStudioComp = kFirstLatePedal + 12;
// 1.66.0: TRACK GATE, DIGI DELAY, ANALOG DLY, TAPE ECHO, SPRING VERB (MorePedals.h).
constexpr int kTrackGate = kFirstLatePedal + 13;
constexpr int kDigiDelay = kFirstLatePedal + 14;
constexpr int kAnalogDelay = kFirstLatePedal + 15;
constexpr int kTapeEcho = kFirstLatePedal + 16;
constexpr int kSpringVerb = kFirstLatePedal + 17;
// 1.67.0: TUBE LAB 2, a second Tube Lab (its own params, stages and capture), for dual amps.
constexpr int kTubeLab2 = kFirstLatePedal + 18;
// 1.76.0: PITCH RACK, a dual-voice studio pitch shifter (PitchRack.h).
constexpr int kPitchRack = kFirstLatePedal + 19;
constexpr int kNumLatePedals = 20;
// 1.82.0: two more copies each of WAH, PRO EQ, DIGI DELAY, ANALOG DLY and TAPE ECHO ("WAH 2", "WAH 3").
// Copy k (1..kLateCopiesPerType) of kLateCopyTypes[t] has id LateCopyId(t, k).
constexpr int kNumLateCopyTypes = 5;
constexpr int kLateCopyTypes[kNumLateCopyTypes] = {kWah, kProEq, kDigiDelay, kAnalogDelay, kTapeEcho};
constexpr int kLateCopiesPerType = 2;
constexpr int kFirstLateCopy = kFirstLatePedal + kNumLatePedals;
constexpr int kNumLateCopies = kNumLateCopyTypes * kLateCopiesPerType;
// 1.84.0: four more late pedals, after the copies (so every older id keeps its number): BEND, PITCH
// SHIFT, DUAL DELAY, AMBIENT DLY (PitchDelayPedals.h). They filled the 64-bit masks (128 bits since 1.88.0).
constexpr int kFirstLatePedal2 = kFirstLateCopy + kNumLateCopies;
constexpr int kBend = kFirstLatePedal2;
constexpr int kPitchShift = kFirstLatePedal2 + 1;
constexpr int kDualDelay = kFirstLatePedal2 + 2;
constexpr int kAmbientDelay = kFirstLatePedal2 + 3;
constexpr int kNumLatePedals2 = 4;
// 1.88.0: a third run, past the 64-bit masks: VOLUME (VolumePedal.h).
constexpr int kFirstLatePedal3 = kFirstLatePedal2 + kNumLatePedals2;
constexpr int kVolume = kFirstLatePedal3;
constexpr int kNumLatePedals3 = 1;
// 1.93.0: a second copy of fifteen more pedals ("GATE 2"), after VOLUME. With the 1.82.0 copies these are
// the late copies: copy type t (0..kNumCopyTypes-1) is kLateCopyTypes[t], then kLateCopyTypes2[t - 5].
constexpr int kNumLateCopyTypes2 = 15;
constexpr int kLateCopyTypes2[kNumLateCopyTypes2] = {kGate,         kTrackGate,  kStudioComp,  kFlanger,   kPhaser,
                                                     kFlangerDoubler, kSkyVerb,  kSpringVerb,  kTightDrive, kHiGainPreamp,
                                                     kPitchShift,   kDualDelay,  kAmbientDelay, kVolume,   kBend};
constexpr int kFirstLateCopy2 = kFirstLatePedal3 + kNumLatePedals3;
constexpr int kNumCopyTypes = kNumLateCopyTypes + kNumLateCopyTypes2;
// 1.94.0: a fourth run, after the 1.93.0 copies: LOOPER (LooperPedal.h). 1.95.0 added FUZZ, VIBE, ROTARY and
// FREEZE (ClassicPedals.h) to its end, so every older id keeps its number.
constexpr int kFirstLatePedal4 = kFirstLateCopy2 + kNumLateCopyTypes2;
constexpr int kLooper = kFirstLatePedal4;
constexpr int kFuzz = kFirstLatePedal4 + 1;
constexpr int kVibe = kFirstLatePedal4 + 2;
constexpr int kRotary = kFirstLatePedal4 + 3;
constexpr int kFreeze = kFirstLatePedal4 + 4;
constexpr int kNumLatePedals4 = 5;
// Every late pedal type (all four runs), for the AMP NEST's list.
constexpr int kNumLatePedalTypes = kNumLatePedals + kNumLatePedals2 + kNumLatePedals3 + kNumLatePedals4;
// Every id: blocks 0..kInput-1, Input, the extra pedals, the late pedals, their copies, the second and
// third runs of late pedals, the 1.93.0 copies, then the fourth run.
constexpr int kNumIds = kFirstLatePedal4 + kNumLatePedals4;
// Every late copy (both runs), numbered densely for tables: LateCopyOrdinal / LateCopyAt.
constexpr int kNumAllLateCopies = kNumLateCopies + kNumLateCopyTypes2;
constexpr int kOutput = kNumIds;

// A set of source ids, one bit each (Output is never a source). 128 bits since 1.88.0 (64 before).
struct Mask
{
  uint64_t lo = 0, hi = 0; // ids 0..63, 64..127

  constexpr Mask() = default;
  constexpr Mask(uint64_t low) : lo(low) {} // (so "= 0" and "== 0" read as before)
  constexpr Mask(uint64_t low, uint64_t high) : lo(low), hi(high) {}

  constexpr bool Has(int id) const { return id < 64 ? (lo >> id) & 1 : (hi >> (id - 64)) & 1; }
  constexpr explicit operator bool() const { return lo != 0 || hi != 0; }
  constexpr Mask operator|(Mask o) const { return Mask(lo | o.lo, hi | o.hi); }
  constexpr Mask operator&(Mask o) const { return Mask(lo & o.lo, hi & o.hi); }
  constexpr Mask operator^(Mask o) const { return Mask(lo ^ o.lo, hi ^ o.hi); }
  constexpr Mask operator~() const { return Mask(~lo, ~hi); }
  constexpr bool operator==(Mask o) const { return lo == o.lo && hi == o.hi; }
  constexpr bool operator!=(Mask o) const { return !(*this == o); }
  Mask& operator|=(Mask o) { return *this = *this | o; }
  Mask& operator&=(Mask o) { return *this = *this & o; }

  // Saved as two params, each exact in a double (whole numbers up to 2^53): bits 0..kLoBits-1 (all that
  // states before 1.82.0 have) and the next kLoBits (GridInHi). Room for 104 ids.
  static constexpr int kLoBits = 52;
  static constexpr uint64_t kLoMask = ((uint64_t)1 << kLoBits) - 1;
  constexpr uint64_t LowWord() const { return lo & kLoMask; }
  constexpr uint64_t HighWord() const { return (lo >> kLoBits) | ((hi << (64 - kLoBits)) & kLoMask); }
  static constexpr Mask FromWords(uint64_t low, uint64_t high)
  {
    return Mask((low & kLoMask) | (high << kLoBits), (high & kLoMask) >> (64 - kLoBits));
  }
};
static_assert(kNumIds <= 2 * Mask::kLoBits, "the two saved words hold 104 ids");
constexpr int kMaskLoBits = Mask::kLoBits;
constexpr bool IsLateCopy(int id)
{
  return (id >= kFirstLateCopy && id < kFirstLatePedal2) || (id >= kFirstLateCopy2 && id < kFirstLatePedal4);
}
// Copy type t's original (a late pedal) and how many copies it has besides the original.
constexpr int CopyTypeOriginal(int t) { return t < kNumLateCopyTypes ? kLateCopyTypes[t] : kLateCopyTypes2[t - kNumLateCopyTypes]; }
constexpr int CopiesOfType(int t) { return t < kNumLateCopyTypes ? kLateCopiesPerType : 1; }
// Which copy type a late pedal is (-1: it has no copies).
constexpr int LateCopyTypeIndex(int type)
{
  for (int t = 0; t < kNumCopyTypes; t++)
    if (CopyTypeOriginal(t) == type)
      return t;
  return -1;
}
constexpr int LateCopyId(int t, int copy)
{
  return t < kNumLateCopyTypes ? kFirstLateCopy + t * kLateCopiesPerType + copy - 1
                               : kFirstLateCopy2 + (t - kNumLateCopyTypes) + copy - 1;
}
// A late copy's copy type, and which copy it is (1..).
constexpr int LateCopyType(int id)
{
  return id < kFirstLatePedal2 ? (id - kFirstLateCopy) / kLateCopiesPerType : kNumLateCopyTypes + (id - kFirstLateCopy2);
}
constexpr int LateCopyNumber(int id) { return id < kFirstLatePedal2 ? 1 + (id - kFirstLateCopy) % kLateCopiesPerType : 1; }
// A late copy's place among all of them (0..kNumAllLateCopies-1), and back.
constexpr int LateCopyOrdinal(int id) { return id < kFirstLatePedal2 ? id - kFirstLateCopy : kNumLateCopies + (id - kFirstLateCopy2); }
constexpr int LateCopyAt(int e) { return e < kNumLateCopies ? kFirstLateCopy + e : kFirstLateCopy2 + (e - kNumLateCopies); }
constexpr Mask Bit(int id) { return id < 64 ? Mask((uint64_t)1 << id, 0) : Mask(0, (uint64_t)1 << (id - 64)); }

constexpr bool IsExtraPedal(int id) { return id >= kFirstExtraPedal && id < kFirstLatePedal; }
constexpr bool IsLatePedal(int id) // originals only
{
  return (id >= kFirstLatePedal && id < kFirstLateCopy) || (id >= kFirstLatePedal2 && id < kFirstLateCopy2)
         || (id >= kFirstLatePedal4 && id < kNumIds);
}
// A late pedal's index in the plugin's kLatePedals table (the 1.84.0 and 1.88.0 runs follow the first;
// they're contiguous ids; the 1.94.0 run follows them).
constexpr int LatePedalIndex(int id)
{
  return id < kFirstLateCopy     ? id - kFirstLatePedal
         : id < kFirstLatePedal4 ? kNumLatePedals + (id - kFirstLatePedal2)
                                 : kNumLatePedals + kNumLatePedals2 + kNumLatePedals3 + (id - kFirstLatePedal4);
}
static_assert(kLooper == 80, "LOOPER's grid id (its GridCell80 / GridIn80 param names)");
static_assert(kFuzz == 81 && kFreeze == 84, "the 1.95.0 pedals' grid ids (their GridCell81..84 param names)");
constexpr bool IsPedal(int id)
{
  return (id >= 0 && id < kNumPedalBlocks) || IsExtraPedal(id) || IsLatePedal(id) || IsLateCopy(id);
}
// A pedal type (a row in the AMP NEST): an original pedal, or a late pedal (its own type).
constexpr bool IsPedalType(int t) { return (t >= 0 && t < kNumPedalBlocks) || IsLatePedal(t); }
// Which kPedals entry a pedal is a copy of, and which copy (0 = the original).
constexpr int PedalType(int id)
{
  return IsExtraPedal(id)  ? (id - kFirstExtraPedal) / kExtraCopiesPerType
         : IsLateCopy(id) ? CopyTypeOriginal(LateCopyType(id))
                          : id;
}
constexpr int PedalCopy(int id)
{
  return IsExtraPedal(id)  ? 1 + (id - kFirstExtraPedal) % kExtraCopiesPerType
         : IsLateCopy(id) ? LateCopyNumber(id)
                          : 0;
}
constexpr int PedalCopyId(int type, int copy)
{
  return copy == 0                    ? type
         : type < kNumMultiPedalTypes ? kFirstExtraPedal + type * kExtraCopiesPerType + copy - 1
                                      : LateCopyId(LateCopyTypeIndex(type), copy);
}
constexpr int NumCopies(int type)
{
  return type < kNumMultiPedalTypes        ? 1 + kExtraCopiesPerType
         : LateCopyTypeIndex(type) >= 0 ? 1 + CopiesOfType(LateCopyTypeIndex(type))
                                         : 1;
}
// Grid params exist for every id but Input: slot = id, less one past Input.
constexpr int ParamSlot(int id) { return id < kInput ? id : id - 1; }
constexpr int kNumParamSlots = kNumIds - 1;

constexpr int CellRow(int cell) { return cell / kCols; }
constexpr int CellCol(int cell) { return cell % kCols; }
constexpr int MakeCell(int row, int col) { return row * kCols + col; }

struct Grid
{
  int cell[kNumIds]; // -1 = not on the grid (always, for kInput)
  Mask in[kNumIds]; // bit s set = cable from source s (a block id, or kInput)
  Mask out = 0; // sources cabled to Output
  // 1.81.0: the part of the grid in use (shown, and offered to Insert / NearestFreeCell).
  int rows = kRows, cols = kCols;
  // 1.91.0: the AMP block is two cells wide -- its cell and the one to its right -- so its picture can be bigger.
  // Set by FitWideAmp (which makes the room), false until then and when the grid has no column to spare. Every rule
  // below sees the width through Span / OutColOf, so a cable out of AMP starts right of its second cell.
  bool ampWide = false;

  // Is cell c inside the part in use?
  bool InArea(int c) const { return c >= 0 && c < kNumCells && CellRow(c) < rows && CellCol(c) < cols; }

  Grid()
  {
    for (int b = 0; b < kNumIds; b++)
    {
      cell[b] = -1;
      in[b] = 0;
    }
  }

  bool Placed(int b) const { return b >= 0 && b < kNumIds && b != kInput && cell[b] >= 0; }
  // How many cells wide block b is (along its row, from its cell rightwards).
  int Span(int b) const { return b == kAmp && ampWide ? 2 : 1; }

  // Column of a cable endpoint: Input sits just left of the grid, Output just right of it.
  int ColOf(int node) const
  {
    if (node == kInput)
      return -1;
    if (node == kOutput)
      return kCols;
    return Placed(node) ? CellCol(cell[node]) : -2;
  }
  // The column a cable leaves `node` from: its last column (ColOf is its first, where cables enter).
  int OutColOf(int node) const { return node < kNumIds && node != kInput && Placed(node) ? ColOf(node) + Span(node) - 1 : ColOf(node); }
  // Input and Output are drawn level with the top row.
  int RowOf(int node) const
  {
    if (node == kInput || node == kOutput)
      return 0;
    return Placed(node) ? CellRow(cell[node]) : 0;
  }

  // The block covering cell c (a wide block covers more than its own cell), or -1.
  int BlockAt(int c) const
  {
    for (int b = 0; b < kNumIds; b++)
      if (b != kInput && cell[b] >= 0 && CellRow(cell[b]) == CellRow(c) && CellCol(c) >= CellCol(cell[b])
          && CellCol(c) < CellCol(cell[b]) + Span(b))
        return b;
    return -1;
  }
  // Whether block b fits at cell c: every cell it would cover is in the area and empty (or b's own).
  bool CanPlace(int b, int c) const
  {
    if (!InArea(c) || CellCol(c) + Span(b) > cols)
      return false;
    for (int k = 0; k < Span(b); k++)
    {
      const int occupant = BlockAt(c + k);
      if (occupant >= 0 && occupant != b)
        return false;
    }
    return true;
  }

  Mask InputsOf(int dst) const { return dst == kOutput ? out : in[dst]; }
  void SetInputs(int dst, Mask mask)
  {
    if (dst == kOutput)
      out = mask;
    else
      in[dst] = mask;
  }
  bool HasEdge(int src, int dst) const { return InputsOf(dst).Has(src); }

  // A cable can only run rightwards, between endpoints that exist.
  bool EdgeValid(int src, int dst) const
  {
    if (src == kOutput || dst == kInput || src == dst)
      return false;
    if (src != kInput && !Placed(src))
      return false;
    if (dst != kOutput && !Placed(dst))
      return false;
    return OutColOf(src) < ColOf(dst);
  }

  // Adds the cable if it's missing, removes it if it's there. Returns false for an invalid cable.
  bool ToggleEdge(int src, int dst)
  {
    if (!EdgeValid(src, dst))
      return false;
    SetInputs(dst, InputsOf(dst) ^ Bit(src));
    return true;
  }

  void RemoveEdge(int src, int dst) { SetInputs(dst, InputsOf(dst) & (Mask)~Bit(src)); }

  // Takes a block off the grid. Anything left with no input at all (it was fed only by this
  // block, i.e. it was in series) is fed from this block's own sources instead, so the chain
  // closes up behind it; a merge that still has other inputs (it was in parallel) is left alone.
  void Remove(int b)
  {
    if (!Placed(b))
      return;
    const Mask bBit = Bit(b);
    const Mask sources = in[b];
    for (int d = 0; d <= kOutput; d++)
    {
      if (d == kInput || (d < kNumIds && !Placed(d)) || d == b)
        continue;
      const Mask m = InputsOf(d);
      if (!(m & bBit))
        continue;
      Mask next = m & (Mask)~bBit;
      if (next == 0)
        next = sources;
      SetInputs(d, next);
    }
    in[b] = 0;
    cell[b] = -1;
  }

  // Puts block b (not currently placed) at an empty cell and wires it in:
  //  - a column that already holds blocks: b goes in parallel with the nearest one (same inputs,
  //    same outputs);
  //  - an empty column: b is inserted in series into the cable crossing that column (the one
  //    whose ends are nearest b's row);
  //  - no cable crosses it (a broken chain): b is fed from the nearest block to its left and
  //    feeds the nearest block to its right.
  void Insert(int b, int c)
  {
    if (b < 0 || b >= kNumIds || b == kInput)
      return;
    Remove(b);
    if (!CanPlace(b, c))
      return;
    const int row = CellRow(c), col = CellCol(c), lastCol = col + Span(b) - 1;

    int sibling = -1;
    for (int o = 0; o < kNumIds; o++)
      if (Placed(o) && CellCol(cell[o]) == col
          && (sibling < 0 || std::abs(CellRow(cell[o]) - row) < std::abs(CellRow(cell[sibling]) - row)))
        sibling = o;

    cell[b] = c;
    // 1.91.0: a wide block can't take a sibling's outputs that sit in its second column; with none left it's
    // wired like a block dropped into an empty column instead, so it never ends up with no output.
    if (sibling >= 0)
    {
      bool anyOutput = false;
      for (int d = 0; d <= kOutput && !anyOutput; d++)
        anyOutput = d != kInput && d != b && (d == kOutput || Placed(d)) && HasEdge(sibling, d) && EdgeValid(b, d);
      if (!anyOutput)
        sibling = -1;
    }
    const Mask bBit = Bit(b);
    if (sibling >= 0)
    {
      in[b] = in[sibling];
      for (int d = 0; d <= kOutput; d++)
        if (d != kInput && d != b && (d == kOutput || Placed(d)) && HasEdge(sibling, d) && EdgeValid(b, d))
          SetInputs(d, InputsOf(d) | bBit);
      return;
    }

    int bestSrc = -1, bestDst = -1, bestScore = 1 << 30;
    for (int d = 0; d <= kOutput; d++)
    {
      if (d == kInput || d == b || (d < kNumIds && !Placed(d)))
        continue;
      const Mask m = InputsOf(d);
      for (int s = 0; s < kNumIds; s++)
      {
        if (!m.Has(s) || s == b || (s != kInput && !Placed(s)))
          continue;
        if (!(OutColOf(s) < col && lastCol < ColOf(d)))
          continue;
        const int ds = std::abs(RowOf(s) - row), dd = std::abs(RowOf(d) - row);
        const int score = (ds < dd ? ds : dd) * 64 + (ColOf(d) - ColOf(s));
        if (score < bestScore)
        {
          bestScore = score;
          bestSrc = s;
          bestDst = d;
        }
      }
    }
    if (bestSrc >= 0)
    {
      RemoveEdge(bestSrc, bestDst);
      in[b] = Bit(bestSrc);
      SetInputs(bestDst, InputsOf(bestDst) | bBit);
      return;
    }

    int src = kInput, dst = kOutput;
    int srcDist = 1 << 30, dstDist = 1 << 30;
    for (int o = 0; o < kNumIds; o++)
    {
      if (o == b || !Placed(o))
        continue;
      const int oc = CellCol(cell[o]);
      const int dist = std::abs(oc - col) * 8 + std::abs(CellRow(cell[o]) - row);
      if (OutColOf(o) < col && dist < srcDist)
      {
        srcDist = dist;
        src = o;
      }
      if (oc > lastCol && dist < dstDist)
      {
        dstDist = dist;
        dst = o;
      }
    }
    in[b] = Bit(src);
    SetInputs(dst, InputsOf(dst) | bBit);
  }

  // Drag-and-drop: re-plugs b at cell c (re-wired by Insert's rules from wherever it lands).
  void Move(int b, int c)
  {
    if (cell[b] == c)
      return;
    Remove(b);
    Insert(b, c);
  }

  // The empty cell nearest `c` (c itself if it's empty), or -1 if the grid is full. `ignore` is
  // treated as empty (the block being dragged), and the cell must fit it (all of a wide block).
  int NearestFreeCell(int c, int ignore = -1) const
  {
    int best = -1, bestDist = 1 << 30;
    for (int k = 0; k < kNumCells; k++)
    {
      if (!InArea(k))
        continue;
      if (ignore >= 0 ? !CanPlace(ignore, k) : BlockAt(k) >= 0)
        continue;
      const int dr = CellRow(k) - CellRow(c), dc = CellCol(k) - CellCol(c);
      const int dist = dr * dr * 2 + dc * dc * 3; // cells are a bit taller than wide
      if (dist < bestDist)
      {
        bestDist = dist;
        best = k;
      }
    }
    return best;
  }

  // 1.91.0: makes AMP two cells wide (ampWide), opening an empty column after it when its second cell is taken, off
  // the area, or fed from AMP: the columns between AMP and the nearest empty column to its right move one right, or
  // (none to the right) AMP and the columns back to the nearest empty one to its left move one left. Order and cables
  // stay as they were, so the sound doesn't change. With no empty column at all, AMP stays one cell wide. Idempotent:
  // the plugin runs it on every grid it reads.
  void FitWideAmp()
  {
    ampWide = false;
    if (!Placed(kAmp))
      return;
    const int row = CellRow(cell[kAmp]), col = CellCol(cell[kAmp]);
    auto columnUsed = [this](int c, int except) {
      for (int b = 0; b < kNumIds; b++)
        if (b != except && Placed(b) && CellCol(cell[b]) == c)
          return true;
      return false;
    };
    auto roomAt = [&](int r, int c) {
      if (c + 1 >= cols)
        return false;
      for (int b = 0; b < kNumIds; b++)
        if (b != kAmp && Placed(b) && CellCol(cell[b]) == c + 1 && (CellRow(cell[b]) == r || HasEdge(kAmp, b)))
          return false;
      return true;
    };
    if (!roomAt(row, col))
    {
      int empty = -1;
      for (int c = col + 1; c < cols && empty < 0; c++)
        if (!columnUsed(c, -1))
          empty = c;
      if (empty >= 0)
      {
        for (int b = 0; b < kNumIds; b++)
          if (Placed(b) && CellCol(cell[b]) > col && CellCol(cell[b]) < empty)
            cell[b] += 1;
      }
      else
      {
        for (int c = col - 1; c >= 0 && empty < 0; c--)
          if (!columnUsed(c, -1))
            empty = c;
        if (empty < 0)
          return;
        for (int b = 0; b < kNumIds; b++)
          if (Placed(b) && CellCol(cell[b]) > empty && CellCol(cell[b]) <= col)
            cell[b] -= 1;
        // AMP's old column is empty now unless a block shares it in another row (moved left with AMP), so it's free.
      }
    }
    ampWide = true;
  }
};

// Lays out a pre-1.17 chain (one serial order) on the top row. The FX Loop Send is a tap, so it
// goes on the row below, fed from the block before it, rather than taking a column of its own --
// that way even the longest possible legacy chain (every pedal, AMP, CAB and Loop Return = 14)
// fits in kCols.
inline Grid FromSerialOrder(const int* order, int n)
{
  Grid g;
  int col = 0, prev = kInput;
  bool sendPending = false;
  int sendSource = kInput;
  for (int i = 0; i < n; i++)
  {
    const int b = order[i];
    if (b == kLoopSend)
    {
      sendPending = true;
      sendSource = prev;
      continue;
    }
    if (col >= kCols)
      break;
    g.cell[b] = MakeCell(0, col);
    g.in[b] = Bit(prev);
    if (sendPending)
    {
      g.cell[kLoopSend] = MakeCell(1, col);
      g.in[kLoopSend] = Bit(sendSource);
      sendPending = false;
    }
    prev = b;
    col++;
  }
  g.out = Bit(prev);
  if (sendPending)
  {
    // Send was last in the chain. With the grid full, tap one block earlier instead.
    const int sendCol = col < kCols ? col : kCols - 1;
    g.cell[kLoopSend] = MakeCell(1, sendCol);
    int src = sendSource;
    if (g.ColOf(src) >= sendCol)
    {
      src = kInput;
      for (int b = 0; b < kNumIds; b++)
        if (g.Placed(b) && b != kLoopSend && g.ColOf(b) == sendCol - 1)
          src = b;
    }
    g.in[kLoopSend] = Bit(src);
  }
  return g;
}
} // namespace chaingrid
