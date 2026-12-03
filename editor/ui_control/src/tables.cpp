// A node's tables: cells, rows, the Envelope's preset, a Curve's knots and
// mode, a Segment's rows and a Shaper's points as the panel edits them.
#include "mforce/ui_control/tables.h"
#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>
#include "mforce/patch/edit.h"
#include "mforce/patch/type_declarations.h"
#include "mforce/ui_control/playing.h"
#include "mforce/ui_control/session.h"
#include "stepping.h"
#include "table_rows.h"

namespace mforce::ui {

using namespace stepping;   // the shared helpers by their short names (C#: a `using` directive)
using namespace table_rows;

namespace {

// A step of no gesture that the sound follows.
template <class Edit>
void edit_now(Session& s, Edit edit) {
  if (step(s, "", edit)) sound_follows(s);
}

// The columns a cell's edit writes: the cell, held to its column; the mirror
// of an ExplicitPartials' _1 cell while evolve is off; a committed exprX,
// the expression rows put in order of it.
Columns cell_columns(const Patch& p, std::string_view node, std::string_view column, std::size_t row, float v) {
  const Node& n = node_or_refuse(p, node, column);
  const TypeDeclarations::Array* a = array_or_refuse(n, column);
  if (is_points_column(n, column))
    throw std::runtime_error(opening(n) + quoted(column) + " is edited as points, not as a cell");
  std::vector<float> rows = column_of(n, column);
  if (row >= rows.size())
    throw std::runtime_error(opening(n) + quoted(column) + " has no row " + std::to_string(row) + " (it has " +
                             std::to_string(rows.size()) + ")");
  rows[row] = held_to_column(*a, column == "exprX" ? std::max(v, kLeastLogX) : v);
  Columns out{{std::string(column), rows}};
  if (n.type == "ExplicitPartials" && setting_of(n, "evolve", 1.0f) == 0.0f && (column == "mult1" || column == "ampl1")) {
    const std::string mirror = column == "mult1" ? "mult2" : "ampl2";
    std::vector<float> m = column_of(n, mirror);
    if (row < m.size()) m[row] = rows[row];
    out[mirror] = m;
  }
  if (column == "exprX") out = expression_rows_in_order(n, rows);
  return out;
}

}  // namespace

void edit_cell(Session& s, std::string_view node, std::string_view column, std::size_t row, float v) {
  const std::string gesture = "cell:" + std::string(node) + "." + std::string(column) + "." + std::to_string(row);
  (void)step(s, gesture, [&](Patch& p) { return set_arrays(p, node, cell_columns(p, node, column, row, v)); });
}

void add_row(Session& s, std::string_view node, std::string_view table) {
  edit_now(s, [&](Patch& p) { return row_added(p, node, table); });
}

void remove_row(Session& s, std::string_view node, std::string_view table, std::size_t row) {
  edit_now(s, [&](Patch& p) { return row_removed(p, node, table, row); });
}

void apply_envelope_preset(Session& s, std::string_view node, std::string_view preset) {
  edit_now(s, [&](Patch& p) { return set_envelope_preset(p, node, preset); });
}

void edit_points(Session& s, std::string_view node, std::string_view which, const std::vector<Point>& points) {
  const std::string gesture = "cell:" + std::string(node) + "." + std::string(which);
  (void)step(s, gesture, [&](Patch& p) {
    const Node& n = node_or_refuse(p, node, which);
    return set_points(p, node, which, points_held(n, points_of(p, node, which), points));
  });
}

void edit_shaper_point(Session& s, std::string_view node, bool curveB, std::size_t row, Point pt) {
  const std::string gesture =
      "cell:" + std::string(node) + "." + (curveB ? "B" : "A") + "." + std::to_string(row);
  (void)step(s, gesture, [&](Patch& p) {
    ShaperShape shape = shaper_shape(p, node);
    std::vector<Point>& curve = curveB ? shape.b : shape.a;
    const Node& n = node_or_refuse(p, node, curveB ? "values2" : "values");
    if (row >= curve.size())
      throw std::runtime_error(opening(n) + "curve " + (curveB ? "B" : "A") + " has no point " + std::to_string(row));
    curve[row] = shaper_point_held(curve, row, pt);
    return set_shaper_shape(p, node, shape);
  });
}

void set_curve_mode(Session& s, std::string_view node, int mode) {
  edit_now(s, [&](Patch& p) {
    const Change kind = set_setting(p, node, "mode", float(mode));
    const Node& n = node_or_refuse(p, node, "mode");
    if (mode == 1 && column_of(n, "exprX").empty()) (void)set_arrays(p, node, first_expression_row());
    return kind;
  });
}

}  // namespace mforce::ui
