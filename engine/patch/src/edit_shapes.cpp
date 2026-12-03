// The shape edits: a CurveNode's knots, a SegmentSource's rows, a Shaper's
// curves and bends, an Envelope's preset.
#include "mforce/patch/shape_edit.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>
#include "mforce/patch/envelope_preset.h"
#include "edit_support.h"
#include "float_text.h"
#include "node_rules.h"
#include "sentence.h"

namespace mforce {

using namespace edit_detail;   // the shared helpers by their short names (C#: a `using` directive)

namespace {

const Node* find_node(const Patch& p, std::string_view id) {
  for (const auto& n : p.graph.nodes)
    if (n.id == id) return &n;
  return nullptr;
}

const std::vector<float>& column(const Node& n, const char* name) {
  static const std::vector<float> kNone;
  const auto it = n.arrays.find(name);
  return it == n.arrays.end() ? kNone : it->second;
}

std::vector<Point> flat_pairs(const std::vector<float>& flat) {
  std::vector<Point> points;
  for (std::size_t i = 0; i + 1 < flat.size(); i += 2) points.push_back({flat[i], flat[i + 1]});
  return points;
}

std::vector<float> flat_of(const std::vector<Point>& points) {
  std::vector<float> flat;
  for (const auto& pt : points) {
    flat.push_back(pt.x);
    flat.push_back(pt.y);
  }
  return flat;
}

std::string point_text(const Point& pt) { return "(" + float_text(pt.x) + ", " + float_text(pt.y) + ")"; }

// Every point two finite numbers; `what` opens the sentence ("node 'n' (T): 'knots'").
void require_finite_points(const std::vector<Point>& points, const std::string& what) {
  for (std::size_t i = 0; i < points.size(); ++i)
    if (!std::isfinite(points[i].x) || !std::isfinite(points[i].y))
      throw std::runtime_error(what + " point " + std::to_string(i) + " is " + point_text(points[i]) +
                               ": a point is two finite numbers");
}

std::vector<Point> in_order_of_x(std::vector<Point> points) {
  std::stable_sort(points.begin(), points.end(), [](const Point& a, const Point& b) { return a.x < b.x; });
  return points;
}

void write_knots(Node& n, const std::vector<Point>& points) {
  std::vector<float> xs, ys;
  for (const auto& pt : in_order_of_x(points)) {
    xs.push_back(pt.x);
    ys.push_back(pt.y);
  }
  n.arrays["x"] = std::move(xs);
  n.arrays["y"] = std::move(ys);
}

// A SegmentSource's rows; an auto time mode is first written as what the
// rows before the edit read as (SegmentSource::refresh_units_' rule).
void write_segment_rows(Node& n, const std::vector<Point>& points, const std::string& what) {
  for (std::size_t i = 0; i < points.size(); ++i)
    if (points[i].x < 0.0f)
      throw std::runtime_error(what + " row " + std::to_string(i) + " has width " + float_text(points[i].x) +
                               ": a width is 0 or more");
  const auto mode = n.settings.find("timeMode");
  if (mode == n.settings.end() || mode->second == 0.0f) {
    const std::vector<float>& before = column(n, "values");
    n.settings["timeMode"] = !before.empty() && before[0] < 1.0f ? 2.0f : 1.0f;
  }
  n.arrays["values"] = flat_of(points);
}

// --- the Shaper ---

// An empty column the record does not hold stays absent, as a file without it reads.
void put_column(Node& n, const char* name, std::vector<float> rows) {
  if (rows.empty() && !n.arrays.count(name)) return;
  n.arrays[name] = std::move(rows);
}

const char* ramp_name(int kind) {
  static constexpr const char* kNames[] = {"not bent", "Linear", "Expo", "InverseExpo", "Sine", "Hold"};
  return kind >= 0 && kind <= 5 ? kNames[kind] : "?";
}

// A curve's bends as the record holds them, ShaperSource's encoding: per
// segment [0, power] not bent, [1 + ramp, power] bent; none when none is bent.
std::vector<float> encoded_bends(const std::vector<Bend>& bends) {
  if (std::none_of(bends.begin(), bends.end(), [](const Bend& b) { return b.bent; })) return {};
  std::vector<float> flat;
  for (const auto& b : bends) {
    flat.push_back(b.bent ? float(1 + int(b.ramp)) : 0.0f);
    flat.push_back(b.bent ? b.power : Bend{}.power);
  }
  return flat;
}

std::vector<Bend> decoded_bends(const std::vector<float>& flat) {
  std::vector<Bend> bends;
  for (std::size_t i = 0; i + 1 < flat.size(); i += 2) {
    const int kind = int(flat[i]);
    Bend b;
    b.power = flat[i + 1];
    if (kind >= 1 && kind <= 5) {
      b.bent = true;
      b.ramp = BendRamp(kind - 1);
    }
    bends.push_back(b);
  }
  return bends;
}

// One curve's points and bends against the rules, its points in order of x
// (each x at or above the one before; nothing is reordered, so each bend
// stays on its segment); `name` is "curve A" or "curve B".
void check_curve(const std::vector<Point>& points, const std::vector<Bend>& bends, const std::string& opening,
                 const std::string& name) {
  require_finite_points(points, opening + name);
  for (std::size_t i = 1; i < points.size(); ++i)
    if (points[i].x < points[i - 1].x)
      throw std::runtime_error(opening + name + " point " + std::to_string(i) + " is " + point_text(points[i]) +
                               ", left of point " + std::to_string(i - 1) + " " + point_text(points[i - 1]) +
                               ": a Shaper's curve is in order of x");
  for (std::size_t i = 0; i < bends.size(); ++i) {
    if (!std::isfinite(bends[i].power))
      throw std::runtime_error(opening + name + " bend " + std::to_string(i) + " has power " +
                               float_text(bends[i].power) + ": a bend's power is a finite number");
    if (int(bends[i].ramp) < 0 || int(bends[i].ramp) > int(BendRamp::Hold))
      throw std::runtime_error(opening + name + " bend " + std::to_string(i) + " is no ramp");
  }
  if (!bends.empty() && bends.size() + 1 != points.size())
    throw std::runtime_error(opening + name + " has " + std::to_string(bends.size()) + " bends for " +
                             std::to_string(points.empty() ? 0 : points.size() - 1) +
                             " segments: a curve has one bend for each segment, or none");
}

// Where both curves keep bends, each segment bends alike on both but for
// Expo against InverseExpo: ShaperSource::validate's rule, so a build never
// refuses what this edit wrote.
void check_bends_agree(const std::vector<float>& a, const std::vector<float>& b, const std::string& opening) {
  if (a.empty() || b.empty()) return;
  const auto power_kind = [](int k) { return k == 2 || k == 3; };
  for (std::size_t i = 0; i + 1 < a.size(); i += 2) {
    const int ka = int(a[i]), kb = int(b[i]);
    if (ka == kb || (power_kind(ka) && power_kind(kb))) continue;
    throw std::runtime_error(opening + "bend " + std::to_string(i / 2) + " is " + ramp_name(ka) +
                             " on curve A and " + ramp_name(kb) +
                             " on curve B: a morph's two curves bend alike, but for Expo against InverseExpo");
  }
}

void write_shaper(Node& n, const ShaperShape& s, const std::string& opening) {
  if (s.a.size() < 2)
    throw std::runtime_error(opening + "curve A has " + std::to_string(s.a.size()) +
                             " points: a Shaper's curve has at least two");
  if (!s.b.empty() && s.b.size() != s.a.size())
    throw std::runtime_error(opening + "curve B has " + std::to_string(s.b.size()) + " points and curve A " +
                             std::to_string(s.a.size()) + ": a morph's two curves have as many points");
  if (s.b.empty() && !s.bendsB.empty())
    throw std::runtime_error(opening + "curve B has no points and " + std::to_string(s.bendsB.size()) +
                             " bends: a curve B with no points has no bends");
  check_curve(s.a, s.bendsA, opening, "curve A");
  check_curve(s.b, s.bendsB, opening, "curve B");
  const std::vector<float> segsA = encoded_bends(s.bendsA), segsB = encoded_bends(s.bendsB);
  check_bends_agree(segsA, segsB, opening);
  n.arrays["values"] = flat_of(s.a);
  put_column(n, "values2", flat_of(s.b));
  put_column(n, "segs", segsA);
  put_column(n, "segs2", segsB);
}

}  // namespace

std::vector<Point> points_of(const Patch& p, std::string_view node, std::string_view which) {
  const Node* n = find_node(p, node);
  if (!n) return {};
  if (n->type == "CurveNode" && which == "knots") {
    const auto &xs = column(*n, "x"), &ys = column(*n, "y");
    std::vector<Point> points;
    for (std::size_t i = 0; i < std::min(xs.size(), ys.size()); ++i) points.push_back({xs[i], ys[i]});
    return points;
  }
  if (n->type == "SegmentSource" && which == "values") return flat_pairs(column(*n, "values"));
  return {};
}

Change set_points(Patch& p, std::string_view node, std::string_view which, const std::vector<Point>& points) {
  Patch copy = p;
  const NamedOnNode at = named_on_node(copy, node, which);
  if (at.node.type == "Shaper")
    throw std::runtime_error(at.head + " is not set by set_points: a Shaper's curves and bends are set whole, "
                                       "by set_shaper_shape");
  require_finite_points(points, at.head);
  if (at.node.type == "CurveNode" && which == "knots") write_knots(at.node, points);
  else if (at.node.type == "SegmentSource" && which == "values") write_segment_rows(at.node, points, at.head);
  else
    throw std::runtime_error(at.head + " is not a shape of " + at.node.type +
                             " (a CurveNode's is 'knots', a SegmentSource's 'values')");
  return adopt(p, copy, Change::Structure);
}

ShaperShape shaper_shape(const Patch& p, std::string_view node) {
  const Node* n = find_node(p, node);
  if (!n || n->type != "Shaper") return {};
  return {flat_pairs(column(*n, "values")), flat_pairs(column(*n, "values2")), decoded_bends(column(*n, "segs")),
          decoded_bends(column(*n, "segs2"))};
}

Change set_shaper_shape(Patch& p, std::string_view node, const ShaperShape& shape) {
  Patch copy = p;
  Node& n = node_named(copy, node, "it has no shape to set");
  const std::string opening = node_opening(n);
  if (n.type != "Shaper")
    throw std::runtime_error(opening + "set_shaper_shape sets the shape of a Shaper only");
  write_shaper(n, shape, opening);
  return adopt(p, copy, Change::Structure);
}

std::vector<std::string> envelope_presets() {
  std::vector<std::string> names;
  for (const auto& e : kEnvelopePresets) names.emplace_back(e.name);
  return names;
}

Change set_envelope_preset(Patch& p, std::string_view node, std::string_view preset) {
  Patch copy = p;
  Node& n = node_named(copy, node, "it has no stages to lay out");
  const std::string opening = node_opening(n);
  if (n.type != "Envelope")
    throw std::runtime_error(opening + "a preset lays out the stages of an Envelope only");
  const auto names = envelope_presets();
  if (std::find(names.begin(), names.end(), preset) == names.end())
    throw std::runtime_error(opening + in_quotes(preset) + " is no Envelope preset (" + comma_list(names) + ")");
  const auto laid = envelope_from_preset_json(envelope_form::json{{"preset", std::string(preset)}});
  const TypeDeclarations* d = type_declarations(n.type);
  for (const auto& a : d->arrays)
    if (a.group == "stages") n.arrays[a.name] = laid->get_array(a.name);
  n.settings["timeMode"] = laid->get_setting("timeMode");
  return adopt(p, copy, Change::Structure);
}

} // namespace mforce
