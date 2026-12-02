// The shape window's view by the mouse: the wheel (x about the mouse),
// Shift and the wheel (y), a middle drag (panned), each also on a shape too
// dense to edit, where a click adds nothing; "Fit" and "log x". After each,
// what must still hold; none is a step of the history.
#include <cstdio>
#include <string>
#include "shape_bench.h"

using namespace shape_bench;

namespace {

// The wheel, Shift and the wheel, a middle drag on `b`'s canvas: each moves
// the view as it should and writes nothing.
void look_around(ShapeBench& b) {
  const std::size_t before = steps(b.s);
  const ShapeView was = b.s.shape;
  const Vec2 at = b.centre("shape:point:1");
  b.e.wheel_at(at, 2.0f);
  const Vec2 still = b.pixel(shape_points(b.s)[1]);
  CHECK(b.s.shape.x1 - b.s.shape.x0 < was.x1 - was.x0 && b.s.shape.y0 == was.y0 && b.s.shape.y1 == was.y1);
  CHECK(near(still.x, at.x, 1.0f) && near(still.y, at.y, 1.0f));      // the point under the mouse stays under it
  const ShapeView zoomed = b.s.shape;
  b.e.wheel_at(at, 2.0f, false, true);
  CHECK(b.s.shape.y1 - b.s.shape.y0 < zoomed.y1 - zoomed.y0 && b.s.shape.x0 == zoomed.x0 && b.s.shape.x1 == zoomed.x1);
  const ShapeView before_pan = b.s.shape;
  const Vec2 from = b.on_canvas(0.5f, 0.5f);
  b.e.middle_drag(from, Vec2{from.x + 60.0f, from.y + 30.0f});
  CHECK(b.s.shape.x0 < before_pan.x0 && b.s.shape.y0 > before_pan.y0);   // the shape follows the hand right and down
  CHECK(near(b.s.shape.x1 - b.s.shape.x0, before_pan.x1 - before_pan.x0, 1e-4f));
  CHECK(steps(b.s) == before && shape_holds(b.s));
}

}  // namespace

void run_shape_view_tests() {
  std::printf("shape window: the wheel, Shift and the wheel, a middle drag\n");
  for (const std::string node : {"seg", "sh"}) {
    ShapeBench b(node);
    look_around(b);
  }
}

void run_shape_dense_tests() {
  std::printf("shape window: a shape of more than 512 points: looked at, never changed\n");
  ShapeBench b("seg", long_segment_patch(520));
  REQUIRE(shape_read_only(b.s));
  look_around(b);
  const std::size_t before = steps(b.s);
  b.e.settle();
  b.e.click_at(b.on_canvas(0.5f, 0.1f));
  CHECK(shape_points(b.s).size() == 520 && steps(b.s) == before && shape_holds(b.s));
  CHECK(!b.e.area("shape:Generate"));                               // the generator is not offered either
}

void run_shape_toolbar_view_tests() {
  std::printf("shape window: Fit, log x\n");
  ShapeBench b("c");
  const ShapeView fitted = b.s.shape;
  b.e.wheel_at(b.on_canvas(0.3f, 0.3f), 3.0f);
  REQUIRE(b.s.shape.x0 != fitted.x0);
  REQUIRE(b.e.click_on("shape:Fit"));
  CHECK(b.s.shape.x0 == fitted.x0 && b.s.shape.x1 == fitted.x1 && b.s.shape.y0 == fitted.y0 && b.s.shape.y1 == fitted.y1);
  CHECK(!b.s.shape.logX);
  const std::size_t before = steps(b.s);
  REQUIRE(b.e.click_on("shape:log x"));
  CHECK(b.s.shape.logX && b.s.shape.x0 > 0.0f && steps(b.s) == before && shape_holds(b.s));
  b.e.frames(2);
  REQUIRE(b.e.click_on("shape:log x"));
  CHECK(!b.s.shape.logX && shape_holds(b.s));
  open_shape(b.s, "sh");
  b.e.frames(2);
  CHECK(b.e.area("shape:Fit") && !b.e.area("shape:log x"));          // a Shaper's x is never on a log axis
}
