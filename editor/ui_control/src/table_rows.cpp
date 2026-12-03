#include "table_rows.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>
#include "mforce/patch/preview.h"

namespace mforce::ui::table_rows {

namespace {

// The arrays of `n` that make the table `table`: the columns of that group,
// or the one standalone array of that name.
std::vector<const TypeDeclarations::Array*> table_columns(const Node& n, std::string_view table) {
  std::vector<const TypeDeclarations::Array*> cols;
  const TypeDeclarations* d = type_declarations(n.type);
  if (!d) return cols;
  for (const auto& a : d->arrays)
    if (a.group == table || (a.group.empty() && a.name == table)) cols.push_back(&a);
  return cols;
}

std::size_t rows_of(const Node& n, const std::vector<const TypeDeclarations::Array*>& cols) {
  std::size_t rows = 0;
  for (const auto* a : cols) rows = std::max(rows, column_of(n, a->name).size());
  return rows;
}

[[noreturn]] void refuse(const Node& n, const std::string& why) { throw std::runtime_error(opening(n) + why); }

// A Shaper's point added on the middle of the last segment of each curve,
// at the y the engine's curve has there, so neither shape changes.
Change shaper_row_added(Patch& p, const Node& n) {
  const std::string id = n.id;                    // `n` is the patch's: the edit replaces it
  ShaperShape s = shaper_shape(p, id);
  for (int curve = 0; curve < 2; ++curve) {
    std::vector<Point>& pts = curve == 0 ? s.a : s.b;
    if (pts.size() < 2) continue;
    const float x = (pts[pts.size() - 2].x + pts.back().x) / 2;
    const std::vector<float> ys = curve_values(p, id, std::vector<float>{x}, {{"morph", float(curve)}});
    const float y = ys.empty() ? (pts[pts.size() - 2].y + pts.back().y) / 2 : ys[0];
    insert_shaper_point(pts, curve == 0 ? s.bendsA : s.bendsB, pts.size() - 1, Point{x, y});
  }
  return set_shaper_shape(p, id, s);
}

Change shaper_row_removed(Patch& p, const Node& n, std::size_t row) {
  const std::string id = n.id;
  ShaperShape s = shaper_shape(p, id);
  if (row >= s.a.size()) refuse(n, "curve A has no point " + std::to_string(row));
  if (s.a.size() <= 2) refuse(n, "a Shaper's curve keeps two points");
  erase_shaper_point(s.a, s.bendsA, row);
  if (!s.b.empty()) erase_shaper_point(s.b, s.bendsB, row);
  return set_shaper_shape(p, id, s);
}

Change points_row_added(Patch& p, const Node& n, std::string_view which) {
  const std::string id = n.id;
  std::vector<Point> pts = points_of(p, id, which);
  if (which == "knots") pts.push_back(pts.empty() ? Point{200, 0} : Point{pts.back().x * 2, pts.back().y});
  else pts.push_back(Point{pts.empty() ? 10.0f : pts.back().x, 0});
  return set_points(p, id, which, pts);
}

Change points_row_removed(Patch& p, const Node& n, std::string_view which, std::size_t row) {
  const std::string id = n.id;
  std::vector<Point> pts = points_of(p, id, which);
  const std::size_t least = which == "knots" ? 2 : 1;
  if (row >= pts.size()) refuse(n, quoted(which) + " has no row " + std::to_string(row));
  if (pts.size() <= least)
    refuse(n, which == "knots" ? "a Curve keeps two knots" : "a SegmentSource keeps one row");
  pts.erase(pts.begin() + std::ptrdiff_t(row));
  return set_points(p, id, which, pts);
}

// An expression row copying the last with its x doubled, or the first row.
Columns expression_row_added(const Node& n) {
  Columns cols;
  for (const char* c : {"exprX", "exprForm", "exprA", "exprB"}) cols[c] = column_of(n, c);
  if (cols["exprX"].empty()) return first_expression_row();
  for (auto& [name, rows] : cols) rows.push_back(name == "exprX" ? rows.back() * 2 : rows.back());
  return cols;
}

Columns generic_row_added(const Node& n, std::string_view table) {
  const auto cols = table_columns(n, table);
  if (cols.empty()) refuse(n, "has no table " + quoted(table));
  const std::size_t rows = rows_of(n, cols);
  const float prevEnd = rows > 0 && !column_of(n, "endVal").empty() ? column_of(n, "endVal")[rows - 1] : 0.0f;
  Columns out;
  for (const auto* a : cols) {
    std::vector<float> v = column_of(n, a->name);
    v.resize(rows, a->rowDefault);
    v.push_back(n.type == "Envelope" && a->name == "startVal" ? prevEnd : a->rowDefault);
    out[a->name] = std::move(v);
  }
  return out;
}

Columns generic_row_removed(const Node& n, std::string_view table, std::size_t row) {
  const auto cols = table_columns(n, table);
  if (cols.empty()) refuse(n, "has no table " + quoted(table));
  Columns out;
  for (const auto* a : cols) {
    std::vector<float> v = column_of(n, a->name);
    if (row >= v.size()) refuse(n, quoted(table) + " has no row " + std::to_string(row));
    v.erase(v.begin() + std::ptrdiff_t(row));
    out[a->name] = std::move(v);
  }
  return out;
}

}  // namespace

const Node& node_or_refuse(const Patch& p, std::string_view node, std::string_view name) {
  for (const auto& n : p.graph.nodes)
    if (n.id == node) return n;
  throw std::runtime_error(quoted(node) + " names no node: it has no " + quoted(name));
}

std::string opening(const Node& n) { return "node " + quoted(n.id) + " (" + n.type + "): "; }

std::string quoted(std::string_view name) { return "'" + std::string(name) + "'"; }

const TypeDeclarations::Array* array_or_refuse(const Node& n, std::string_view column) {
  const TypeDeclarations* d = type_declarations(n.type);
  const TypeDeclarations::Array* a = d ? d->array(column) : nullptr;
  if (!a) refuse(n, quoted(column) + " is not an array of " + n.type);
  return a;
}

bool is_points_column(const Node& n, std::string_view column) {
  return n.type == "Shaper" || (n.type == "CurveNode" && (column == "x" || column == "y")) ||
         (n.type == "SegmentSource" && column == "values");
}

std::vector<float> column_of(const Node& n, std::string_view name) {
  const auto it = n.arrays.find(std::string(name));
  return it == n.arrays.end() ? std::vector<float>{} : it->second;
}

float setting_of(const Node& n, std::string_view name, float otherwise) {
  const auto it = n.settings.find(std::string(name));
  return it == n.settings.end() ? otherwise : it->second;
}

float held_to_column(const TypeDeclarations::Array& a, float v) {
  if (!a.labels.empty()) return std::clamp(std::round(v), 0.0f, float(a.labels.size() - 1));
  return a.min < a.max ? std::clamp(v, a.min, a.max) : v;
}

Columns expression_rows_in_order(const Node& n, const std::vector<float>& exprX) {
  Columns in;
  for (const char* c : {"exprForm", "exprA", "exprB"}) in[c] = column_of(n, c);
  in["exprX"] = exprX;
  std::vector<std::size_t> order(exprX.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return exprX[a] < exprX[b]; });
  Columns out;
  for (const auto& [name, rows] : in)
    for (std::size_t i : order) out[name].push_back(i < rows.size() ? rows[i] : 0.0f);
  return out;
}

Columns first_expression_row() { return {{"exprX", {100}}, {"exprForm", {0}}, {"exprA", {1}}, {"exprB", {0}}}; }

std::vector<Point> points_held(const Node& n, const std::vector<Point>& was, std::vector<Point> points) {
  const float interp = setting_of(n, "interp", 0.0f);
  for (std::size_t i = 0; i < points.size(); ++i) {
    Point& pt = points[i];
    if (i < was.size() && pt.x == was[i].x && pt.y == was[i].y) continue;
    if (n.type == "CurveNode" && interp != 0.0f) pt.x = std::max(pt.x, kLeastLogX);
    if (n.type == "SegmentSource") {
      pt.x = std::max(pt.x, 0.0f);
      pt.y = std::clamp(pt.y, -kSegmentPanelValue, kSegmentPanelValue);
    }
  }
  return points;
}

Point shaper_point_held(const std::vector<Point>& curve, std::size_t row, Point to) {
  to.x = std::clamp(to.x, -kShaperLimit, kShaperLimit);
  to.y = std::clamp(to.y, -kShaperLimit, kShaperLimit);
  if (row > 0) to.x = std::max(to.x, curve[row - 1].x);
  if (row + 1 < curve.size()) to.x = std::min(to.x, curve[row + 1].x);
  return to;
}

void insert_shaper_point(std::vector<Point>& curve, std::vector<Bend>& bends, std::size_t at, Point p) {
  curve.insert(curve.begin() + std::ptrdiff_t(at), p);
  if (bends.empty()) return;
  if (at == 0) bends.insert(bends.begin(), Bend{});
  else if (at + 1 >= curve.size()) bends.push_back(Bend{});
  else bends.insert(bends.begin() + std::ptrdiff_t(at - 1), bends[at - 1]);
}

void erase_shaper_point(std::vector<Point>& curve, std::vector<Bend>& bends, std::size_t at) {
  if (!bends.empty()) bends.erase(bends.begin() + std::ptrdiff_t(std::min(at, bends.size() - 1)));
  curve.erase(curve.begin() + std::ptrdiff_t(at));
}

Change row_added(Patch& p, std::string_view node, std::string_view table) {
  const Node& n = node_or_refuse(p, node, table);
  if (n.type == "Shaper" && table == "values") return shaper_row_added(p, n);
  if ((n.type == "CurveNode" && table == "knots") || (n.type == "SegmentSource" && table == "values"))
    return points_row_added(p, n, table);
  if (n.type == "CurveNode" && table == "exprKnots") return set_arrays(p, node, expression_row_added(n));
  return set_arrays(p, node, generic_row_added(n, table));
}

Change row_removed(Patch& p, std::string_view node, std::string_view table, std::size_t row) {
  const Node& n = node_or_refuse(p, node, table);
  if (n.type == "Shaper" && table == "values") return shaper_row_removed(p, n, row);
  if ((n.type == "CurveNode" && table == "knots") || (n.type == "SegmentSource" && table == "values"))
    return points_row_removed(p, n, table, row);
  if (n.type == "CurveNode" && table == "exprKnots" && column_of(n, "exprX").size() <= 1)
    refuse(n, "the expression rows keep one");
  return set_arrays(p, node, generic_row_removed(n, table, row));
}

}  // namespace mforce::ui::table_rows
