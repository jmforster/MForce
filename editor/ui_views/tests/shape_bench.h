#pragma once
// The shape window under the headless editor: the panel's patch (panel_bench)
// with the window opened on one node, the canvas's mapping between a point of
// the shape and the screen, and what must still hold after every gesture.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/shapes.h"
#include "panel_bench.h"

namespace shape_bench {

using namespace mforce;
using namespace mforce::ui;
using namespace panel_bench;

// The panel's patch with the Shaper sh as one curve, no morph.
inline Patch single_shaper_patch() {
  Patch p = panel_patch();
  (void)set_shaper_shape(p, "sh", ShaperShape{{{-1, -1}, {0, 0}, {1, 1}}, {}, {}, {}});
  return p;
}

// The panel's patch with the Segment seg made of `rows` rows of width 1.
inline Patch long_segment_patch(std::size_t rows) {
  Patch p = panel_patch();
  std::vector<Point> pts;
  for (std::size_t i = 0; i < rows; ++i) pts.push_back(Point{1.0f, (i % 2) ? 0.5f : -0.5f});
  (void)set_points(p, "seg", "values", pts);
  return p;
}

// The window open on `node`, drawn until it is settled.
struct ShapeBench : Bench {
  explicit ShapeBench(const std::string& node, Patch p = panel_patch()) : Bench(node, std::move(p)) {
    open_shape(s, node);
    e.frames(3);
  }
  Area canvas() const { return *e.area("shape:canvas"); }
  // Where a point of the shape is on screen, as the canvas maps it.
  Vec2 pixel(Point p) const {
    const Area c = canvas();
    const ShapeView& v = s.shape;
    const auto lx = [&](float x) { return v.logX ? std::log(std::max(x, 1e-6f)) : x; };
    return Vec2{c.lo.x + (lx(p.x) - lx(v.x0)) / (lx(v.x1) - lx(v.x0)) * c.width(),
                c.lo.y + (1.0f - (p.y - v.y0) / (v.y1 - v.y0)) * c.height()};
  }
  Point point_at(Vec2 px) const {
    const Area c = canvas();
    const ShapeView& v = s.shape;
    const float t = (px.x - c.lo.x) / c.width();
    const float x = v.logX ? std::exp(std::log(v.x0) + t * (std::log(v.x1) - std::log(v.x0))) : v.x0 + t * (v.x1 - v.x0);
    return Point{x, v.y0 + (1.0f - (px.y - c.lo.y) / c.height()) * (v.y1 - v.y0)};
  }
  // A place on the canvas at these shares of its width and height.
  Vec2 on_canvas(float fx, float fy) const {
    const Area c = canvas();
    return Vec2{c.lo.x + c.width() * fx, c.lo.y + c.height() * fy};
  }
  // The centre of the thing of this name as last drawn; far off the canvas when it was not drawn.
  Vec2 centre(const std::string& name) const {
    const auto a = e.area(name);
    return a ? a->centre() : Vec2{-1000.0f, -1000.0f};
  }
};

// What every gesture of the window leaves: what holds for the panel
// (panel_bench::holds), the window naming a node that exists and of its
// kind, the point held -1 or inside the shape, the bend held -1 or a
// segment of it, a Segment's time mode at `timeMode` (-1: not checked).
inline bool shape_holds(const Session& s, float timeMode = -1.0f) {
  bool ok = holds(s);
  if (!s.shape.node.empty()) {
    const Node* n = node_of(s, s.shape.node);
    const int count = int(shape_points(s).size());
    ok = ok && n != nullptr && s.shape.held >= -1 && s.shape.held < count && s.shape.heldBend >= -1 &&
         s.shape.heldBend < std::max(1, count - 1);
    if (n && timeMode >= 0.0f) ok = ok && n->settings.count("timeMode") && n->settings.at("timeMode") == timeMode;
  }
  if (!ok) std::printf("  shape_holds: no\n");
  return ok;
}

// Undo of the last step, then the same holds.
inline bool undo_holds(Bench& b, float timeMode = -1.0f) {
  undo(b.s);
  b.e.frames(2);
  return shape_holds(b.s, timeMode);
}

inline bool near(float a, float b, float within) { return std::fabs(a - b) <= within; }

inline bool same(const std::vector<Point>& a, const std::vector<Point>& b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (a[i].x != b[i].x || a[i].y != b[i].y) return false;
  return true;
}

}  // namespace shape_bench
