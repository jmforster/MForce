// Audition's window under the headless editor's mouse: File > Audition...,
// the folders remembered at opening, Browse on each side, a click on a WAV,
// Prev, Play, Stop, Repeat, Next, Auto-advance, the close box; the
// transport's Stop and Play ending a variant.
#include <cstdio>
#include "audition_bench.h"

using namespace audition_bench;

namespace {

const Sound* line(Session& s) { return s.audio.playing(AudioAdapter::Line::Playback); }

}  // namespace

void run_audition_window_tests() {
  std::printf("audition: opened from File with the remembered Source, Browse each side, a WAV clicked, every button, closed\n");
  Bench b;
  b.dialogs.remembered[FileKind::AuditionSource] = b.f.source;
  const auto before = files_under(b.f.root);
  REQUIRE(b.open_window());
  CHECK(b.s.audition.open && b.s.audition.source == b.f.source && b.s.audition.wavs.size() == 3);
  CHECK(b.s.audition.target.empty() && b.dialogs.asked == 0);       // nothing remembered for it
  CHECK(b.e.click_on("audition:Browse source") && b.dialogs.asked == 1 && b.s.audition.source == b.f.source);
  CHECK(b.e.click_on("audition:Browse target") && b.s.audition.target == b.f.target);
  CHECK(b.s.audition.saved.size() == 4);
  b.e.frames(2);
  CHECK(b.e.click_on("audition:wav:v2.wav") && b.s.audition.at == 1 && b.s.audition.playing && line(b.s));
  b.holds();
  b.e.frames(2);
  CHECK(b.e.click_on("audition:Prev") && b.s.audition.at == 0 && b.s.audition.playing);
  CHECK(b.e.click_on("audition:Stop") && !b.s.audition.playing && !line(b.s) && b.s.audition.at == 0);
  b.e.frames(2);
  CHECK(b.e.click_on("audition:Play") && b.s.audition.playing && b.s.audition.at == 0 && line(b.s));
  const Sound* first = line(b.s);
  b.e.frames(2);
  CHECK(b.e.click_on("audition:Repeat") && b.s.audition.playing && b.s.audition.at == 0 && line(b.s) != first);
  CHECK(b.e.click_on("audition:Next") && b.s.audition.at == 1 && b.s.audition.playing);
  b.holds();
  CHECK(b.e.click_on("audition:Auto-advance") && !b.s.audition.autoAdvance);
  CHECK(b.e.click_on("audition:Auto-advance") && b.s.audition.autoAdvance);
  CHECK(b.e.click_on("audition:close") && !b.s.audition.open && !b.s.audition.playing && !line(b.s));
  b.e.frames(1);
  CHECK(!b.e.area("audition:Prev").has_value());
  b.holds();
  CHECK(files_under(b.f.root) == before);                             // nothing written, moved or removed
}

void run_audition_transport_end_tests() {
  std::printf("audition: the transport's Stop, Space and Generate end a playing variant, with no advance\n");
  Bench b;
  REQUIRE(b.open_window());
  const auto close = b.e.area("audition:close");                     // the window dragged by its title bar off the transport
  REQUIRE(close.has_value());
  b.e.drag(Vec2{close->lo.x - 120.0f, close->centre().y}, Vec2{close->lo.x - 120.0f, close->centre().y + 300.0f});
  b.e.frames(2);
  REQUIRE(b.e.click_on("audition:Browse source"));
  b.e.frames(2);
  REQUIRE(b.e.click_on("audition:wav:v1.wav") && b.s.audition.playing);
  REQUIRE(b.e.drawn("Stop") && !b.e.drawn("Play"));                  // a variant playing: the transport offers Stop
  CHECK(b.e.click("Stop") && !b.s.audition.playing && b.s.audition.at == 0 && !line(b.s));
  b.holds();
  b.e.frames(2);
  REQUIRE(b.e.click_on("audition:wav:v2.wav") && b.s.audition.playing);
  b.e.click_canvas_corner();                                           // the keys away from the window's list
  b.e.press_space();
  CHECK(!b.s.audition.playing && b.s.audition.at == 1 && !line(b.s));
  b.holds();
  b.e.frames(2);
  REQUIRE(b.e.click_on("audition:wav:v3.wav") && b.s.audition.playing);
  REQUIRE(b.e.click("Generate"));
  b.e.frames(2);
  CHECK(!b.s.audition.playing && b.s.audition.at == 2 && b.s.takes > b.takes);
}

void run_audition_reopen_scan_tests() {
  std::printf("audition: the window opened a second time lists a file added to the Target since\n");
  Bench b;
  REQUIRE(b.open_window());
  CHECK(b.e.click_on("audition:Browse target") && b.s.audition.saved.size() == 4);
  b.e.frames(2);
  CHECK(b.e.area("audition:saved:a.json").has_value() && !b.e.area("audition:saved:e.json").has_value());
  CHECK(b.e.click_on("audition:close") && !b.s.audition.open);
  write_text(fs::path(b.f.target) / "e.json", "e");
  b.e.settle();
  REQUIRE(b.open_window());
  CHECK(b.s.audition.open && b.s.audition.saved.size() == 5);
  CHECK(b.e.area("audition:saved:e.json").has_value());
  b.holds();
}
