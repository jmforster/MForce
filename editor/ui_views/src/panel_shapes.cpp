// The Segment and the Shaper in the properties panel: each one's preview,
// asked of the engine (segment_shape, curve_values), and its point rows. A
// double-click on a preview opens the shape editor.
#include <cstddef>
#include <string>
#include <vector>
#include <imgui.h>
#include "mforce/patch/preview.h"
#include "mforce/patch/shape_edit.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/shapes.h"
#include "mforce/ui_control/tables.h"
#include "mforce/ui_views/properties_panel.h"
#include "panel_parts.h"

namespace mforce::ui {

namespace {

constexpr float kPreviewHeight = 90.0f, kCellWidth = 90.0f;
constexpr int kPreviewPoints = 256;
constexpr float kShaperReach = 1.5f, kShaperYReach = 1.6f;   // the Shaper's preview: x and y shown

bool hysteresis_on(const Node& n) {
  const auto at = n.settings.find("hysteresis");
  return at != n.settings.end() && at->second != 0.0f;
}

// Under a preview, the words for a pin a wire feeds that it stands at its default.
void wired_words_under(const std::string& words, const std::string& place, Places& places) {
  if (words.empty()) return;
  ImGui::TextWrapped("%s", words.c_str());
  places.note_item(place);
}

}  // namespace

// One pass as the engine makes it, with two rows or more and a width.
void PropertiesPanel::segment_preview(Session& s, const Node& n) {
  const std::vector<Point> rows = points_of(s.open.patch, n.id, "values");
  float total = 0.0f;
  for (const Point& p : rows) total += p.x;
  if (rows.size() < 2 || !(total > 0.0f)) return;
  KeptPlot& kept = segmentKept_;
  if (kept.node != n.id || kept.changes != s.changes) {
    const SegmentPass pass = segment_shape(s.open.patch, n.id, kPreviewPoints);
    kept = KeptPlot{n.id, s.changes, 0.0f, pass.values, pass.length};
  }
  float lo = 0.0f, hi = 1.0f;
  panel_parts::padded_range(kept.values, lo, hi);
  if (panel_parts::plot("plot:segment", kept.values, lo, hi, kPreviewHeight, "", true, places_)) open_shape(s, n.id);
  wired_words_under(wired_default_words(n, {"width", "gap"}), "words:segment", places_);
}

// The (width, value) rows: each typed and applied when committed, " x "
// while there is more than one, " + point ".
void PropertiesPanel::segment_rows(Session& s, const Node& n) {
  const std::vector<Point> rows = points_of(s.open.patch, n.id, "values");
  if (ImGui::BeginTable("segvals", 4, ImGuiTableFlags_SizingFixedFit)) {
    for (const char* header : {"#", "Width", "Value", ""}) ImGui::TableSetupColumn(header);
    ImGui::TableHeadersRow();
    for (std::size_t r = 0; r < rows.size(); ++r) {
      const std::string at = "." + std::to_string(r);
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::Text("%zu", r);
      std::vector<Point> edited = rows;
      float typed = 0.0f;
      ImGui::TableNextColumn();
      bool changed = typed_cell("cell:width" + at, rows[r].x, "%.6g", kCellWidth, typed);
      if (changed) edited[r].x = typed;
      ImGui::TableNextColumn();
      if (typed_cell("cell:value" + at, rows[r].y, "%.4f", kCellWidth, typed)) {
        edited[r].y = typed;
        changed = true;
      }
      ImGui::TableNextColumn();
      if (rows.size() > 1 && panel_parts::small_button(" x ", "delete:values" + at, places_))
        remove_row(s, n.id, "values", r);
      if (changed) {
        edit_points(s, n.id, "values", edited);
        end_gesture(s);
      }
    }
    ImGui::EndTable();
  }
  if (panel_parts::small_button(" + point ", "add:values", places_)) add_row(s, n.id, "values");
}

// The curve the engine makes, its bends and its morph in it, from -1.5 to 1.5.
void PropertiesPanel::shaper_preview(Session& s, const Node& n) {
  if (shaper_shape(s.open.patch, n.id).a.size() < 2) return;
  std::vector<float> xs(static_cast<std::size_t>(kPreviewPoints));
  for (int i = 0; i < kPreviewPoints; ++i)
    xs[std::size_t(i)] = -kShaperReach + 2.0f * kShaperReach * float(i) / float(kPreviewPoints - 1);
  const std::vector<float> ys = curve_values(s.open.patch, n.id, xs);
  if (panel_parts::plot("plot:shaper", ys, -kShaperYReach, kShaperYReach, kPreviewHeight, "", true, places_))
    open_shape(s, n.id);
  wired_words_under(wired_default_words(n, {"morph", "smoothness"}), "words:shaper", places_);
}

// Curve A's points, and while it morphs curve B's under a line that names
// it; "x" while there are more than two points (from both curves); "+ point"
// (on both).
void PropertiesPanel::shaper_rows(Session& s, const Node& n) {
  const ShaperShape shape = shaper_shape(s.open.patch, n.id);
  const bool named = hysteresis_on(n);
  panel_parts::grey(named ? "Stick" : "Curve A");
  shaper_curve(s, n, false, shape.a);
  if (!shape.b.empty()) {
    panel_parts::grey(named ? "Slip" : "Curve B");
    shaper_curve(s, n, true, shape.b);
  }
  if (panel_parts::small_button("+ point", "add:values", places_)) add_row(s, n.id, "values");
}

void PropertiesPanel::shaper_curve(Session& s, const Node& n, bool curveB, const std::vector<Point>& points) {
  const std::string curve = curveB ? "B" : "A";
  if (!ImGui::BeginTable(("shaper" + curve).c_str(), 3, ImGuiTableFlags_SizingFixedFit)) return;
  for (std::size_t r = 0; r < points.size(); ++r) {
    const std::string at = "." + std::to_string(r);
    ImGui::TableNextRow();
    Point edited = points[r];
    float typed = 0.0f;
    ImGui::TableNextColumn();
    bool changed = typed_cell("cell:" + curve + "x" + at, points[r].x, "%.4f", kCellWidth, typed);
    if (changed) edited.x = typed;
    ImGui::TableNextColumn();
    if (typed_cell("cell:" + curve + "y" + at, points[r].y, "%.4f", kCellWidth, typed)) {
      edited.y = typed;
      changed = true;
    }
    ImGui::TableNextColumn();
    if (!curveB && points.size() > 2 && panel_parts::small_button("x", "delete:values" + at, places_))
      remove_row(s, n.id, "values", r);
    if (changed) {
      edit_shaper_point(s, n.id, curveB, r, edited);
      end_gesture(s);
    }
  }
  ImGui::EndTable();
}

}  // namespace mforce::ui
