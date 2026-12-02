#include "mforce/ui_views/audition_window.h"
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>
#include <imgui.h>
#include "mforce/ui_control/audition.h"
#include "panel_parts.h"

namespace mforce::ui {

namespace {

constexpr const char* kSaveTitle = "Save curated patch";
constexpr const char* kRetireTitle = "Retire saved patch";

const char* or_none(const std::string& folder) { return folder.empty() ? "(none)" : folder.c_str(); }

}  // namespace

// The Source and the Target remembered by the dialogs, for each the window
// opens without.
void AuditionWindow::take_remembered(Session& s) {
  if (s.audition.source.empty())
    if (const std::string f = dialogs_.remembered_folder(FileKind::AuditionSource); !f.empty())
      set_audition_source(s, f);
  if (s.audition.target.empty())
    if (const std::string f = dialogs_.remembered_folder(FileKind::AuditionTarget); !f.empty())
      set_audition_target(s, f);
}

// Prev, Play or Stop, Repeat, Next, Auto-advance, Save...: none while there are no WAVs.
void AuditionWindow::buttons(Session& s) {
  Audition& a = s.audition;
  const auto button = [&](const char* words) {
    const bool pressed = ImGui::Button(words);
    places_.note_item(std::string("audition:") + words);
    ImGui::SameLine();
    return pressed;
  };
  ImGui::BeginDisabled(a.wavs.empty());
  if (button("Prev")) previous_variant(s);
  if (a.playing) {
    if (button("Stop")) stop_audition(s);
  } else if (button("Play")) {
    play_audition(s);
  }
  if (button("Repeat")) repeat_variant(s);
  if (button("Next")) next_variant(s);
  bool advance = a.autoAdvance;
  if (ImGui::Checkbox("Auto-advance", &advance)) set_auto_advance(s, advance);
  places_.note_item("audition:Auto-advance");
  ImGui::SameLine();
  if (ImGui::Button("Save...")) ask_save_variant(s);
  places_.note_item("audition:Save...");
  ImGui::EndDisabled();
}

void AuditionWindow::source(Session& s) {
  const Audition& a = s.audition;
  ImGui::TextUnformatted("Source folder:");
  ImGui::SameLine();
  if (ImGui::Button("Browse##audition_browse"))
    if (const std::string f = dialogs_.pick_folder(FileKind::AuditionSource); !f.empty()) set_audition_source(s, f);
  places_.note_item("audition:Browse source");
  ImGui::TextWrapped("%s", or_none(a.source));
  if (a.wavs.empty()) {
    ImGui::TextDisabled("(no .wav files in the selected folder)");
  } else {
    ImGui::Text("Variant %d of %d:  %s", a.at + 1, int(a.wavs.size()),
                a.at >= 0 ? a.wavs[std::size_t(a.at)].c_str() : "(none)");
  }
  buttons(s);
  ImGui::Separator();
  if (ImGui::BeginChild("##audition_list", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
    const std::vector<std::string> wavs = a.wavs;   // a copy: a click may change the list while it is walked
    for (std::size_t i = 0; i < wavs.size(); ++i) {
      if (ImGui::Selectable(wavs[i].c_str(), int(i) == s.audition.at)) play_variant(s, int(i));
      places_.note_item("audition:wav:" + wavs[i]);
    }
  }
  ImGui::EndChild();
}

// The Target's folder and its saved patches. Delete acts on the selection
// only while this list has the keyboard and no field takes text, so it
// cannot meet the canvas's Delete.
void AuditionWindow::target(Session& s) {
  ImGui::TextUnformatted("Target folder:");
  ImGui::SameLine();
  if (ImGui::Button("Browse##curated_browse"))
    if (const std::string f = dialogs_.pick_folder(FileKind::AuditionTarget); !f.empty()) set_audition_target(s, f);
  places_.note_item("audition:Browse target");
  ImGui::TextWrapped("%s", or_none(s.audition.target));
  ImGui::Separator();
  if (ImGui::BeginChild("##audition_jsonlist", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
    if (s.audition.saved.empty()) ImGui::TextDisabled("(no .json patches in the target folder)");
    const std::vector<std::string> saved = s.audition.saved;
    for (const auto& file : saved) {
      if (ImGui::Selectable(file.c_str(), file == s.audition.selected)) select_saved(s, file);
      places_.note_item("audition:saved:" + file);
    }
    if (ImGui::IsWindowFocused() && !ImGui::GetIO().WantTextInput && !s.audition.selected.empty() &&
        ImGui::IsKeyPressed(ImGuiKey_Delete))
      ask_retire(s);
  }
  ImGui::EndChild();
}

// The Save box, up while session.audition.save waits: the name (the
// variant's when it opens), Overwrite, why the last Save was refused.
void AuditionWindow::save_box(Session& s) {
  SaveBox& box = s.audition.save;
  if (!box.open) {
    naming_ = false;
    return;
  }
  if (!naming_) {
    name_.fill('\0');
    std::memcpy(name_.data(), box.name.data(), std::min(box.name.size(), name_.size() - 1));
    overwrite_ = box.overwrite;
    naming_ = true;
  }
  ImGui::OpenPopup(kSaveTitle);                     // each frame while it waits; once open, it stays open
  if (!ImGui::BeginPopupModal(kSaveTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
  ImGui::TextUnformatted("Save the .patch.json behind this variant.");
  ImGui::Text("Target folder: %s", s.audition.target.empty() ? "(none: choose one with its Browse)"
                                                              : s.audition.target.c_str());
  ImGui::Spacing();
  ImGui::TextUnformatted("Name:");
  ImGui::SameLine();
  ImGui::SetNextItemWidth(320.0f);
  ImGui::InputText("##save_name", name_.data(), name_.size());
  places_.note_item("audition:name");
  ImGui::Checkbox("Overwrite if exists", &overwrite_);
  places_.note_item("audition:Overwrite if exists");
  if (!box.words.empty()) ImGui::TextWrapped("%s", box.words.c_str());
  ImGui::Spacing();
  if (ImGui::Button("Save")) save_variant(s, name_.data(), overwrite_);
  places_.note_item("audition:box:Save");
  ImGui::SameLine();
  if (ImGui::Button("Cancel")) cancel_save_variant(s);
  places_.note_item("audition:box:Cancel");
  if (!s.audition.save.open) ImGui::CloseCurrentPopup();
  ImGui::EndPopup();
}

// The retire box, up while session.audition.retiring names a saved patch:
// Enter or Move moves it to the retired folder, Esc or Cancel leaves it.
void AuditionWindow::retire_box(Session& s) {
  if (s.audition.retiring.empty()) return;
  const std::string file = s.audition.retiring;
  ImGui::OpenPopup(kRetireTitle);
  if (!ImGui::BeginPopupModal(kRetireTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
  ImGui::Text("Move %s out of the Target folder to %s?", file.c_str(), or_none(s.audition.retired));
  ImGui::TextDisabled("Enter to move, Esc to cancel.");
  ImGui::Spacing();
  const bool move = ImGui::Button("Move", ImVec2(100, 0));
  places_.note_item("audition:box:Move");
  ImGui::SameLine();
  const bool cancel = ImGui::Button("Cancel", ImVec2(100, 0));
  places_.note_item("audition:box:Cancel");
  if (move || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) retire_saved(s, file);
  else if (cancel || ImGui::IsKeyPressed(ImGuiKey_Escape)) cancel_retire(s);
  if (s.audition.retiring.empty()) ImGui::CloseCurrentPopup();
  ImGui::EndPopup();
}

void AuditionWindow::draw(Session& s) {
  places_.clear();
  if (s.audition.open && !wasOpen_) take_remembered(s);
  wasOpen_ = s.audition.open;
  if (!s.audition.open) return;
  ImGui::SetNextWindowSize(ImVec2(780, 480), ImGuiCond_FirstUseEver);
  bool open = true;
  if (ImGui::Begin("Audition", &open, ImGuiWindowFlags_NoCollapse)) {
    places_.note("audition:close", panel_parts::close_button());
    const float half = ImGui::GetContentRegionAvail().x * 0.5f - ImGui::GetStyle().ItemSpacing.x * 0.5f;
    if (ImGui::BeginChild("##audition_left", ImVec2(half, 0), ImGuiChildFlags_Borders)) source(s);
    ImGui::EndChild();
    ImGui::SameLine();
    if (ImGui::BeginChild("##audition_right", ImVec2(0, 0), ImGuiChildFlags_Borders)) target(s);
    ImGui::EndChild();
  }
  ImGui::End();
  save_box(s);
  retire_box(s);
  if (!open) close_audition(s);
}

}  // namespace mforce::ui
