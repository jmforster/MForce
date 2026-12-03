// Audition's folders: the lists scanned, a variant's patch saved into the
// Target, and a saved patch moved to the retired folder. Nothing here
// removes a file, and only Save with Overwrite replaces one.
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>
#include "mforce/ui_control/audition.h"
#include "mforce/ui_control/session.h"

namespace mforce::ui {

namespace {

namespace fs = std::filesystem;   // a namespace alias: a shorter name for std::filesystem

// The names of the files in `folder` whose extension is `ext` in any case,
// sorted; none for a folder that is not there.
std::vector<std::string> files_in(const std::string& folder, const std::string& ext) {
  std::vector<std::string> names;
  std::error_code ec;
  if (folder.empty() || !fs::is_directory(folder, ec)) return names;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    if (!it->is_regular_file(ec)) continue;
    std::string e = it->path().extension().string();
    std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (e == ext) names.push_back(it->path().filename().string());
  }
  std::sort(names.begin(), names.end());
  return names;
}

// The Target listed again, its selection kept while its file is still there.
void scan_target(Audition& a) {
  a.saved = files_in(a.target, ".json");
  if (std::find(a.saved.begin(), a.saved.end(), a.selected) == a.saved.end()) a.selected.clear();
}

// The name a saved patch takes: '/' and '\' made '_', ".json" added when it
// does not end so; empty for an empty name.
std::string saved_name(std::string name) {
  if (name.empty()) return name;
  std::replace(name.begin(), name.end(), '/', '_');
  std::replace(name.begin(), name.end(), '\\', '_');
  if (name.size() < 5 || name.substr(name.size() - 5) != ".json") name += ".json";
  return name;
}

// The variant's patch copied into the Target as `name`: the path written, or
// (empty path) why not in `why`.
fs::path copy_variant(const Audition& a, const std::string& name, bool overwrite, std::string& why) {
  if (a.at < 0 || a.at >= int(a.wavs.size())) {
    why = "No variant selected.";
    return {};
  }
  const fs::path from = fs::path(a.source) / (fs::path(a.wavs[std::size_t(a.at)]).stem().string() + ".patch.json");
  std::error_code ec;
  if (!fs::exists(from, ec)) {
    why = "Source patch not found: " + from.string();
    return {};
  }
  if (a.target.empty()) {
    why = "No Target folder chosen: choose one with its Browse first.";
    return {};
  }
  const std::string file = saved_name(name);
  if (file.empty()) {
    why = "Name is empty.";
    return {};
  }
  // A name such as "C:take" carries a drive of its own, and `/` then gives
  // back the name alone, outside the Target.
  const fs::path to = fs::path(a.target) / file;
  if (to.parent_path() != (fs::path(a.target) / "x").parent_path()) {
    why = "That name would leave the Target folder.";
    return {};
  }
  if (file.find(':') != std::string::npos) {
    why = "A name cannot hold ':'.";
    return {};
  }
  fs::create_directories(a.target, ec);
  if (fs::exists(to, ec) && !overwrite) {
    why = "A patch with that name already exists. Tick 'Overwrite' to replace it.";
    return {};
  }
  fs::copy_file(from, to, overwrite ? fs::copy_options::overwrite_existing : fs::copy_options::none, ec);
  if (ec) {
    why = "Copy failed: " + ec.message();
    return {};
  }
  return to;
}

// `file`'s own name in `folder`, or the first of <stem>_2, <stem>_3 ... that
// is free. A name whose look fails is not free: the search stops there with
// `ec` set, and that name is returned for the words.
fs::path free_name(const fs::path& folder, const fs::path& file, std::error_code& ec) {
  fs::path to = folder / file;
  for (int n = 2; fs::exists(to, ec) && !ec; ++n)
    to = folder / (file.stem().string() + "_" + std::to_string(n) + file.extension().string());
  return to;
}

}  // namespace

void set_audition_source(Session& s, const std::string& folder) {
  stop_audition(s);
  s.audition.source = folder;
  s.audition.wavs = files_in(folder, ".wav");
  s.audition.at = -1;
}

void set_audition_target(Session& s, const std::string& folder) {
  s.audition.target = folder;
  scan_target(s.audition);
}

void save_variant(Session& s, const std::string& name, bool overwrite) {
  Audition& a = s.audition;
  a.save.name = name;
  a.save.overwrite = overwrite;
  std::string why;
  const fs::path to = copy_variant(a, name, overwrite, why);
  if (to.empty()) {
    a.save.words = why;                           // the box stays open, the variant quiet
    return;
  }
  s.status = "Saved to " + to.string();
  scan_target(a);
  const bool resume = a.save.resume;
  a.save = SaveBox{};
  if (resume) repeat_variant(s);
}

void select_saved(Session& s, const std::string& file) { s.audition.selected = file; }

void ask_retire(Session& s) { s.audition.retiring = s.audition.selected; }

void cancel_retire(Session& s) { s.audition.retiring.clear(); }

void retire_saved(Session& s, const std::string& file) {
  Audition& a = s.audition;
  a.retiring.clear();
  const fs::path from = fs::path(a.target) / file;
  std::error_code ec;
  if (a.retired.empty()) {
    s.status = "Could not move " + file + ": there is no folder for retired patches; nothing moved";
    return;
  }
  if (fs::create_directories(a.retired, ec); ec || !fs::is_directory(a.retired, ec)) {
    s.status = "Could not move " + file + ": the folder " + a.retired + " cannot be made (" + ec.message() + "); nothing moved";
    return;
  }
  const fs::path to = free_name(a.retired, fs::path(file).filename(), ec);
  if (!ec) fs::rename(from, to, ec);              // never over a file: only onto a name seen free
  if (ec) s.status = "Could not move " + file + " to " + to.string() + ": " + ec.message() + "; nothing moved";
  else s.status = "Moved " + file + " to " + to.string();
  scan_target(a);
}

}  // namespace mforce::ui
