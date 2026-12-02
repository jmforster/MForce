// The shape editor's window: which node, how it is looked at, its confirm
// boxes, and what keeps it naming a node that exists.
#include "mforce/ui_control/shapes.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "mforce/ui_control/session.h"
#include "shape_support.h"
#include "stepping.h"

namespace mforce::ui {

using namespace shape_support;   // the shared helpers by their short names (C#: a `using` directive)

namespace {

// The wheel's factor a notch.
constexpr float kZoomPerNotch = 1.18f;

// The shape's points' count as the record holds them: a Shaper's curve A.
std::size_t point_count(const Session& s) {
  const Node* n = shape_node(s);
  if (!n) return 0;
  ShapeView a = s.shape;
  a.showB = false;
  return shown_points(s.open.patch, a).size();
}

}  // namespace

void open_shape(Session& s, std::string_view node) {
  for (const auto& n : s.open.patch.graph.nodes) {
    if (n.id != node) continue;
    const std::string kind = kind_of(n.type);
    if (kind.empty()) return;
    ShapeView v;
    v.node = n.id;
    v.which = kind;
    v.logX = kind == "knots" && n.settings.count("interp") && n.settings.at("interp") != 0.0f;
    v.showVariance = s.shape.showVariance;     // the generator's fields stay the window's
    v.pulse = s.shape.pulse;
    s.shape = v;
    fit_shape(s);
    return;
  }
}

void close_shape(Session& s) {
  const ShapeView keep = s.shape;
  s.shape = ShapeView{};
  s.shape.showVariance = keep.showVariance;
  s.shape.pulse = keep.pulse;
}

std::string shape_title(const Session& s) { return "Shape \xE2\x80\x94 " + s.shape.node; }   // "Shape — <node>"

std::vector<Point> shape_points(const Session& s) {
  return shape_node(s) ? shown_points(s.open.patch, s.shape) : std::vector<Point>{};
}

bool shape_read_only(const Session& s) { return s.shape.which != "knots" && point_count(s) > kMostEditablePoints; }

std::string read_only_words(const Session& s) {
  return std::to_string(point_count(s)) + " points \xE2\x80\x94 too dense to edit; regenerate instead (read-only)";
}

void stepping::keep_shape_view(Session& s) {
  const Node* n = shape_node(s);
  if (!n || kind_of(n->type) != s.shape.which) {
    if (!s.shape.node.empty()) close_shape(s);
    return;
  }
  if (s.shape.showB && shaper_shape(s.open.patch, n->id).b.empty()) s.shape.showB = false;
  const int points = int(shape_points(s).size());
  if (s.shape.held >= points) s.shape.held = -1;
  if (s.shape.heldBend >= points - 1) s.shape.heldBend = -1;
}

void zoom_shape(Session& s, float notches, bool vertical, Point about) {
  ShapeView& v = s.shape;
  const float f = std::pow(kZoomPerNotch, -notches);
  if (vertical) {
    v.y0 = about.y + (v.y0 - about.y) * f;
    v.y1 = about.y + (v.y1 - about.y) * f;
  } else if (v.logX) {
    const float c = std::log(std::max(about.x, 1e-6f));
    v.x0 = std::exp(c + (std::log(v.x0) - c) * f);
    v.x1 = std::exp(c + (std::log(v.x1) - c) * f);
  } else {
    v.x0 = about.x + (v.x0 - about.x) * f;
    v.x1 = about.x + (v.x1 - about.x) * f;
  }
}

void pan_shape(Session& s, Vec2 pixels, Vec2 canvas) {
  ShapeView& v = s.shape;
  if (canvas.x <= 0.0f || canvas.y <= 0.0f) return;
  if (v.logX) {
    const float shift = -pixels.x / canvas.x * (std::log(v.x1) - std::log(v.x0));
    v.x0 = std::exp(std::log(v.x0) + shift);
    v.x1 = std::exp(std::log(v.x1) + shift);
  } else {
    const float shift = -pixels.x / canvas.x * (v.x1 - v.x0);
    v.x0 += shift;
    v.x1 += shift;
  }
  const float yShift = pixels.y / canvas.y * (v.y1 - v.y0);
  v.y0 += yShift;
  v.y1 += yShift;
}

// Fit: the points' bounds, a Segment's x from 0
// and y at least -1..1, a Shaper's y at least -1..1, a span of nothing
// widened, margins of 8% and 10%; a log x at least 0.8 of the first x and
// never at or below 0.
void fit_shape(Session& s) {
  ShapeView& v = s.shape;
  const std::vector<Point> pts = shape_points(s);
  if (!pts.empty()) {
    float x0 = pts.front().x, x1 = x0, y0 = pts.front().y, y1 = y0;
    for (const auto& p : pts) {
      x0 = std::min(x0, p.x), x1 = std::max(x1, p.x);
      y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
    }
    if (v.which == "values") x0 = 0.0f;
    if (v.which != "knots") y0 = std::min(y0, -1.0f), y1 = std::max(y1, 1.0f);
    if (x1 - x0 < 1e-6f) x0 -= 1.0f, x1 += 1.0f;
    if (y1 - y0 < 1e-6f) y0 -= 0.5f, y1 += 0.5f;
    const float xm = (x1 - x0) * 0.08f, ym = (y1 - y0) * 0.10f;
    v.x0 = x0 - xm, v.x1 = x1 + xm, v.y0 = y0 - ym, v.y1 = y1 + ym;
    if (v.logX) v.x0 = std::max(v.x0, x0 * 0.8f);
  }
  if (v.logX && v.x0 <= 0.0f) v.x0 = 1e-3f;
}

void set_shape_log_x(Session& s, bool on) {
  s.shape.logX = on;
  if (on && s.shape.x0 <= 0.0f) s.shape.x0 = 1e-3f;
}

void hold_point(Session& s, int point) {
  if (point >= 0 && std::size_t(point) < shape_points(s).size()) s.shape.held = point;
}

void hold_bend(Session& s, int segment) {
  if (s.shape.which == "shaper" && segment >= 0 && std::size_t(segment) + 1 < shape_points(s).size())
    s.shape.heldBend = segment;
}

void let_go_shape(Session& s) {
  s.shape.held = -1;
  s.shape.heldBend = -1;
}

void show_curve(Session& s, bool curveB) {
  const Node* n = shape_node(s);
  s.shape.showB = curveB && n && s.shape.which == "shaper" && !shaper_shape(s.open.patch, n->id).b.empty();
  s.shape.held = -1;
}

void ask_shape_confirm(Session& s, ShapeConfirm what) { s.shape.confirm = what; }

void answer_shape_confirm(Session& s, bool yes) {
  const ShapeConfirm what = s.shape.confirm;
  s.shape.confirm = ShapeConfirm::None;
  if (!yes) return;
  if (what == ShapeConfirm::Clear) clear_shaper(s);
  else if (what == ShapeConfirm::ClearBends) clear_bends(s);
  else if (what == ShapeConfirm::RemoveMorph) remove_morph(s);
}

}  // namespace mforce::ui
