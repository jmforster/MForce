// The tables of tables.h: a cell held to its column, rows added and
// removed, the Envelope's preset, a Curve's knots and expression rows, a
// Segment's rows, an ExplicitPartials' mirror while evolve is off, a
// Shaper's points; after each, the record whole and one step.
#include "mforce/testing/check.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/edits.h"
#include "mforce/ui_control/tables.h"
#include "shape_fixture.h"
#include <string>
#include <vector>

using namespace mforce;
using namespace mforce::ui;
using namespace control_fixture;
using namespace shape_fixture;

namespace {

const std::vector<float>& col(const Session& s, const char* node, const char* column) {
  return node_of(s, node)->arrays.at(column);
}

// One call of `edit` made exactly one step and left the record whole.
template <class Edit>
void one_step(Session& s, Edit edit) {
  const std::size_t before = steps(s);
  edit();
  end_gesture(s);
  CHECK(steps(s) == before + 1);
  CHECK(whole(s));
}

// A refused call changed nothing and its sentence is in status.
template <class Edit>
void refused(Session& s, Edit edit, const std::string& words) {
  const Patch before = s.open.patch;
  edit();
  end_gesture(s);
  if (s.status != words) std::printf("  got  %s\n  want %s\n", s.status.c_str(), words.c_str());
  CHECK(s.status == words);
  CHECK(s.open.patch == before);
}

}  // namespace

void run_cell_tests() {
  Session s;
  start(s, shapes_patch());
  one_step(s, [&] { edit_cell(s, "env", "percent", 0, 2000.0f); });
  CHECK(col(s, "env", "percent")[0] == 1000.0f);   // the declared range
  one_step(s, [&] { edit_cell(s, "env", "type", 1, 7.6f); });
  CHECK(col(s, "env", "type")[1] == 4.0f);          // an index of the labels
  one_step(s, [&] { edit_setting(s, "ep", "evolve", 0.0f); });
  CHECK(col(s, "ep", "mult2") == col(s, "ep", "mult1"));
  one_step(s, [&] { edit_cell(s, "ep", "mult1", 3, 7.5f); });
  CHECK(col(s, "ep", "mult2")[3] == 7.5f);
  one_step(s, [&] { edit_cell(s, "fp", "gain", 0, 3.0f); });
  CHECK(col(s, "fp", "gain")[0] == 3.0f);
  refused(s, [&] { edit_cell(s, "env", "nope", 0, 1.0f); }, "node 'env' (Envelope): 'nope' is not an array of Envelope");
  refused(s, [&] { edit_cell(s, "c", "x", 0, 1.0f); }, "node 'c' (CurveNode): 'x' is edited as points, not as a cell");
}

void run_row_tests() {
  Session s;
  start(s, shapes_patch());
  const float lastEnd = col(s, "env", "endVal").back();
  one_step(s, [&] { add_row(s, "env", "stages"); });
  CHECK(col(s, "env", "startVal").back() == lastEnd);
  CHECK(col(s, "env", "percent").back() == 0.2f);
  CHECK(col(s, "env", "nominal").size() == 5);
  for (int k = 0; k < 5; ++k) one_step(s, [&] { remove_row(s, "env", "stages", 0); });
  CHECK(col(s, "env", "percent").empty());
  one_step(s, [&] { add_row(s, "env", "stages"); });
  CHECK(col(s, "env", "startVal")[0] == 0.0f);
  one_step(s, [&] { add_row(s, "fp", "peaks"); });
  CHECK(col(s, "fp", "frequency").back() == 1000.0f && col(s, "fp", "power").size() == 3);
  one_step(s, [&] { apply_envelope_preset(s, "env", "ar"); });
  CHECK(col(s, "env", "percent").size() == 2);
  refused(s, [&] { add_row(s, "env", "nope"); }, "node 'env' (Envelope): has no table 'nope'");
}

void run_curve_rows_tests() {
  Session s;
  start(s, shapes_patch());
  one_step(s, [&] { add_row(s, "c", "knots"); });
  CHECK(col(s, "c", "x") == (std::vector<float>{0, 1, 2}));
  CHECK(col(s, "c", "y").back() == 1.0f);
  one_step(s, [&] { edit_points(s, "c", "knots", {{0, 0}, {3, 1}, {2, 1}}); });
  CHECK(col(s, "c", "x") == (std::vector<float>{0, 2, 3}));   // the knots in order of x; 0 kept on a linear curve
  one_step(s, [&] { remove_row(s, "c", "knots", 1); });
  refused(s, [&] { remove_row(s, "c", "knots", 1); }, "node 'c' (CurveNode): a Curve keeps two knots");
  one_step(s, [&] { edit_setting(s, "c", "interp", 1.0f); });
  one_step(s, [&] { edit_points(s, "c", "knots", {{-1, 0}, {3, 1}}); });
  CHECK(col(s, "c", "x")[0] == 0.0001f);                       // a typed x held above 0 on a log interp
  Patch atZero = s.open.patch;
  (void)set_points(atZero, "c", "knots", {{0, 0}, {3, 1}});
  start(s, atZero);
  one_step(s, [&] { edit_points(s, "c", "knots", {{0, 0}, {3, 0.5f}}); });
  CHECK(col(s, "c", "x") == (std::vector<float>{0, 3}));      // the knot not typed stays at 0
  one_step(s, [&] { set_curve_mode(s, "c", 1); });
  CHECK(col(s, "c", "exprX") == std::vector<float>{100});
  CHECK(col(s, "c", "exprA") == std::vector<float>{1});
  one_step(s, [&] { add_row(s, "c", "exprKnots"); });
  CHECK(col(s, "c", "exprX") == (std::vector<float>{100, 200}));
  one_step(s, [&] { edit_cell(s, "c", "exprA", 1, 5.0f); });
  one_step(s, [&] { edit_cell(s, "c", "exprX", 1, 50.0f); });
  CHECK(col(s, "c", "exprX") == (std::vector<float>{50, 100}));
  CHECK(col(s, "c", "exprA") == (std::vector<float>{5, 1}));  // the rows moved whole
  one_step(s, [&] { remove_row(s, "c", "exprKnots", 0); });
  refused(s, [&] { remove_row(s, "c", "exprKnots", 0); }, "node 'c' (CurveNode): the expression rows keep one");
}

void run_segment_rows_tests() {
  Session s;
  start(s, shapes_patch());
  one_step(s, [&] { add_row(s, "seg", "values"); });
  CHECK(col(s, "seg", "values") == (std::vector<float>{0.5f, 1, 0.25f, 0, 0.25f, 0}));
  CHECK(node_of(s, "seg")->settings.at("timeMode") == 2.0f);   // read as seconds, kept so
  one_step(s, [&] { edit_points(s, "seg", "values", {{40, 20}, {-3, -1}}); });
  CHECK(col(s, "seg", "values") == (std::vector<float>{40, 10, 0, -1}));
  CHECK(node_of(s, "seg")->settings.at("timeMode") == 2.0f);
  one_step(s, [&] { remove_row(s, "seg", "values", 0); });
  refused(s, [&] { remove_row(s, "seg", "values", 0); }, "node 'seg' (SegmentSource): a SegmentSource keeps one row");
  Patch twelve = shapes_patch();
  (void)set_points(twelve, "seg", "values", {{0.5f, 12}, {0.25f, 0}});
  start(s, twelve);
  one_step(s, [&] { edit_points(s, "seg", "values", {{0.5f, 12}, {0.3f, 20}}); });
  CHECK(col(s, "seg", "values") == (std::vector<float>{0.5f, 12, 0.3f, 10}));   // row 1 typed and held; row 0 as it was
}

void run_shaper_rows_tests() {
  Session s;
  start(s, shapes_patch());
  one_step(s, [&] { add_row(s, "sh", "values"); });
  CHECK(col(s, "sh", "values") == (std::vector<float>{-1, -1, 0, 0, 1, 1}));   // on the curve: nothing changes
  one_step(s, [&] { edit_shaper_point(s, "sh", false, 1, Point{5, 9}); });
  CHECK(col(s, "sh", "values") == (std::vector<float>{-1, -1, 1, 2, 1, 1}));   // between its neighbours, within 2
  Patch p = s.open.patch;
  ShaperShape morph = shaper_shape(p, "sh");
  morph.b = morph.a;
  morph.bendsA = {Bend{true, BendRamp::Expo, 3}, Bend{}};
  morph.bendsB = morph.bendsA;
  (void)set_shaper_shape(p, "sh", morph);
  start(s, p);
  one_step(s, [&] { add_row(s, "sh", "values"); });
  CHECK(shaper_shape(s.open.patch, "sh").b.size() == 4);
  one_step(s, [&] { remove_row(s, "sh", "values", 1); });
  const ShaperShape after = shaper_shape(s.open.patch, "sh");
  CHECK(after.a.size() == 3 && after.b.size() == 3);
  CHECK(after.bendsA.size() == 2 && after.bendsA[0].bent);    // the left segment's bend kept
  one_step(s, [&] { remove_row(s, "sh", "values", 1); });
  refused(s, [&] { remove_row(s, "sh", "values", 0); }, "node 'sh' (Shaper): a Shaper's curve keeps two points");
}
