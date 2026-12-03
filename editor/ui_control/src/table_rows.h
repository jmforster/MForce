#pragma once
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "mforce/patch/edit.h"
#include "mforce/patch/shape_edit.h"
#include "mforce/patch/type_declarations.h"

// What tables.cpp and the shape editor share: reading a node's columns, the
// limits a cell or a point is held to, and a row added or removed as one
// engine edit. Each function that names a node or a table refuses one that
// is not there, in its own words.
namespace mforce::ui::table_rows {

using Columns = std::map<std::string, std::vector<float>>;

// The least x of a log axis, and of an expression row.
constexpr float kLeastLogX = 0.0001f;
// A Shaper's points stay inside its array's declared range.
constexpr float kShaperLimit = 2.0f;
// A Segment's value in the panel (the shape editor holds it to -1..1).
constexpr float kSegmentPanelValue = 10.0f;

const Node& node_or_refuse(const Patch& p, std::string_view node, std::string_view name);
std::string opening(const Node& n);                       // "node 'id' (Type): "
std::string quoted(std::string_view name);                // 'name'
const TypeDeclarations::Array* array_or_refuse(const Node& n, std::string_view column);
// A column the record keeps as points: a Curve's x and y, a Segment's values,
// any array of a Shaper.
bool is_points_column(const Node& n, std::string_view column);
std::vector<float> column_of(const Node& n, std::string_view name);   // empty when the record has none
float setting_of(const Node& n, std::string_view name, float otherwise);
// `v` held to the column's declared range; a labelled column's to an index.
float held_to_column(const TypeDeclarations::Array& a, float v);
// The four expression columns, `exprX` as given, put in order of exprX (stable).
Columns expression_rows_in_order(const Node& n, const std::vector<float>& exprX);
// The row a first switch to expressions seeds: (100, linear, 1, 0).
Columns first_expression_row();
// A Curve's knots or a Segment's rows held as the panel holds them: a
// Curve's x at kLeastLogX or more while its interp is logx or loglog; a
// Segment's width at 0 or more and its value to -10..10. Only a point that
// differs from the one at its index in `was` (what the record holds) is
// held: a row not touched stays as the file has it.
std::vector<Point> points_held(const Node& n, const std::vector<Point>& was, std::vector<Point> points);
// Point `row` of a Shaper's curve moved to `to`: held to -2..2 and between
// its neighbours' x.
Point shaper_point_held(const std::vector<Point>& curve, std::size_t row, Point to);
// A Shaper's curve and bends with a point put at `at` (an index into the
// curve before) and the bend of the segment it splits copied onto both
// halves; a point outside the ends opens an unbent segment.
void insert_shaper_point(std::vector<Point>& curve, std::vector<Bend>& bends, std::size_t at, Point p);
// A Shaper's point taken out, the bend of the segment on its left kept
// ("the left segment's override survives (left point owns)").
void erase_shaper_point(std::vector<Point>& curve, std::vector<Bend>& bends, std::size_t at);
// A row added to or removed from `table` of `node` as tables.h says, as
// one engine edit.
Change row_added  (Patch& p, std::string_view node, std::string_view table);
Change row_removed(Patch& p, std::string_view node, std::string_view table, std::size_t row);

}  // namespace mforce::ui::table_rows
