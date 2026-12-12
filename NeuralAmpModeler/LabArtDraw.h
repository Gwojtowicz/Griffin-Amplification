#pragma once

// Drawing the Blender renders (LabArt.h, Blender/make_lab_textures.py): textures by file stem, and the amp head
// pictures that the SPEAKER LAB, the AMP popup and the grid's AMP block share.
//
// 1.90.0: the AMP popup is the head's front. Its rendered shell, cage and tubes run across the top, the gold control
// panel under them grows to whatever height the amp's controls need (lab_plate_gold_front: the panel rendered
// without its knobs), and the plinth closes it off at the bottom. The grid's AMP block is the head standing on the
// cab.

#include <algorithm>
#include <string>

#include "IControls.h"
#include "Colors.h"
#include "LabArt.h"
#include "nanovg.h"

namespace labart
{
using namespace iplug;
using namespace iplug::igraphics;

// A texture by file stem ("cab_4x12_front"): lab_<stem><ext>, or its @2x when it would be drawn drawnW wide (in
// layout pixels) at more than the 1x has pixels for. iPlug2 caches both after the first load, so this is a lookup.
// False if it isn't there.
inline bool Texture(IGraphics& g, const std::string& stem, const char* ext, float drawnW, IBitmap& out)
{
  const std::string file = "lab_" + stem + ext;
  out = g.LoadBitmap(file.c_str(), 1, false, 1);
  if (!out.GetAPIBitmap() || out.W() <= 0)
    return false;
  if (drawnW * g.GetDrawScale() * g.GetScreenScale() > 1.25f * out.W())
  {
    IBitmap hi = g.LoadBitmap(file.c_str(), 1, false, 2);
    if (hi.GetAPIBitmap() && hi.W() > 0)
      out = hi;
  }
  return true;
}

// Fills the screen polygon xs/ys (n points) with the bitmap mapped so that bitmap UV (0,0), (1,0), (0,1) land on the
// screen points o, ux, vy (an affine map; with a sub-rect of the bitmap, UV are of the whole bitmap).
inline void FillAffine(IGraphics& g, const IBitmap& bmp, const float* xs, const float* ys, int n, float o[2], float ux[2],
                       float vy[2], float alpha)
{
  auto* vg = static_cast<NVGcontext*>(g.GetDrawContext());
  NVGpaint paint{};
  paint.xform[0] = ux[0] - o[0];
  paint.xform[1] = ux[1] - o[1];
  paint.xform[2] = vy[0] - o[0];
  paint.xform[3] = vy[1] - o[1];
  paint.xform[4] = o[0];
  paint.xform[5] = o[1];
  paint.extent[0] = paint.extent[1] = 1.f;
  paint.innerColor = paint.outerColor = nvgRGBAf(1.f, 1.f, 1.f, alpha);
  paint.image = bmp.GetAPIBitmap()->GetBitmap();
  nvgBeginPath(vg);
  nvgMoveTo(vg, xs[0], ys[0]);
  for (int i = 1; i < n; i++)
    nvgLineTo(vg, xs[i], ys[i]);
  nvgClosePath(vg);
  nvgFillPaint(vg, paint);
  nvgFill(vg);
}

// The part u0..u1 x v0..v1 of a bitmap (fractions of it) stretched over the screen rect r.
inline void TexPart(IGraphics& g, const IBitmap& bmp, float u0, float v0, float u1, float v1, const IRECT& r,
                    float alpha = 1.f)
{
  if (r.W() <= 0.f || r.H() <= 0.f || u1 <= u0 || v1 <= v0)
    return;
  const float sx = r.W() / (u1 - u0), sy = r.H() / (v1 - v0);
  float o[2] = {r.L - u0 * sx, r.T - v0 * sy}, ux[2] = {o[0] + sx, o[1]}, vy[2] = {o[0], o[1] + sy};
  const float xs[4] = {r.L, r.R, r.R, r.L}, ys[4] = {r.T, r.T, r.B, r.B};
  FillAffine(g, bmp, xs, ys, 4, o, ux, vy, alpha);
}

// A whole bitmap drawn into a screen rect.
inline void TexRect(IGraphics& g, const IBitmap& bmp, const IRECT& r, float alpha = 1.f)
{
  TexPart(g, bmp, 0.f, 0.f, 1.f, 1.f, r, alpha);
}

// THE AMP FACEPLATE ===============================================================================================
// Where its parts go in a rect: the head picture across the rect's full width, the plinth at the bottom at its
// natural height, the header band (brand and model name) and the cage with the tubes at the top at their natural
// height unless that would leave the gold panel less than its minimum (then the cage is cropped from its top, the
// tubes and the header kept, and the header only goes when the cage has), and the panel in between.
struct Faceplate
{
  IRECT bounds; // The whole head front
  IRECT header; // The header band: the brand and the model's name
  IRECT cage; // The cage and the tubes
  IRECT gold; // The gold control panel: where the controls go
  IRECT plinth;
  float cageV0 = 0.f; // Where the cage's picture starts (fraction of the front picture)
};

// The head picture's natural height at a width.
inline float HeadHeight(float width) { return width * static_cast<float>(kHeadH / kHeadW); }

// How much taller the head makes a panel of controls width wide: its upper part and plinth at natural size.
inline float FaceplateExtraHeight(float width) { return (kHeadDeckV + 1.f - kHeadPanelBottomV) * HeadHeight(width); }

inline Faceplate LayoutFaceplate(const IRECT& r, float goldMinH)
{
  Faceplate f;
  f.bounds = r;
  const float hn = HeadHeight(r.W());
  const float plinthH = std::min((1.f - kHeadPanelBottomV) * hn, r.H());
  const float upperH = std::clamp(r.H() - plinthH - goldMinH, 0.f, kHeadDeckV * hn);
  const float cageNat = (kHeadDeckV - kHeadHeaderV) * hn;
  const float headerH = upperH > 0.4f * cageNat ? kHeadHeaderV * hn : 0.f; // the cage is mostly there
  const float cageH = std::max(0.f, upperH - headerH);
  f.header = r.GetFromTop(headerH);
  f.cage = IRECT(r.L, f.header.B, r.R, f.header.B + cageH);
  f.plinth = r.GetFromBottom(plinthH);
  f.gold = IRECT(r.L + kHeadPanelU0 * r.W(), f.cage.B, r.L + kHeadPanelU1 * r.W(), f.plinth.T);
  f.cageV0 = kHeadDeckV - cageH / std::max(hn, 1.f);
  return f;
}

// Draws head (an index into kHeads) as the faceplate f. Without the pictures, a plain panel.
inline void DrawFaceplate(IGraphics& g, const Faceplate& f, int head)
{
  const IRECT& r = f.bounds;
  IBitmap front, plate;
  const int h = std::clamp(head, 0, static_cast<int>(sizeof(kHeads) / sizeof(kHeads[0])) - 1);
  if (!Texture(g, std::string(kHeads[h]) + "_front", ".jpg", r.W(), front))
  {
    g.FillRoundRect(PluginColors::NAM_PANEL, r, 8.f);
    g.DrawRoundRect(PluginColors::NAM_THEMECOLOR.WithOpacity(0.35f), r, 8.f, nullptr, 1.f);
    return;
  }
  TexPart(g, front, 0.f, 0.f, 1.f, kHeadHeaderV, f.header);
  TexPart(g, front, 0.f, f.cageV0, 1.f, kHeadDeckV, f.cage);
  // The shell's sides beside the panel: a strip of them from the picture's panel rows, stretched to the panel's
  // height (a little in from the panel's top and bottom, clear of the sill's and plinth's edges).
  const float v0 = kHeadDeckV + 0.02f, v1 = kHeadPanelBottomV - 0.02f;
  TexPart(g, front, 0.f, v0, kHeadPanelU0, v1, IRECT(r.L, f.gold.T, f.gold.L, f.gold.B));
  TexPart(g, front, kHeadPanelU1, v0, 1.f, v1, IRECT(f.gold.R, f.gold.T, r.R, f.gold.B));
  if (Texture(g, "plate_gold_front", ".jpg", f.gold.W(), plate))
    TexRect(g, plate, f.gold);
  else
    g.FillRect(IColor(255, 150, 120, 68), f.gold);
  // The sill's shadow falling on the panel's top edge.
  g.PathRect(f.gold.GetFromTop(std::min(6.f, f.gold.H())));
  g.PathFill(IPattern::CreateLinearGradient(f.gold.GetFromTop(6.f), EDirection::Vertical,
                                            {{COLOR_BLACK.WithOpacity(0.35f), 0.f}, {COLOR_BLACK.WithOpacity(0.f), 1.f}}));
  TexPart(g, front, 0.f, kHeadPanelBottomV, 1.f, 1.f, f.plinth);
}

// The panel's silkscreen colour, for text printed on the gold.
inline IColor PanelInk(float a = 1.f) { return IColor(static_cast<int>(255 * a), 38, 28, 18); }

// THE RIG (the grid's AMP block) =====================================================================================
// The head standing on a cab: the cab's front (cabStem, e.g. "cab_4x12", cabW x cabH metres) with the head on top,
// scaled down to the cab's width when it's wider (as the SPEAKER LAB shows it). Fitted in r, bottom-centred; the head
// is drawn at alpha, the cab at cabAlpha (1.90.2: faint when no cab is in the chain, so the block keeps its size).
// Returns the cab's rect (empty when the pictures aren't there).
inline IRECT DrawRig(IGraphics& g, const IRECT& r, int head, const std::string& cabStem, float cabW, float cabH,
                     float alpha, float cabAlpha)
{
  const float k = std::min(1.f, cabW / static_cast<float>(kHeadW));
  const float headW = static_cast<float>(kHeadW) * k, headH = static_cast<float>(kHeadH) * k;
  const float totalW = std::max(cabW, headW), totalH = cabH + headH;
  if (totalW <= 0.f || totalH <= 0.f)
    return IRECT();
  const float s = std::min(r.W() / totalW, r.H() / totalH);
  const IRECT cab(r.MW() - 0.5f * cabW * s, r.B - cabH * s, r.MW() + 0.5f * cabW * s, r.B);
  const IRECT top(r.MW() - 0.5f * headW * s, cab.T - headH * s, r.MW() + 0.5f * headW * s, cab.T);
  IBitmap cabFront, headFront;
  const int h = std::clamp(head, 0, static_cast<int>(sizeof(kHeads) / sizeof(kHeads[0])) - 1);
  if (!Texture(g, cabStem + "_front", ".jpg", cab.W(), cabFront)
      || !Texture(g, std::string(kHeads[h]) + "_front", ".jpg", top.W(), headFront))
    return IRECT();
  TexRect(g, cabFront, cab, cabAlpha);
  TexRect(g, headFront, top, alpha);
  return cab;
}
} // namespace labart
