#pragma once
#include <string>
#include <vector>
#include "mforce/ui_control/session.h"
#include "mforce/ui_control/transport.h"

namespace mforce::ui {

// The command line: mforce_editor [patch.json] [--frames N] [--shot FILE] [--select NAME] [--tab NAME]
//   [--generate] [--pane NAME] [--columns N] [--popout NAME] [--collapse] [--listen NAME] [--group NAME]
//   [--shape NODE] [--shape-b] [--shape-generator] [--scrub X] [--mapping] [--audition FOLDER]
//   [--crash-test fault|thread|throw|refusal]
struct Options {
  std::string patch;         // opened at start; empty for none
  int frames{-1};            // frames to draw before exiting; -1: until the window is closed
  std::string shot;          // where the last frame is written as a BMP; empty for none
  std::string select;        // what is selected before the first frame, names joined by commas; empty for none
  std::string tab;           // the transport tab shown first: note, passage, chords or drums; empty for note
  // For pictures, each applied before the first frame:
  bool generate{false};      // a Generate on the tab shown
  std::string pane;          // the pane's tab shown: waveforms, spectrum or keyboard; empty for waveforms
  int columns{0};            // the strips' columns; 0 leaves them as they are
  std::string popout;        // a strip popped out, by its node ("Output" for the output)
  bool collapse{false};      // the pane collapsed
  std::string listen;        // the node listened to
  std::string group;         // the group gone into, from the level it is shown at
  std::string shape;         // the node whose shape editor is open
  bool shapeB{false};        // a morphing Shaper's curve B shown in it
  bool shapeGenerator{false};   // a Segment's pulse-train generator opened in it
  float scrub{0.0f};         // the Scrub slider's place, 0 to 1
  bool mapping{false};       // the Parameter mapping window open
  std::string audition;      // the Audition window open on this Source folder; empty for closed
  // For the proof of the crash log:
  std::string crashTest;     // after the frames: fault, thread, throw or refusal; refused unless the
                             // variable MFORCE_EDITOR_CRASH_LOG names the log's file (crash_handler.h)
};

// Throws std::runtime_error with the usage on a command line it cannot read.
Options read_options(int argc, char** argv);

// `t` showing the tab `--tab` names (note, passage, chords, drums).
Transport with_tab(Transport t, const std::string& tab);

// The picture options applied to the session, each a call of ui_control, in
// the order the program would take them: the group gone into, listen,
// generate, then the pane and its scrub, then the shape editor, the mapping
// and Audition.
void apply_picture_options(Session& s, const Options& o);

// The names --select gives, joined by commas, each its own.
std::vector<std::string> selected_names(const std::string& select);

}  // namespace mforce::ui
