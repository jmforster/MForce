// The Segment's pulse-train generator in the shape window: its fields, the
// two ways to generate, and "Show variance".
#include <cstdint>
#include <string>
#include <imgui.h>
#include "mforce/ui_control/shapes.h"
#include "mforce/ui_views/shape_window.h"

namespace mforce::ui {

namespace {

constexpr float kFieldWidth = 110.0f;

}  // namespace

// Under its header, while the shape can be edited: the fields, then
// "Generate (new seed)", "Reuse seed", "Show variance" and what the
// buttons do. Each generation fits the view to the new points.
void ShapeWindow::generator(Session& s) {
  if (s.shape.which != "values" || shape_read_only(s)) return;
  if (openGenerator_) ImGui::SetNextItemOpen(true);
  openGenerator_ = false;
  const bool open = ImGui::CollapsingHeader("Generate \xE2\x80\x94 Pulse Train");   // "Generate — Pulse Train"
  places_.note_item("shape:Generate");
  if (!open) return;
  PulseTrain g = s.shape.pulse;
  if (generator_fields(g)) set_pulse_train(s, g);
  if (ImGui::Button("Generate (new seed)")) {
    make_pulse_train_new_seed(s, g);
    fit_shape(s);
  }
  places_.note_item("shape:Generate (new seed)");
  ImGui::SameLine();
  if (ImGui::Button("Reuse seed")) {
    make_pulse_train(s, g);
    fit_shape(s);
  }
  places_.note_item("shape:Reuse seed");
  ImGui::SameLine();
  bool variance = s.shape.showVariance;
  if (ImGui::Checkbox("Show variance", &variance)) show_variance(s, variance);
  places_.note_item("shape:Show variance");
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Ghost traces of the node's widthVarPct/valVarPct re-randomization\n(nothing to show while both "
                      "are 0)");
  ImGui::SameLine();
  ImGui::TextDisabled("replaces the current points");
  ImGui::Separator();
}

// The fields, 110 wide, three to a line, each with its old range, speed and
// format; true when one changed.
bool ShapeWindow::generator_fields(PulseTrain& g) {
  const PulseTrain was = g;
  ImGui::PushItemWidth(kFieldWidth);
  ImGui::DragInt("pulses", &g.pulses, 0.2f, 1, 64);
  places_.note_item("shape:pulse:pulses");
  ImGui::SameLine();
  ImGui::DragFloat("width", &g.width, 1.0f, 1.0f, 4000.0f, "%.0f");
  places_.note_item("shape:pulse:width");
  ImGui::SameLine();
  ImGui::DragFloat("widthRamp", &g.widthRamp, 0.02f, 0.1f, 8.0f, "%.2f");
  places_.note_item("shape:pulse:widthRamp");
  ImGui::DragFloat("spacing", &g.spacing, 1.0f, 0.0f, 8000.0f, "%.0f");
  places_.note_item("shape:pulse:spacing");
  ImGui::SameLine();
  ImGui::DragFloat("spacingRamp", &g.spacingRamp, 0.02f, 0.05f, 8.0f, "%.2f");
  places_.note_item("shape:pulse:spacingRamp");
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("<1: sparse->dense (pile up)\n>1: dense->sparse");
  ImGui::SameLine();
  ImGui::DragFloat("peakEnd", &g.peakEnd, 0.01f, 0.0f, 1.0f, "%.2f");
  places_.note_item("shape:pulse:peakEnd");
  ImGui::DragFloat("varPct", &g.varPct, 0.005f, 0.0f, 1.0f, "%.2f");
  places_.note_item("shape:pulse:varPct");
  ImGui::SameLine();
  ImGui::Checkbox("bipolar", &g.bipolar);
  places_.note_item("shape:pulse:bipolar");
  ImGui::SameLine();
  int seed = int(g.seed & 0x7fffffffu);              // the field shows the seed's 31 bits
  if (ImGui::InputInt("seed", &seed, 0, 0)) g.seed = std::uint32_t(seed);
  places_.note_item("shape:pulse:seed");
  ImGui::PopItemWidth();
  return g.pulses != was.pulses || g.width != was.width || g.widthRamp != was.widthRamp || g.spacing != was.spacing ||
         g.spacingRamp != was.spacingRamp || g.peakEnd != was.peakEnd || g.varPct != was.varPct ||
         g.bipolar != was.bipolar || g.seed != was.seed;
}

}  // namespace mforce::ui
