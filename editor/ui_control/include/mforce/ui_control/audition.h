#pragma once
#include <string>
#include <vector>
#include "mforce/ui_control/take.h"

namespace mforce::ui {

struct Session;

// Audition: step through a folder of WAVs (the Source, as mforce_cli
// --explore writes them, each beside its <name>.patch.json), and save the
// patch behind one worth keeping to a folder of saved patches (the Target).
// A variant plays on the output's Playback line, as a take does; the
// transport's Stop, Play and Generate end it. Nothing here removes a file:
// a saved patch retired is moved to the folder for retired patches.

// The Save box, while it waits for its answer.
struct SaveBox {
  bool open{false};
  std::string name;         // the name typed; filled with the variant's when the box opens
  bool overwrite{false};
  std::string words;        // why the last Save was refused, shown in the box
  bool resume{false};       // a variant was playing when Save was asked: it plays again after the box closes
};

struct Audition {
  bool open{false};                   // the window is shown
  std::string source, target;         // the folders chosen; empty for none
  std::string retired;                // where a retired patch is moved; handed in by the program
  std::vector<std::string> wavs;      // the Source's .wav files, by name, sorted
  int at{-1};                         // the variant loaded, an index into wavs; -1 for none
  bool autoAdvance{true};             // a variant that plays out is followed by the next
  bool playing{false};                // the variant is what the Playback line holds
  std::vector<std::string> saved;     // the Target's .json files, by name, sorted
  std::string selected;               // the saved list's selection, by name, so a scan keeps it; empty for none
  Take variant;                       // the variant loaded: never Generate's take
  SaveBox save;
  std::string retiring;               // the saved patch the Delete box waits on; empty when it waits on none
};

// The window shown, the Target scanned again; and hidden, a playing variant
// stopped.
void open_audition(Session& s);
void close_audition(Session& s);
// The Source chosen: its .wav files listed, nothing loaded, a playing
// variant stopped. The Target chosen: its .json files listed.
void set_audition_source(Session& s, const std::string& folder);
void set_audition_target(Session& s, const std::string& folder);
void set_retired_folder(Session& s, const std::string& folder);

// The variant `which` read (render's WAV reader, both channels) and played
// from its start at the output's rate; one that cannot be read leaves
// nothing playing and says so in status. Outside the list: nothing.
void play_variant(Session& s, int which);
void play_audition(Session& s);       // Play: the first when none is loaded, else the one loaded again
void stop_audition(Session& s);       // Stop: the variant silenced, still loaded
void repeat_variant(Session& s);      // the one loaded again from its start; nothing when none is
void next_variant(Session& s);        // the next; past the last, Stop
void previous_variant(Session& s);    // the one before; at the first, the first again
void set_auto_advance(Session& s, bool on);
// Once a frame, after keep_up: a variant that has played out (playing, and
// the line let go) is followed by the next when Auto-advance is on, else
// stopped.
void tick_audition(Session& s);

// Save...: the box opens with the variant's name, Overwrite off and no
// words; a playing variant stops until the box closes.
void ask_save_variant(Session& s);
// Save: <source>/<variant>.patch.json copied into the Target as `name`
// ('/' and '\' made '_', ".json" added when it does not end so). Refused,
// in the box's words and with the box left open: no variant, the source
// patch missing, no Target chosen, an empty name, a name that exists
// without `overwrite`, a copy that failed. Done: "Saved to <path>" in status,
// the box closed, the Target scanned again, and the variant played again
// from its start when it had been playing.
void save_variant(Session& s, const std::string& name, bool overwrite);
void cancel_save_variant(Session& s);   // the box closed; the variant plays again when it had been playing

// The saved list's selection, and Delete on it: the box waits on the file.
void select_saved(Session& s, const std::string& file);
void ask_retire(Session& s);
void cancel_retire(Session& s);
// `file` of the Target moved into the retired folder (made when missing)
// under its own name, or the first of <stem>_2.json, <stem>_3.json ... that
// is free: never over a file there. By a rename only: where that fails (no
// retired folder, one that cannot be made, another drive) nothing moves and
// status says why. Done: "Moved <file> to <path>" in status, the Target
// scanned again.
void retire_saved(Session& s, const std::string& file);

}  // namespace mforce::ui
