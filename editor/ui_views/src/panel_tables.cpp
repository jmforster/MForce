// The properties panel's arrays: a column standing alone, a table of the
// columns of one group, and the typed cell both use. A cell applies when it
// is committed; every rule is ui_control's (tables.h).
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>
#include <imgui.h>
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/tables.h"
#include "mforce/ui_views/properties_panel.h"
#include "panel_parts.h"

namespace mforce::ui {

namespace {

using Array = TypeDeclarations::Array;

constexpr float kLabelWidth = 120.0f;              // a column's cells start here, after "[i]"
constexpr float kRowPrefix = 28.0f, kDeleteWidth = 22.0f, kGutter = 4.0f, kLeastColumn = 40.0f;
constexpr std::size_t kClipAbove = 50;              // a longer table draws only the rows in view

// An array the node's own editor draws: an Envelope's stages, a Segment's
// rows, a Shaper's curves and bends.
bool own_editor(const Node& n, const Array& a) {
  return (n.type == "Envelope" && a.group == "stages") || (n.type == "SegmentSource" && a.name == "values") ||
         n.type == "Shaper";
}

std::vector<float> column_of(const Node& n, const std::string& name) {
  const auto at = n.arrays.find(name);
  return at == n.arrays.end() ? std::vector<float>() : at->second;
}

// An ExplicitPartials' second columns while its evolve is off: they follow the first.
bool follows_first(const Node& n, const std::string& column) {
  if (n.type != "ExplicitPartials" || (column != "mult2" && column != "ampl2")) return false;
  const auto evolve = n.settings.find("evolve");
  return evolve != n.settings.end() && evolve->second == 0.0f;
}

// Rows [0, count), or only those in view through ImGui's clipper when there are many.
template <class Row>   // a template: one function for any callable, as a C# generic over a delegate
void each_row(std::size_t count, Row row) {
  if (count <= kClipAbove) {
    for (std::size_t r = 0; r < count; ++r) row(r);
    return;
  }
  ImGuiListClipper clipper;
  clipper.Begin(int(count));
  while (clipper.Step())
    for (int r = clipper.DisplayStart; r < clipper.DisplayEnd; ++r) row(std::size_t(r));
}

}  // namespace

bool PropertiesPanel::typed_cell(const std::string& place, float now, const char* format, float width, float& out) {
  float v = cellKey_ == place ? cellValue_ : now;
  ImGui::SetNextItemWidth(width);
  if (ImGui::InputFloat(("##" + place).c_str(), &v, 0.0f, 0.0f, format)) {
    cellKey_ = place;
    cellValue_ = v;
  }
  places_.note_item(place);
  const bool committed = ImGui::IsItemDeactivatedAfterEdit() && cellKey_ == place;
  if (committed) out = cellValue_;
  if (!ImGui::IsItemActive() && cellKey_ == place) cellKey_.clear();
  return committed && out != now;
}

void PropertiesPanel::arrays(Session& s, const Node& n, const TypeDeclarations& d) {
  std::vector<const Array*> shown;
  for (const auto& a : d.arrays)
    if (!own_editor(n, a)) shown.push_back(&a);
  if (shown.empty()) return;
  panel_parts::heading_rule();
  for (std::size_t i = 0; i < shown.size();) {
    if (shown[i]->group.empty()) {
      column(s, n, *shown[i++]);
      continue;
    }
    std::vector<const Array*> group{shown[i++]};
    while (i < shown.size() && shown[i]->group == group.front()->group) group.push_back(shown[i++]);
    table(s, n, group);
  }
}

// A column alone: "[i]", its cell, " x " on every row; " + Add row ".
void PropertiesPanel::column(Session& s, const Node& n, const Array& a) {
  panel_parts::grey(a.name);
  const std::vector<float> values = column_of(n, a.name);
  const float width = std::min(kLabelWidth, ImGui::GetContentRegionAvail().x - kLabelWidth);
  each_row(values.size(), [&](std::size_t r) {
    const std::string at = a.name + "." + std::to_string(r);
    ImGui::Text("[%zu]", r);
    ImGui::SameLine(kLabelWidth);
    float typed = 0.0f;
    if (typed_cell("cell:" + at, values[r], "%.4f", width, typed)) {
      edit_cell(s, n.id, a.name, r, typed);
      end_gesture(s);
    }
    ImGui::SameLine();
    if (panel_parts::small_button(" x ", "delete:" + at, places_)) remove_row(s, n.id, a.name, r);
  });
  if (panel_parts::small_button(" + Add row ", "add:" + a.name, places_)) add_row(s, n.id, a.name);
}

// The columns of one group side by side, one row count: "  #" and each
// column's name, then each row's index, cells and " x "; " + Add row ".
void PropertiesPanel::table(Session& s, const Node& n, const std::vector<const Array*>& columns) {
  const std::string& group = columns.front()->group;
  panel_parts::grey(group);
  const float c = float(columns.size());
  const float avail = ImGui::GetContentRegionAvail().x;
  const float width = std::max(kLeastColumn, (avail - kRowPrefix - kDeleteWidth - kGutter * c) / c);
  ImGui::TextUnformatted("  #");
  for (std::size_t i = 0; i < columns.size(); ++i) {
    ImGui::SameLine(kRowPrefix + float(i) * (width + kGutter));
    ImGui::TextUnformatted(columns[i]->name.c_str());
  }
  std::size_t rows = 0;
  for (const Array* a : columns) rows = std::max(rows, column_of(n, a->name).size());
  each_row(rows, [&](std::size_t r) { table_row(s, n, columns, r, width); });
  if (panel_parts::small_button(" + Add row ", "add:" + group, places_)) add_row(s, n.id, group);
}

void PropertiesPanel::table_row(Session& s, const Node& n, const std::vector<const Array*>& columns, std::size_t row,
                                float columnWidth) {
  ImGui::Text("%2zu", row);
  for (std::size_t i = 0; i < columns.size(); ++i) {
    const std::string& name = columns[i]->name;
    const std::vector<float> values = column_of(n, name);
    ImGui::SameLine(kRowPrefix + float(i) * (columnWidth + kGutter));
    const bool disabled = follows_first(n, name);
    ImGui::BeginDisabled(disabled);
    float typed = 0.0f;
    if (typed_cell("cell:" + name + "." + std::to_string(row), row < values.size() ? values[row] : 0.0f, "%.4f",
                   columnWidth, typed)) {
      edit_cell(s, n.id, name, row, typed);
      end_gesture(s);
    }
    ImGui::EndDisabled();
  }
  ImGui::SameLine(kRowPrefix + float(columns.size()) * (columnWidth + kGutter));
  const std::string& group = columns.front()->group;
  if (panel_parts::small_button(" x ", "delete:" + group + "." + std::to_string(row), places_))
    remove_row(s, n.id, group, row);
}

}  // namespace mforce::ui
