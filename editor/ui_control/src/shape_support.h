#pragma once
#include <string>
#include <vector>
#include "mforce/patch/shape_edit.h"
#include "mforce/ui_control/shapes.h"

// What the shape editor's files share: the shape's points as the window
// works on them (absolute), written back as the record keeps them, and the
// limits a point is held to. (shapes.cpp, shape_edits.cpp, shape_traces.cpp)
namespace mforce::ui::shape_support {

// The node the window is on; null while it is closed or the node is gone.
const Node* shape_node(const Session& s);
// The shape's kind for a node's type: "knots", "values", "shaper", or empty.
std::string kind_of(const std::string& type);
// A Segment's rows as absolute points from (0, 0), and back as widths
// max(0, x - the x before).
std::vector<Point> absolute(const std::vector<Point>& rows);
std::vector<Point> as_rows(const std::vector<Point>& points);
// The curve shown, absolute, and the whole shape of a Shaper.
std::vector<Point> shown_points(const Patch& p, const ShapeView& v);
// `points` (absolute) written as the curve shown: a Curve's knots, a
// Segment's rows, a Shaper's curve A or B. One engine edit.
Change write_shown(Patch& p, const ShapeView& v, const std::vector<Point>& points);
// A point held to the shape's limits: a Segment's x at 0.001
// or more and y in -1..1; a Shaper's x and y in -2..2; a Curve's x at 0.0001
// or more on a log interp.
Point held_to_shape(const Patch& p, const ShapeView& v, Point pt);
// The gesture a drag of the window is a step of: "shape:<node>".
std::string gesture_of(const ShapeView& v);
// True, with the read-only words in status, when the shape has more points
// than the window edits.
bool refused_read_only(Session& s);

}  // namespace mforce::ui::shape_support
