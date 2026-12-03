// The panel's Curve, Segment and Shaper by the mouse and the keys: the mode
// and interp combos, a typed knot that changes the order, "x" and its
// absence, "+ point", the expression rows; a Segment's typed width and value,
// " x ", " + point "; a Shaper's typed point, "x" and "+ point" on both
// curves; a double-click on each preview. After each, what must still hold.
#include <cstdio>
#include <string>
#include <vector>
#include "mforce/ui_control/shapes.h"
#include "mforce/ui_control/tables.h"
#include "mforce/ui_model/open_patch.h"
#include "panel_bench.h"

using namespace panel_bench;

void run_panel_curve_tests() {
  std::printf("panel: the Curve's knots, combos, x and + point, and the double-click\n");
  Bench b("c");
  REQUIRE(b.shown("cell:x.1"));
  CHECK(!b.e.area("delete:knots.0") && !b.e.area("cell:x.2"));   // two knots: no x
  std::size_t before = steps(b.s);
  REQUIRE(b.click("add:knots"));                                   // (2, 1)
  b.e.frames(2);
  CHECK(points_of(b.s.open.patch, "c", "knots").size() == 3 && b.e.area("delete:knots.0") && steps(b.s) == before + 1);
  REQUIRE(b.type("cell:x.0", "1.5"));                              // the knot (0, 0) moves past (1, 1)
  const auto k = points_of(b.s.open.patch, "c", "knots");
  REQUIRE(k.size() == 3);
  CHECK(k[0].x == 1.0f && k[1].x == 1.5f && k[1].y == 0.0f && k[2].x == 2.0f && steps(b.s) == before + 2 && holds(b.s));
  b.e.frames(2);
  REQUIRE(b.click("delete:knots.2"));
  CHECK(points_of(b.s.open.patch, "c", "knots").size() == 2 && steps(b.s) == before + 3 && holds(b.s));
  b.e.frames(2);
  CHECK(!b.e.area("delete:knots.0") && !b.e.area("cell:y.2"));
  REQUIRE(b.choose("combo:interp", "logx"));
  CHECK(node_of(b.s, "c")->settings.at("interp") == 1.0f && steps(b.s) == before + 4 && holds(b.s));
  b.e.settle();
  REQUIRE(b.shown("plot:curve"));
  REQUIRE(b.e.double_click_on("plot:curve"));
  CHECK(b.s.shape.node == "c");
}

void run_panel_expression_tests() {
  std::printf("panel: the Curve's expression rows: the mode's seed row, a typed x, x and + point\n");
  Bench b("c");
  std::size_t before = steps(b.s);
  REQUIRE(b.choose("combo:mode", "expressions"));
  CHECK(node_of(b.s, "c")->settings.at("mode") == 1.0f && column(b.s, "c", "exprX") == (std::vector<float>{100.0f}) &&
        steps(b.s) == before + 1 && holds(b.s));
  b.e.frames(2);
  CHECK(b.e.area("cell:exprX.0") && !b.e.area("delete:exprKnots.0") && !b.e.area("cell:exprX.1"));
  REQUIRE(b.click("add:exprKnots"));                               // a copy of the last, x doubled: 200
  b.e.frames(2);
  REQUIRE(b.type("cell:exprX.0", "300"));                          // past the other: in order after the commit
  CHECK(column(b.s, "c", "exprX") == (std::vector<float>{200.0f, 300.0f}) && steps(b.s) == before + 3 && holds(b.s));
  REQUIRE(b.type("cell:exprA.1", "2"));
  CHECK(column(b.s, "c", "exprA")[1] == 2.0f && steps(b.s) == before + 4);
  b.e.frames(2);
  REQUIRE(b.click("delete:exprKnots.0"));
  CHECK(column(b.s, "c", "exprX") == (std::vector<float>{300.0f}) && steps(b.s) == before + 5 && holds(b.s));
  b.e.frames(2);
  CHECK(!b.e.area("delete:exprKnots.0") && b.e.area("plot:curve"));
}

void run_panel_segment_tests() {
  std::printf("panel: the Segment's typed width and value, x, + point, and the double-click\n");
  Bench b("seg");
  REQUIRE(b.shown("cell:width.1"));
  CHECK(!b.e.area("cell:width.2"));
  std::size_t before = steps(b.s);
  REQUIRE(b.type("cell:width.0", "0.75"));
  auto rows = points_of(b.s.open.patch, "seg", "values");
  CHECK(rows[0].x == 0.75f && steps(b.s) == before + 1 && holds(b.s));
  CHECK(node_of(b.s, "seg")->settings.at("timeMode") == 2.0f);    // read as seconds: kept so
  REQUIRE(b.type("cell:value.1", "20"));                           // the panel holds a value to -10..10
  CHECK(points_of(b.s.open.patch, "seg", "values")[1].y == 10.0f && steps(b.s) == before + 2 && holds(b.s));
  REQUIRE(b.click("add:values"));
  CHECK(points_of(b.s.open.patch, "seg", "values").size() == 3 && steps(b.s) == before + 3);
  b.e.frames(2);
  REQUIRE(b.click("delete:values.0"));
  rows = points_of(b.s.open.patch, "seg", "values");
  CHECK(rows.size() == 2 && rows[0].x == 0.25f && steps(b.s) == before + 4 && holds(b.s));
  CHECK(node_of(b.s, "seg")->settings.at("timeMode") == 2.0f);
  b.e.settle();
  REQUIRE(b.shown("plot:segment"));
  REQUIRE(b.e.double_click_on("plot:segment"));
  CHECK(b.s.shape.node == "seg");
}

void run_panel_shaper_tests() {
  std::printf("panel: the Shaper's typed point, x and + point on both curves, and the double-click\n");
  Bench b("sh");
  REQUIRE(b.shown("cell:By.2"));
  CHECK(!b.e.area("cell:Ax.3") && !b.e.area("cell:Bx.3"));
  std::size_t before = steps(b.s);
  REQUIRE(b.type("cell:Ay.0", "-0.5"));
  CHECK(shaper_shape(b.s.open.patch, "sh").a[0].y == -0.5f && steps(b.s) == before + 1 && holds(b.s));
  REQUIRE(b.type("cell:Bx.1", "0.25"));
  CHECK(shaper_shape(b.s.open.patch, "sh").b[1].x == 0.25f && steps(b.s) == before + 2 && holds(b.s));
  REQUIRE(b.click("delete:values.1"));
  ShaperShape sh = shaper_shape(b.s.open.patch, "sh");
  CHECK(sh.a.size() == 2 && sh.b.size() == 2 && steps(b.s) == before + 3 && holds(b.s));
  b.e.frames(2);
  CHECK(!b.e.area("delete:values.0") && !b.e.area("cell:Ax.2"));   // two points: no x
  REQUIRE(b.click("add:values"));
  sh = shaper_shape(b.s.open.patch, "sh");
  CHECK(sh.a.size() == 3 && sh.b.size() == 3 && steps(b.s) == before + 4 && holds(b.s));
  b.e.settle();
  REQUIRE(b.shown("plot:shaper"));
  REQUIRE(b.e.double_click_on("plot:shaper"));
  CHECK(b.s.shape.node == "sh");
}

void run_panel_expression_form_tests() {
  std::printf("panel: an expression row's form box, \"a*x^p\" picked by the mouse\n");
  Bench b("c");
  REQUIRE(b.choose("combo:mode", "expressions"));
  b.e.frames(2);
  const std::size_t before = steps(b.s);
  CHECK(column(b.s, "c", "exprForm") == (std::vector<float>{0.0f}));
  REQUIRE(b.choose("combo:exprForm.0", "a*x^p"));
  CHECK(column(b.s, "c", "exprForm") == (std::vector<float>{1.0f}) && steps(b.s) == before + 1 && holds(b.s));
  CHECK(column(b.s, "c", "exprX").size() == 1 && column(b.s, "c", "exprA").size() == 1 && column(b.s, "c", "exprB").size() == 1);
}

void run_panel_wired_words_tests() {
  std::printf("panel: the Segment preview of piano_seg's Hammer says its wired width stands at its default\n");
  {
    OpenPatch o = open_patch("patches/library/keys/acoustic_piano/piano_seg.json");
    REQUIRE(o.patch.graph.nodes.size() > 0);
    Bench b("Hammer", o.patch);
    REQUIRE(node_of(b.s, "Hammer") && node_of(b.s, "Hammer")->wires.count("width"));
    REQUIRE(b.shown("plot:segment"));
    b.e.frames(2);
    CHECK(b.e.area("words:segment").has_value());
    CHECK(wired_default_words(*node_of(b.s, "Hammer"), {"width", "gap"}).find("drawn with 'width' at its default") == 0);
  }                                                                  // one headless editor at a time
  Bench plain("seg");
  REQUIRE(plain.shown("plot:segment"));
  CHECK(!plain.e.area("words:segment").has_value());
}
