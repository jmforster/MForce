// The shape editor's gestures on the record: a point inserted, moved and
// deleted, a Shaper's bends, presets, identity and morph.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "mforce/patch/preview.h"
#include "mforce/ui_control/playing.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_control/shapes.h"
#include "shape_support.h"
#include "stepping.h"
#include "table_rows.h"

namespace mforce::ui {

using namespace shape_support;   // the shared helpers by their short names (C#: a `using` directive)
using namespace stepping;

namespace {

// A sweep's curvature is held here: a power of about 20.
constexpr float kMostCurvature = 4.32f;
// A point inserted at either end of the other curve sits this far outside it.
constexpr float kOutside = 1e-3f;

// A step of no gesture that the sound follows.
template <class Edit>
void edit_now(Session& s, Edit edit) {
  if (step(s, "", edit)) sound_follows(s);
}

// The Shaper's curve shown and the other, with their bends.
struct Curves {
  std::vector<Point>* shown;
  std::vector<Bend>* shownBends;
  std::vector<Point>* other;
  std::vector<Bend>* otherBends;
};
Curves curves_of(ShaperShape& shape, bool showB) {
  if (showB && !shape.b.empty()) return {&shape.b, &shape.bendsB, &shape.a, &shape.bendsA};
  return {&shape.a, &shape.bendsA, shape.b.empty() ? nullptr : &shape.b, &shape.bendsB};
}

// The other curve's point for an insert at `k` of the shown curve: at either
// end a copy just outside its end point; inside, at the same share of its
// own segment, on the curve the engine makes there.
Point other_point(const Patch& p, const ShapeView& v, const std::vector<Point>& shown, const std::vector<Point>& other,
                  std::size_t k) {
  if (k == 0) return Point{other.front().x - kOutside, other.front().y};
  if (k + 1 >= shown.size()) return Point{other.back().x + kOutside, other.back().y};
  const Point l = shown[k - 1], r = shown[k + 1];
  const float share = r.x - l.x > 1e-9f ? (shown[k].x - l.x) / (r.x - l.x) : 0.5f;
  const float x = other[k - 1].x + (other[k].x - other[k - 1].x) * share;
  const std::vector<float> y = curve_values(p, v.node, std::vector<float>{x}, {{"morph", v.showB ? 0.0f : 1.0f}});
  return Point{x, y.empty() ? other[k - 1].y : y[0]};
}

Change shaper_inserted(Patch& p, const ShapeView& v, Point at, int& index) {
  ShaperShape shape = shaper_shape(p, v.node);
  Curves c = curves_of(shape, v.showB);
  const auto it = std::lower_bound(c.shown->begin(), c.shown->end(), at.x,
                                   [](const Point& q, float x) { return q.x < x; });
  const std::size_t k = std::size_t(it - c.shown->begin());
  table_rows::insert_shaper_point(*c.shown, *c.shownBends, k, at);
  if (c.other) table_rows::insert_shaper_point(*c.other, *c.otherBends, k, other_point(p, v, *c.shown, *c.other, k));
  index = int(k);
  return set_shaper_shape(p, v.node, shape);
}

// A point at `point` moved to `to`, as move_point says; false when nothing moves.
bool moved(const Patch& p, const ShapeView& v, std::vector<Point>& pts, int point, Point to, bool slideTail) {
  to = held_to_shape(p, v, to);
  const float eps = v.logX ? pts[std::size_t(point)].x * 1e-4f + 1e-6f : 1e-6f;
  if (point > 0) to.x = std::max(to.x, pts[std::size_t(point) - 1].x + eps);
  if (!slideTail && std::size_t(point) + 1 < pts.size()) to.x = std::min(to.x, pts[std::size_t(point) + 1].x - eps);
  float dx = to.x - pts[std::size_t(point)].x;
  if (slideTail && dx != 0.0f) {             // the tail held to what a plain drag is held to
    const Point last = pts.back();
    dx = held_to_shape(p, v, Point{last.x + dx, last.y}).x - last.x;
    to.x = pts[std::size_t(point)].x + dx;
    to = held_to_shape(p, v, to);
  }
  if (to.x == pts[std::size_t(point)].x && to.y == pts[std::size_t(point)].y) return false;
  pts[std::size_t(point)] = to;
  if (slideTail)
    for (std::size_t j = std::size_t(point) + 1; j < pts.size(); ++j) pts[j].x += dx;
  return true;
}

// Every segment's bend of a curve, unbent ones written out.
std::vector<Bend> all_bends(const std::vector<Bend>& bends, std::size_t points) {
  std::vector<Bend> all = bends;
  all.resize(points < 2 ? 0 : points - 1);
  return all;
}

// The nine presets' points and their one bend.
struct Preset {
  std::vector<Point> points;
  int bentSegment{-1};
};
Preset preset_of(std::string_view name) {
  if (name == "bow")
    return {{{-1.00f, -0.40f}, {-0.80f, -0.41f}, {-0.55f, -0.44f}, {-0.35f, -0.49f}, {-0.20f, -0.57f}, {-0.10f, -0.68f},
             {-0.05f, -0.79f}, {-0.015f, -0.92f}, {0.015f, 0.92f}, {0.05f, 0.79f}, {0.10f, 0.68f}, {0.20f, 0.57f},
             {0.35f, 0.49f}, {0.55f, 0.44f}, {0.80f, 0.41f}, {1.00f, 0.40f}}};
  if (name == "reed1")
    return {{{-1.00f, -1.44f}, {-0.75f, -1.24f}, {-0.55f, -1.07f}, {-0.35f, -0.85f}, {-0.20f, -0.62f}, {-0.10f, -0.40f},
             {-0.05f, -0.27f}, {0.00f, 0.00f}, {0.05f, 0.24f}, {0.10f, 0.33f}, {0.20f, 0.41f}, {0.33f, 0.44f},
             {0.45f, 0.42f}, {0.60f, 0.36f}, {0.75f, 0.25f}, {0.90f, 0.11f}, {1.00f, 0.00f}}};
  if (name == "reed2")
    return {{{-1.00f, -1.44f}, {-0.75f, -1.24f}, {-0.50f, -1.02f}, {-0.30f, -0.79f}, {-0.14f, -0.54f}, {-0.07f, -0.34f},
             {0.00f, 0.00f}, {0.05f, 0.23f}, {0.10f, 0.30f}, {0.185f, 0.33f}, {0.27f, 0.31f}, {0.35f, 0.25f},
             {0.45f, 0.15f}, {0.52f, 0.05f}, {0.556f, 0.00f}, {1.00f, 0.00f}},
            14};
  if (name == "lip")
    return {{{-1.00f, -0.32f}, {-0.50f, -0.16f}, {0.00f, 0.00f}, {0.10f, 0.03f}, {0.20f, 0.12f}, {0.30f, 0.24f},
             {0.40f, 0.40f}, {0.50f, 0.60f}, {0.60f, 0.84f}, {0.66f, 1.00f}, {1.00f, 1.00f}}};
  if (name == "jet")
    return {{{-1.00f, -0.84f}, {-0.80f, -0.82f}, {-0.60f, -0.78f}, {-0.45f, -0.70f}, {-0.30f, -0.56f}, {-0.20f, -0.41f},
             {-0.10f, -0.22f}, {0.00f, 0.00f}, {0.10f, 0.22f}, {0.20f, 0.41f}, {0.30f, 0.56f}, {0.45f, 0.70f},
             {0.60f, 0.78f}, {0.80f, 0.82f}, {1.00f, 0.84f}}};
  if (name == "hard") return {{{-0.52f, -0.60f}, {0.52f, 0.60f}}};
  if (name == "sine")
    return {{{-1.00f, 0.00f}, {-0.83f, -0.50f}, {-0.67f, -0.87f}, {-0.50f, -1.00f}, {-0.33f, -0.87f}, {-0.17f, -0.50f},
             {0.00f, 0.00f}, {0.17f, 0.50f}, {0.33f, 0.87f}, {0.50f, 1.00f}, {0.67f, 0.87f}, {0.83f, 0.50f},
             {1.00f, 0.00f}}};
  if (name == "saw") return {{{-1.00f, -1.00f}, {-0.002f, 1.00f}, {0.002f, -1.00f}, {1.00f, 1.00f}}};
  if (name == "triangle") return {{{-1.00f, 0.00f}, {-0.50f, -1.00f}, {0.00f, 0.00f}, {0.50f, 1.00f}, {1.00f, 0.00f}}};
  return {};
}

// The shown curve (and with morph the other, a copy) replaced by `points`
// and `bends`: one engine edit.
Change shaper_replaced(Patch& p, const ShapeView& v, const std::vector<Point>& points, const std::vector<Bend>& bends) {
  ShaperShape shape = shaper_shape(p, v.node);
  Curves c = curves_of(shape, v.showB);
  *c.shown = points;
  *c.shownBends = bends;
  if (c.other) *c.other = points, *c.otherBends = bends;
  return set_shaper_shape(p, v.node, shape);
}

}  // namespace

void insert_point(Session& s, Point at) {
  if (!shape_support::shape_node(s) || refused_read_only(s)) return;
  const ShapeView v = s.shape;
  int index = -1;
  const auto done = step(s, gesture_of(v), [&](Patch& p) {
    const Point held = held_to_shape(p, v, at);
    if (v.which == "shaper") return shaper_inserted(p, v, held, index);
    std::vector<Point> pts = shown_points(p, v);
    const auto it = std::lower_bound(pts.begin(), pts.end(), held.x, [](const Point& q, float x) { return q.x < x; });
    index = int(it - pts.begin());
    pts.insert(it, held);
    return write_shown(p, v, pts);
  });
  if (done) s.shape.held = index;
}

void move_point(Session& s, int point, Point to, bool slideTail) {
  if (!shape_support::shape_node(s) || refused_read_only(s)) return;
  std::vector<Point> pts = shape_points(s);
  if (point < 0 || std::size_t(point) >= pts.size()) return;
  if (!moved(s.open.patch, s.shape, pts, point, to, slideTail)) return;   // nothing moved: nothing written
  const ShapeView v = s.shape;
  if (step(s, gesture_of(v), [&](Patch& p) { return write_shown(p, v, pts); })) s.shape.held = point;
}

void delete_point(Session& s, int point) {
  if (!shape_support::shape_node(s) || refused_read_only(s)) return;
  const ShapeView v = s.shape;
  const std::vector<Point> pts = shape_points(s);
  const std::size_t least = v.which == "values" ? 1 : 2;
  if (point < 0 || std::size_t(point) >= pts.size() || pts.size() <= least) return;
  edit_now(s, [&](Patch& p) {
    if (v.which != "shaper") {
      std::vector<Point> rest = pts;
      rest.erase(rest.begin() + point);
      return write_shown(p, v, rest);
    }
    ShaperShape shape = shaper_shape(p, v.node);
    table_rows::erase_shaper_point(shape.a, shape.bendsA, std::size_t(point));
    if (!shape.b.empty()) table_rows::erase_shaper_point(shape.b, shape.bendsB, std::size_t(point));
    return set_shaper_shape(p, v.node, shape);
  });
  if (s.shape.held == point) s.shape.held = -1;
  else if (s.shape.held > point) --s.shape.held;
}

float segment_curvature(const Session& s, int segment) {
  if (s.shape.which != "shaper" || !shape_node(s) || segment < 0) return 0.0f;
  ShaperShape shape = shaper_shape(s.open.patch, s.shape.node);
  const Curves c = curves_of(shape, s.shape.showB);
  if (std::size_t(segment) >= c.shownBends->size()) return 0.0f;
  const Bend& b = (*c.shownBends)[std::size_t(segment)];
  if (!b.bent) return 0.0f;
  const float lg = std::log2(std::max(b.power, 1e-3f));
  return b.ramp == BendRamp::Expo ? -lg : b.ramp == BendRamp::InverseExpo ? lg : 0.0f;
}

// A segment's bend set on both curves; one never bent is born straight, at
// Expo of power 1, when the curvature is 0 ("visually
// identical to the segment it replaces until dragged").
void bend_segment(Session& s, int segment, float curvature) {
  if (s.shape.which != "shaper" || !shape_node(s) || refused_read_only(s)) return;
  const ShapeView v = s.shape;
  const auto done = step(s, gesture_of(v), [&](Patch& p) {
    ShaperShape shape = shaper_shape(p, v.node);
    shape.bendsA = all_bends(shape.bendsA, shape.a.size());
    if (!shape.b.empty()) shape.bendsB = all_bends(shape.bendsB, shape.b.size());
    const float c = std::clamp(curvature, -kMostCurvature, kMostCurvature);
    for (auto* bends : {&shape.bendsA, &shape.bendsB}) {
      if (std::size_t(segment) >= bends->size()) continue;
      Bend& b = (*bends)[std::size_t(segment)];
      if (!b.bent && c == 0.0f) b = Bend{true, BendRamp::Expo, 1.0f};
      else b = Bend{true, c >= 0.0f ? BendRamp::InverseExpo : BendRamp::Expo, std::pow(2.0f, std::fabs(c))};
    }
    return set_shaper_shape(p, v.node, shape);
  });
  if (done) s.shape.heldBend = segment;
}

void reset_bend(Session& s, int segment) {
  if (s.shape.which != "shaper" || !shape_node(s) || refused_read_only(s)) return;
  const ShapeView v = s.shape;
  edit_now(s, [&](Patch& p) {
    ShaperShape shape = shaper_shape(p, v.node);
    for (auto* bends : {&shape.bendsA, &shape.bendsB})
      if (std::size_t(segment) < bends->size()) (*bends)[std::size_t(segment)] = Bend{};
    return set_shaper_shape(p, v.node, shape);
  });
}

void clear_bends(Session& s) {
  if (s.shape.which != "shaper" || !shape_node(s) || refused_read_only(s)) return;
  const ShapeView v = s.shape;
  edit_now(s, [&](Patch& p) {
    ShaperShape shape = shaper_shape(p, v.node);
    shape.bendsA.clear();
    shape.bendsB.clear();
    return set_shaper_shape(p, v.node, shape);
  });
}

std::vector<std::string> shaper_presets() {
  return {"bow", "reed1", "reed2", "lip", "jet", "hard", "sine", "saw", "triangle"};
}

void shaper_preset(Session& s, std::string_view name) {
  const Preset preset = preset_of(name);
  if (s.shape.which != "shaper" || !shape_node(s) || preset.points.empty() || refused_read_only(s)) return;
  std::vector<Bend> bends;
  if (preset.bentSegment >= 0) {
    bends.assign(preset.points.size() - 1, Bend{});
    bends[std::size_t(preset.bentSegment)] = Bend{true, BendRamp::Hold, 0.0f};   // reed2's closed reed
  }
  const ShapeView v = s.shape;
  edit_now(s, [&](Patch& p) { return shaper_replaced(p, v, preset.points, bends); });
}

void clear_shaper(Session& s) {
  if (s.shape.which != "shaper" || !shape_node(s) || refused_read_only(s)) return;
  const ShapeView v = s.shape;
  edit_now(s, [&](Patch& p) { return shaper_replaced(p, v, {{-1, -1}, {1, 1}}, {}); });
}

void add_morph(Session& s) {
  if (s.shape.which != "shaper" || !shape_node(s) || refused_read_only(s)) return;
  const ShapeView v = s.shape;
  const auto done = step(s, "", [&](Patch& p) {
    ShaperShape shape = shaper_shape(p, v.node);
    if (!shape.b.empty()) return Change::Structure;
    shape.b = shape.a;
    shape.bendsB = shape.bendsA;
    return set_shaper_shape(p, v.node, shape);
  });
  if (!done) return;
  sound_follows(s);
  s.shape.showB = true;
}

void remove_morph(Session& s) {
  if (s.shape.which != "shaper" || !shape_node(s) || refused_read_only(s)) return;
  const ShapeView v = s.shape;
  edit_now(s, [&](Patch& p) {
    ShaperShape shape = shaper_shape(p, v.node);
    if (v.showB && !shape.b.empty()) shape.a = shape.b, shape.bendsA = shape.bendsB;
    shape.b.clear();
    shape.bendsB.clear();
    return set_shaper_shape(p, v.node, shape);
  });
  s.shape.showB = false;
  s.shape.held = -1;
}

}  // namespace mforce::ui
