// The shape window's canvas: the grid and its labels, the curve the engine
// makes (with a Segment's ghosts, a Shaper's other curve and its blend), the
// grey skeleton being edited, a Shaper's bent segments with their dots, the
// points, and the readout of the point under the mouse. Every curve is asked
// of the engine through ui_control/shapes.h.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>
#include <imgui.h>
#include "mforce/patch/shape_edit.h"
#include "mforce/ui_control/shapes.h"
#include "mforce/ui_views/shape_window.h"

namespace mforce::ui {

namespace {

constexpr ImVec2 kLeastCanvas(120.0f, 100.0f);
constexpr ImU32 kBackground = IM_COL32(24, 24, 28, 255), kBorder = IM_COL32(70, 70, 78, 255);
constexpr ImU32 kGrid = IM_COL32(50, 50, 58, 255), kLabel = IM_COL32(120, 120, 130, 255);
constexpr ImU32 kEngine = IM_COL32(120, 200, 220, 255), kSkeleton = IM_COL32(110, 110, 120, 160);
constexpr ImU32 kGhost = IM_COL32(235, 160, 90, 96), kOther = IM_COL32(140, 140, 150, 90);
constexpr ImU32 kBlend = IM_COL32(120, 200, 220, 130), kBent = IM_COL32(110, 220, 120, 235);
constexpr ImU32 kDot = IM_COL32(255, 150, 60, 255), kPoint = IM_COL32(210, 210, 220, 255);
constexpr ImU32 kLit = IM_COL32(255, 210, 90, 255), kWords = IM_COL32(230, 150, 80, 255);
constexpr float kEngineWidth = 1.6f, kBentWidth = 1.8f;
constexpr float kPointRadius = 4.0f, kLitRadius = 6.0f, kDotRadius = 5.0f, kLitDotRadius = 6.0f;
constexpr float kPick = 10.0f;                 // a point within this many pixels is under the mouse
constexpr int kBentSteps = 24;                 // a bent segment is drawn in this many steps

ImVec2 im(Vec2 v) { return ImVec2(v.x, v.y); }

const Node* node_of(const Session& s) {
  for (const auto& n : s.open.patch.graph.nodes)
    if (n.id == s.shape.node) return &n;
  return nullptr;
}

// The shown curve's bends, one per segment (none bent when the list is short).
std::vector<Bend> shown_bends(const Session& s, std::size_t points) {
  const ShaperShape shape = shaper_shape(s.open.patch, s.shape.node);
  std::vector<Bend> bends = s.shape.showB ? shape.bendsB : shape.bendsA;
  bends.resize(points < 2 ? 0 : points - 1);
  return bends;
}

// `ys` at `xs` as one line, broken where `drawn` is false.
void polyline(const ShapeWindow::Frame& f, const std::vector<float>& xs, const std::vector<float>& ys,
              const std::vector<bool>& drawn, ImU32 colour, float width) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  bool run = false;
  ImVec2 prev;
  for (std::size_t i = 0; i < xs.size() && i < ys.size(); ++i) {
    if (!drawn.empty() && !drawn[i]) {
      run = false;
      continue;
    }
    const ImVec2 p = im(f.pixel(Point{xs[i], ys[i]}));
    if (run) dl->AddLine(prev, p, colour, width);
    prev = p;
    run = true;
  }
}

// One x for every `step` pixels across the canvas, at least 64.
std::vector<float> canvas_xs(const ShapeWindow::Frame& f, float step) {
  const int n = std::max(64, int(f.size.x / step));
  std::vector<float> xs(std::size_t(n), 0.0f);
  for (int i = 0; i < n; ++i) xs[std::size_t(i)] = f.at(Vec2{f.lo.x + f.size.x * float(i) / float(n - 1), 0.0f}).x;
  return xs;
}

}  // namespace

// A log axis maps x by its logarithm, at least 1e-6.
Vec2 ShapeWindow::Frame::pixel(Point p) const {
  const float lx = logX ? std::log(std::max(p.x, 1e-6f)) : p.x;
  const float l0 = logX ? std::log(x0) : x0, l1 = logX ? std::log(x1) : x1;
  return Vec2{lo.x + (lx - l0) / (l1 - l0) * size.x, lo.y + (1.0f - (p.y - y0) / (y1 - y0)) * size.y};
}

Point ShapeWindow::Frame::at(Vec2 px) const {
  const float l0 = logX ? std::log(x0) : x0, l1 = logX ? std::log(x1) : x1;
  const float lx = l0 + (px.x - lo.x) / size.x * (l1 - l0);
  return Point{logX ? std::exp(lx) : lx, y0 + (1.0f - (px.y - lo.y) / size.y) * (y1 - y0)};
}

// The rest of the window, at least 120 by 100: one button nobody sees takes
// the three buttons; on it, everything drawn, then what the mouse does.
void ShapeWindow::canvas(Session& s) {
  const ImVec2 cp = ImGui::GetCursorScreenPos();
  ImVec2 cs = ImGui::GetContentRegionAvail();
  cs.x = std::max(cs.x, kLeastCanvas.x);
  cs.y = std::max(cs.y, kLeastCanvas.y);
  ImGui::InvisibleButton("##shapeCanvas", cs,
                         ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
                             ImGuiButtonFlags_MouseButtonMiddle);
  const bool hovered = ImGui::IsItemHovered();   // asked now, of the canvas, and kept for the frame
  const Frame f{Vec2{cp.x, cp.y}, Vec2{cs.x, cs.y}, s.shape.x0, s.shape.x1, s.shape.y0, s.shape.y1, s.shape.logX};
  places_.note("shape:canvas", Area{f.lo, Vec2{cp.x + cs.x, cp.y + cs.y}});
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(cp, ImVec2(cp.x + cs.x, cp.y + cs.y), kBackground);
  dl->AddRect(cp, ImVec2(cp.x + cs.x, cp.y + cs.y), kBorder);
  dl->PushClipRect(cp, ImVec2(cp.x + cs.x, cp.y + cs.y), true);
  grid(f);
  const std::vector<Point> pts = shape_points(s);
  if (s.shape.which == "values") segment_drawn(s, f);
  else engine_curve(s, f, pts);
  skeleton(s, f, pts);
  if (s.shape.which == "shaper") {
    morph_curves(s, f);
    bends(s, f, pts);
  }
  const int hot = points_drawn(s, f, pts, hovered);
  if (!why_.empty()) dl->AddText(ImVec2(cp.x + 6.0f, cp.y + 4.0f), kWords, why_.c_str());
  dl->PopClipRect();
  readout(f, pts, hovered ? hot : -1);
  gestures(s, f, pts, hot, hovered);
}

// y at the five quarters, labelled at the left, but for a label that would
// touch the x labels' line; x at the decades from 0.001 to 100000 inside the
// view on a log axis, else at the five quarters, labelled at the bottom.
void ShapeWindow::grid(const Frame& f) const {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  char label[32];
  const float left = f.lo.x, right = f.lo.x + f.size.x, top = f.lo.y, bottom = f.lo.y + f.size.y;
  const float xLabels = bottom - 16.0f, line = ImGui::GetTextLineHeight();
  for (int q = 0; q <= 4; ++q) {
    const float y = f.y0 + (f.y1 - f.y0) * float(q) / 4.0f;
    const float py = f.pixel(Point{f.x0, y}).y;
    dl->AddLine(ImVec2(left, py), ImVec2(right, py), kGrid);
    if (py - 14.0f + line > xLabels) continue;
    std::snprintf(label, sizeof(label), "%.4g", y);
    dl->AddText(ImVec2(left + 4.0f, py - 14.0f), kLabel, label);
  }
  std::vector<float> xs;
  if (f.logX) {
    for (float d = 1e-3f; d <= 1e5f; d *= 10.0f)
      if (d >= f.x0 && d <= f.x1) xs.push_back(d);
  } else {
    for (int q = 0; q <= 4; ++q) xs.push_back(f.x0 + (f.x1 - f.x0) * float(q) / 4.0f);
  }
  for (float x : xs) {
    const float px = f.pixel(Point{x, f.y0}).x;
    dl->AddLine(ImVec2(px, top), ImVec2(px, bottom), kGrid);
    std::snprintf(label, sizeof(label), "%.4g", x);
    dl->AddText(ImVec2(px + 3.0f, xLabels), kLabel, label);
  }
}

const SegmentTraces& ShapeWindow::traces(const Session& s, int points) {
  KeptTraces& k = kept_;
  if (k.node != s.shape.node || k.changes != s.changes || k.points != points || k.variance != s.shape.showVariance)
    k = KeptTraces{s.shape.node, s.changes, points, s.shape.showVariance, segment_traces(s, points)};
  return k.traces;
}

// A Segment: the ghosts behind, then its pass, one sample every 2 pixels,
// each over its own length from 0.
void ShapeWindow::segment_drawn(const Session& s, const Frame& f) {
  const SegmentTraces& t = traces(s, std::max(kLeastSamples, int(f.size.x / 2.0f)));
  note_words(t.why);
  for (std::size_t k = t.passes.size(); k-- > 0;) {   // last to first: the pass itself drawn over its ghosts
    const std::vector<float>& ys = t.passes[k];
    const float length = k < t.lengths.size() ? t.lengths[k] : t.length;
    std::vector<float> xs(ys.size(), 0.0f);
    for (std::size_t i = 0; i < ys.size(); ++i) xs[i] = ys.size() > 1 ? length * float(i) / float(ys.size() - 1) : 0.0f;
    polyline(f, xs, ys, {}, k == 0 ? kEngine : kGhost, k == 0 ? kEngineWidth : 1.0f);
  }
}

// A Curve or a Shaper: the engine's y, one sample every 3 pixels; a log
// interp skips x at or below 0; a Shaper's line breaks over its bent
// segments, which are drawn green.
void ShapeWindow::engine_curve(const Session& s, const Frame& f, const std::vector<Point>& pts) {
  const std::vector<float> xs = canvas_xs(f, 3.0f);
  std::vector<bool> drawn(xs.size(), true);
  const Node* n = node_of(s);
  const bool logInterp = n && n->settings.count("interp") && n->settings.at("interp") != 0.0f;
  const std::vector<Bend> bends = s.shape.which == "shaper" ? shown_bends(s, pts.size()) : std::vector<Bend>{};
  for (std::size_t i = 0; i < xs.size(); ++i) {
    if (s.shape.which == "knots" && logInterp && xs[i] <= 0.0f) drawn[i] = false;
    for (std::size_t k = 0; k < bends.size(); ++k)
      if (bends[k].bent && xs[i] >= pts[k].x && xs[i] <= pts[k + 1].x) drawn[i] = false;
  }
  const ShapeTrace t = shape_curve(s, xs);
  note_words(t.why);
  polyline(f, xs, t.ys, drawn, kEngine, kEngineWidth);
}

// The straight grey lines between the points (a Segment's from (0, 0)); a
// Shaper's bent segment has its green curve instead.
void ShapeWindow::skeleton(const Session& s, const Frame& f, const std::vector<Point>& pts) const {
  if (pts.empty()) return;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  if (s.shape.which == "values") dl->AddLine(im(f.pixel(Point{0.0f, 0.0f})), im(f.pixel(pts[0])), kSkeleton);
  const std::vector<Bend> bends = s.shape.which == "shaper" ? shown_bends(s, pts.size()) : std::vector<Bend>{};
  for (std::size_t i = 0; i + 1 < pts.size(); ++i)
    if (i >= bends.size() || !bends[i].bent) dl->AddLine(im(f.pixel(pts[i])), im(f.pixel(pts[i + 1])), kSkeleton);
}

// A morphing Shaper: the other curve faint behind, and the blend the morph
// pin makes, or why it is not drawn.
void ShapeWindow::morph_curves(const Session& s, const Frame& f) {
  const std::vector<float> xs = canvas_xs(f, 3.0f);
  polyline(f, xs, other_curve(s, xs).ys, {}, kOther, 1.0f);
  const ShapeTrace blend = blend_curve(s, xs);
  note_words(blend.why);
  polyline(f, xs, blend.ys, {}, kBlend, 1.0f);
}

// Each bent segment of the curve shown, green, in 24 steps, its dot at its
// middle; and every segment's straight middle noted, where a right click
// bends it.
void ShapeWindow::bends(const Session& s, const Frame& f, const std::vector<Point>& pts) {
  const std::vector<Bend> bent = shown_bends(s, pts.size());
  std::vector<float> xs;
  std::vector<int> segments;
  for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
    const Vec2 a = f.pixel(pts[i]), b = f.pixel(pts[i + 1]);
    const Vec2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
    places_.note("shape:segment:" + std::to_string(i), Area{mid, mid});
    if (!bent[i].bent) continue;
    segments.push_back(int(i));
    for (int k = 0; k <= kBentSteps; ++k)
      xs.push_back(pts[i].x + (pts[i + 1].x - pts[i].x) * float(k) / float(kBentSteps));
  }
  if (segments.empty()) return;
  const std::vector<float> ys = shape_curve(s, xs).ys;
  if (ys.size() != xs.size()) return;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const std::size_t each = std::size_t(kBentSteps) + 1;
  for (std::size_t j = 0; j < segments.size(); ++j) {
    const std::vector<float> sx(xs.begin() + std::ptrdiff_t(j * each), xs.begin() + std::ptrdiff_t((j + 1) * each));
    const std::vector<float> sy(ys.begin() + std::ptrdiff_t(j * each), ys.begin() + std::ptrdiff_t((j + 1) * each));
    polyline(f, sx, sy, {}, kBent, kBentWidth);
    const Vec2 dot = f.pixel(Point{sx[each / 2], sy[each / 2]});
    const bool lit = segments[j] == s.shape.heldBend;
    dl->AddCircleFilled(im(dot), lit ? kLitDotRadius : kDotRadius, kDot);
    dots_.emplace_back(segments[j], dot);
    places_.note("shape:dot:" + std::to_string(segments[j]),
                 Area{Vec2{dot.x - kDotRadius, dot.y - kDotRadius}, Vec2{dot.x + kDotRadius, dot.y + kDotRadius}});
  }
}

// The points, the one nearest the mouse within 10 pixels (while the mouse is
// on the canvas) and the one held lit and larger; that nearest one's index.
int ShapeWindow::points_drawn(const Session& s, const Frame& f, const std::vector<Point>& pts, bool hovered) {
  const ImVec2 m = ImGui::GetIO().MousePos;
  int hot = -1;
  float best = kPick * kPick;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    const Vec2 p = f.pixel(pts[i]);
    const float d2 = (p.x - m.x) * (p.x - m.x) + (p.y - m.y) * (p.y - m.y);
    if (d2 < best) best = d2, hot = int(i);
  }
  ImDrawList* dl = ImGui::GetWindowDrawList();
  for (std::size_t i = 0; i < pts.size(); ++i) {
    const Vec2 p = f.pixel(pts[i]);
    const bool lit = (int(i) == hot && hovered) || int(i) == s.shape.held;
    dl->AddCircleFilled(im(p), lit ? kLitRadius : kPointRadius, lit ? kLit : kPoint);
    places_.note("shape:point:" + std::to_string(i),
                 Area{Vec2{p.x - kPointRadius, p.y - kPointRadius}, Vec2{p.x + kPointRadius, p.y + kPointRadius}});
  }
  return hot;
}

// "(x, y)" of the point under the mouse, at the canvas's top right.
void ShapeWindow::readout(const Frame& f, const std::vector<Point>& pts, int hot) const {
  if (hot < 0) return;
  char words[64];
  std::snprintf(words, sizeof(words), "(%.6g, %.6g)", pts[std::size_t(hot)].x, pts[std::size_t(hot)].y);
  const float w = ImGui::CalcTextSize(words).x;
  ImGui::GetWindowDrawList()->AddText(ImVec2(f.lo.x + f.size.x - w - 8.0f, f.lo.y + 4.0f), kLit, words);
}

}  // namespace mforce::ui
