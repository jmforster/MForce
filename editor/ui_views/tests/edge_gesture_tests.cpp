// The window's three edges under the headless editor's mouse: each dragged
// follows the mouse and moves only its two neighbours; dragged past its limit
// it stops with every part still there; the pane's is gone while the pane is
// collapsed and back where it was after; and the parts still take their
// clicks where they now are.
#include "mforce/testing/check.h"
#include "mforce/ui_control/files.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_views/headless.h"
#include <cmath>
#include <cstdio>
#include <string>

using namespace mforce;
using namespace mforce::ui;

namespace {

const std::string kOboe = "patches/library/winds/oboe1.json";

Vec2 operator+(Vec2 a, Vec2 b) { return Vec2{a.x + b.x, a.y + b.y}; }

bool near(float a, float b) { return std::fabs(a - b) <= 1.0f; }

// oboe1 open, drawn until it is settled.
struct Bench {
  Session s;
  HeadlessEditor e;
  Bench() : e(start(s)) { e.frames(3); }
  static Session& start(Session& s) {
    open_file(s, kOboe);
    return s;
  }
  Vec2 edge(const std::string& name) const { return e.area("edge:" + name)->centre(); }
  bool has(const std::string& name) const { return e.area("edge:" + name).has_value(); }
  // The edge taken by its middle and let go `by` away.
  void pull(const std::string& name, Vec2 by) { e.drag(edge(name), edge(name) + by); }
  Area part(const std::string& name) const { return *e.area("part:" + name); }
  // What must hold after any drag: the three edges are drawn, and every part
  // has its least size as placed (the transport 60 high, the panel 160 wide,
  // the pane 90 high, the canvas 200 by 120).
  bool holds() const {
    if (!has("transport") || !has("panel") || !has("pane")) return false;
    constexpr float kSlack = 0.01f;
    const bool ok = part("transport").height() >= 60.0f - kSlack && part("panel").width() >= 160.0f - kSlack &&
                    part("pane").height() >= 90.0f - kSlack && part("canvas").width() >= 200.0f - kSlack &&
                    part("canvas").height() >= 120.0f - kSlack;
    if (!ok) std::printf("  after the drag a part has less than its least size\n");
    return ok;
  }
};

}  // namespace

void run_edge_drag_tests() {
  std::printf("edges: each dragged follows the mouse and moves its two neighbours alone\n");
  Bench b;
  REQUIRE(b.holds());
  const Vec2 size = b.e.canvas_size(), origin = b.e.canvas_origin();
  const Vec2 pane = b.edge("pane"), panel = b.edge("panel"), transport = b.edge("transport");
  b.pull("pane", Vec2{0, -100});
  CHECK(near(b.edge("pane").y, pane.y - 100) && near(b.e.canvas_size().y, size.y - 100) && b.holds());
  CHECK(near(b.edge("transport").y, transport.y) && near(b.edge("panel").x, panel.x));
  b.pull("panel", Vec2{-120, 0});
  CHECK(near(b.edge("panel").x, panel.x - 120) && near(b.e.canvas_size().x, size.x - 120) && b.holds());
  CHECK(near(b.edge("pane").y, pane.y - 100) && near(b.e.canvas_size().y, size.y - 100));
  b.pull("transport", Vec2{0, -80});
  CHECK(near(b.edge("transport").y, transport.y - 80) && near(b.e.canvas_origin().y, origin.y - 80) && b.holds());
  CHECK(near(b.e.canvas_size().y, size.y - 100 + 80) && near(b.edge("pane").y, pane.y - 100));
  // The parts take their clicks where they are now.
  REQUIRE(b.e.click_on("tab:Spectrum"));
  CHECK(b.s.pane.tab == Pane::Tab::Spectrum);
  REQUIRE(b.e.click("Passage"));
  CHECK(b.s.transport.mode == Transport::Mode::Passage);
}

void run_edge_limit_tests() {
  std::printf("edges: dragged past its limit an edge stops, every part still there; a small move back moves it\n");
  for (const std::string name : {"pane", "transport", "panel"})
    for (const Vec2 by : {Vec2{-3000, -3000}, Vec2{3000, 3000}}) {
      Bench b;
      const Vec2 transport = b.edge("transport"), pane = b.edge("pane"), panel = b.edge("panel");
      b.pull(name, by);
      CHECK(b.holds());
      CHECK((name == "transport" || near(b.edge("transport").y, transport.y)) &&      // the edges not held stay
            (name == "pane" || near(b.edge("pane").y, pane.y)) && (name == "panel" || near(b.edge("panel").x, panel.x)));
      const Vec2 stopped = b.edge(name);
      b.pull(name, Vec2{by.x > 0 ? -30.0f : 30.0f, by.y > 0 ? -30.0f : 30.0f});
      CHECK(b.holds() && (name == "panel" ? near(b.edge(name).x, stopped.x + (by.x > 0 ? -30 : 30))
                                          : near(b.edge(name).y, stopped.y + (by.y > 0 ? -30 : 30))));
    }
}

void run_edge_collapsed_tests() {
  std::printf("edges: the pane's is gone while the pane is collapsed, and back where it was left\n");
  Bench b;
  b.pull("pane", Vec2{0, -100});
  const Vec2 left = b.edge("pane");
  REQUIRE(b.e.click_on("chevron"));
  b.e.frames(1);
  CHECK(b.s.pane.collapsed && !b.has("pane") && b.has("transport") && b.has("panel"));
  const float share = b.s.edges.pane;
  b.e.drag(left, left + Vec2{0, -150});                                     // where the edge was: nothing to take hold of
  CHECK(b.s.edges.pane == share && b.s.pane.collapsed);
  REQUIRE(b.e.click_on("chevron"));
  b.e.frames(1);
  CHECK(!b.s.pane.collapsed && b.has("pane") && near(b.edge("pane").y, left.y) && b.holds());
}
