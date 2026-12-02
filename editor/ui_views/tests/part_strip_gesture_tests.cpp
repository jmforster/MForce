// The part strips and the Scrub slider under the headless editor's mouse: a
// partial set's and a formant's strip drawn before any Generate and with no
// arrow; the words under the mouse on each; the slider dragged, a wired set's
// words before a render and its bars at the scrub after one, and back to 0.
#include "mforce/testing/check.h"
#include "mforce/ui_control/files.h"
#include "mforce/ui_control/generating.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_control/tables.h"
#include "mforce/ui_control/waveforms.h"
#include "mforce/ui_views/headless.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace mforce;
using namespace mforce::ui;

namespace {

// An ExplicitPartials whose columns differ, its multEnv and amplEnv wired to an Envelope.
const std::string kEvolving = "patches/baselines/fadd_explicit_test.json";
// An instrument whose ExplicitPartials has its amplEnv wired to an Envelope
// (its two columns equal, so the test makes the first level of the second differ).
const std::string kViola = "patches/library/strings/viola_default.json";
const std::string kAlto = "patches/library/voice/sing_alto_A.json";          // a FormantPeaks

// A patch opened with the strips in four columns, so every one is in view.
struct Bench {
  Session s;
  HeadlessEditor e;
  explicit Bench(const std::string& patch) : e(start(s, patch)) { e.frames(3); }
  static Session& start(Session& s, const std::string& patch) {
    open_file(s, patch);
    set_columns(s.waves, 4);
    return s;
  }
};

// The ids of the patch's part strips of `kind`; with `evolving`, only partial sets that evolve.
std::vector<std::string> parts_of(const Session& s, PartStrip::Kind kind, bool evolving) {
  std::vector<std::string> ids;
  for (const auto& p : part_strips(s, kLeastFormantPoints))
    if (p.kind == kind && (!evolving || !p.evolved.empty())) ids.push_back(p.node);
  return ids;
}

const PartStrip* part_named(const std::vector<PartStrip>& parts, const std::string& node) {
  for (const auto& p : parts)
    if (p.node == node) return &p;
  return nullptr;
}

}  // namespace

void run_part_strip_draw_tests() {
  std::printf("part strips: drawn before any Generate, no arrow; the words under the mouse on a partial set and a formant\n");
  {
    Bench b(kEvolving);
    const auto parts = part_strips(b.s, kLeastFormantPoints);
    const int takes = b.s.takes;
    REQUIRE(!parts.empty() && b.s.take.mono.empty());
    for (const auto& p : parts) {
      CHECK(b.e.area("strip:" + p.node).has_value());
      CHECK(!b.e.area("arrow:" + p.node).has_value());
    }
    const auto ids = parts_of(b.s, PartStrip::Kind::Partials, true);
    REQUIRE(!ids.empty());
    const PartStrip& set = *part_named(parts, ids.front());
    const Area a = *b.e.area("strip:" + set.node);
    b.e.hover(Vec2{a.lo.x + 1.0f, a.centre().y});                      // the plot's left edge: the first partial
    char want[112];
    std::snprintf(want, sizeof want, "p1  m1=%.2f level1=%.3f  m2=%.2f level2=%.3f", double(set.levels[0].multiplier),
                  double(set.levels[0].level), double(set.evolved[0].multiplier), double(set.evolved[0].level));
    CHECK(b.e.strip_readout() == want);
    if (b.e.strip_readout() != want) std::printf("  readout: '%s', want '%s'\n", b.e.strip_readout().c_str(), want);
    b.e.hover(Vec2{b.e.canvas_origin().x + 50.0f, b.e.canvas_origin().y + 50.0f});
    CHECK(b.e.strip_readout().empty());
    CHECK(b.s.open.history.past.empty() && b.s.takes == takes);   // a hover changes nothing
  }
  Bench b(kAlto);
  const auto ids = parts_of(b.s, PartStrip::Kind::Formant, false);
  REQUIRE(!ids.empty());
  CHECK(!b.e.area("arrow:" + ids.front()).has_value());
  const Area a = *b.e.area("strip:" + ids.front());
  const float x1 = a.hi.x - 4.0f;                                    // the plot's right end
  b.e.hover(Vec2{(a.lo.x + x1) * 0.5f, a.centre().y});              // half way along a log axis from 20 Hz to 20 kHz
  const std::string words = b.e.strip_readout();
  const double hz = std::atof(words.c_str()), want = std::pow(10.0, (std::log10(20.0) + std::log10(20000.0)) / 2.0);
  CHECK(words.find(" Hz   gain ") != std::string::npos && std::fabs(hz - want) < 0.02 * want);
  if (std::fabs(hz - want) >= 0.02 * want) std::printf("  readout: '%s'\n", words.c_str());
  CHECK(b.s.open.history.past.empty());
}

void run_scrub_slider_tests() {
  std::printf("the Scrub slider: dragged; a wired set's words before a render, its bars at the scrub after one; back to 0\n");
  Bench b(kViola);
  edit_cell(b.s, "ExplicitPartials1", "ampl2", 0, 0.05f);
  end_gesture(b.s);
  b.e.frames(2);
  const auto ids = parts_of(b.s, PartStrip::Kind::Partials, true);
  REQUIRE(ids.size() == 1);
  const std::size_t steps = b.s.open.history.past.size();
  const auto slider = b.e.area("Scrub");
  REQUIRE(slider.has_value());
  const int changes = b.s.changes;
  REQUIRE(b.e.click_on("Scrub"));
  CHECK(std::fabs(b.s.waves.scrub - 0.5f) < 0.03f);
  b.e.frames(2);
  for (const auto& id : ids) {
    CHECK(b.e.area("scrub why:" + id).has_value());               // no take: the wired pin's feed has no strip
    CHECK(!b.e.area("scrub:" + id).has_value());
  }
  generate(b.s);
  b.e.frames(3);
  const int takes = b.s.takes;
  const std::size_t frames = b.s.take.mono.size();
  const auto at = part_strips_at(b.s, b.s.waves.scrub);
  for (const auto& id : ids) {
    CHECK(b.e.area("scrub:" + id).has_value());
    CHECK(!b.e.area("scrub why:" + id).has_value());
    const PartStrip* answer = part_named(at, id);
    CHECK(answer && answer->why.empty() && !answer->levels.empty());
  }
  b.e.drag(slider->centre(), Vec2{slider->lo.x - 40.0f, slider->centre().y});
  CHECK(b.s.waves.scrub == 0.0f);
  b.e.frames(2);
  for (const auto& id : ids) CHECK(!b.e.area("scrub:" + id).has_value() && !b.e.area("scrub why:" + id).has_value());
  // The scrub is how the strips are looked at: no edit, no step, the take as it was.
  CHECK(b.s.changes == changes && b.s.open.history.past.size() == steps);
  CHECK(b.s.takes == takes && b.s.take.mono.size() == frames);
}
