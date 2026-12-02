#pragma once
// One part strip drawn: a partial set's bars or a formant's gain curve, from
// what the control asked of the engine (PartStrip). Included only by .cpp
// files of ui_views, which may use ImGui.
#include <algorithm>
#include <string>
#include <imgui.h>
#include "mforce/ui_control/waveforms.h"
#include "mforce/ui_views/places.h"

namespace mforce::ui::part_strip {

constexpr ImU32 kTeal = IM_COL32(60, 200, 200, 255);   // the part strips' colour, the spectrum's

// `strip` in `a`: the background, the label, the plot, the border. A partial
// set: a bar for each partial's level at its index, a second column beside
// it (at 60 percent of the colour) when the set evolves; `scrub`, the same
// set at the scrub (null for none), puts an amber bar over each partial of a
// set that evolves, or its words where it has nothing there. A formant: its
// gain curve on a log axis, filled under, over a grid of 1, 2 and 5 of each
// decade. With `hovered`, the words under the mouse are drawn and returned;
// else (or off the plot) empty. Notes "scrub:<node>" where amber bars were
// drawn and "scrub why:<node>" where the words were.
std::string draw(ImDrawList* dl, const PartStrip& strip, const PartStrip* scrub, Area a, bool hovered,
                 Places& places);

// How many frequencies a formant strip `width` wide is asked at: one a column of its plot.
inline int formant_points(float width) {
  return std::max(kLeastFormantPoints, int(width) - kStripMargin - 4);
}

}  // namespace mforce::ui::part_strip
