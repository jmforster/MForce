#pragma once
// Audition's window under the headless editor: folders this test makes under
// the system's temporary folder (three WAVs and the patches behind two of
// them; a Target with saved patches; a retired folder), file dialogs that
// answer with those folders, oboe1 open and rendered, and what must still
// hold after every gesture.
#include "mforce/render/wav_writer.h"
#include "mforce/testing/check.h"
#include "mforce/ui_control/audition.h"
#include "mforce/ui_control/files.h"
#include "mforce/ui_control/generating.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_views/file_dialogs.h"
#include "mforce/ui_views/headless.h"
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace audition_bench {

using namespace mforce;
using namespace mforce::ui;
namespace fs = std::filesystem;

// Dialogs whose folder picker answers with the folder the test sets, and
// remembers it under its kind, as the program's does.
class FolderDialogs final : public FileDialogs {
public:
  std::string source, target;        // what pick_folder answers for each kind
  std::map<FileKind, std::string> remembered;
  int asked{0};
  std::string pick_open(FileKind) override { return {}; }
  std::string pick_save(FileKind, const std::string&) override { return {}; }
  std::string pick_folder(FileKind kind) override {
    ++asked;
    const std::string f = kind == FileKind::AuditionSource ? source : target;
    remembered[kind] = f;
    return f;
  }
  std::string remembered_folder(FileKind kind) override {
    const auto it = remembered.find(kind);
    return it == remembered.end() ? std::string() : it->second;
  }
};

inline void write_text(const fs::path& path, const std::string& text) { std::ofstream(path, std::ios::binary) << text; }

inline std::string read_text(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Every file under `root`, by its path from there, with its bytes.
inline std::map<std::string, std::string> files_under(const fs::path& root) {
  std::map<std::string, std::string> files;
  for (const auto& entry : fs::recursive_directory_iterator(root))
    if (entry.is_regular_file()) files[fs::relative(entry.path(), root).generic_string()] = read_text(entry.path());
  return files;
}

// The folders: source/ (v1.wav, v2.wav, v3.wav, a tenth of a second each at
// 22050 Hz; v1.patch.json and v2.patch.json), target/ (a.json, b.json,
// c.json, d.json) and old/ (empty), all under one folder made fresh and
// removed at the end.
struct Folders {
  fs::path root = fs::temp_directory_path() / "mforce_ui_views_audition";
  std::string source = (root / "source").string(), target = (root / "target").string(), old = (root / "old").string();
  Folders() {
    std::error_code ignored;
    fs::remove_all(root, ignored);
    for (const auto& f : {source, target, old}) fs::create_directories(f);
    const std::vector<float> tone(2 * 2205, 0.25f);
    for (const char* v : {"v1", "v2", "v3"})
      (void)write_wav_16le_stereo((fs::path(source) / (std::string(v) + ".wav")).string(), 22050, tone);
    write_text(fs::path(source) / "v1.patch.json", "{\"v\": 1}");
    write_text(fs::path(source) / "v2.patch.json", "{\"v\": 2}");
    for (const char* p : {"a", "b", "c", "d"}) write_text(fs::path(target) / (std::string(p) + ".json"), p);
  }
  ~Folders() {
    std::error_code ignored;
    fs::remove_all(root, ignored);
  }
  Folders(const Folders&) = delete;
  Folders& operator=(const Folders&) = delete;
};

// oboe1 open and rendered, the retired folder the test's, the dialogs
// answering with the test's folders; the window opened from File.
struct Bench {
  Folders f;
  FolderDialogs dialogs;
  Session s;
  HeadlessEditor e;
  int takes{0};
  std::size_t frames{0};
  Bench() : e(start(s, f, dialogs), dialogs) {
    e.frames(3);
    takes = s.takes;
    frames = s.take.mono.size();
  }
  static Session& start(Session& s, const Folders& f, FolderDialogs& d) {
    open_file(s, "patches/library/winds/oboe1.json");
    generate(s);
    set_retired_folder(s, f.old);
    d.source = f.source;
    d.target = f.target;
    return s;
  }
  bool open_window() { return e.click_on("menu:File") && e.click_on("menu:Audition...") && (e.frames(2), true); }
  // What must hold after every gesture: Generate's take as it was; the
  // Playback line holding a variant only while Audition says it plays.
  void holds() {
    CHECK(s.takes == takes && s.take.mono.size() == frames);
    if (s.audition.playing) CHECK(s.audio.playing(AudioAdapter::Line::Playback) != nullptr);
  }
};

}  // namespace audition_bench
