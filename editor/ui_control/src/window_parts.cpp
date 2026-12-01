#include "mforce/ui_control/window_parts.h"
#include <algorithm>

namespace mforce::ui {

namespace {

constexpr float kEdge = 6.0f;            // an edge's thickness: the gap between two parts
constexpr float kStatus = 26.0f;         // the status line's height
constexpr float kStatusGap = 4.0f;       // between the pane and the status line
constexpr float kLeastTransport = 60.0f, kLeastPanel = 160.0f, kLeastPane = 90.0f;
constexpr Vec2 kLeastCanvas{200.0f, 120.0f};

// `wanted` kept between `least` and `most`, `least` winning where they cross.
float kept(float wanted, float least, float most) { return std::max(least, std::min(wanted, most)); }

// The height the transport, the canvas and the pane share.
float shared_height(const Room& room) { return room.all.height() - 2.0f * kEdge - kStatusGap - kStatus; }

// The transport's height, the canvas's (and the panel's), the pane's; the
// canvas's width and the panel's.
struct Sizes { float transport, middle, pane, canvas, panel; };

Sizes sizes(const Edges& e, const Room& room) {
  const float height = room.all.height(), width = room.all.width(), shared = shared_height(room);
  const float asked = room.paneCollapsed ? room.paneBar : std::max(kLeastPane, e.pane * height);   // the pane's
  Sizes s{};
  s.transport = kept(e.transport, kLeastTransport, shared - kLeastCanvas.y - asked);
  s.pane = room.paneCollapsed ? asked : kept(asked, kLeastPane, shared - s.transport - kLeastCanvas.y);
  s.middle = std::max(1.0f, shared - s.transport - s.pane);
  s.panel = kept(e.panel, kLeastPanel, width - kEdge - kLeastCanvas.x);
  s.canvas = std::max(1.0f, width - kEdge - s.panel);
  return s;
}

}  // namespace

WindowParts window_parts(const Edges& e, const Room& room) {
  const Sizes s = sizes(e, room);
  const Vec2 lo = room.all.lo, hi = room.all.hi;
  float y = lo.y;
  // The next band down the window, `h` high and as wide as the room.
  const auto band = [&](float h) {
    const Area a{Vec2{lo.x, y}, Vec2{hi.x, y + h}};
    y += h;
    return a;
  };
  WindowParts p;
  p.transport = band(s.transport);
  p.transportEdge = band(kEdge);
  const Area middle = band(s.middle);
  p.paneEdge = band(kEdge);
  p.pane = band(s.pane);
  y += kStatusGap;
  p.status = band(kStatus);
  const float split = lo.x + s.canvas;
  p.canvas = Area{middle.lo, Vec2{split, middle.hi.y}};
  p.panelEdge = Area{Vec2{split, middle.lo.y}, Vec2{split + kEdge, middle.hi.y}};
  p.panel = Area{Vec2{split + kEdge, middle.lo.y}, Vec2{split + kEdge + s.panel, middle.hi.y}};
  return p;
}

void move_edge(Edges& e, Edge edge, Vec2 at, const Room& room) {
  const float half = kEdge * 0.5f, height = room.all.height();
  switch (edge) {
    case Edge::Transport:
      e.transport = at.y - half - room.all.lo.y;
      e.transport = sizes(e, room).transport;
      break;
    case Edge::Panel:
      e.panel = room.all.hi.x - (at.x + half);
      e.panel = sizes(e, room).panel;
      break;
    case Edge::Pane: {
      if (room.paneCollapsed || height <= 0.0f) break;
      const float wanted = room.all.hi.y - kStatus - kStatusGap - (at.y + half);
      const float most = shared_height(room) - sizes(e, room).transport - kLeastCanvas.y;   // the transport stays as it stands
      e.pane = kept(wanted, kLeastPane, most) / height;
      break;
    }
  }
}

}  // namespace mforce::ui
