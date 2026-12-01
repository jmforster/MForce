// The window's parts as plain data: where each goes in a room, that none
// overlaps another, each edge put where the mouse is, the least sizes at
// each limit, a collapsed pane, and a room too small.
#include "mforce/testing/check.h"
#include "mforce/ui_control/window_parts.h"
#include <cmath>
#include <cstdio>

using namespace mforce;
using namespace mforce::ui;

namespace {

const Room kRoom{Area{Vec2{8, 27}, Vec2{1392, 892}}, false, 29.0f};

bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

// The parts fill the room: the transport, the canvas beside the panel, the
// pane and the status line down it, each edge exactly between its two parts.
bool fills(const WindowParts& p, const Room& room) {
  const Area& all = room.all;
  const bool across = near(p.transport.lo.x, all.lo.x) && near(p.transport.hi.x, all.hi.x) && near(p.pane.lo.x, all.lo.x) &&
                      near(p.pane.hi.x, all.hi.x) && near(p.canvas.lo.x, all.lo.x) && near(p.panel.hi.x, all.hi.x);
  const bool down = near(p.transport.lo.y, all.lo.y) && near(p.transportEdge.lo.y, p.transport.hi.y) &&
                    near(p.canvas.lo.y, p.transportEdge.hi.y) && near(p.paneEdge.lo.y, p.canvas.hi.y) &&
                    near(p.pane.lo.y, p.paneEdge.hi.y) && p.status.lo.y > p.pane.hi.y && near(p.status.hi.y, all.hi.y);
  const bool beside = near(p.panelEdge.lo.x, p.canvas.hi.x) && near(p.panel.lo.x, p.panelEdge.hi.x) &&
                      near(p.panel.lo.y, p.canvas.lo.y) && near(p.panel.hi.y, p.canvas.hi.y) &&
                      near(p.panelEdge.lo.y, p.canvas.lo.y) && near(p.panelEdge.hi.y, p.canvas.hi.y);
  return across && down && beside;
}

// Every part has its least size.
bool roomy(const WindowParts& p) {
  return p.transport.height() >= 60.0f && p.panel.width() >= 160.0f && p.pane.height() >= 90.0f &&
         p.canvas.width() >= 200.0f && p.canvas.height() >= 120.0f;
}

}  // namespace

void run_window_parts_tests() {
  std::printf("the window's parts: where each goes, each edge under the mouse, the least sizes, collapsed, too small\n");
  Edges e;
  const WindowParts first = window_parts(e, kRoom);
  CHECK(fills(first, kRoom) && roomy(first));
  CHECK(near(first.transport.height(), 172.0f) && near(first.panel.width(), 360.0f));
  CHECK(near(first.pane.height(), 0.28f * kRoom.all.height()));

  // Each edge's middle comes to the mouse, and only its own size changes.
  move_edge(e, Edge::Transport, Vec2{700, 300}, kRoom);
  WindowParts p = window_parts(e, kRoom);
  CHECK(near(p.transportEdge.centre().y, 300.0f) && near(p.pane.height(), first.pane.height()) && fills(p, kRoom));
  move_edge(e, Edge::Pane, Vec2{700, 500}, kRoom);
  p = window_parts(e, kRoom);
  CHECK(near(p.paneEdge.centre().y, 500.0f) && near(p.transportEdge.centre().y, 300.0f) && fills(p, kRoom));
  move_edge(e, Edge::Panel, Vec2{900, 400}, kRoom);
  p = window_parts(e, kRoom);
  CHECK(near(p.panelEdge.centre().x, 900.0f) && near(p.paneEdge.centre().y, 500.0f) && fills(p, kRoom) && roomy(p));

  // Past each limit the edge stops where its neighbours keep their least
  // size, and what is kept is where it stopped: the mouse coming back a
  // little moves it at once.
  for (const Vec2 beyond : {Vec2{-500, -500}, Vec2{5000, 5000}})
    for (const Edge edge : {Edge::Transport, Edge::Pane, Edge::Panel}) {
      Edges at;
      move_edge(at, edge, beyond, kRoom);
      const WindowParts limit = window_parts(at, kRoom);
      CHECK(fills(limit, kRoom) && roomy(limit));
      Edges again = at;
      move_edge(again, edge, beyond, kRoom);
      CHECK(again.transport == at.transport && std::fabs(again.pane - at.pane) < 1e-5f && again.panel == at.panel);
    }
  Edges top;
  move_edge(top, Edge::Transport, Vec2{0, -500}, kRoom);
  CHECK(near(window_parts(top, kRoom).transport.height(), 60.0f));
  move_edge(top, Edge::Transport, Vec2{0, 5000}, kRoom);
  CHECK(near(window_parts(top, kRoom).canvas.height(), 120.0f));           // the canvas keeps its least, the pane its height
  CHECK(near(window_parts(top, kRoom).pane.height(), first.pane.height()));
  Edges up;
  move_edge(up, Edge::Pane, Vec2{700, -500}, kRoom);
  const WindowParts high = window_parts(up, kRoom);
  CHECK(near(high.canvas.height(), 120.0f) && near(high.transport.height(), 172.0f) && fills(high, kRoom));   // and here the transport its

  // Collapsed: the pane is its bar, the canvas has the room, and its edge
  // does not move; opened again it is as the hand left it.
  Edges c;
  move_edge(c, Edge::Pane, Vec2{700, 500}, kRoom);
  const float share = c.pane;
  Room collapsed = kRoom;
  collapsed.paneCollapsed = true;
  const WindowParts shut = window_parts(c, collapsed);
  CHECK(near(shut.pane.height(), 29.0f) && fills(shut, collapsed) && shut.canvas.height() > p.canvas.height() + 100.0f);
  move_edge(c, Edge::Pane, Vec2{700, 300}, collapsed);
  CHECK(c.pane == share && near(window_parts(c, kRoom).paneEdge.centre().y, 500.0f));

  // A smaller window after a drag: the sizes kept give way to the least sizes.
  Edges wide;
  move_edge(wide, Edge::Panel, Vec2{300, 400}, kRoom);
  move_edge(wide, Edge::Pane, Vec2{700, 300}, kRoom);
  const Room smaller{Area{Vec2{8, 27}, Vec2{700, 500}}, false, 29.0f};
  const WindowParts less = window_parts(wide, smaller);
  CHECK(fills(less, smaller) && roomy(less));

  // A room too small for every least size: nothing is less than a pixel, and
  // the parts keep their order down the window.
  const Room tiny{Area{Vec2{8, 27}, Vec2{200, 150}}, false, 29.0f};
  const WindowParts t = window_parts(Edges{}, tiny);
  CHECK(t.canvas.height() >= 1.0f && t.canvas.width() >= 1.0f && t.pane.lo.y > t.canvas.hi.y && t.status.lo.y > t.pane.hi.y);
  CHECK(t.transport.height() >= 60.0f && t.pane.height() >= 90.0f && t.panel.width() >= 160.0f);
}
