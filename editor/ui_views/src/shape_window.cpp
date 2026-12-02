// The shape editor's window: its frame, its toolbar and its three confirm
// boxes. The canvas is shape_canvas.cpp, the mouse on it shape_gestures.cpp,
// the Segment's generator shape_generator.cpp.
#include "mforce/ui_views/shape_window.h"
#include <string>
#include <imgui.h>
#include "mforce/patch/shape_edit.h"
#include "mforce/ui_control/shapes.h"
#include "panel_parts.h"

namespace mforce::ui {

namespace {

constexpr ImVec2 kFirstSize(760, 440);
constexpr float kPresetWidth = 110.0f, kBoxButtonWidth = 120.0f;
constexpr ImVec4 kReadOnly(0.9f, 0.6f, 0.3f, 1.0f);   // the read-only notice's orange
constexpr const char* kClearTitle = "Clear curve?";
constexpr const char* kBendsTitle = "Clear segment overrides?";
constexpr const char* kMorphTitle = "Remove morph?";

bool morphing(const Session& s) { return !shaper_shape(s.open.patch, s.shape.node).b.empty(); }

bool any_bent(const Session& s) {
  const ShaperShape shape = shaper_shape(s.open.patch, s.shape.node);
  for (const auto* bends : {&shape.bendsA, &shape.bendsB})
    for (const Bend& b : *bends)
      if (b.bent) return true;
  return false;
}

bool hysteresis_on(const Session& s) {
  for (const auto& n : s.open.patch.graph.nodes)
    if (n.id == s.shape.node) {
      const auto at = n.settings.find("hysteresis");
      return at != n.settings.end() && at->second != 0.0f;
    }
  return false;
}

}  // namespace

// The window, while session.shape names a node; its close box closes it.
// "###" gives the window one name whatever its title says, so a rename keeps it.
void ShapeWindow::draw(Session& s) {
  places_.clear();
  dots_.clear();
  if (s.shape.node.empty()) {
    press_ = Press::None;
    return;
  }
  ImGui::SetNextWindowSize(kFirstSize, ImGuiCond_FirstUseEver);
  bool open = true;
  const std::string title = shape_title(s) + "###shapeEditor";
  if (ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollWithMouse)) {
    places_.note("shape:close", panel_parts::close_button());
    why_.clear();
    toolbar(s);
    generator(s);
    canvas(s);
    boxes(s);
  }
  ImGui::End();
  if (!open) close_shape(s);
}

// "log x" (not for a Shaper), "Fit", a Segment's unit, a Shaper's own, then
// the count of points or the read-only notice, then "Clear overrides".
void ShapeWindow::toolbar(Session& s) {
  const bool shaper = s.shape.which == "shaper";
  if (!shaper) {
    bool logX = s.shape.logX;
    if (ImGui::Checkbox("log x", &logX)) set_shape_log_x(s, logX);
    places_.note_item("shape:log x");
    ImGui::SameLine();
  }
  if (ImGui::SmallButton("Fit")) fit_shape(s);
  places_.note_item("shape:Fit");
  ImGui::SameLine();
  const bool readOnly = shape_read_only(s);
  if (s.shape.which == "values") {
    ImGui::TextDisabled("x: %s", traces(s, kept_.points > 0 ? kept_.points : kLeastSamples).seconds ? "seconds" : "samples");
    ImGui::SameLine();
  } else if (shaper && !readOnly) {
    shaper_tools(s);
  }
  if (readOnly) ImGui::TextColored(kReadOnly, "%s", read_only_words(s).c_str());
  else ImGui::TextDisabled("(%d points)", int(shape_points(s).size()));
  if (shaper && !readOnly && any_bent(s)) {
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear overrides")) ask_shape_confirm(s, ShapeConfirm::ClearBends);
    places_.note_item("shape:Clear overrides");
  }
}

// "Add Morph", or the curve shown ("A" | "B", "Stick" | "Slip" under
// hysteresis) and "Remove Morph"; "Clear"; the preset box.
void ShapeWindow::shaper_tools(Session& s) {
  if (!morphing(s)) {
    if (ImGui::SmallButton("Add Morph")) add_morph(s);
    places_.note_item("shape:Add Morph");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Add a second curve; the morph pin blends A to B");
  } else {
    const bool named = hysteresis_on(s);
    if (ImGui::RadioButton(named ? "Stick" : "A", !s.shape.showB)) show_curve(s, false);
    places_.note_item("shape:A");
    ImGui::SameLine();
    if (ImGui::RadioButton(named ? "Slip" : "B", s.shape.showB)) show_curve(s, true);
    places_.note_item("shape:B");
    ImGui::SameLine();
    if (ImGui::SmallButton("Remove Morph")) ask_shape_confirm(s, ShapeConfirm::RemoveMorph);
    places_.note_item("shape:Remove Morph");
  }
  ImGui::SameLine();
  if (ImGui::SmallButton("Clear")) ask_shape_confirm(s, ShapeConfirm::Clear);
  places_.note_item("shape:Clear");
  ImGui::SameLine();
  presets(s);
  ImGui::SameLine();
}

// The nine presets in a box 110 wide; one chosen replaces the curve shown
// and the view is fitted to it.
void ShapeWindow::presets(Session& s) {
  ImGui::PushItemWidth(kPresetWidth);
  const bool open = ImGui::BeginCombo("##shaperPreset", "Preset\xE2\x80\xA6");   // "Preset…"
  places_.note_item("shape:Preset");
  if (open) {
    for (const std::string& name : shaper_presets()) {
      if (ImGui::Selectable(name.c_str())) {
        shaper_preset(s, name);
        fit_shape(s);
      }
      places_.note_item("shape:item:" + name);
    }
    ImGui::EndCombo();
  }
  ImGui::PopItemWidth();
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Replaces the current points");
}

// The box session.shape waits on, opened each frame while it waits.
void ShapeWindow::boxes(Session& s) {
  switch (s.shape.confirm) {
    case ShapeConfirm::Clear:
      box(s, kClearTitle,
          morphing(s) ? "Reset to the identity curve?\nBoth morph curves and all segment overrides are cleared."
                      : "Reset to the identity curve?\nAll points and segment overrides are cleared.",
          "Clear");
      break;
    case ShapeConfirm::ClearBends:
      box(s, kBendsTitle,
          "Reset every segment to the default interpolation?\nAll per-segment curve shapes on this node are cleared.",
          "Clear");
      break;
    case ShapeConfirm::RemoveMorph:
      box(s, kMorphTitle, "Collapse to a single curve?\nThe ACTIVE curve is kept; the other is deleted.", "Remove");
      break;
    case ShapeConfirm::None: break;
  }
}

// A box: its words, `yes` and "Cancel", each 120 wide. Clear's yes fits the
// view to the identity.
void ShapeWindow::box(Session& s, const char* title, const char* words, const char* yes) {
  ImGui::OpenPopup(title);
  if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
  ImGui::TextUnformatted(words);
  const ShapeConfirm what = s.shape.confirm;
  const bool agreed = ImGui::Button(yes, ImVec2(kBoxButtonWidth, 0));
  places_.note_item(std::string("shape:box:") + yes);
  ImGui::SameLine();
  const bool cancelled = ImGui::Button("Cancel", ImVec2(kBoxButtonWidth, 0));
  places_.note_item("shape:box:Cancel");
  if (agreed || cancelled) {
    answer_shape_confirm(s, agreed);
    if (agreed && what == ShapeConfirm::Clear) fit_shape(s);
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndPopup();
}

void ShapeWindow::note_words(const std::string& why) {
  if (why.empty() || why_.find(why) != std::string::npos) return;
  why_ += (why_.empty() ? "" : "\n") + why;
}

}  // namespace mforce::ui
