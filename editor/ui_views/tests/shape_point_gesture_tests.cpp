// The shape window by the mouse and the keys: opened from each preview,
// closed by its box and by the node's deletion, following a rename; a click
// on empty canvas, a click on a point, a drag, Shift and a drag, a right
// click; the wheel, Shift and the wheel, a middle drag, also on a shape too
// dense to edit; "Fit" and "log x". After each, what must still hold.
#include <cstdio>
#include <string>
#include <vector>
#include "mforce/ui_control/edits.h"
#include "mforce/ui_control/selecting.h"
#include "shape_bench.h"

using namespace shape_bench;

void run_shape_open_tests() {
  std::printf("shape window: opened from each preview, closed by its box, by a delete, renamed\n");
  for (const std::string node : {"c", "seg", "sh"}) {
    Bench b(node);
    const std::string plot = node == "c" ? "plot:curve" : node == "seg" ? "plot:segment" : "plot:shaper";
    REQUIRE(b.shown(plot) && b.e.double_click_on(plot));
    b.e.frames(2);
    CHECK(b.s.shape.node == node && b.e.area("shape:canvas") && shape_holds(b.s));
    REQUIRE(b.e.click_on("shape:close"));
    CHECK(b.s.shape.node.empty() && !b.e.area("shape:canvas"));
  }
  ShapeBench b("seg");
  REQUIRE(b.type("field:name", "seg2"));
  b.e.frames(2);
  CHECK(b.s.shape.node == "seg2" && shape_title(b.s) == "Shape \xE2\x80\x94 seg2" && b.e.area("shape:canvas"));
  const Area canvas = *b.e.area("part:canvas");
  b.e.click_at(Vec2{canvas.lo.x + 10.0f, canvas.hi.y - 20.0f});   // the node canvas, clear of the window
  select_node(b.s, "seg2");
  b.e.press_delete();
  b.e.frames(2);
  CHECK(!node_of(b.s, "seg2") && b.s.shape.node.empty() && !b.e.area("shape:canvas") && holds(b.s));
}

void run_shape_click_tests() {
  std::printf("shape window: a click on empty canvas adds a point there; a click on a point writes nothing\n");
  for (const std::string node : {"c", "seg"}) {
    ShapeBench b(node);
    const float mode = node == "seg" ? 2.0f : -1.0f;               // seg is read as seconds: kept so
    const float first = node == "seg" ? 0.0f : -1.0f;              // and was auto before
    const std::size_t before = steps(b.s), count = shape_points(b.s).size();
    const Vec2 at = b.on_canvas(0.5f, 0.3f);
    const Point want = b.point_at(at);
    b.e.click_at(at);
    const std::vector<Point> pts = shape_points(b.s);
    REQUIRE(pts.size() == count + 1);
    bool found = false;
    for (const Point& p : pts) found = found || (near(p.x, want.x, 0.01f) && near(p.y, std::min(want.y, 1.0f), 0.01f));
    CHECK(found && steps(b.s) == before + 1 && b.s.shape.held == -1 && shape_holds(b.s, mode));
    b.e.settle();
    const Patch kept = b.s.open.patch;
    b.e.click_at(b.centre("shape:point:1"));
    CHECK(b.s.open.patch == kept && steps(b.s) == before + 1 && shape_holds(b.s, mode));
    CHECK(undo_holds(b, first) && shape_points(b.s).size() == count);
  }
}

void run_shape_drag_tests() {
  std::printf("shape window: a point dragged is one step, held between its neighbours, heard at the release\n");
  ShapeBench b("c");
  const std::size_t before = steps(b.s);
  const auto* player = b.s.live.player();
  REQUIRE(player != nullptr);
  const std::vector<Point> was = shape_points(b.s);                  // (0, 0), (1, 1)
  const Vec2 from = b.centre("shape:point:0"), past = b.pixel(Point{2.0f, 0.5f});
  b.e.mouse_down_at(from);
  for (int k = 1; k <= 4; ++k)
    b.e.hover(Vec2{from.x + (past.x - from.x) * float(k) / 4.0f, from.y + (past.y - from.y) * float(k) / 4.0f});
  CHECK(b.s.live.player() == player && !b.s.gesture.empty());       // the sound waits for the release
  b.e.mouse_up();
  const std::vector<Point> pts = shape_points(b.s);
  REQUIRE(pts.size() == 2);
  CHECK(pts[0].x < was[1].x && pts[0].x > was[0].x && near(pts[0].y, 0.5f, 0.02f) && pts[1].x == was[1].x);
  CHECK(steps(b.s) == before + 1 && b.s.live.player() != player && shape_holds(b.s));
  CHECK(undo_holds(b) && same(shape_points(b.s), was));
}

void run_shape_shift_drag_tests() {
  std::printf("shape window: Shift and a drag slides the later points by the same dx\n");
  ShapeBench b("seg");
  const std::vector<Point> was = shape_points(b.s);                 // (0.5, 1), (0.75, 0)
  const std::size_t before = steps(b.s);
  const Vec2 from = b.centre("shape:point:0");
  b.e.drag(from, Vec2{from.x + 40.0f, from.y}, false, true);
  const std::vector<Point> pts = shape_points(b.s);
  REQUIRE(pts.size() == 2);
  const float dx = pts[0].x - was[0].x;
  CHECK(dx > 0.01f && near(pts[1].x - was[1].x, dx, 1e-5f) && near(pts[0].y, was[0].y, 0.02f));
  CHECK(steps(b.s) == before + 1 && shape_holds(b.s, 2.0f) && undo_holds(b, 0.0f) && same(shape_points(b.s), was));
  b.e.settle();
  b.e.drag(b.centre("shape:point:0"), Vec2{from.x + 400.0f, from.y});   // no Shift: held before its neighbour
  const std::vector<Point> held = shape_points(b.s);
  CHECK(held[0].x < held[1].x && held[1].x == was[1].x && shape_holds(b.s, 2.0f));
}

void run_shape_right_click_tests() {
  std::printf("shape window: a right click on a point deletes it, never below the fewest\n");
  ShapeBench b("seg");
  std::size_t before = steps(b.s);
  b.e.right_click_at(b.centre("shape:point:1"));
  CHECK(shape_points(b.s).size() == 1 && steps(b.s) == before + 1 && shape_holds(b.s, 2.0f));
  b.e.frames(2);
  b.e.right_click_at(b.centre("shape:point:0"));                    // one row: the fewest
  CHECK(shape_points(b.s).size() == 1 && steps(b.s) == before + 1 && shape_holds(b.s, 2.0f));
  CHECK(undo_holds(b, 0.0f) && shape_points(b.s).size() == 2);
  open_shape(b.s, "c");
  b.e.frames(2);
  before = steps(b.s);
  b.e.right_click_at(b.centre("shape:point:0"));                    // a Curve's two knots: the fewest
  CHECK(shape_points(b.s).size() == 2 && steps(b.s) == before && shape_holds(b.s));
}

void run_shape_undo_in_drag_tests() {
  std::printf("shape window: Ctrl+Z with the button still down after a click on empty canvas lets the point go\n");
  ShapeBench b("seg");
  const std::vector<Point> was = shape_points(b.s);                 // (0.5, 1), (0.75, 0)
  const Vec2 at = b.pixel(Point{0.6f, 0.5f});
  b.e.mouse_down_at(at);
  REQUIRE(shape_points(b.s).size() == 3 && b.s.shape.held == 1);
  b.e.press_key("Z", false, true);
  CHECK(same(shape_points(b.s), was) && b.s.shape.held == -1);
  b.e.hover(b.pixel(Point{0.7f, -0.5f}));                           // the hand still down moves on
  b.e.mouse_up();
  CHECK(same(shape_points(b.s), was) && shape_holds(b.s, 0.0f));
  b.e.press_key("Y", false, true);
  const std::vector<Point> back = shape_points(b.s);
  REQUIRE(back.size() == 3);
  CHECK(near(back[1].x, 0.6f, 0.01f) && near(back[1].y, 0.5f, 0.01f) && same({back[0], back[2]}, was) && shape_holds(b.s, 2.0f));
}
