#include "mforce/ui_views/menu_bar.h"
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <imgui.h>
#include "mforce/patch/fragment_text.h"
#include "mforce/ui_control/audition.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/clipboard.h"
#include "mforce/ui_control/edits.h"
#include "mforce/ui_control/files.h"
#include "mforce/ui_control/generating.h"
#include "mforce/ui_control/mapping.h"
#include "mforce/ui_control/unsaved.h"
#include "mforce/ui_control/watchdog.h"

namespace mforce::ui {

namespace {

// A shortcut that works wherever the focus is. ImGuiInputFlags_RouteGlobal is
// ImGui's lowest-priority route, so a text field that has the keyboard keeps
// its own keys first (Ctrl+Z among them).
bool shortcut(ImGuiKeyChord keys) { return ImGui::Shortcut(keys, ImGuiInputFlags_RouteGlobal); }

}  // namespace

MenuBar::MenuBar(FileDialogs& dialogs, Clipboard& clipboard) : dialogs_(dialogs), clipboard_(clipboard) {}

void MenuBar::open(Session& s) {
  const std::string path = dialogs_.pick_open(FileKind::Patch);
  if (!path.empty()) request_open(s, path);
}

void MenuBar::save(Session& s) {
  if (s.open.path.empty()) save_as(s);
  else save_file(s);
}

void MenuBar::save_as(Session& s) {
  const std::string path = dialogs_.pick_save(FileKind::Patch, s.open.path);
  if (!path.empty()) save_file_as(s, path);
}

void MenuBar::shortcuts(Session& s) {
  if (shortcut(ImGuiMod_Ctrl | ImGuiKey_N)) request_new(s);
  if (shortcut(ImGuiMod_Ctrl | ImGuiKey_O)) open(s);
  if (shortcut(ImGuiMod_Ctrl | ImGuiKey_S)) save(s);
  if (shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S)) save_as(s);
  if (ImGui::GetIO().WantTextInput) return;
  if (shortcut(ImGuiMod_Ctrl | ImGuiKey_Z)) undo(s);
  if (shortcut(ImGuiMod_Ctrl | ImGuiKey_Y)) redo(s);
  if (shortcut(ImGuiMod_Ctrl | ImGuiKey_X))
    if (const std::string text = cut_text(s); !text.empty()) clipboard_.set_text(text);
  if (shortcut(ImGuiMod_Ctrl | ImGuiKey_C))
    if (const std::string text = copy_text(s); !text.empty()) clipboard_.set_text(text);
  if (shortcut(ImGuiMod_Ctrl | ImGuiKey_V)) paste_text(s, clipboard_.text(), std::nullopt);
  if (shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_A)) restart_audio(s, "by hand");
  if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) play_or_stop(s);
}

// Cut and Copy with something selected; Paste with a fragment on the clipboard.
void MenuBar::clipboard_items(Session& s) {
  const bool any = !s.selections.empty();
  const bool cut = ImGui::MenuItem("Cut", "Ctrl+X", false, any);
  places_.note_item("menu:Cut");
  const bool copy = ImGui::MenuItem("Copy", "Ctrl+C", false, any);
  places_.note_item("menu:Copy");
  const std::string held = clipboard_.text();
  bool fragment = !held.empty();
  try {
    if (fragment) (void)fragment_from_text(held);
  } catch (const std::exception&) {
    fragment = false;
  }
  const bool paste = ImGui::MenuItem("Paste", "Ctrl+V", false, fragment);
  places_.note_item("menu:Paste");
  if (cut)
    if (const std::string text = cut_text(s); !text.empty()) clipboard_.set_text(text);
  if (copy)
    if (const std::string text = copy_text(s); !text.empty()) clipboard_.set_text(text);
  if (paste) paste_text(s, held, std::nullopt);
}

void MenuBar::play_or_stop(Session& s) {
  if (playing(s)) stop(s);
  else play(s);
}

// Each file by its name, its full path as the tooltip; then Clear.
void MenuBar::recent(Session& s) {
  if (!ImGui::BeginMenu("Open Recent", !s.recent.paths.empty())) return;
  const auto paths = s.recent.paths;               // request_open may reorder the list
  for (const auto& path : paths) {
    ImGui::PushID(path.c_str());
    if (ImGui::MenuItem(std::filesystem::path(path).filename().string().c_str())) request_open(s, path);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", path.c_str());
    ImGui::PopID();
  }
  ImGui::Separator();
  if (ImGui::MenuItem("Clear")) clear_recent(s);
  ImGui::EndMenu();
}

void MenuBar::draw(Session& s) {
  places_.clear();
  shortcuts(s);
  if (!ImGui::BeginMenuBar()) return;
  const bool file = ImGui::BeginMenu("File");
  places_.note_item("menu:File");
  if (file) {
    if (ImGui::MenuItem("New", "Ctrl+N")) request_new(s);
    if (ImGui::MenuItem("Open...", "Ctrl+O")) open(s);
    recent(s);
    if (ImGui::MenuItem("Save", "Ctrl+S")) save(s);
    if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S")) save_as(s);
    ImGui::Separator();
    if (ImGui::MenuItem("Audition...")) open_audition(s);
    places_.note_item("menu:Audition...");
    ImGui::Separator();
    if (ImGui::MenuItem("Quit")) request_close(s);
    ImGui::EndMenu();
  }
  const bool edit = ImGui::BeginMenu("Edit");
  places_.note_item("menu:Edit");
  if (edit) {
    if (ImGui::MenuItem("Undo", "Ctrl+Z", false, !s.open.history.past.empty())) undo(s);
    if (ImGui::MenuItem("Redo", "Ctrl+Y", false, !s.open.history.future.empty())) redo(s);
    ImGui::Separator();
    clipboard_items(s);
    ImGui::Separator();
    if (ImGui::MenuItem("Parameter mapping...", nullptr, false, s.open.patch.instrument.has_value()))
      show_mapping(s, true);
    places_.note_item("menu:Parameter mapping...");
    ImGui::Separator();
    if (ImGui::MenuItem("Restart audio", "Ctrl+Shift+A")) restart_audio(s, "by hand");
    places_.note_item("menu:Restart audio");
    ImGui::EndMenu();
  }
  if (ImGui::BeginMenu("Transport")) {
    if (playing(s)) {
      if (ImGui::MenuItem("Stop", "Space")) stop(s);
    } else if (ImGui::MenuItem("Play", "Space")) {
      play(s);
    }
    ImGui::EndMenu();
  }
  if (ImGui::BeginMenu("View")) {
    if (ImGui::MenuItem("Arrange nodes", nullptr, false, !s.open.patch.graph.nodes.empty())) arrange(s);
    ImGui::EndMenu();
  }
  ImGui::EndMenuBar();
}

}  // namespace mforce::ui
