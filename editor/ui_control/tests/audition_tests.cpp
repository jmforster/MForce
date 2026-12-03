// Audition: every transport move over a folder of WAVs this test writes; a
// WAV at 22050 Hz played at the output's rate; a variant played out with and
// without Auto-advance; the transport's Stop, Play and Generate ending it
// with no advance; Generate's take untouched; Save's every sentence and its
// copy; a retire beside a file of the same name; a retire that cannot move.
// Every file is in a folder under the system's temporary folder made here.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "mforce/render/wav_writer.h"
#include "mforce/testing/check.h"
#include "mforce/ui_control/audition.h"
#include "mforce/ui_control/sounds.h"
#include "transport_fixture.h"

using namespace transport_fixture;

namespace {

namespace fs = std::filesystem;
using Line = AudioAdapter::Line;

// A folder under the system's temporary folder, deleted with its files at the end.
struct TempFolder {
  fs::path path;
  explicit TempFolder(const std::string& name) : path(fs::temp_directory_path() / ("mforce_ui_control_" + name)) {
    std::error_code ignored;
    fs::remove_all(path, ignored);
    fs::create_directories(path);
  }
  ~TempFolder() {
    std::error_code ignored;
    fs::remove_all(path, ignored);
  }
  std::string at(const std::string& name) const { return (path / name).string(); }
};

void write_text(const fs::path& path, const std::string& text) { std::ofstream(path, std::ios::binary) << text; }

std::string read_text(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// v1.wav, v2.wav and v3.wav, a tenth of a second each at 22050 Hz, and the
// patches behind v1 and v2 (v3 has none); `bad.wav` in a folder of its own.
struct Folders {
  TempFolder root{"audition"};
  std::string source = root.at("source"), target = root.at("target"), old = root.at("old"), bad = root.at("bad");
  Folders() {
    for (const auto& f : {source, target, old, bad}) fs::create_directories(f);
    const std::vector<float> tone(2 * 2205, 0.25f);
    for (const char* v : {"v1", "v2", "v3"}) (void)write_wav_16le_stereo((fs::path(source) / (std::string(v) + ".wav")).string(), 22050, tone);
    write_text(fs::path(source) / "v1.patch.json", "{\"v\": 1}");
    write_text(fs::path(source) / "v2.patch.json", "{\"v\": 2}");
    write_text(fs::path(source) / "notes.txt", "not a variant");
    write_text(fs::path(bad) / "bad.wav", "not a wav");
  }
};

const Sound* line(Session& s) { return s.audio.playing(Line::Playback); }

// The output run until the variant has played and keep_up let it go.
bool play_out(Session& s) {
  for (int k = 0; k < 100 && line(s) != nullptr; ++k) {
    (void)run(s, 1);
    keep_up(s);
  }
  return line(s) == nullptr;
}

}  // namespace

void run_audition_transport_tests() {
  std::printf("audition: the Source listed, Play, Next, Prev, Repeat, Stop, a WAV at its own rate, one unread\n");
  Folders f;
  Session s;
  CHECK(s.audition.autoAdvance && !s.audition.playing && s.audition.at == -1);
  repeat_variant(s);                                  // nothing loaded: nothing
  play_audition(s);                                   // no WAVs: nothing
  CHECK(line(s) == nullptr && s.audition.at == -1);
  set_audition_source(s, f.source);
  CHECK((s.audition.wavs == std::vector<std::string>{"v1.wav", "v2.wav", "v3.wav"}) && s.audition.at == -1 && line(s) == nullptr);
  repeat_variant(s);
  CHECK(line(s) == nullptr && !s.audition.playing);
  play_audition(s);
  REQUIRE(s.audition.at == 0 && s.audition.playing && line(s) != nullptr);
  CHECK(s.audition.variant.sampleRate == 22050 && s.audition.variant.frames == 2205 && s.take.stereo.empty());
  const auto* sound = static_cast<const TakeSound*>(line(s));   // the audition's own: a TakeSound
  CHECK(sound->frames() >= 4799 && sound->frames() <= 4801);     // a tenth of a second at the output's 48000
  next_variant(s);
  CHECK(s.audition.at == 1 && line(s) != sound);
  previous_variant(s);
  CHECK(s.audition.at == 0);
  const Sound* first = line(s);
  previous_variant(s);                                // at the first: the first again, from its start
  CHECK(s.audition.at == 0 && s.audition.playing && line(s) != first);
  repeat_variant(s);
  CHECK(s.audition.at == 0 && s.audition.playing);
  play_variant(s, 2);
  next_variant(s);                                    // past the last: Stop
  CHECK(s.audition.at == 2 && !s.audition.playing && line(s) == nullptr);
  play_audition(s);                                   // the one loaded, again
  CHECK(s.audition.at == 2 && s.audition.playing);
  stop_audition(s);
  CHECK(s.audition.at == 2 && !s.audition.playing && line(s) == nullptr);
  play_variant(s, 3);
  play_variant(s, -1);
  CHECK(s.audition.at == 2 && line(s) == nullptr);
  play_variant(s, 1);
  set_audition_source(s, f.bad);                      // another Source: the variant stops, nothing loaded
  CHECK(!s.audition.playing && line(s) == nullptr && s.audition.at == -1 && s.audition.wavs.size() == 1);
  play_audition(s);
  CHECK(s.status == "Audition: could not read " + (fs::path(f.bad) / "bad.wav").string());
  CHECK(!s.audition.playing && line(s) == nullptr);
  play_variant(s, 0);
  set_audition_source(s, f.root.at("no_such_folder"));
  CHECK(s.audition.wavs.empty() && !s.audition.playing);
  next_variant(s);
  previous_variant(s);
  CHECK(s.audition.at == -1 && line(s) == nullptr);
}

void run_audition_played_out_tests() {
  std::printf("audition: played out with and without Auto-advance; Stop, Play and Generate end it\n");
  Folders f;
  Session s;
  set_audition_source(s, f.source);
  play_variant(s, 0);
  tick_audition(s);                                   // still playing: nothing
  CHECK(s.audition.at == 0 && s.audition.playing);
  REQUIRE(play_out(s));
  CHECK(s.audition.playing);                          // the line let go; the tick has not seen it yet
  tick_audition(s);
  CHECK(s.audition.at == 1 && s.audition.playing && line(s) != nullptr);
  play_variant(s, 2);
  REQUIRE(play_out(s));
  tick_audition(s);
  CHECK(s.audition.at == 2 && !s.audition.playing && line(s) == nullptr);
  set_auto_advance(s, false);
  play_variant(s, 0);
  REQUIRE(play_out(s));
  tick_audition(s);
  CHECK(s.audition.at == 0 && !s.audition.playing && line(s) == nullptr);
  set_auto_advance(s, true);
  play_variant(s, 0);
  stop(s);                                            // the transport's Stop
  tick_audition(s);
  CHECK(s.audition.at == 0 && !s.audition.playing && line(s) == nullptr);
  play_variant(s, 1);
  play(s);                                            // the transport's Play, with no patch to play
  tick_audition(s);
  CHECK(s.audition.at == 1 && !s.audition.playing);

  Session o;
  open_file(o, kOboe);
  generate(o);
  REQUIRE(!o.take.stereo.empty());
  const Take before = o.take;
  const int takes = o.takes;
  set_audition_source(o, f.source);
  play_variant(o, 0);
  next_variant(o);
  generate(o);                                        // the transport's Generate ends it
  tick_audition(o);
  CHECK(o.audition.at == 1 && !o.audition.playing);
  CHECK(o.takes > takes && o.take.stripIds == before.stripIds && o.take.strips.size() == before.strips.size());
  const Take kept = o.take;
  const int keptTakes = o.takes;
  play_variant(o, 0);
  CHECK(play_out(o));
  tick_audition(o);
  CHECK(o.audition.at == 1);
  CHECK(o.take.stereo == kept.stereo && o.take.strips == kept.strips && o.takes == keptTakes);   // an audition never touches the take
  play_variant(o, 1);
  open_file(o, kOboe);                                // a patch opened lets the line go: the audition ends
  tick_audition(o);
  CHECK(o.audition.at == 1 && !o.audition.playing);
}

void run_audition_save_tests() {
  std::printf("audition: Save's every sentence, its copy, and the variant resumed\n");
  Folders f;
  Session s;
  set_audition_source(s, f.source);
  ask_save_variant(s);
  save_variant(s, "x", false);
  CHECK(s.audition.save.open && s.audition.save.words == "No variant selected.");
  cancel_save_variant(s);
  CHECK(!s.audition.save.open && s.audition.save.words.empty() && !s.audition.playing);
  play_variant(s, 0);
  ask_save_variant(s);
  CHECK(s.audition.save.open && s.audition.save.name == "v1" && !s.audition.save.overwrite && s.audition.save.resume);
  CHECK(!s.audition.playing && line(s) == nullptr);   // quiet while the box waits
  save_variant(s, "v1", false);
  CHECK(s.audition.save.words == "No Target folder chosen: choose one with its Browse first.");
  set_audition_target(s, f.target);
  save_variant(s, "", false);
  CHECK(s.audition.save.words == "Name is empty." && s.audition.save.open && !s.audition.playing);
  s.status.clear();
  save_variant(s, "a/b\\c", false);
  const fs::path saved = fs::path(f.target) / "a_b_c.json";
  CHECK(s.status == "Saved to " + saved.string() && read_text(saved) == "{\"v\": 1}");
  CHECK(!s.audition.save.open && s.audition.save.words.empty());
  CHECK((s.audition.saved == std::vector<std::string>{"a_b_c.json"}));
  CHECK(s.audition.playing && s.audition.at == 0 && line(s) != nullptr);   // it had been playing: again from its start
  play_variant(s, 1);
  ask_save_variant(s);
  save_variant(s, "a_b_c.json", false);
  CHECK(s.audition.save.words == "A patch with that name already exists. Tick 'Overwrite' to replace it.");
  CHECK(read_text(saved) == "{\"v\": 1}");
  save_variant(s, "a_b_c", true);
  CHECK(read_text(saved) == "{\"v\": 2}" && !s.audition.save.open && s.audition.at == 1 && s.audition.playing);
  ask_save_variant(s);
  const std::string drive = fs::path(f.target).root_name().string() == "Q:" ? "R:" : "Q:";
  save_variant(s, drive + "take", true);              // another drive than the Target's: it would leave it
  CHECK(s.audition.save.words == "That name would leave the Target folder." && s.audition.save.open);
  const std::string own = fs::path(f.target).root_name().string();
  save_variant(s, own + "take", true);                // the Target's own drive: inside it, but a ':'
  CHECK(s.audition.save.words == "A name cannot hold ':'." && s.audition.save.open);
  save_variant(s, "take:2", true);
  CHECK(s.audition.save.words == "A name cannot hold ':'." && s.audition.save.open);
  CHECK(!fs::exists(fs::path(drive + "take.json")) && !fs::exists(fs::path(own + "take.json")));
  CHECK(!fs::exists(fs::path("take.json")) && !fs::exists(fs::path("take")));
  CHECK((s.audition.saved == std::vector<std::string>{"a_b_c.json"}));
  std::size_t inTarget = 0;
  for (const auto& e : fs::directory_iterator(f.target)) inTarget += e.is_regular_file() ? 1 : 0;
  CHECK(inTarget == 1);                               // nothing written there either
  cancel_save_variant(s);
  stop_audition(s);
  play_variant(s, 2);
  stop_audition(s);
  ask_save_variant(s);
  CHECK(!s.audition.save.resume && s.audition.save.name == "v3");
  save_variant(s, "v3", false);
  CHECK(s.audition.save.words == "Source patch not found: " + (fs::path(f.source) / "v3.patch.json").string());
  cancel_save_variant(s);
  CHECK(!s.audition.playing && line(s) == nullptr);   // it had not been playing
  play_variant(s, 0);
  ask_save_variant(s);
  cancel_save_variant(s);
  CHECK(s.audition.playing && s.audition.at == 0);
}

void run_audition_retire_tests() {
  std::printf("audition: a saved patch retired beside one of its name; a retire that cannot move\n");
  Folders f;
  write_text(fs::path(f.target) / "keep.json", "A");
  write_text(fs::path(f.target) / "other.json", "C");
  write_text(fs::path(f.old) / "keep.json", "B");
  Session s;
  set_audition_target(s, f.target);
  CHECK((s.audition.saved == std::vector<std::string>{"keep.json", "other.json"}));
  ask_retire(s);
  CHECK(s.audition.retiring.empty());                 // nothing selected: nothing waits
  select_saved(s, "keep.json");
  ask_retire(s);
  CHECK(s.audition.retiring == "keep.json");
  cancel_retire(s);
  CHECK(s.audition.retiring.empty());
  retire_saved(s, "keep.json");
  CHECK(s.status == "Could not move keep.json: there is no folder for retired patches; nothing moved");
  CHECK(fs::exists(fs::path(f.target) / "keep.json"));
  write_text(f.root.path / "afile", "a file, not a folder");
  set_retired_folder(s, (f.root.path / "afile" / "old").string());
  retire_saved(s, "keep.json");
  CHECK(s.status.rfind("Could not move keep.json: the folder ", 0) == 0 && s.status.find("; nothing moved") != std::string::npos);
  CHECK(read_text(fs::path(f.target) / "keep.json") == "A");
  set_retired_folder(s, f.old);
  ask_retire(s);
  retire_saved(s, "keep.json");
  const fs::path moved = fs::path(f.old) / "keep_2.json";
  CHECK(s.status == "Moved keep.json to " + moved.string());
  CHECK(read_text(fs::path(f.old) / "keep.json") == "B" && read_text(moved) == "A");
  CHECK(!fs::exists(fs::path(f.target) / "keep.json") && s.audition.selected.empty() && s.audition.retiring.empty());
  CHECK((s.audition.saved == std::vector<std::string>{"other.json"}));
  write_text(fs::path(f.target) / "keep.json", "D");
  retire_saved(s, "keep.json");
  CHECK(read_text(fs::path(f.old) / "keep_3.json") == "D" && read_text(moved) == "A");

  write_text(fs::path(f.target) / "new.json", "E");
  select_saved(s, "other.json");
  open_audition(s);                                   // the Target scanned again, the selection kept
  CHECK(s.audition.open && (s.audition.saved == std::vector<std::string>{"new.json", "other.json"}) && s.audition.selected == "other.json");
  set_audition_source(s, f.source);
  play_variant(s, 0);
  close_audition(s);
  CHECK(!s.audition.open && !s.audition.playing && line(s) == nullptr);
}
