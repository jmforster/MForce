#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "mforce/patch/edit.h"

namespace mforce {

// The edits of a node's shape. A shape is written whole, as pairs, so a pair
// can never be split: a CurveNode's knots, a SegmentSource's rows, a
// Shaper's curves with their bends; and an Envelope's stages laid out as a
// preset. Each edit applies whole or throws std::runtime_error with one
// sentence and leaves the patch as it was, as the edits of edit.h do, and
// returns Change::Structure.

struct Point { float x{0}, y{0}; };

// The shape `which` of a node, as pairs: "knots", a CurveNode's (x, y) knots;
// "values", a SegmentSource's (width, value) rows, a width in the samples or
// seconds its time mode reads. Empty for a node there is not, or a name its
// type has no such shape under (a Shaper's is shaper_shape's).
std::vector<Point> points_of(const Patch&, std::string_view node, std::string_view which);
// Writes the shape `which` whole. A CurveNode's knots are written in order of
// x (a stable sort: knots of one x keep their order). A SegmentSource's widths
// are 0 or more; while its timeMode is auto, the mode is written as what the
// rows read as before this edit (seconds when the first width was under 1,
// else samples), so an edit never moves the shape between the two. Every
// coordinate finite. Refused on a Shaper: its shape is set_shaper_shape's.
Change set_points(Patch&, std::string_view node, std::string_view which, const std::vector<Point>& points);

// How a Shaper's segment runs from its left point to the next: as the
// node's smoothness gives it (not bent), or bent as a ramp of this kind and
// power. The kinds are the engine's ramps, in their order.
enum class BendRamp { Linear, Expo, InverseExpo, Sine, Hold };
struct Bend {
  bool bent{false};
  BendRamp ramp{BendRamp::Linear};
  float power{2.0f};
};
// A Shaper's whole shape: curve A, and curve B when it morphs (empty when
// not); each curve's bends, one per segment, or none when none is bent.
struct ShaperShape {
  std::vector<Point> a, b;
  std::vector<Bend> bendsA, bendsB;
};
// A Shaper's shape as the record holds it; empty for a node that is no Shaper.
ShaperShape shaper_shape(const Patch&, std::string_view node);
// Writes a Shaper's shape whole. Each curve is given in order of x (each x
// at or above the one before) and refused otherwise, in words that name the
// curve and the point: nothing is reordered, so a bend stays on its segment
// and a point of A on its partner in B. Curve A at least two points; curve B empty or exactly as many points as A; a
// curve's bends one per segment or none, and written as none when none is
// bent (as the engine keeps them); a curve B with no points has no bends.
// Where both curves have bends, each segment bends alike on both, but for
// Expo against InverseExpo (the morph's one signed-curvature axis); a pair
// that does not is refused. Every coordinate and power finite.
Change set_shaper_shape(Patch&, std::string_view node, const ShaperShape& shape);

// The Envelope's presets by name, in the engine's order: ar, as, asr, ads,
// adr, adsr.
std::vector<std::string> envelope_presets();
// An Envelope's eight stage columns and its timeMode as the preset lays them
// out with its own defaults; nothing else of the node changes.
Change set_envelope_preset(Patch&, std::string_view node, std::string_view preset);

} // namespace mforce
