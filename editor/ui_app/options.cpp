#include "options.h"
#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include "crash_handler.h"
#include "mforce/ui_control/audition.h"
#include "mforce/ui_control/generating.h"
#include "mforce/ui_control/grouping.h"
#include "mforce/ui_control/listening.h"
#include "mforce/ui_control/mapping.h"
#include "mforce/ui_control/pane.h"
#include "mforce/ui_control/shapes.h"
#include "mforce/ui_control/waveforms.h"

namespace mforce::ui {

namespace {

const char* const kUsage =
    "usage: mforce_editor [patch.json] [--frames N] [--shot FILE] [--select NAME] [--tab note|passage|chords|drums]"
    " [--generate] [--pane waveforms|spectrum|keyboard] [--columns N] [--popout NAME] [--collapse] [--listen NAME]"
    " [--group NAME] [--shape NODE] [--shape-b] [--shape-generator] [--scrub X] [--mapping] [--audition FOLDER]"
    " [--crash-test fault|thread|throw|refusal]"
    " (the crash log goes to the file the environment variable MFORCE_EDITOR_CRASH_LOG names, when it is set)";

int frame_count(const std::string& text) {
  try {
    const int n = std::stoi(text);
    if (n >= 0) return n;
  } catch (const std::exception&) {                 // not a number, or out of range
  }
  throw std::runtime_error(std::string(kUsage) + ": N is a count of frames, 0 or more");
}

float scrub_place(const std::string& text) {
  try {
    const float x = std::stof(text);
    if (x >= 0.0f && x <= 1.0f) return x;
  } catch (const std::exception&) {                 // not a number, or out of range
  }
  throw std::runtime_error(std::string(kUsage) + ": --scrub X is a place from 0 to 1");
}

}  // namespace

Options read_options(int argc, char** argv) {
  Options o;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    const bool hasValue = i + 1 < argc;
    if (arg == "--frames" && hasValue) o.frames = frame_count(argv[++i]);
    else if (arg == "--shot" && hasValue) o.shot = argv[++i];
    else if (arg == "--select" && hasValue) o.select = argv[++i];
    else if (arg == "--tab" && hasValue) o.tab = argv[++i];
    else if (arg == "--generate") o.generate = true;
    else if (arg == "--pane" && hasValue) o.pane = argv[++i];
    else if (arg == "--columns" && hasValue) o.columns = frame_count(argv[++i]);
    else if (arg == "--popout" && hasValue) o.popout = argv[++i];
    else if (arg == "--collapse") o.collapse = true;
    else if (arg == "--listen" && hasValue) o.listen = argv[++i];
    else if (arg == "--group" && hasValue) o.group = argv[++i];
    else if (arg == "--shape" && hasValue) o.shape = argv[++i];
    else if (arg == "--shape-b") o.shapeB = true;
    else if (arg == "--shape-generator") o.shapeGenerator = true;
    else if (arg == "--scrub" && hasValue) o.scrub = scrub_place(argv[++i]);
    else if (arg == "--mapping") o.mapping = true;
    else if (arg == "--audition" && hasValue) o.audition = argv[++i];
    else if (arg == "--crash-test" && hasValue) o.crashTest = argv[++i];
    else if (!arg.empty() && arg[0] != '-' && o.patch.empty()) o.patch = arg;
    else throw std::runtime_error(kUsage);
  }
  if (!o.shot.empty() && o.frames < 1) throw std::runtime_error(std::string(kUsage) + ": --shot needs --frames");
  if (!o.tab.empty() && o.tab != "note" && o.tab != "passage" && o.tab != "chords" && o.tab != "drums")
    throw std::runtime_error(std::string(kUsage) + ": --tab names note, passage, chords or drums");
  if (!o.crashTest.empty() && o.crashTest != "fault" && o.crashTest != "thread" && o.crashTest != "throw" &&
      o.crashTest != "refusal")
    throw std::runtime_error(std::string(kUsage) + ": --crash-test names fault, thread, throw or refusal");
  if (!o.crashTest.empty() && crash_log_variable().empty())
    throw std::runtime_error(std::string(kUsage) +
                             ": --crash-test needs MFORCE_EDITOR_CRASH_LOG set to the file its log goes to");
  return o;
}

std::vector<std::string> selected_names(const std::string& select) {
  std::vector<std::string> names;
  std::size_t start = 0;
  while (start <= select.size()) {
    const std::size_t comma = std::min(select.find(',', start), select.size());
    if (comma > start) names.push_back(select.substr(start, comma - start));
    start = comma + 1;
  }
  return names;
}

void apply_picture_options(Session& s, const Options& o) {
  if (!o.group.empty()) {
    go_to(s, o.group, std::nullopt);
    open_group(s, o.group);
  }
  if (!o.listen.empty()) listen_at(s, o.listen);
  if (o.generate) generate(s);
  if (o.pane == "spectrum") show_pane_tab(s, Pane::Tab::Spectrum);
  else if (o.pane == "keyboard") show_pane_tab(s, Pane::Tab::Keyboard);
  if (o.columns > 0) set_columns(s.waves, o.columns);
  if (!o.popout.empty()) open_pop_out(s, o.popout == "Output" ? std::string() : o.popout);
  if (o.collapse) collapse_pane(s, true);
  set_scrub(s.waves, o.scrub);
  if (!o.shape.empty()) open_shape(s, o.shape);
  if (o.shapeB) show_curve(s, true);
  if (o.mapping) show_mapping(s, true);
  if (!o.audition.empty()) {
    set_audition_source(s, o.audition);
    open_audition(s);
  }
}

Transport with_tab(Transport t, const std::string& tab) {
  if (tab == "passage") t.mode = Transport::Mode::Passage;
  else if (tab == "chords") t.mode = Transport::Mode::Chords;
  else if (tab == "drums") t.mode = Transport::Mode::Drums;
  else t.mode = Transport::Mode::Note;
  return t;
}

}  // namespace mforce::ui
