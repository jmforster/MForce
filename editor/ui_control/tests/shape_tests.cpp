// The shape editor's state and gestures (shapes.h): the window opened,
// followed and closed; points inserted, dragged and deleted; a Shaper's
// bends, presets, identity and morph; the pulse train; the read-only limit;
// the view; and what is drawn beside the points, asked of the engine.
#include "mforce/testing/check.h"
#include "mforce/patch/preview.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/edits.h"
#include "mforce/ui_control/shapes.h"
#include "mforce/ui_control/wiring.h"
#include "shape_fixture.h"
#include <cmath>
#include <string>
#include <vector>

using namespace mforce;
using namespace mforce::ui;
using namespace control_fixture;
using namespace shape_fixture;

namespace {

// What every shape gesture leaves: the record whole, the window naming a
// node of a shape type, a held point inside the shape.
void holds(const Session& s) {
  CHECK(whole(s));
  if (s.shape.node.empty()) return;
  const Node* n = node_of(s, s.shape.node);
  CHECK(n != nullptr);
  CHECK(s.shape.held >= -1 && s.shape.held < int(shape_points(s).size()));
}

}  // namespace

void run_shape_window_tests() {
  Session s;
  start(s, shapes_patch());
  open_shape(s, "osc");
  CHECK(s.shape.node.empty());
  open_shape(s, "c");
  CHECK(s.shape.which == "knots" && !s.shape.logX);
  CHECK(shape_title(s) == "Shape \xE2\x80\x94 c");
  CHECK(s.shape.x0 < 0.0f && s.shape.x1 > 1.0f);   // fitted: 8% either side
  rename(s, "c", "c2");
  CHECK(s.shape.node == "c2");
  undo(s);                                         // c2 is gone again: the window closes
  CHECK(s.shape.node.empty());
  edit_setting(s, "c", "interp", 2.0f);
  open_shape(s, "c");
  CHECK(s.shape.logX && s.shape.x0 > 0.0f);
  const float span = s.shape.x1 - s.shape.x0;
  zoom_shape(s, 1.0f, true, Point{0, 0});
  CHECK(std::fabs(s.shape.x1 - s.shape.x0 - span) < 1e-6f);   // vertical: x untouched
  open_shape(s, "seg");
  CHECK(s.shape.which == "values" && s.shape.x0 < 0.0f);
  const float w = s.shape.x1 - s.shape.x0;
  zoom_shape(s, 1.0f, false, Point{0.3f, 0});
  CHECK(std::fabs((s.shape.x1 - s.shape.x0) - w / 1.18f) < 1e-5f);
  pan_shape(s, Vec2{100, 0}, Vec2{100, 100});
  delete_these(s, {}, {"seg"});
  CHECK(s.shape.node.empty());
}

void run_shape_point_tests() {
  Session s;
  start(s, shapes_patch());
  open_shape(s, "seg");
  CHECK(shape_points(s).size() == 2 && shape_points(s)[1].x == 0.75f);   // absolute from (0, 0)
  const std::size_t steps0 = steps(s);
  insert_point(s, Point{0.6f, 5.0f});
  CHECK(s.shape.held == 1);
  for (int f = 1; f <= 5; ++f) move_point(s, 1, Point{0.6f + 0.01f * float(f), 0.5f}, false);
  end_gesture(s);
  CHECK(steps(s) == steps0 + 1);                   // the insert and its drag: one step
  CHECK(shape_points(s)[1].y == 0.5f);
  CHECK(node_of(s, "seg")->settings.at("timeMode") == 2.0f);   // still seconds
  holds(s);
  move_point(s, 1, shape_points(s)[1], false);     // to where it is: nothing written
  end_gesture(s);
  CHECK(steps(s) == steps0 + 1);
  move_point(s, 1, Point{5.0f, 0.0f}, false);      // held before its right neighbour
  end_gesture(s);
  CHECK(shape_points(s)[1].x < shape_points(s)[2].x);
  delete_point(s, 0);
  delete_point(s, 0);
  CHECK(shape_points(s).size() == 1);
  delete_point(s, 0);                              // a Segment keeps one point
  CHECK(shape_points(s).size() == 1);
  holds(s);
  undo(s);
  holds(s);
}

void run_shaper_shape_window_tests() {
  Session s;
  start(s, shapes_patch());
  open_shape(s, "sh");
  add_morph(s);
  CHECK(s.shape.showB && shaper_shape(s.open.patch, "sh").b.size() == 2);
  insert_point(s, Point{0.5f, 0.9f});
  end_gesture(s);
  const ShaperShape shape = shaper_shape(s.open.patch, "sh");
  CHECK(shape.a.size() == 3 && shape.b.size() == 3);
  holds(s);
  move_point(s, 1, Point{0.0f, 0.0f}, true);      // the tail slides, held within 2
  move_point(s, 1, Point{1.9f, 0.0f}, true);
  end_gesture(s);
  CHECK(shape_points(s).back().x <= 2.0f);
  holds(s);
  bend_segment(s, 0, 0.0f);
  CHECK(shaper_shape(s.open.patch, "sh").bendsA[0].ramp == BendRamp::Expo);   // born straight
  bend_segment(s, 0, 10.0f);
  end_gesture(s);
  CHECK(std::fabs(segment_curvature(s, 0) - 4.32f) < 1e-4f);
  CHECK(shaper_shape(s.open.patch, "sh").bendsA[0].ramp == BendRamp::InverseExpo);
  holds(s);
  reset_bend(s, 0);
  CHECK(shaper_shape(s.open.patch, "sh").bendsA.empty());
  ask_shape_confirm(s, ShapeConfirm::RemoveMorph);
  answer_shape_confirm(s, false);
  CHECK(!shaper_shape(s.open.patch, "sh").b.empty());
  ask_shape_confirm(s, ShapeConfirm::RemoveMorph);
  answer_shape_confirm(s, true);
  CHECK(shaper_shape(s.open.patch, "sh").b.empty() && !s.shape.showB);
  holds(s);
  ask_shape_confirm(s, ShapeConfirm::Clear);
  answer_shape_confirm(s, true);
  CHECK(shaper_shape(s.open.patch, "sh").a.size() == 2);
}

// Each preset's count and first and last points, as the presets were drawn.
void run_shaper_preset_tests() {
  Session s;
  start(s, shapes_patch());
  open_shape(s, "sh");
  struct Want { const char* name; std::size_t count; Point first, last; };
  const Want wants[] = {{"bow", 16, {-1, -0.40f}, {1, 0.40f}},       {"reed1", 17, {-1, -1.44f}, {1, 0}},
                        {"reed2", 16, {-1, -1.44f}, {1, 0}},         {"lip", 11, {-1, -0.32f}, {1, 1}},
                        {"jet", 15, {-1, -0.84f}, {1, 0.84f}},        {"hard", 2, {-0.52f, -0.60f}, {0.52f, 0.60f}},
                        {"sine", 13, {-1, 0}, {1, 0}},                {"saw", 4, {-1, -1}, {1, 1}},
                        {"triangle", 5, {-1, 0}, {1, 0}}};
  CHECK(shaper_presets().size() == 9);
  for (const auto& w : wants) {
    shaper_preset(s, w.name);
    const auto pts = shape_points(s);
    REQUIRE(pts.size() == w.count);
    CHECK(pts.front().x == w.first.x && pts.front().y == w.first.y);
    CHECK(pts.back().x == w.last.x && pts.back().y == w.last.y);
    holds(s);
  }
  shaper_preset(s, "reed2");
  const ShaperShape r = shaper_shape(s.open.patch, "sh");
  CHECK(r.bendsA.size() == 15 && r.bendsA[14].bent && r.bendsA[14].ramp == BendRamp::Hold);
}

void run_pulse_and_limit_tests() {
  Session s;
  start(s, shapes_patch());
  open_shape(s, "seg");
  const std::size_t steps0 = steps(s);
  make_pulse_train(s, PulseTrain{});
  CHECK(steps(s) == steps0 + 1);
  CHECK(shape_points(s).size() == 23);             // 2 for the first pulse, 3 for each after
  CHECK(node_of(s, "seg")->settings.at("timeMode") == 1.0f);
  CHECK(shape_points(s).size() == pulse_train_points(PulseTrain{}).size());
  holds(s);
  std::vector<Point> many;
  for (int k = 0; k < 520; ++k) many.push_back(Point{1, 0});
  (void)set_points(s.open.patch, "seg", "values", many);
  CHECK(shape_read_only(s));
  const Patch before = s.open.patch;
  insert_point(s, Point{3, 0});
  CHECK(s.open.patch == before);
  CHECK(s.status == "520 points \xE2\x80\x94 too dense to edit; regenerate instead (read-only)");
  fit_shape(s);                                    // the view still moves
  CHECK(s.shape.x1 > 500.0f);
}

void run_shape_trace_tests() {
  Session s;
  Patch p = shapes_patch();
  ShaperShape morph = shaper_shape(p, "sh");
  morph.b = {{-1, 1}, {1, -1}};
  (void)set_shaper_shape(p, "sh", morph);
  (void)set_value(p, "sh", "morph", 0.5f);
  (void)set_value(p, "seg", "valVarPct", 0.3f);
  start(s, p);
  const std::vector<float> xs = {-0.5f, 0.0f, 0.5f};
  open_shape(s, "sh");
  CHECK(shape_curve(s, xs).ys == curve_values(s.open.patch, "sh", xs, {{"morph", 0.0f}}));
  CHECK(other_curve(s, xs).ys == curve_values(s.open.patch, "sh", xs, {{"morph", 1.0f}}));
  CHECK(blend_curve(s, xs).ys == curve_values(s.open.patch, "sh", xs));
  wire(s, PinEnd{PinEnd::Kind::Output, "env", {}}, PinEnd{PinEnd::Kind::Input, "sh", "morph"});
  const ShapeTrace wiredBlend = blend_curve(s, xs);
  CHECK(wiredBlend.ys.empty());
  CHECK(wiredBlend.why == "the blend is not drawn: 'morph' is fed by a wire: its value is known only in a render");
  open_shape(s, "seg");
  const SegmentTraces t = segment_traces(s, 64);
  CHECK(t.passes.size() == 4 && t.passes[1] != t.passes[0]);
  CHECK(t.length == 0.75f);
  s.shape.showVariance = false;
  CHECK(segment_traces(s, 64).passes.size() == 1);
}

void run_shape_window_state_tests() {
  Session s;
  Patch p = shapes_patch();
  (void)set_value(p, "seg", "valVarPct", 0.3f);
  (void)set_value(p, "seg", "amplitude", 2.0f);
  start(s, p);
  open_shape(s, "seg");
  const std::size_t before = s.open.history.past.size();
  const int changes = s.changes;
  hold_point(s, 1);
  CHECK(s.shape.held == 1);
  hold_point(s, 2);                                   // the shape has two points: nothing
  CHECK(s.shape.held == 1);
  hold_bend(s, 0);                                    // a Segment has no bends
  CHECK(s.shape.heldBend == -1);
  let_go_shape(s);
  CHECK(s.shape.held == -1 && s.shape.heldBend == -1);
  set_shape_log_x(s, true);
  CHECK(s.shape.logX && s.shape.x0 == 1e-3f);         // fitted from 0, so moved off it
  set_shape_log_x(s, false);
  CHECK(!s.shape.logX && s.shape.x0 == 1e-3f);
  PulseTrain train;
  train.pulses = 3;
  set_pulse_train(s, train);
  show_variance(s, false);
  CHECK(s.shape.pulse.pulses == 3 && !s.shape.showVariance);
  CHECK(s.open.history.past.size() == before && s.changes == changes);   // none of it a step
  show_variance(s, true);
  const SegmentTraces t = segment_traces(s, 32);
  CHECK(t.lengths.size() == 4 && t.lengths[0] == t.length && t.seconds);
  CHECK(t.passes[0] == segment_shape(s.open.patch, "seg", 32, 0, {{"amplitude", 1.0f}}).values);   // over the points
  make_pulse_train_new_seed(s, train);
  CHECK(s.open.history.past.size() == before + 1 && s.shape.pulse.seed <= 0x7fffffffu);
  const std::vector<Point> made = shape_points(s), want = pulse_train_points(s.shape.pulse);
  CHECK(made.size() == want.size() && made.back().x == want.back().x && made.back().y == want.back().y);
  CHECK(!segment_traces(s, 32).seconds);              // the train's time mode: samples
  open_shape(s, "sh");
  hold_bend(s, 0);
  CHECK(s.shape.heldBend == 0);
  hold_bend(s, 1);                                    // the identity has one segment
  CHECK(s.shape.heldBend == 0);
  holds(s);
}

// An Undo or a Redo lets go of the held point and bend: an index kept across
// it may name another point.
void run_shape_undo_lets_go_tests() {
  Session s;
  start(s, shapes_patch());
  open_shape(s, "seg");
  insert_point(s, Point{0.6f, 0.5f});                 // the button still down: held
  CHECK(s.shape.held == 1 && shape_points(s).size() == 3);
  undo(s);
  CHECK(s.shape.held == -1 && s.shape.heldBend == -1 && shape_points(s).size() == 2);
  hold_point(s, 1);
  redo(s);
  CHECK(s.shape.held == -1 && shape_points(s).size() == 3);
  holds(s);
  open_shape(s, "sh");
  bend_segment(s, 0, 10.0f);
  CHECK(s.shape.heldBend == 0);
  undo(s);
  CHECK(s.shape.heldBend == -1 && s.shape.held == -1);
  holds(s);
}

// Every drawing that stands a wired pin at its default says so: the
// Segment's width and gap, the Shaper's morph and smoothness.
void run_shape_wired_words_tests() {
  Session s;
  Patch p = shapes_patch();
  (void)set_value(p, "seg", "valVarPct", 0.3f);
  start(s, p);
  const auto words = [](const char* pin) {
    return std::string("drawn with '") + pin + "' at its default: '" + pin + "' is fed by a wire: its value is known only in a render";
  };
  open_shape(s, "seg");
  CHECK(segment_traces(s, 32).why.empty() && wired_default_words(*node_of(s, "seg"), {"width", "gap"}).empty());
  wire(s, PinEnd{PinEnd::Kind::Output, "env", {}}, PinEnd{PinEnd::Kind::Input, "seg", "width"});
  CHECK(segment_traces(s, 32).why == words("width"));
  CHECK(segment_traces(s, 32).passes.size() == 4);          // the ghosts still drawn: their pins hold numbers
  wire(s, PinEnd{PinEnd::Kind::Output, "env", {}}, PinEnd{PinEnd::Kind::Input, "seg", "gap"});
  CHECK(segment_traces(s, 32).why == words("width") + "\n" + words("gap"));
  CHECK(wired_default_words(*node_of(s, "seg"), {"width", "gap"}) == words("width") + "\n" + words("gap"));
  wire(s, PinEnd{PinEnd::Kind::Output, "env", {}}, PinEnd{PinEnd::Kind::Input, "seg", "valVarPct"});
  CHECK(segment_traces(s, 32).why == words("width") + "\n" + words("gap") +
                                         "\nthe variance is not drawn: 'valVarPct' is fed by a wire: its value is known only in a render");
  const Node& sh = *node_of(s, "sh");
  CHECK(wired_default_words(sh, {"morph", "smoothness"}).empty());
  wire(s, PinEnd{PinEnd::Kind::Output, "env", {}}, PinEnd{PinEnd::Kind::Input, "sh", "morph"});
  CHECK(wired_default_words(*node_of(s, "sh"), {"morph", "smoothness"}) == words("morph"));
  wire(s, PinEnd{PinEnd::Kind::Output, "env", {}}, PinEnd{PinEnd::Kind::Input, "sh", "smoothness"});
  CHECK(wired_default_words(*node_of(s, "sh"), {"morph", "smoothness"}) == words("morph") + "\n" + words("smoothness"));
  open_shape(s, "sh");
  const std::vector<float> xs = {-0.5f, 0.5f};
  CHECK(shape_curve(s, xs).why == words("smoothness"));
}
