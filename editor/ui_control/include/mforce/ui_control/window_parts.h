#pragma once
#include "mforce/ui_control/area.h"

namespace mforce::ui {

// Where the window's parts go, as plain data: the transport across the top,
// the status line across the bottom, the bottom pane above it, the
// properties panel down the right side and the canvas in the rest; and the
// three edges between them a hand can drag. A view asks where everything
// goes, draws it there, and says where the mouse is while it holds an edge;
// every amount is worked out here.

// What the hand has made of the three edges. Not part of the patch, and not
// kept between launches.
struct Edges {
  float transport{172.0f};   // the transport's height, in pixels
  float panel{360.0f};       // the properties panel's width, in pixels
  float pane{0.28f};         // the bottom pane's share of the room's height
};

// The transport's lower edge, the panel's left edge, the pane's upper edge.
enum class Edge { Transport, Panel, Pane };

// What the window gives its parts this frame.
struct Room {
  Area  all;                    // everything under the menu bar
  bool  paneCollapsed{false};   // the bottom pane is its tab bar alone
  float paneBar{0.0f};          // and how high that is, which only the drawing knows
};

// Each part's place, and each edge's: the gap between two parts, which is
// what the hand takes hold of.
struct WindowParts {
  Area transport, canvas, panel, pane, status;
  Area transportEdge, panelEdge, paneEdge;
};

// The parts in `room` as the edges ask, each edge kept where the transport,
// the panel, the pane and the canvas all have their least size (60 high, 160
// wide, 90 high, 200 by 120). A collapsed pane is its bar's height and its
// edge is a gap no hand moves. A room too small for the sizes asked takes
// from the canvas down to its least, then from the transport, then from the
// pane; too small for every least size, the canvas gives way and the parts
// run past the room's end.
WindowParts window_parts(const Edges& e, const Room& room);

// The edge's middle put at `at` (the mouse, on screen), as near as the least
// sizes let it come, its two neighbours alone giving way: the transport's
// and the pane's each stop where the canvas has its least height, the other
// staying as it stands. What is kept is where the edge came to rest. Nothing
// for the pane's edge while the pane is collapsed.
void move_edge(Edges& e, Edge edge, Vec2 at, const Room& room);

}  // namespace mforce::ui
