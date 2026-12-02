#include "shape_support.h"
#include <algorithm>
#include <string>
#include <vector>
#include "mforce/ui_control/session.h"

namespace mforce::ui::shape_support {

namespace {

// The shape editor's limits.
constexpr float kLeastSegmentX = 1e-3f;
constexpr float kSegmentY = 1.0f;
constexpr float kShaperLimit = 2.0f;
constexpr float kLeastLogX = 1e-4f;

}  // namespace

const Node* shape_node(const Session& s) {
  if (s.shape.node.empty()) return nullptr;
  for (const auto& n : s.open.patch.graph.nodes)
    if (n.id == s.shape.node) return &n;
  return nullptr;
}

std::string kind_of(const std::string& type) {
  if (type == "CurveNode") return "knots";
  if (type == "SegmentSource") return "values";
  if (type == "Shaper") return "shaper";
  return {};
}

std::vector<Point> absolute(const std::vector<Point>& rows) {
  std::vector<Point> points;
  float x = 0.0f;
  for (const auto& r : rows) {
    x += r.x;
    points.push_back(Point{x, r.y});
  }
  return points;
}

std::vector<Point> as_rows(const std::vector<Point>& points) {
  std::vector<Point> rows;
  float before = 0.0f;
  for (const auto& pt : points) {
    rows.push_back(Point{std::max(0.0f, pt.x - before), pt.y});
    before = pt.x;
  }
  return rows;
}

std::vector<Point> shown_points(const Patch& p, const ShapeView& v) {
  if (v.which == "knots") return points_of(p, v.node, "knots");
  if (v.which == "values") return absolute(points_of(p, v.node, "values"));
  const ShaperShape shape = shaper_shape(p, v.node);
  return v.showB && !shape.b.empty() ? shape.b : shape.a;
}

Change write_shown(Patch& p, const ShapeView& v, const std::vector<Point>& points) {
  if (v.which == "knots") return set_points(p, v.node, "knots", points);
  if (v.which == "values") return set_points(p, v.node, "values", as_rows(points));
  ShaperShape shape = shaper_shape(p, v.node);
  (v.showB && !shape.b.empty() ? shape.b : shape.a) = points;
  return set_shaper_shape(p, v.node, shape);
}

Point held_to_shape(const Patch& p, const ShapeView& v, Point pt) {
  if (v.which == "values") {
    pt.x = std::max(pt.x, kLeastSegmentX);
    pt.y = std::clamp(pt.y, -kSegmentY, kSegmentY);
  } else if (v.which == "shaper") {
    pt.x = std::clamp(pt.x, -kShaperLimit, kShaperLimit);
    pt.y = std::clamp(pt.y, -kShaperLimit, kShaperLimit);
  } else {
    for (const auto& n : p.graph.nodes)
      if (n.id == v.node && n.settings.count("interp") && n.settings.at("interp") != 0.0f)
        pt.x = std::max(pt.x, kLeastLogX);
  }
  return pt;
}

std::string gesture_of(const ShapeView& v) { return "shape:" + v.node; }

bool refused_read_only(Session& s) {
  if (!shape_read_only(s)) return false;
  s.status = read_only_words(s);
  return true;
}

}  // namespace mforce::ui::shape_support
