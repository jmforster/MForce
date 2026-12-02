// What the mouse does on the shape window's canvas. Which gesture a press
// begins is decided once, at the press, from what is under the mouse: for
// the left button a point, then a bend's dot, then empty canvas; for the
// right a point, then a dot, then a segment's line. The wheel and the
// middle button look, also at a shape that cannot be edited.
#include <cstddef>
#include <vector>
#include <imgui.h>
#include "mforce/patch/shape_edit.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/shapes.h"
#include "mforce/ui_views/shape_window.h"

namespace mforce::ui {

namespace {

constexpr float kPick = 10.0f;               // a dot within this many pixels is under the mouse
constexpr float kLinePick = 8.0f;            // and a segment's line within this many
constexpr float kSweepPixels = 60.0f;        // a bend's curvature changes by 1 for this many pixels up

Vec2 mouse_now() {
  const ImVec2 m = ImGui::GetIO().MousePos;
  return Vec2{m.x, m.y};
}

// The shown curve's bend of `segment`, unbent when it has none.
Bend bend_of(const Session& s, int segment) {
  const ShaperShape shape = shaper_shape(s.open.patch, s.shape.node);
  const std::vector<Bend>& bends = s.shape.showB ? shape.bendsB : shape.bendsA;
  return segment >= 0 && std::size_t(segment) < bends.size() ? bends[std::size_t(segment)] : Bend{};
}

// Only a bend of the power family is swept; another's dot only resets.
bool sweepable(const Bend& b) { return b.bent && (b.ramp == BendRamp::Expo || b.ramp == BendRamp::InverseExpo); }

// The segment whose straight line is nearest `m` within 8 pixels; -1: none.
int segment_under(const ShapeWindow::Frame& f, const std::vector<Point>& pts, Vec2 m) {
  float best = kLinePick * kLinePick;
  int found = -1;
  for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
    const Vec2 a = f.pixel(pts[i]), b = f.pixel(pts[i + 1]);
    const float abx = b.x - a.x, aby = b.y - a.y, len2 = abx * abx + aby * aby;
    float t = len2 > 0.0f ? ((m.x - a.x) * abx + (m.y - a.y) * aby) / len2 : 0.0f;
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    const float dx = a.x + abx * t - m.x, dy = a.y + aby * t - m.y;
    if (dx * dx + dy * dy < best) best = dx * dx + dy * dy, found = int(i);
  }
  return found;
}

}  // namespace

// A press decides the gesture; a held one follows the mouse until its
// button goes up; the wheel zooms (Shift: y) and a middle drag pans while
// the mouse is on the canvas.
void ShapeWindow::gestures(Session& s, const Frame& f, const std::vector<Point>& pts, int hot, bool hovered) {
  if (press_ != Press::None) follow(s, f);
  else if (hovered && !shape_read_only(s)) {
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) left_press(s, f, pts, hot);
    else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) right_press(s, f, pts, hot);
  }
  if (!hovered) return;
  const ImGuiIO& io = ImGui::GetIO();
  if (io.MouseWheel != 0.0f) zoom_shape(s, io.MouseWheel, io.KeyShift, f.at(mouse_now()));
  if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) pan_shape(s, Vec2{io.MouseDelta.x, io.MouseDelta.y}, f.size);
}

// A point: held where it is, nothing written. A dot: its sweep begins.
// Empty canvas: a point put at the mouse and held, its drag to follow.
void ShapeWindow::left_press(Session& s, const Frame& f, const std::vector<Point>& pts, int hot) {
  pressedAt_ = mouse_now();
  moved_ = false;
  button_ = ImGuiMouseButton_Left;
  if (hot >= 0) {
    hold_point(s, hot);
    const Vec2 p = f.pixel(pts[std::size_t(hot)]);
    grab_ = Vec2{p.x - pressedAt_.x, p.y - pressedAt_.y};
    press_ = Press::Point;
    return;
  }
  const int dot = s.shape.which == "shaper" ? dot_under(pressedAt_) : -1;
  if (dot >= 0) {
    sweep_from(s, dot, ImGuiMouseButton_Left);
    return;
  }
  insert_point(s, f.at(pressedAt_));
  grab_ = Vec2{};
  press_ = s.shape.held >= 0 ? Press::Point : Press::None;
}

// A point: deleted (never below the fewest). A Shaper's dot: reset. A
// Shaper's segment line: bent if it was not, and its sweep begins.
void ShapeWindow::right_press(Session& s, const Frame& f, const std::vector<Point>& pts, int hot) {
  if (hot >= 0) {
    delete_point(s, hot);
    return;
  }
  if (s.shape.which != "shaper") return;
  const Vec2 m = mouse_now();
  const int dot = dot_under(m);
  if (dot >= 0) {
    reset_bend(s, dot);
    return;
  }
  const int segment = segment_under(f, pts, m);
  if (segment < 0) return;
  pressedAt_ = m;
  moved_ = false;
  if (!bend_of(s, segment).bent) bend_segment(s, segment, 0.0f);
  sweep_from(s, segment, ImGuiMouseButton_Right);
}

void ShapeWindow::sweep_from(Session& s, int segment, int button) {
  hold_bend(s, segment);
  sweepFrom_ = segment_curvature(s, segment);
  swept_ = sweepFrom_;
  button_ = button;
  press_ = Press::Bend;
}

// While its button is down: a held point follows the mouse (kept the same
// distance from it as at the press; with Shift the later points slide with
// it), a swept bend's curvature follows the mouse up and down. The button
// up: let go, and the gesture ends, one step of the history.
void ShapeWindow::follow(Session& s, const Frame& f) {
  const Vec2 m = mouse_now();
  if (!ImGui::IsMouseDown(button_)) {
    press_ = Press::None;
    let_go_shape(s);
    end_gesture(s);
    return;
  }
  moved_ = moved_ || !(m == pressedAt_);
  if (!moved_) return;
  if (press_ == Press::Point && s.shape.held >= 0) {
    move_point(s, s.shape.held, f.at(Vec2{m.x + grab_.x, m.y + grab_.y}), ImGui::GetIO().KeyShift);
  } else if (press_ == Press::Bend && s.shape.heldBend >= 0 && sweepable(bend_of(s, s.shape.heldBend))) {
    const float c = sweepFrom_ - ImGui::GetMouseDragDelta(button_).y / kSweepPixels;
    if (c != swept_) bend_segment(s, s.shape.heldBend, c);
    swept_ = c;
  }
}

// The dot nearest `m` within 10 pixels, as drawn this frame; -1: none.
int ShapeWindow::dot_under(Vec2 m) const {
  float best = kPick * kPick;
  int found = -1;
  for (const auto& [segment, at] : dots_) {   // each pair taken apart by name (C#: deconstruction)
    const float d2 = (at.x - m.x) * (at.x - m.x) + (at.y - m.y) * (at.y - m.y);
    if (d2 < best) best = d2, found = segment;
  }
  return found;
}

}  // namespace mforce::ui
