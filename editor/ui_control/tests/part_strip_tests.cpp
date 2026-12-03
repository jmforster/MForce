// The part strips as plain data: which nodes get one and what each holds,
// asked of the engine's previews; the partial sets at the scrub, from pins
// that hold numbers, from a pin wired to an Envelope after a Generate, and
// from a feed with no strip; the pane's order; and the cache made again only
// when the patch, the take or the scrub changed.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "mforce/patch/edit.h"
#include "mforce/patch/preview.h"
#include "mforce/testing/check.h"
#include "mforce/ui_control/edits.h"
#include "mforce/ui_control/generating.h"
#include "mforce/ui_control/waveforms.h"
#include "mforce/ui_model/open_patch.h"
#include "transport_fixture.h"

using namespace transport_fixture;

namespace {

const std::string kEvolving = "patches/baselines/fadd_explicit_test.json";       // an ExplicitPartials whose two columns differ
const std::string kComposite = "patches/baselines/additive_bright_attack_test.json";
const std::string kViola = "patches/library/strings/viola_default.json";         // amplEnv wired to an Envelope; an instrument

bool same(const std::vector<PartialLevel>& a, const std::vector<PartialLevel>& b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (a[i].multiplier != b[i].multiplier || a[i].level != b[i].level) return false;
  return true;
}

Pins envelopes_at(float v) { return Pins{{"multEnv", v}, {"amplEnv", v}, {"roEnv", v}}; }

const Node* node_of(const Patch& p, const std::string& id) {
  for (const auto& n : p.graph.nodes)
    if (n.id == id) return &n;
  return nullptr;
}

// The first patch of the measured set with a node of `type`, and its id.
bool first_with(const std::string& type, std::string& path, std::string& id) {
  for (const char* folder : {"patches/library", "patches/baselines"})
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
      if (entry.path().extension() != ".json") continue;
      const OpenPatch o = open_patch(entry.path().generic_string());
      for (const auto& n : o.patch.graph.nodes)
        if (n.type == type) {
          path = entry.path().generic_string();
          id = n.id;
          return true;
        }
    }
  return false;
}

// A formant strip asked at `points`: the frequencies 20 Hz to 20 kHz, log-spaced, and the engine's gains there.
void check_formant(const std::string& type, int points) {
  std::string path, id;
  REQUIRE(first_with(type, path, id));
  std::printf("  %s: %s in %s\n", type.c_str(), id.c_str(), path.c_str());
  Session s;
  s.open = open_patch(path);
  const auto strips = part_strips(s, points);
  const auto at = std::find_if(strips.begin(), strips.end(), [&](const PartStrip& x) { return x.node == id; });
  REQUIRE(at != strips.end());
  CHECK(at->kind == PartStrip::Kind::Formant && at->levels.empty() && at->evolved.empty());
  CHECK(int(at->hz.size()) == std::max(points, kLeastFormantPoints) && at->gains.size() == at->hz.size());
  CHECK_NEAR(at->hz.front(), 20.0f, 1e-3);
  CHECK_NEAR(at->hz.back(), 20000.0f, 1.0);
  CHECK(at->hz[1] / at->hz[0] > 1.0f && std::fabs(at->hz[1] / at->hz[0] - at->hz[2] / at->hz[1]) < 1e-3f);
  const Node* n = node_of(s.open.patch, id);
  const bool wired = type == "FormantSequence" && n->wires.count("blend");
  CHECK(at->gains == formant_gains(s.open.patch, id, at->hz, wired ? Pins{{"blend", 0.0f}} : Pins()));
  CHECK((at->label != id) == wired);
  if (wired) std::printf("    its label: %s\n", at->label.c_str());
}

}  // namespace

// oboe1 has none; an evolving ExplicitPartials has both columns, the engine's
// at 0 and at 1; a CompositePartials has none; one of each formant type,
// found in the measured set, with or without a take.
void run_part_strips_tests() {
  std::printf("part strips: which nodes, each partial's two columns, each formant type's gains\n");
  Session oboe;
  open_file(oboe, kOboe);
  CHECK(part_strips(oboe, 100).empty());

  Session s;
  s.open = open_patch(kEvolving);
  auto strips = part_strips(s, 100);
  REQUIRE(strips.size() == 1);
  CHECK(strips[0].node == "fas_partials" && strips[0].label == "fas_partials" && strips[0].kind == PartStrip::Kind::Partials);
  CHECK(strips[0].levels.size() == 7 && strips[0].hz.empty() && strips[0].why.empty());
  CHECK(same(strips[0].levels, partial_levels(s.open.patch, "fas_partials", envelopes_at(0.0f))));
  CHECK(same(strips[0].evolved, partial_levels(s.open.patch, "fas_partials", envelopes_at(1.0f))));
  CHECK(!same(strips[0].levels, strips[0].evolved));

  s.open = open_patch(kComposite);
  strips = part_strips(s, 100);
  REQUIRE(strips.size() == 2);
  CHECK(strips[0].node == "lo" && strips[1].node == "hi");   // the patch's order; "comp" has none
  CHECK(strips[0].evolved.empty() == same(partial_levels(s.open.patch, "lo", envelopes_at(0.0f)),
                                          partial_levels(s.open.patch, "lo", envelopes_at(1.0f))));

  check_formant("FormantPeaks", 10);
  check_formant("FormantBands", 300);
  check_formant("FormantSequence", 128);
}

// The scrub: at 0 nothing; pins that hold numbers read as those numbers,
// with or without a take; a pin wired to an Envelope reads the take's strip
// of it, held to 0..1; with no take that set has nothing, and says why.
void run_scrub_tests() {
  std::printf("the scrub: numbers, a wired pin after a Generate, a feed with no strip\n");
  Session s;
  s.open = open_patch(kComposite);
  CHECK(part_strips_at(s, 0.0f).empty());
  auto at = part_strips_at(s, 0.5f);                 // lo and hi: amplEnv wired, no take
  REQUIRE(at.size() == 2);
  CHECK(at[0].levels.empty() && at[0].why == "nothing at the scrub: 'amplEnv' is fed by 'loEnv', which has no strip in the take");

  std::string path, id;
  REQUIRE(first_with("FullPartials", path, id));
  s.open = open_patch(path);
  const Node* n = node_of(s.open.patch, id);
  REQUIRE(n && !n->wires.count("multEnv") && !n->wires.count("amplEnv") && !n->wires.count("roEnv"));
  at = part_strips_at(s, 0.3f);
  REQUIRE(!at.empty() && at[0].node == id);
  const Pins numbers{{"multEnv", n->values.at("multEnv")}, {"amplEnv", n->values.at("amplEnv")}, {"roEnv", n->values.at("roEnv")}};
  CHECK(at[0].why.empty() && same(at[0].levels, partial_levels(s.open.patch, id, numbers)));

  Session v;
  open_file(v, kViola);
  generate(v);
  REQUIRE(!v.take.stereo.empty());
  const Node* e = node_of(v.open.patch, "ExplicitPartials1");
  REQUIRE(e && e->wires.count("amplEnv"));
  const std::string feed = e->wires.at("amplEnv").front().source;
  const auto ids = v.take.stripIds;
  const auto i = std::size_t(std::find(ids.begin(), ids.end(), feed) - ids.begin());
  REQUIRE(i < ids.size());
  const std::vector<float>& samples = v.take.strips[i];
  const float sample = std::clamp(samples[std::size_t(0.5f * float(samples.size() - 1))], 0.0f, 1.0f);
  Pins pins{{"amplEnv", sample}, {"multEnv", e->values.at("multEnv")}, {"roEnv", e->values.at("roEnv")}};
  at = part_strips_at(v, 0.5f);
  REQUIRE(at.size() == 1);
  CHECK(at[0].why.empty() && same(at[0].levels, partial_levels(v.open.patch, "ExplicitPartials1", pins)));
  std::printf("  viola's amplEnv at 0.5 of the take: %.4f\n", double(sample));
  CHECK(part_strips_at(v, 1.0f).size() == 1 && same(part_strips_at(v, 2.0f)[0].levels, part_strips_at(v, 1.0f)[0].levels));
}

// The pane's order: the Output, then the patch's nodes, signal strips and
// part strips each once.
void run_pane_order_tests() {
  std::printf("the pane's order: the Output, then each node in the patch's order\n");
  Session v;
  open_file(v, kViola);
  generate(v);
  const auto strips = strips_of(v);
  const auto parts = part_strips(v, 100);
  const auto order = pane_order(v, strips, parts);
  REQUIRE(order.size() == strips.size() + parts.size());
  CHECK(!order[0].part && strips[order[0].index].label == "Output");
  std::vector<std::string> ids;
  for (const auto& o : order) ids.push_back(o.part ? parts[o.index].node : strips[o.index].node);
  std::size_t last = 0;
  bool ordered = true;
  for (std::size_t k = 1; k < ids.size(); ++k) {
    const auto& nodes = v.open.patch.graph.nodes;
    const auto at = std::size_t(std::find_if(nodes.begin(), nodes.end(), [&](const Node& x) { return x.id == ids[k]; }) - nodes.begin());
    ordered = ordered && at < nodes.size() && (k == 1 || at > last);
    last = at;
  }
  CHECK(ordered);
  CHECK(std::count_if(order.begin(), order.end(), [](const PaneStrip& o) { return o.part; }) == 2);
}

// The cache: made again after an edit, a Generate, a move of the scrub and
// another count of frequencies, and not otherwise.
void run_part_cache_tests() {
  std::printf("the part strips' cache: made again after an edit, a Generate, the scrub; not otherwise\n");
  Session v;
  open_file(v, kViola);
  PartStripCache cache;
  const std::vector<PartStrip> first = cache.strips(v, 100);
  CHECK(cache.made() == 1 && first.size() == 2);
  (void)cache.strips(v, 100);
  (void)cache.at_scrub(v, 100);
  CHECK(cache.made() == 1);
  edit_value(v, "ExplicitPartials1", "multEnv", 0.25f);
  CHECK(cache.strips(v, 100).size() == first.size() && cache.made() == 2);
  generate(v);
  (void)cache.at_scrub(v, 100);
  CHECK(cache.made() == 3);
  set_scrub(v.waves, 0.5f);
  CHECK(cache.at_scrub(v, 100).size() == 1 && cache.made() == 4);
  set_scrub(v.waves, 0.5f);
  (void)cache.strips(v, 100);
  CHECK(cache.made() == 4);
  (void)cache.strips(v, 30);                         // another count: below the least, so 64
  CHECK(cache.made() == 5);
  (void)cache.strips(v, 64);                         // the same 64 frequencies
  CHECK(cache.made() == 5);
  const auto& wide = cache.strips(v, 200);
  CHECK(cache.made() == 6 && std::any_of(wide.begin(), wide.end(), [](const PartStrip& x) { return x.hz.size() == 200; }));
  set_scrub(v.waves, 7.0f);
  CHECK(v.waves.scrub == 1.0f);
  set_scrub(v.waves, -1.0f);
  CHECK(v.waves.scrub == 0.0f && cache.at_scrub(v, 200).empty());
}

// A FormantBands whose startFreq or freqIncrement a wire feeds is drawn with
// that pin at its default, and its label says so.
void run_formant_wired_tests() {
  std::printf("part strips: a FormantBands with a wired pin its gains read says so in its label\n");
  std::string path, id;
  REQUIRE(first_with("FormantBands", path, id));
  Session s;
  s.open = open_patch(path);
  (void)add_node(s.open.patch, "Envelope", "feed", 11, Vec2{});
  (void)connect(s.open.patch, id, "startFreq", "feed", false);
  auto strips = part_strips(s, 100);
  auto at = std::find_if(strips.begin(), strips.end(), [&](const PartStrip& x) { return x.node == id; });
  REQUIRE(at != strips.end());
  CHECK(at->label == id + "  (shown at its default startFreq: its startFreq is wired)");
  CHECK(at->gains == formant_gains(s.open.patch, id, at->hz));
  (void)connect(s.open.patch, id, "freqIncrement", "feed", false);
  strips = part_strips(s, 100);
  at = std::find_if(strips.begin(), strips.end(), [&](const PartStrip& x) { return x.node == id; });
  REQUIRE(at != strips.end());
  CHECK(at->label == id + "  (shown at its default startFreq: its startFreq is wired)"
                          "  (shown at its default freqIncrement: its freqIncrement is wired)");
}
