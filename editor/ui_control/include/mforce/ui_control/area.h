#pragma once
#include "mforce/patch/layout.h"

namespace mforce::ui {

// A rectangle on screen.
struct Area {
  Vec2 lo, hi;
  Vec2 centre() const { return Vec2{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f}; }
  float width() const { return hi.x - lo.x; }
  float height() const { return hi.y - lo.y; }
};

}  // namespace mforce::ui
