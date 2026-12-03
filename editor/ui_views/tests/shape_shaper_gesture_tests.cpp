// The shape window's Shaper and Segment by the mouse: a segment's line
// right-clicked and dragged (bent, on both curves while it morphs), a dot
// dragged and right-clicked, "Clear overrides", each preset, "Clear",
// "Add Morph", "A" and "B", "Remove Morph", each box's two answers; the
// pulse train's "Generate (new seed)" and "Reuse seed", "Show variance".
// After each, what must still hold.
#include <cstdio>
#include <string>
#include <vector>
#include "shape_bench.h"

using namespace shape_bench;

namespace {

bool bent(const Session& s, bool curveB, std::size_t segment) {
  const ShaperShape sh = shaper_shape(s.open.patch, "sh");
  const std::vector<Bend>& b = curveB ? sh.bendsB : sh.bendsA;
  return segment < b.size() && b[segment].bent;
}

// A box asked by `button`, answered first "Cancel" (nothing changes), then
// `yes` (one step).
void both_answers(ShapeBench& b, const std::string& button, const std::string& yes) {
  const std::size_t before = steps(b.s);
  const Patch kept = b.s.open.patch;
  REQUIRE(b.e.click_on("shape:" + button));
  b.e.frames(2);
  REQUIRE(b.e.click_on("shape:box:Cancel"));
  CHECK(b.s.open.patch == kept && steps(b.s) == before && b.s.shape.confirm == ShapeConfirm::None);
  b.e.frames(2);
  REQUIRE(b.e.click_on("shape:" + button));
  b.e.frames(2);
  REQUIRE(b.e.click_on("shape:box:" + yes));
  CHECK(steps(b.s) == before + 1 && b.s.shape.confirm == ShapeConfirm::None && shape_holds(b.s));
  b.e.frames(2);
}

}  // namespace

void run_shape_bend_tests() {
  std::printf("shape window: a segment bent and swept by the right button, a dot swept and reset, on both curves\n");
  ShapeBench b("sh");                                               // morphing: A shown
  std::size_t before = steps(b.s);
  b.e.right_click_at(b.centre("shape:segment:0"));
  CHECK(bent(b.s, false, 0) && bent(b.s, true, 0) && segment_curvature(b.s, 0) == 0.0f);
  CHECK(steps(b.s) == before + 1 && b.s.shape.heldBend == -1 && shape_holds(b.s));
  b.e.frames(2);
  const Vec2 from = b.centre("shape:segment:1");
  b.e.right_drag(from, Vec2{from.x, from.y - 66.0f});               // up: bulging up, about +1 past the drag threshold
  CHECK(bent(b.s, false, 1) && bent(b.s, true, 1) && segment_curvature(b.s, 1) > 0.5f);
  CHECK(steps(b.s) == before + 2 && shape_holds(b.s));
  b.e.frames(2);
  const float swept = segment_curvature(b.s, 1);
  const Vec2 dot = b.centre("shape:dot:1");
  b.e.drag(dot, Vec2{dot.x, dot.y + 126.0f});                       // down by two: the other way
  CHECK(segment_curvature(b.s, 1) < swept - 1.5f && steps(b.s) == before + 3 && shape_holds(b.s));
  CHECK(undo_holds(b) && segment_curvature(b.s, 1) == swept);
  b.e.frames(2);
  b.e.right_click_at(b.centre("shape:dot:1"));
  CHECK(!bent(b.s, false, 1) && !bent(b.s, true, 1) && bent(b.s, false, 0) && shape_holds(b.s));
  b.e.frames(2);
  both_answers(b, "Clear overrides", "Clear");
  CHECK(!bent(b.s, false, 0) && !bent(b.s, true, 0) && !b.e.area("shape:Clear overrides"));
}

void run_shape_preset_tests() {
  std::printf("shape window: each preset, Clear and its two answers\n");
  ShapeBench b("sh", single_shaper_patch());
  const std::vector<std::size_t> counts = {16, 17, 16, 11, 15, 2, 13, 4, 5};
  const std::vector<std::string> names = shaper_presets();
  REQUIRE(names.size() == counts.size());
  for (std::size_t k = 0; k < names.size(); ++k) {
    const std::size_t before = steps(b.s);
    REQUIRE(b.e.click_on("shape:Preset"));
    b.e.frames(2);
    b.e.wheel_at(b.centre("shape:item:" + names[0]), -float(k));   // the box shows eight: the later ones scrolled to
    REQUIRE(b.e.click_on("shape:item:" + names[k]));
    CHECK(shaper_shape(b.s.open.patch, "sh").a.size() == counts[k] && steps(b.s) == before + 1 && shape_holds(b.s));
    b.e.settle();
  }
  CHECK(undo_holds(b) && shaper_shape(b.s.open.patch, "sh").a.size() == counts[counts.size() - 2]);
  b.e.frames(2);
  both_answers(b, "Clear", "Clear");
  const ShaperShape sh = shaper_shape(b.s.open.patch, "sh");
  CHECK(sh.a.size() == 2 && sh.a[0].x == -1.0f && sh.a[0].y == -1.0f && sh.a[1].x == 1.0f && sh.a[1].y == 1.0f);
}

void run_shape_morph_tests() {
  std::printf("shape window: Add Morph, A and B, Remove Morph and its two answers\n");
  ShapeBench b("sh", single_shaper_patch());
  const std::size_t before = steps(b.s);
  REQUIRE(b.e.click_on("shape:Add Morph"));
  ShaperShape sh = shaper_shape(b.s.open.patch, "sh");
  CHECK(sh.b.size() == sh.a.size() && same(sh.a, sh.b) && b.s.shape.showB && steps(b.s) == before + 1);
  CHECK(shape_holds(b.s));
  b.e.frames(2);
  REQUIRE(b.e.click_on("shape:A"));
  CHECK(!b.s.shape.showB && steps(b.s) == before + 1);
  b.e.frames(2);
  REQUIRE(b.e.click_on("shape:B"));
  CHECK(b.s.shape.showB);
  b.e.frames(2);
  b.e.click_at(b.pixel(Point{0.5f, -0.5f}));                        // a point on B, and on A at the same share
  sh = shaper_shape(b.s.open.patch, "sh");
  CHECK(sh.b.size() == 4 && sh.a.size() == 4 && steps(b.s) == before + 2 && shape_holds(b.s));
  b.e.settle();
  both_answers(b, "Remove Morph", "Remove");
  sh = shaper_shape(b.s.open.patch, "sh");
  CHECK(sh.b.empty() && sh.a.size() == 4 && near(sh.a[2].y, -0.5f, 0.05f) && !b.s.shape.showB);   // B kept as A
  CHECK(undo_holds(b) && shaper_shape(b.s.open.patch, "sh").b.size() == 4);
}

void run_shape_generator_tests() {
  std::printf("shape window: the pulse train, a new seed and the same; Show variance\n");
  ShapeBench b("seg");
  const std::size_t before = steps(b.s);
  REQUIRE(b.e.click_on("shape:Generate"));
  b.e.frames(2);
  REQUIRE(b.e.click_on("shape:Generate (new seed)"));
  const std::vector<Point> made = shape_points(b.s);
  CHECK(same(made, pulse_train_points(b.s.shape.pulse)) && steps(b.s) == before + 1 && shape_holds(b.s, 1.0f));
  b.e.settle();
  PulseTrain train = b.s.shape.pulse;
  train.pulses = 4;                                                 // as if the field were typed
  set_pulse_train(b.s, train);
  b.e.frames(2);
  REQUIRE(b.e.click_on("shape:Reuse seed"));
  CHECK(same(shape_points(b.s), pulse_train_points(train)) && b.s.shape.pulse.seed == train.seed);
  CHECK(shape_points(b.s).size() < made.size() && steps(b.s) == before + 2);
  CHECK(shape_holds(b.s, 1.0f));
  b.e.settle();
  REQUIRE(b.e.click_on("shape:Show variance"));
  CHECK(!b.s.shape.showVariance && steps(b.s) == before + 2);
  b.e.frames(2);
  REQUIRE(b.e.click_on("shape:Show variance"));
  CHECK(b.s.shape.showVariance && shape_holds(b.s, 1.0f));
  CHECK(undo_holds(b, 1.0f) && undo_holds(b, 0.0f) && shape_points(b.s).size() == 2);
}

void run_shape_generator_fields_tests() {
  std::printf("shape window: the pulse train's fields typed into, then Reuse seed\n");
  ShapeBench b("seg");
  const std::size_t before = steps(b.s);
  REQUIRE(b.e.click_on("shape:Generate"));
  b.e.frames(2);
  REQUIRE(b.e.ctrl_click_on("shape:pulse:pulses"));                // Ctrl and a click: the field takes typing
  b.e.press_key("A", false, true);
  b.e.type_text("3");
  b.e.press_key("Enter");
  b.e.settle();
  REQUIRE(b.e.ctrl_click_on("shape:pulse:width"));
  b.e.press_key("A", false, true);
  b.e.type_text("25");
  b.e.press_key("Enter");
  CHECK(b.s.shape.pulse.pulses == 3 && b.s.shape.pulse.width == 25.0f && steps(b.s) == before);   // the fields write nothing
  b.e.settle();
  REQUIRE(b.e.click_on("shape:Reuse seed"));
  const std::vector<Point> made = shape_points(b.s);
  CHECK(made.size() == 8 && same(made, pulse_train_points(b.s.shape.pulse)));   // 2 for the first pulse, 3 for each after
  CHECK(made.size() == 8 && made[0].x >= 22.5f && made[0].x <= 27.5f);         // the first side: 25, jittered by 10%
  CHECK(steps(b.s) == before + 1 && shape_holds(b.s, 1.0f));
}
