// mforce_editor, the patch editor.
//
//   mforce_editor [patch.json] [--frames N] [--shot FILE] [--select NAME[,NAME...]] [--tab NAME]
//                 [--generate] [--pane NAME] [--columns N] [--popout NAME] [--collapse] [--listen NAME]
//                 [--group NAME] [--shape NODE] [--shape-b] [--shape-generator] [--scrub X] [--mapping]
//                 [--audition FOLDER]
//                 [--crash-test fault|thread|throw|refusal]
//
// Run from the repository root. A patch named is opened at start; with none,
// a new patch is shown, as File > New gives. --group NAME goes into that
// group, --select NAME,... selects those things before the first frame,
// and --tab NAME (note, passage, chords, drums) is the transport tab shown
// (all for pictures); the rest set up the pane, the shape editor, the
// mapping and Audition for a picture (options.h). --frames N
// draws N frames and exits with 0, writing nothing but the --shot picture of
// the last frame. The first MIDI port is opened at start when there is one.
// A failure is shown in a message box ("could not start" before the window
// is up, "stopped" after) and the exit code is 1. A fault, or a throw nobody
// catches, is logged to %APPDATA%\MForce\mforce_editor_crash.log, or to
// the file the environment variable MFORCE_EDITOR_CRASH_LOG names when it is
// set; --crash-test proves that log, and is refused unless the variable is
// set, so a proof never writes under %APPDATA% (crash_handler.h).
#include <random>
#include <stdexcept>
#include <string>
#include "app_loop.h"
#include "app_window.h"
#include "build_stamp_reader.h"
#include "crash_handler.h"
#include "error_box.h"
#include "options.h"
#include "settings_folder.h"
#include "system_clipboard.h"
#include "win32_file_dialogs.h"
#include "mforce/ui_control/audition.h"
#include "mforce/ui_control/edits.h"
#include "mforce/ui_control/files.h"
#include "mforce/ui_control/generating.h"
#include "mforce/ui_control/midi.h"
#include "mforce/ui_control/selecting.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_model/folder_memory.h"
#include "mforce/ui_model/recent_files.h"
#include "mforce/ui_views/editor_views.h"

namespace {

using namespace mforce::ui;

// What main hands the run, and what the run tells main's catch.
struct Run {
  const Options* options{nullptr};
  bool windowUp{false};
};

// After the frames, the proof --crash-test asks for: a fault on this thread
// or another, a throw nobody catches below main, or an edit the engine
// refuses, which the control catches (nothing is logged).
void crash_test(Session& s, const std::string& test) {
  if (test == "fault") (void)crash_test_fault();
  else if (test == "thread") crash_test_thread();
  else if (test == "throw") crash_test_throw();
  else if (test == "refusal") edit_value(s, "no such node", "amplitude", 1.0f);
}

int run_editor(void* arg) {
  Run& started = *static_cast<Run*>(arg);
  const Options& options = *started.options;
  const SettingsFiles files = options.frames < 0 ? settings_files() : SettingsFiles{};
  AppWindow window(1400, 900, "MForce", files.imguiIni);
  started.windowUp = true;
  Session session;
  session.seeds.seed(std::random_device{}());   // a new node's seed is random, kept in its file
  session.audio.open();                           // before any player is built: its rate is final here
  set_retired_folder(session, "patches/old");     // where Audition moves a saved patch it retires
  open_first_midi(session);
  session.stamp = read_build_stamp();
  if (!files.recentFiles.empty()) session.recent = read_recent_files(files.recentFiles);
  if (options.patch.empty()) new_file(session);
  else open_file(session, options.patch);
  if (!options.tab.empty()) set_transport(session, with_tab(session.transport, options.tab));
  apply_picture_options(session, options);
  if (!options.select.empty()) select_nodes(session, selected_names(options.select));
  FolderMemory folders = files.folders.empty() ? FolderMemory{} : read_folder_memory(files.folders);
  Win32FileDialogs dialogs(folders);
  SystemClipboard clipboard;
  EditorViews views(dialogs, clipboard);
  if (options.shapeGenerator) views.open_shape_generator();
  run(window, session, views, options);
  if (!options.crashTest.empty()) crash_test(session, options.crashTest);
  if (!files.recentFiles.empty()) write_recent_files(session.recent, files.recentFiles);
  if (!files.folders.empty()) write_folder_memory(folders, files.folders);
  return 0;
}

}  // namespace

// Under --frames with no --crash-test no log is installed and the run is
// called plainly; otherwise the log is installed first and the run goes
// inside the guard that logs a throw nobody below catches. The catch here
// still shows its box (not in a proof run).
int main(int argc, char** argv) {
  Run run;
  bool proof = false;
  try {
    const Options options = read_options(argc, argv);
    proof = !options.crashTest.empty();
    run.options = &options;
    if (options.frames >= 0 && !proof) return run_editor(&run);
    install_crash_log(proof);
    return run_logged(run_editor, &run);
  } catch (const std::exception& e) {
    if (!proof) show_error_box(run.windowUp ? "MForce stopped" : "MForce could not start", e.what());
    return 1;
  }
}
