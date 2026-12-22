// CircuitDriveControls.h (1.95.0): CIRCUIT DRIVE's picture in the AMP popup, over the head's cage band.
//
// While the AMP runs HYBRID + PREAMP with CIRCUIT DRIVE on, it draws the lab's module as its tubes in signal
// order. The tubes before the capture's grid are the circuit's maths; from that grid on, the NAM capture
// plays the amp (an accent bracket marks it). Each tube glows with how hard a typical pick drives its grid at
// the current knobs (from the module's measured onsets). The header line has what is applied right now: the
// drive into the capture, the tilt (100 Hz / 4 kHz shelves) and the supply's sag.
//
// It costs nothing while hidden or still: it redraws only when what it would draw changes (IsDirty compares
// a rounded key), reading the audio thread's snapshot wait-free (circuitdrive::View).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>

#include "CircuitDrive.h"
#include "Colors.h"
#include "TubeChassisControls.h" // chassis::Glow: the tube glow the chassis pages use

class NAMCircuitDriveControl : public IControl
{
public:
  // shown: whether CIRCUIT DRIVE is in play (the AMP's settings). view: the audio thread's snapshot.
  NAMCircuitDriveControl(const IRECT& bounds, std::function<bool()> shown, std::function<circuitdrive::View()> view)
  : IControl(bounds)
  , mShown(std::move(shown))
  , mView(std::move(view))
  {
    mIgnoreMouse = true;
  }

  bool IsDirty() override { return IControl::IsDirty() || _Key() != mDrawnKey; }

  void Draw(IGraphics& g) override
  {
    mDrawnKey = _Key();
    if (!mShown || !mShown() || mRECT.H() < 12.f)
      return;
    const circuitdrive::View v = mView();
    const IRECT R = mRECT;
    const bool compact = R.H() < 40.f;
    g.FillRoundRect(PluginColors::NAM_PANEL.WithOpacity(0.9f), R, 6.f);
    g.DrawRoundRect(PluginColors::NAM_SURFACE, R, 6.f, nullptr, 1.f);
    const IRECT inner = R.GetPadded(-6.f);
    const float textPx = std::clamp(R.H() * 0.2f, 9.f, 12.f);
    const IColor ink = PluginColors::NAM_THEMEFONTCOLOR;
    const IText left(textPx, ink, "Roboto-Regular", EAlign::Near, EVAlign::Middle);
    const IText leftDim(textPx, ink.WithOpacity(0.55f), "Roboto-Regular", EAlign::Near, EVAlign::Middle);
    const IText right(textPx, ink.WithOpacity(0.85f), "Roboto-Regular", EAlign::Far, EVAlign::Middle);

    if (v.module <= 0)
    {
      g.DrawText(leftDim, "CIRCUIT DRIVE: put the lab on the MODULAR chassis, and its module drives the capture",
                 compact ? inner : inner.GetFromTop(textPx + 6.f));
      return;
    }
    const auto& def = tube::module::GetModule(v.module);
    char title[96], values[128];
    std::snprintf(title, sizeof title, "CIRCUIT DRIVE  \xC2\xB7  %s", def.name);
    if (!v.solved)
    {
      std::snprintf(values, sizeof values, "measuring the circuit...");
      _Header(g, inner, compact, textPx, left, right, title, values);
      return;
    }
    int n = std::snprintf(values, sizeof values, "drive %+.1f dB    tilt %+.1f / %+.1f dB", v.driveDB, v.lowDB, v.highDB);
    if (std::fabs(v.feelDB) >= 0.05f && n > 0 && n < (int)sizeof values)
      std::snprintf(values + n, sizeof values - n, "    sag %+.1f dB", v.feelDB);
    if (compact)
    {
      char line[160];
      std::snprintf(line, sizeof line, "%s  \xC2\xB7  NAM from V%d", title, v.captureStage + 1);
      _Header(g, inner, true, textPx, left, right, line, values);
      return;
    }
    const IRECT head = inner.GetFromTop(textPx + 6.f);
    _Header(g, head, false, textPx, left, right, title, values);
    _Tubes(g, inner.GetReducedFromTop(head.H() + 4.f), v, textPx);
  }

private:
  using Key = std::array<int, 12 + circuitdrive::Staging::kMax>;

  Key _Key() const
  {
    Key k{};
    const bool shown = mShown && mShown();
    k[0] = shown;
    if (!shown || !mView)
      return k;
    const circuitdrive::View v = mView();
    auto q = [](float x) { return (int)std::lround(x * 10.f); };
    k[1] = v.module;
    k[2] = v.solved;
    k[3] = v.numStages;
    k[4] = v.captureStage;
    k[5] = v.clipStage;
    k[6] = q(v.driveDB);
    k[7] = q(v.lowDB);
    k[8] = q(v.highDB);
    k[9] = q(v.feelDB);
    k[10] = (int)mRECT.W();
    k[11] = (int)mRECT.H();
    for (int s = 0; s < circuitdrive::Staging::kMax; s++)
      k[12 + s] = (int)std::lround(v.onsetDBV[s]);
    return k;
  }

  static void _Header(IGraphics& g, const IRECT& r, bool compact, float textPx, const IText& left, const IText& right,
                      const char* title, const char* values)
  {
    const IRECT line = compact ? r : r.GetFromTop(textPx + 6.f);
    g.DrawText(left, title, line);
    g.DrawText(right, values, line);
  }

  // How hard a typical pick drives a grid that starts clipping at onsetDBV at the jack: 0 cold .. 1 hot. A
  // pick here is about -30 dBV at the jack (a low guitar level through Drive 12 dB, as the user's interface
  // gives), so a grid clipping at -30 dBV is half way, one at -60 dBV or below is flat out.
  static float _Heat(float onsetDBV) { return std::clamp((-30.f - onsetDBV) / 60.f + 0.5f, 0.f, 1.f); }

  static void _Tubes(IGraphics& g, const IRECT& area, const circuitdrive::View& v, float textPx)
  {
    const int n = std::clamp(v.numStages, 1, circuitdrive::Staging::kMax);
    const float labelH = textPx + 4.f;
    const IRECT row = area.GetReducedFromBottom(labelH).GetReducedFromTop(labelH); // (top band: NAM CAPTURE)
    const float cell = row.W() / n;
    const float tw = std::min(cell * 0.38f, row.H() * 0.55f), th = row.H() * 0.86f;
    const float cy = row.MH();
    const IColor ink = PluginColors::NAM_THEMEFONTCOLOR;
    // The signal path behind the tubes.
    g.DrawLine(ink.WithOpacity(0.2f), row.L + cell * 0.5f, cy, row.L + cell * (n - 0.5f), cy, nullptr, 1.5f);
    // The capture's part: an accent bracket from its grid on.
    const int cap = std::clamp(v.captureStage, 0, n - 1);
    const IRECT capRect(row.L + cell * cap + 2.f, area.T, row.R - 2.f, area.B);
    g.DrawRoundRect(PluginColors::NAM_THEMECOLOR, capRect, 6.f, nullptr, 1.5f);
    g.DrawText(IText(textPx, PluginColors::NAM_THEMECOLOR, "Roboto-Regular", EAlign::Far, EVAlign::Top), "NAM CAPTURE",
               capRect.GetPadded(-4.f));
    for (int k = 0; k < n; k++)
    {
      const float cx = row.L + cell * (k + 0.5f);
      const float heat = _Heat(v.onsetDBV[k]);
      const IColor glow = chassis::Glow(0.75 + 0.55 * heat);
      const IRECT tube(cx - tw * 0.5f, cy - th * 0.5f, cx + tw * 0.5f, cy + th * 0.5f);
      g.FillRoundRect(PluginColors::NAM_SURFACE, tube, tw * 0.45f);
      g.FillRoundRect(glow.WithOpacity(0.12f + 0.78f * heat), tube.GetPadded(-2.f), tw * 0.4f);
      g.DrawRoundRect(COLOR_WHITE.WithOpacity(0.35f), tube, tw * 0.45f, nullptr, 1.f);
      char label[24];
      std::snprintf(label, sizeof label, k == v.clipStage ? "V%d clips" : "V%d", k + 1);
      const IRECT lr(cx - cell * 0.5f, row.B, cx + cell * 0.5f, row.B + labelH);
      g.DrawText(IText(textPx, k == v.clipStage ? glow : ink.WithOpacity(0.7f), "Roboto-Regular", EAlign::Center,
                       EVAlign::Middle),
                 label, lr);
    }
  }

  std::function<bool()> mShown;
  std::function<circuitdrive::View()> mView;
  Key mDrawnKey{};
};
