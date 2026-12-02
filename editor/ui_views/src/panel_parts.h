#pragma once
// What the panel's table and shape blocks share: the grey heading, the "x"
// and "+" buttons noted by name, and a plot that opens the shape editor on
// a double-click. Included only by .cpp files of ui_views, which may use
// ImGui.
#include <cstddef>
#include <string>
#include <vector>
#include "mforce/ui_views/places.h"

namespace mforce::ui::panel_parts {

void grey(const std::string& text);                        // a heading in grey (0.7)
void heading_rule();                                       // Spacing, Separator, Spacing
// A small button, its words `words`, noted as `place`; true when clicked.
bool small_button(const std::string& words, const std::string& place, Places& places);
// The height of a table of `rows` rows of fields (and a header line) that
// scrolls sideways: its columns keep their widths in a narrower panel.
float scrolled_table_height(std::size_t rows, bool header);
// The values' least and greatest, padded by a twentieth of their span; a
// span under 0.001 is widened by 1.
void padded_range(const std::vector<float>& ys, float& lo, float& hi);
// `ys` drawn as a line `height` high across the panel (200 wide when the
// panel is under 80), between `lo` and `hi`, the overlay words on it,
// noted as `place`. With `opens`, hovered it says "Double-click to open the
// shape editor" and a double-click answers true.
bool plot(const std::string& place, const std::vector<float>& ys, float lo, float hi, float height,
          const std::string& overlay, bool opens, Places& places);

}  // namespace mforce::ui::panel_parts
