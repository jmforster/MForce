// The Envelope in the properties panel: "Stages", the preset box and Apply,
// the stage table (a dragged cell is one step, the sound following at the
// release), and the plot of the run the engine makes for a note of the
// keyboard's length.
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>
#include <imgui.h>
#include "mforce/patch/preview.h"
#include "mforce/patch/shape_edit.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/tables.h"
#include "mforce/ui_views/properties_panel.h"
#include "panel_parts.h"

namespace mforce::ui {

namespace {

// A shown column of the stage table: its name, its header, its width, and
// how its drag goes.
struct StageColumn {
  const char* name;
  const char* header;
  float width, speed, lo, hi;
  const char* format;
};
// The Curve column ("type") is a combo between Max Secs and the rest; it is drawn apart.
constexpr StageColumn kBefore[] = {
    {"percent", "Pct", 60.0f, 0.005f, 0.0f, 1.0f, "%.3f"},
    {"startVal", "Start", 60.0f, 0.01f, -10.0f, 10.0f, "%.3f"},
    {"endVal", "End", 60.0f, 0.01f, -10.0f, 10.0f, "%.3f"},
};
constexpr StageColumn kAfter[] = {
    {"power", "Power", 60.0f, 0.05f, 0.0f, 10.0f, "%.2f"},
    {"minSec", "Min Secs", 60.0f, 0.005f, 0.0f, 99.0f, "%.3f"},
    {"maxSec", "Max Secs", 60.0f, 0.05f, 0.0f, 99.0f, "%.2f"},
};
constexpr const char* kCurveHeader = "Curve";
constexpr float kCurveWidth = 90.0f, kPresetWidth = 80.0f, kPlotHeight = 110.0f;
constexpr float kSecondsHi = 99.0f;                // in seconds mode the first column is a duration
constexpr int kPlotPoints = 256;
constexpr const char* kShownColumns[] = {"percent", "startVal", "endVal", "type", "power", "minSec", "maxSec"};

std::vector<float> column_of(const Node& n, const std::string& name) {
  const auto at = n.arrays.find(name);
  return at == n.arrays.end() ? std::vector<float>() : at->second;
}

std::string upper(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::toupper(c)); });
  return text;
}

void centred(const char* words) {
  const float room = ImGui::GetColumnWidth() - ImGui::CalcTextSize(words).x;
  if (room > 0.0f) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + room * 0.5f);
  ImGui::TextUnformatted(words);
}

std::size_t stage_rows(const Node& n) {
  std::size_t rows = 0;
  bool first = true;
  for (const char* c : kShownColumns) {
    const std::size_t size = column_of(n, c).size();
    rows = first ? size : std::min(rows, size);
    first = false;
  }
  return rows;
}

std::vector<std::string> curve_labels() {
  const TypeDeclarations* d = type_declarations("Envelope");
  const TypeDeclarations::Array* a = d ? d->array("type") : nullptr;
  return a ? a->labels : std::vector<std::string>();
}

}  // namespace

void PropertiesPanel::envelope(Session& s, const Node& n) {
  panel_parts::heading_rule();
  panel_parts::grey("Stages");
  const std::vector<std::string> presets = envelope_presets();
  if (envelopePreset_ < 0 || envelopePreset_ >= int(presets.size())) envelopePreset_ = int(presets.size()) - 1;
  ImGui::TextUnformatted("Preset");
  ImGui::SameLine();
  ImGui::SetNextItemWidth(kPresetWidth);
  const bool open = ImGui::BeginCombo("##envpreset", presets.empty() ? "" : upper(presets[std::size_t(envelopePreset_)]).c_str());
  places_.note_item("combo:preset");
  if (open) {
    for (std::size_t k = 0; k < presets.size(); ++k) {
      if (ImGui::Selectable(upper(presets[k]).c_str(), int(k) == envelopePreset_)) envelopePreset_ = int(k);
      places_.note_item("item:" + upper(presets[k]));
    }
    ImGui::EndCombo();
  }
  ImGui::SameLine();
  if (panel_parts::small_button("Apply", "button:Apply", places_) && !presets.empty())
    apply_envelope_preset(s, n.id, presets[std::size_t(envelopePreset_)]);
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Lay the stages out as this preset with its defaults;\nedit the values in the table below.");
  const auto mode = n.settings.find("timeMode");
  const bool seconds = mode != n.settings.end() && mode->second == 1.0f;
  // Its columns keep their widths: a panel narrower than the table scrolls it sideways.
  const std::size_t rows = stage_rows(n);
  const float height = panel_parts::scrolled_table_height(rows, true);
  if (ImGui::BeginTable("stages", 8, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollX,
                        ImVec2(0.0f, height))) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    centred(seconds ? "Secs" : kBefore[0].header);
    for (std::size_t i = 1; i < std::size(kBefore); ++i) { ImGui::TableNextColumn(); centred(kBefore[i].header); }
    ImGui::TableNextColumn();
    centred(kCurveHeader);
    for (const auto& c : kAfter) { ImGui::TableNextColumn(); centred(c.header); }
    ImGui::TableNextColumn();
    for (std::size_t r = 0; r < rows; ++r) stage_row(s, n, r, seconds);
    ImGui::EndTable();
  }
  if (panel_parts::small_button(" + Add Stage ", "add:stages", places_)) add_row(s, n.id, "stages");
  envelope_plot(s, n);
}

// One stage: each shown cell dragged (a step for the whole drag, the sound
// following at the release), the Curve a combo, " x ".
void PropertiesPanel::stage_row(Session& s, const Node& n, std::size_t row, bool seconds) {
  const std::string at = "." + std::to_string(row);
  ImGui::TableNextRow();
  auto drag = [&](const StageColumn& c, float hi) {
    ImGui::TableNextColumn();
    float v = column_of(n, c.name)[row];
    ImGui::SetNextItemWidth(c.width);
    if (ImGui::DragFloat(("##cell:" + std::string(c.name) + at).c_str(), &v, c.speed, c.lo, hi, c.format))
      edit_cell(s, n.id, c.name, row, v);
    places_.note_item("cell:" + std::string(c.name) + at);
    if (ImGui::IsItemDeactivated()) end_gesture(s);
  };
  drag(kBefore[0], seconds ? kSecondsHi : kBefore[0].hi);
  drag(kBefore[1], kBefore[1].hi);
  drag(kBefore[2], kBefore[2].hi);
  ImGui::TableNextColumn();
  const std::vector<std::string> labels = curve_labels();
  const int type = int(column_of(n, "type")[row]);
  ImGui::SetNextItemWidth(kCurveWidth);
  const bool open = ImGui::BeginCombo(("##combo:type" + at).c_str(),
                                      type >= 0 && type < int(labels.size()) ? labels[std::size_t(type)].c_str() : "?");
  places_.note_item("combo:type" + at);
  if (open) {
    for (std::size_t k = 0; k < labels.size(); ++k) {
      if (ImGui::Selectable(labels[k].c_str(), int(k) == type)) {
        edit_cell(s, n.id, "type", row, float(k));
        end_gesture(s);
      }
      places_.note_item("item:" + labels[k]);
    }
    ImGui::EndCombo();
  }
  for (const auto& c : kAfter) drag(c, c.hi);
  ImGui::TableNextColumn();
  if (panel_parts::small_button(" x ", "delete:stages" + at, places_)) remove_row(s, n.id, "stages", row);
}

// The run the engine makes for a note of the keyboard's length, asked again
// only when the patch, the length or the node changed; under it, how long it is.
void PropertiesPanel::envelope_plot(Session& s, const Node& n) {
  KeptPlot& kept = envelopeKept_;
  if (kept.node != n.id || kept.changes != s.changes || kept.seconds != s.keyboard.seconds) {
    const EnvelopeRun run = envelope_shape(s.open.patch, n.id, kPlotPoints, s.keyboard.seconds);
    kept = KeptPlot{n.id, s.changes, s.keyboard.seconds, run.values, run.seconds};
  }
  float lo = 0.0f, hi = 1.0f;
  panel_parts::padded_range(kept.values, lo, hi);
  (void)panel_parts::plot("plot:envelope", kept.values, lo, hi, kPlotHeight, "", false, places_);
  ImGui::TextDisabled("0 .. %.3g s, a note of the keyboard's length", double(kept.length));
}

}  // namespace mforce::ui
