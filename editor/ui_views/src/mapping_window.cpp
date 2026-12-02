#include "mforce/ui_views/mapping_window.h"
#include <string>
#include <imgui.h>
#include "panel_parts.h"

namespace mforce::ui {

namespace {

const ImVec4 kGold(0.85f, 0.72f, 0.30f, 1.0f);   // a dynamic pin's kind

// `words` with its tooltip while the mouse is on it.
void tip(std::string_view words) {
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%.*s", int(words.size()), words.data());
}

}  // namespace

void MappingWindow::table(const std::vector<MappingRow>& rows) {
  if (!ImGui::BeginTable("##mapping", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) return;
  ImGui::TableSetupColumn("Target", ImGuiTableColumnFlags_WidthStretch);
  ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthFixed, 110.0f);
  ImGui::TableSetupColumn("Driven by", ImGuiTableColumnFlags_WidthFixed, 130.0f);
  ImGui::TableSetupColumn("Shape", ImGuiTableColumnFlags_WidthFixed, 70.0f);
  ImGui::TableHeadersRow();
  for (const auto& row : rows) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(row.target.c_str());
    places_.note_item("mapping:row:" + row.target);
    ImGui::TableNextColumn();
    if (row.kind == "dynamic pin") {
      ImGui::TextColored(kGold, "%s", row.kind.c_str());
      tip(kDynamicPinTip);
    } else {
      ImGui::TextDisabled("%s", row.kind.c_str());
      tip(kFixedPinTip);
    }
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(row.drivenBy.c_str());
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(row.shape.c_str());
  }
  ImGui::EndTable();
}

void MappingWindow::draw(Session& s) {
  places_.clear();
  if (!s.mappingOpen) return;
  if (s.changes != changes_) {
    rows_ = mapping(s.open.patch);
    changes_ = s.changes;
  }
  ImGui::SetNextWindowSize(ImVec2(560, 380), ImGuiCond_FirstUseEver);
  bool open = true;
  if (ImGui::Begin("Parameter mapping", &open)) {
    places_.note("mapping:close", panel_parts::close_button());
    const std::string_view none = !s.open.patch.instrument ? kInstrumentsOnly : rows_.empty() ? kNothingDriven : "";
    if (!none.empty()) {
      ImGui::TextDisabled("%.*s", int(none.size()), none.data());
      places_.note_item("mapping:words");
    } else {
      table(rows_);
    }
  }
  ImGui::End();
  if (!open) show_mapping(s, false);
}

}  // namespace mforce::ui
