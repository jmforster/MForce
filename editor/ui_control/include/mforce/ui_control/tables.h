#pragma once
#include <cstddef>
#include <string_view>
#include <vector>
#include "mforce/patch/shape_edit.h"

namespace mforce::ui {

struct Session;

// A node's tables as the properties panel edits them. Each function is one
// step of the history; a refusal's sentence goes to session.status and
// nothing changes. A cell is a step of the gesture "cell:<node>.<column>.<row>":
// while it is dragged the record changes every frame and the keys' player is
// rebuilt once, at end_gesture. Every other function here is a step of its
// own and the sound follows at once.
//
// A table is named by its group ("stages", "partials", "knots", "exprKnots",
// "peaks", "layers"), a column that stands alone by its own name ("gains",
// "weights"), a Segment's rows by "values", and a Shaper's points by
// "values" (curve A; a row added or removed is added to or removed from both
// curves).

// A cell of a column, held to the column's declared range (a labelled
// column's, to an index of its labels). On an ExplicitPartials whose evolve
// is off, a cell of mult1 or ampl1 is written to the same row of mult2 or
// ampl2 too. A committed exprX is held at 0.0001 or more and the expression
// rows are put in order of exprX in the same edit. A Curve's knots, a
// Segment's rows and a Shaper's points are edited as points (below).
void edit_cell (Session& s, std::string_view node, std::string_view column, std::size_t row, float v);
// A row added at the end: every column of the table at its declared default;
// an Envelope's stage with percent 0.2 and startVal the row above's endVal
// (0 on none); a Curve's knot at (the last x doubled, the last y), or
// (200, 0) on none; an expression row copying the last with its x doubled,
// or (100, linear, 1, 0) on none; a Segment's row (the last width, or 10; 0);
// a Shaper's point on the middle of the last segment of each curve, on the
// curve the engine makes there.
void add_row   (Session& s, std::string_view node, std::string_view table);
// A row removed from every column of the table. A generic table and an
// Envelope's stages may be emptied; a Curve keeps two knots, a Segment one
// row, the expression rows one, a Shaper two points (the point goes from
// both curves; the bend of the segment on its left is kept).
void remove_row(Session& s, std::string_view node, std::string_view table, std::size_t row);
// The Envelope's stages and timeMode laid out as the preset (set_envelope_preset).
void apply_envelope_preset(Session& s, std::string_view node, std::string_view preset);
// A Curve's knots ("knots") or a Segment's rows ("values") whole, a step of
// the gesture "cell:<node>.<which>". A Curve's x is held at 0.0001 or more
// while its interp is logx or loglog; a Segment's width at 0 or more and its
// value to -10..10.
void edit_points(Session& s, std::string_view node, std::string_view which, const std::vector<Point>& points);
// A point of a Shaper's curve A (or B) typed: x and y held to -2..2 and x
// between its neighbours' x. A step of the gesture "cell:<node>.<A|B>.<row>".
void edit_shaper_point(Session& s, std::string_view node, bool curveB, std::size_t row, Point p);
// A Curve's mode (0 points, 1 expressions). The first switch to expressions
// on a node with no expression rows seeds one row, (100, linear, 1, 0), in
// the same step.
void set_curve_mode(Session& s, std::string_view node, int mode);

}  // namespace mforce::ui
