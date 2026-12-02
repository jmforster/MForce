// The previews of patch/preview.h, each against the engine object asked
// directly: the curve of a CurveNode and of a Shaper (curve A and B alone),
// an Envelope's run, a Segment's pass, a partial set's levels, a formant's
// gains; and the empty answer for a name or a type a preview does not serve.
#include "patch/tests/edit_fixture.h"
#include "mforce/core/source_registry.h"
#include "mforce/patch/patch_json.h"
#include "mforce/patch/preview.h"
#include "mforce/source/additive/explicit_partials.h"
#include "mforce/source/additive/formant_peaks.h"
#include "mforce/source/envelope/envelope.h"
#include "mforce/source/envelope/segment_source.h"
#include "mforce/source/filter/shaper_source.h"
#include "mforce/source/modulator/curve_node.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace mforce;
using namespace edit_fixture;

namespace {

std::vector<std::string> measured_patches() {
  std::vector<std::string> paths;
  for (const char* dir : {"patches/library", "patches/baselines"})
    for (const auto& e : std::filesystem::recursive_directory_iterator(dir))
      if (e.is_regular_file() && e.path().extension() == ".json") paths.push_back(e.path().generic_string());
  std::sort(paths.begin(), paths.end());
  return paths;
}

// The node of `type` the registry makes, given the record's settings and
// arrays (in declaration order, as the build gives them).
template <class T>
std::shared_ptr<T> direct(const Node& n) {
  auto c = SourceRegistry::instance().create(n.type, n.seed);
  for (const auto& d : c->setting_descriptors())
    if (auto s = n.settings.find(d.name); s != n.settings.end()) c->set_setting(d.name, s->second);
  for (const auto& d : c->array_descriptors())
    if (auto a = n.arrays.find(d.name); a != n.arrays.end()) c->set_array(d.name, a->second);
  return std::static_pointer_cast<T>(c);
}

RenderContext at_48k() {
  RenderContext ctx;
  ctx.sampleRate = 48000;
  return ctx;
}

}  // namespace

void run_preview_curve_tests() {
  std::printf("previews: the curves starting at x = 0, and a Shaper's curve A and B alone\n");
  const std::vector<float> xs = {0.0f, 0.1f, 0.5f, 0.9f, 1.0f, 2.0f};
  int fromZero = 0, morphs = 0;
  for (const auto& path : measured_patches()) {
    const Patch p = load_patch(path);
    for (const auto& n : p.graph.nodes) {
      if (n.type == "CurveNode" && n.arrays.count("x") && !n.arrays.at("x").empty() && n.arrays.at("x")[0] == 0.0f) {
        ++fromZero;
        const auto curve = direct<CurveNode>(n);
        const auto ys = curve_values(p, n.id, xs);
        REQUIRE(ys.size() == xs.size());
        for (size_t i = 0; i < xs.size(); ++i) CHECK(ys[i] == curve->map(xs[i]));
      }
      if (n.type != "Shaper" || !n.arrays.count("values2") || n.arrays.at("values2").empty()) continue;
      ++morphs;
      for (int which = 0; which < 2; ++which) {
        Node alone = n;
        if (which == 1) {
          alone.arrays["values"] = n.arrays.at("values2");
          if (n.arrays.count("segs2")) alone.arrays["segs"] = n.arrays.at("segs2");
        }
        alone.arrays.erase("values2");
        alone.arrays.erase("segs2");
        const auto shaper = direct<ShaperSource>(alone);
        shaper->smoothness.constant = n.values.at("smoothness");
        (void)shaper->next();
        const std::vector<float> in = {-1.5f, -0.7f, -0.2f, 0.0f, 0.3f, 0.8f, 1.5f};
        const auto ys = curve_values(p, n.id, in, {{"morph", float(which)}});
        REQUIRE(ys.size() == in.size());
        for (size_t i = 0; i < in.size(); ++i) CHECK_NEAR(ys[i], shaper->map(in[i]), 1e-5f);
      }
    }
  }
  std::printf("  %d curves from x = 0, %d morphing shapers\n", fromZero, morphs);
  CHECK(fromZero == 6);
  CHECK(morphs > 0);
}

void run_preview_envelope_tests() {
  std::printf("previews: an Envelope's run is the envelope's own output over the note\n");
  Patch p = instrument();
  p.sampleRate = 48000;
  const auto adsr = Envelope::make_adsr(0.05f, 0.1f, 0.7f, 0.2f);
  Node& env = at(p, "env");
  for (const auto& a : type_declarations("Envelope")->arrays) env.arrays[a.name] = adsr->get_array(a.name);
  env.values["minValue"] = 0.1f;
  const EnvelopeRun run = envelope_shape(p, "env", 200, 2.0f);
  REQUIRE(run.values.size() == 200);
  CHECK(run.seconds == 2.0f);
  auto direct_env = direct<Envelope>(env);
  direct_env->minValue.constant = 0.1f;
  direct_env->maxValue.constant = 0.8f;
  direct_env->prepare(at_48k());
  direct_env->start(96000);
  std::vector<float> all;
  for (int i = 0; i < 96000; ++i) all.push_back(direct_env->next());
  for (int k = 0; k < 200; ++k) CHECK(run.values[size_t(k)] == all[size_t(k) * 95999 / 199]);
  CHECK(run.values.back() == 0.1f);   // past the last stage: the envelope's minValue
  const EnvelopeRun louder = envelope_shape(p, "env", 200, 2.0f, {{"maxValue", 1.6f}});
  CHECK(louder.values[50] > run.values[50]);
}

void run_preview_segment_tests() {
  std::printf("previews: a Segment's pass, its length in its rows' unit, another draw\n");
  Patch p = instrument();
  Node seg = node("seg", "SegmentSource");
  seg.seed = 9u;
  seg.arrays["values"] = {100.0f, 1.0f, 50.0f, -0.5f, 150.0f, 0.0f};
  seg.values["valVarPct"] = 0.5f;
  seg.values["smoothness"] = 0.5f;
  seg.settings["timeMode"] = 1.0f;
  p.graph.nodes.push_back(seg);
  const SegmentPass pass = segment_shape(p, "seg", 300);
  REQUIRE(pass.values.size() == 300);
  CHECK(pass.length == 300.0f);
  CHECK(!pass.seconds);
  auto d = direct<SegmentSource>(seg);
  d->valVarPct.constant = 0.5f;
  d->prepare(at_48k());
  d->start(300);
  std::vector<float> all;
  for (int i = 0; i < 300; ++i) all.push_back(d->next());
  for (int k = 0; k < 300; ++k) CHECK(pass.values[size_t(k)] == all[size_t(k)]);
  CHECK(segment_shape(p, "seg", 300).values == pass.values);      // the same draw again
  CHECK(segment_shape(p, "seg", 300, 1).values != pass.values);   // drawn afresh
  at(p, "seg").arrays["values"] = {0.001f, 1.0f, 0.002f, 0.0f};
  at(p, "seg").settings["timeMode"] = 0.0f;
  const SegmentPass secs = segment_shape(p, "seg", 10);
  CHECK(secs.seconds);
  CHECK_NEAR(secs.length, 0.003f, 1e-7f);
}

void run_preview_partial_tests() {
  std::printf("previews: a partial set's levels are the set's own\n");
  Patch p = instrument();
  Node& ep = at(p, "ep");
  ep.arrays = {{"mult1", {1, 2, 3}}, {"ampl1", {1, 0.5f, 0.25f}}, {"mult2", {1, 2.5f, 3}}, {"ampl2", {0, 1, 1}}};
  ep.settings["rolloff1"] = 1.0f;
  ep.settings["rolloff2"] = 2.0f;
  ep.values["amplEnv"] = 0.5f;
  const auto levels = partial_levels(p, "ep", {{"multEnv", 1.0f}});
  REQUIRE(levels.size() == 3);
  auto d = direct<ExplicitPartials>(ep);
  d->prepare(at_48k());
  for (int i = 0; i < 3; ++i) {
    const Partials::Level want = d->partial_level(i, 1.0f, 0.5f, 0.0f);
    CHECK(levels[size_t(i)].multiplier == want.multiplier);
    CHECK(levels[size_t(i)].level == want.level);
  }
  CHECK(levels[1].multiplier == 2.5f);
  CHECK_NEAR(levels[1].level, 0.75f / 2.5f, 1e-6f);   // (0.5 + 0.5 * 0.5) / 2.5^1
  Patch full = instrument();
  full.graph.nodes.push_back(node("fp", "FullPartials"));
  const auto harmonics = partial_levels(full, "fp");
  CHECK(harmonics.size() == 30);
  CHECK(harmonics[1].multiplier == 2.0f);
  CHECK(harmonics[1].level == 0.5f);
  Patch fresh = instrument();
  CHECK(partial_levels(fresh, "ep").size() == 16);    // the record holds no rows: the set's own sixteen
}

void run_preview_formant_tests() {
  std::printf("previews: a formant's gains; a FormantSequence built with its members\n");
  Patch p = instrument();
  Node peaks = node("fp", "FormantPeaks");
  peaks.arrays = {{"frequency", {500, 1500}}, {"gain", {1, 0.5f}}, {"width", {400, 600}}, {"power", {2, 1}}};
  p.graph.nodes.push_back(peaks);
  const std::vector<float> hz = {100, 400, 500, 650, 1300, 1500, 1790, 5000};
  const auto gains = formant_gains(p, "fp", hz);
  REQUIRE(gains.size() == hz.size());
  const auto d = direct<FormantPeaks>(peaks);
  for (size_t i = 0; i < hz.size(); ++i) CHECK(gains[i] == d->gain(hz[i]));
  int sequences = 0;
  for (const auto& path : measured_patches()) {
    const Patch file = load_patch(path);
    for (const auto& n : file.graph.nodes) {
      if (n.type != "FormantSequence") continue;
      ++sequences;
      const auto seq = formant_gains(file, n.id, hz);
      const auto first = formant_gains(file, n.wires.at("spectra").front().source, hz);
      CHECK(!seq.empty() && seq == first);   // its blend is wired: at the default 0, the first member
    }
  }
  CHECK(sequences == 3);
}

void run_preview_empty_tests() {
  std::printf("previews: an unknown name or a type a preview does not serve answers empty\n");
  const Patch p = instrument();
  const std::vector<float> xs = {0.5f};
  CHECK(curve_values(p, "nope", xs).empty());
  CHECK(curve_values(p, "osc", xs).empty());
  CHECK(envelope_shape(p, "osc", 10, 1.0f).values.empty());
  CHECK(envelope_shape(p, "nope", 10, 1.0f).values.empty());
  CHECK(segment_shape(p, "env", 10).values.empty());
  CHECK(partial_levels(p, "osc").empty());
  CHECK(formant_gains(p, "ep", xs).empty());
  Patch composite = instrument();
  composite.graph.nodes.push_back(node("cp", "CompositePartials"));
  CHECK(partial_levels(composite, "cp").empty());
  Patch ragged = instrument();
  at(ragged, "ep").arrays = {{"mult1", {1, 2}}, {"ampl1", {1}}, {"mult2", {1, 2}}, {"ampl2", {1, 1}}};
  CHECK(partial_levels(ragged, "ep").empty());   // a record the build refuses
}
