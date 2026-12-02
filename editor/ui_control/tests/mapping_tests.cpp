// The parameter mapping: oboe1's rows word for word; a patch made here where
// a note's field reaches a pin through two Curves (a row), through a Sine (no
// row), directly (a row), and a setting through a Curve (a row); a plain
// sound's none; and the count over the measured set, printed.
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "mforce/patch/edit.h"
#include "mforce/testing/check.h"
#include "mforce/ui_control/mapping.h"
#include "mforce/ui_model/open_patch.h"
#include "transport_fixture.h"

using namespace transport_fixture;

namespace {

bool row_is(const MappingRow& r, const char* target, const char* kind, const char* drivenBy, const char* shape) {
  return r.target == target && r.kind == kind && r.drivenBy == drivenBy && r.shape == shape;
}

void print(const std::vector<MappingRow>& rows) {
  for (const auto& r : rows)
    std::printf("    %s | %s | %s | %s\n", r.target.c_str(), r.kind.c_str(), r.drivenBy.c_str(), r.shape.c_str());
}

// A note face whose frequency reaches osc through two Curves and wobble
// directly, osc's amplitude through wobble (a Sine), and whose velocity
// drives the string's brightness once a note through a Curve; a tapped feed
// of the frequency into wobble's amplitude.
Patch made_patch() {
  Patch p;
  (void)set_instrument(p, InstrumentBlock{});
  (void)add_face(p, "Note1", Vec2{-300, 0});
  const std::string pitch = face_field(p, "Note1", "frequency");
  const std::string velocity = face_field(p, "Note1", "velocity");
  (void)add_node(p, "CurveNode", "c1", 1, Vec2{0, 0});
  (void)add_node(p, "CurveNode", "c2", 2, Vec2{0, 100});
  (void)add_node(p, "CurveNode", "c3", 3, Vec2{0, 200});
  (void)add_node(p, "SineSource", "osc", 4, Vec2{300, 0});
  (void)add_node(p, "SineSource", "wobble", 5, Vec2{300, 100});
  (void)add_node(p, "KSString", "ks", 6, Vec2{300, 200});
  (void)connect(p, "c1", "source", pitch, false);
  (void)connect(p, "c2", "source", "c1", false);
  (void)connect(p, "osc", "frequency", "c2", false);
  (void)connect(p, "wobble", "frequency", pitch, false);
  (void)connect(p, "wobble", "amplitude", pitch, true);
  (void)connect(p, "osc", "amplitude", "wobble", false);
  (void)connect(p, "c3", "source", velocity, false);
  (void)feed_setting(p, "ks", "brightness", "c3");
  (void)set_output(p, "osc");
  return p;
}

}  // namespace

void run_mapping_tests() {
  std::printf("the mapping: oboe1's rows, two Curves, a Sine, a setting, a plain sound, the measured set\n");
  Session s;
  open_file(s, kOboe);
  const auto oboe = mapping(s.open.patch);
  print(oboe);
  REQUIRE(oboe.size() == 3);
  CHECK(row_is(oboe[0], "WhiteNoise.amplitude", "fixed pin", "Note1.frequency", "curve"));
  CHECK(row_is(oboe[1], "Damp_lpf.cutoffFreq", "fixed pin", "Note2.frequency", "curve"));
  CHECK(row_is(oboe[2], "Pitch_vibrato.frequency", "fixed pin", "Note3.frequency", "direct"));

  const Patch p = made_patch();
  const auto rows = mapping(p);
  print(rows);
  REQUIRE(rows.size() == 3);
  CHECK(row_is(rows[0], "osc.frequency", "fixed pin", "Note1.frequency", "curve"));
  CHECK(row_is(rows[1], "wobble.frequency", "fixed pin", "Note1.frequency", "direct"));
  CHECK(row_is(rows[2], "ks.brightness", "dynamic pin", "Note1.velocity", "curve"));

  Session plain;
  open_file(plain, kPlain);
  CHECK(!plain.open.patch.instrument && mapping(plain.open.patch).empty());

  int count = 0, patches = 0;
  for (const char* folder : {"patches/library", "patches/baselines"})
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
      if (entry.path().extension() != ".json") continue;
      const std::size_t n = mapping(open_patch(entry.path().generic_string()).patch).size();
      count += int(n);
      patches += n > 0 ? 1 : 0;
    }
  std::printf("  the measured set: %d rows in %d patches\n", count, patches);

  CHECK(!s.mappingOpen);
  show_mapping(s, true);
  CHECK(s.mappingOpen);
  show_mapping(s, false);
  CHECK(!s.mappingOpen);
}
