#pragma once
#include <array>
#include "mforce/ui_control/session.h"
#include "mforce/ui_views/file_dialogs.h"
#include "mforce/ui_views/places.h"

namespace mforce::ui {

// File > Audition...: a window of its own while session.audition.open. Two
// halves: the Source (its folder, Browse, which variant plays, Prev, Play or
// Stop, Repeat, Next, Auto-advance, Save..., and its WAVs, a click playing
// one) and the Target (its folder, Browse, and its saved patches, a click
// selecting one). Browse asks the dialogs for a folder; opening with no
// Source or no Target takes the folder remembered for each. Save... opens
// the box that names the copy; Delete, while the saved list has the keyboard
// and a patch is selected, opens the box that retires it (moves it out of
// the Target), answered by Enter, Move, Esc or Cancel. Every change is a call
// of ui_control/audition.h; its close box stops the variant.
class AuditionWindow {
public:
  explicit AuditionWindow(FileDialogs& dialogs) : dialogs_(dialogs) {}
  void draw(Session& s);
  // Where each thing was drawn last frame, each "audition:" and: "close",
  // "Browse source", "Browse target", "Prev", "Play", "Stop", "Repeat",
  // "Next", "Auto-advance", "Save...", "wav:<file>", "saved:<file>"; in the
  // Save box "name", "Overwrite if exists", "box:Save", "box:Cancel"; in
  // the retire box "box:Move", "box:Cancel".
  const Places& places() const { return places_; }

private:
  void take_remembered(Session& s);
  void source(Session& s);
  void buttons(Session& s);
  void target(Session& s);
  void save_box(Session& s);
  void retire_box(Session& s);

  FileDialogs& dialogs_;
  bool wasOpen_{false};              // the window was shown last frame
  bool naming_{false};               // the Save box was up last frame: its field holds what is typed
  std::array<char, 128> name_{};     // the name typed in the Save box, until Save takes it
  bool overwrite_{false};            // and its Overwrite box
  Places places_;
};

}  // namespace mforce::ui
