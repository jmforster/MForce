// The previews: one node built from the record as the build builds it, and
// asked its shape.
#include "mforce/patch/preview.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "mforce/core/source_registry.h"
#include "mforce/patch/type_declarations.h"
#include "mforce/source/additive/formant.h"
#include "mforce/source/additive/partials.h"
#include "mforce/source/envelope/envelope.h"
#include "mforce/source/envelope/segment_source.h"
#include "mforce/source/filter/shaper_source.h"
#include "mforce/source/modulator/curve_node.h"
#include "node_fill.h"

namespace mforce {

namespace {

// Slots reach this many nodes deep at most: a record whose slots close a
// loop builds nothing rather than recurse for ever.
constexpr int kDeepest = 8;

const Node* find_node(const Patch& p, std::string_view id) {
  for (const auto& n : p.graph.nodes)
    if (n.id == id) return &n;
  return nullptr;
}

// The number a pin stands at: the caller's, the record's, or (wired) the
// declared default.
float pin_value(const Node& n, const std::string& name, float declared, const Pins& pins) {
  if (auto it = pins.find(name); it != pins.end()) return it->second;
  if (auto it = n.values.find(name); it != n.values.end()) return it->second;
  return declared;
}

// A Param's value (pin_value) where its declared default is the type's own.
float param_value(const Node& n, const std::string& name, const Pins& pins) {
  const TypeDeclarations* d = type_declarations(n.type);
  const TypeDeclarations::Param* declared = d ? d->param(name) : nullptr;
  return pin_value(n, name, declared ? declared->defaultValue : 0.0f, pins);
}

std::shared_ptr<Component> made(const Patch& p, const Node& n, const Pins& pins, std::optional<uint32_t> seed,
                                 int depth);

// The node's inputs: a number on a signal input as the build puts it, and
// each slot's parts built from the nodes it names. A signal input a wire
// feeds is left unfed.
void fill_inputs(const Patch& p, Component& c, const Node& n, const Pins& pins, int depth) {
  for (const auto& d : c.input_descriptors()) {
    const std::string name = d.name;
    if (!d.slot) {
      if (pins.count(name) || n.values.count(name))
        (void)node_fill::put_number(c, n.id, d.name, pin_value(n, name, 0.0f, pins), false);
      continue;
    }
    const auto w = n.wires.find(name);
    if (w == n.wires.end()) continue;
    if (d.multi) c.clear_param(d.name);
    for (const auto& feed : w->second) {
      const Node* member = feed.tap ? nullptr : find_node(p, feed.source);
      if (!member) continue;
      if (auto part = made(p, *member, {}, member->seed, depth + 1)) node_fill::wire(c, n.id, d.name, part, d.multi, false);
    }
  }
}

// The node's Params: each at the number it stands at (pin_value).
void fill_params(Component& c, const Node& n, const Pins& pins) {
  for (const auto& d : c.param_descriptors())
    (void)node_fill::put_number(c, n.id, d.name, pin_value(n, d.name, d.default_value, pins), true);
}

// The node made from its record, or null for a type the registry does not have.
std::shared_ptr<Component> made(const Patch& p, const Node& n, const Pins& pins, std::optional<uint32_t> seed,
                                int depth) {
  if (depth > kDeepest || n.type == "PerformNode" || !type_declarations(n.type)) return nullptr;
  std::shared_ptr<Component> c = SourceRegistry::instance().create(n.type, seed);
  fill_inputs(p, *c, n, pins, depth);
  fill_params(*c, n, pins);
  node_fill::fill_settings_and_arrays(*c, n);
  return c;
}

// The named node, made, when its type is one of `types`; null otherwise. The
// object is that type: the registry made it for that name.
std::shared_ptr<Component> made_of(const Patch& p, std::string_view node, std::initializer_list<std::string_view> types,
                                   const Pins& pins, std::optional<uint32_t> seed = std::nullopt, bool reseed = false) {
  const Node* n = find_node(p, node);
  if (!n) return nullptr;
  bool served = false;
  for (auto t : types) served = served || n->type == t;
  if (!served) return nullptr;
  auto c = made(p, *n, pins, reseed ? seed : n->seed, 0);
  return c && c->type_name() == n->type ? c : nullptr;
}

RenderContext context_of(const Patch& p) {
  RenderContext ctx;
  ctx.sampleRate = p.sampleRate > 0 ? p.sampleRate : 48000;
  return ctx;
}

// The index of point k of `points` over `count` samples, first to last.
long long sample_of(int k, int points, long long count) {
  if (points <= 1 || count <= 1) return 0;
  return (long long)k * (count - 1) / (points - 1);
}

// `count` samples pulled from `source`, the one at each point's time kept.
std::vector<float> pulled(ValueSource& source, long long count, int points) {
  std::vector<float> values;
  if (points <= 0 || count <= 0) return values;
  values.reserve(size_t(points));
  int k = 0;
  for (long long i = 0; i < count && k < points; ++i) {
    const float v = source.next();
    while (k < points && sample_of(k, points, count) == i) {
      values.push_back(v);
      ++k;
    }
  }
  return values;
}

float the_setting(const Node& n, const char* name, float otherwise) {
  const auto it = n.settings.find(name);
  return it == n.settings.end() ? otherwise : it->second;
}

}  // namespace

std::vector<float> curve_values(const Patch& patch, std::string_view node, std::span<const float> xs,
                                const Pins& pins) {
  std::vector<float> ys;
  try {
    auto c = made_of(patch, node, {"CurveNode", "Shaper"}, pins);
    if (!c) return ys;
    if (c->type_name() == std::string_view("CurveNode")) {
      const auto& curve = static_cast<const CurveNode&>(*c);
      for (float x : xs) ys.push_back(curve.map(x));
      return ys;
    }
    auto& shaper = static_cast<ShaperSource&>(*c);
    shaper.prepare(context_of(patch));
    (void)shaper.next();   // compute() is what takes the smoothness and the morph for map()
    for (float x : xs) ys.push_back(shaper.map(x));
  } catch (const std::exception&) {
    ys.clear();
  }
  return ys;
}

EnvelopeRun envelope_shape(const Patch& patch, std::string_view node, int points, float seconds, const Pins& pins) {
  EnvelopeRun run;
  try {
    auto c = made_of(patch, node, {"Envelope"}, pins);
    if (!c || !(seconds > 0.0f)) return run;
    auto& env = static_cast<Envelope&>(*c);
    const RenderContext ctx = context_of(patch);
    const int frames = int(seconds * float(ctx.sampleRate));   // as a note's samples are counted
    env.prepare(ctx);
    env.start(frames);
    run.values = pulled(env, frames, points);
    run.seconds = float(frames) / float(ctx.sampleRate);
  } catch (const std::exception&) {
    run = {};
  }
  return run;
}

SegmentPass segment_shape(const Patch& patch, std::string_view node, int points, int draw, const Pins& pins) {
  SegmentPass pass;
  try {
    const Node* n = find_node(patch, node);
    if (!n) return pass;
    const uint32_t perturbation = uint32_t(draw) * 0x9E3779B9u;
    const std::optional<uint32_t> seed = n->seed ? (*n->seed ^ perturbation) : perturbation;
    auto c = made_of(patch, node, {"SegmentSource"}, pins, seed, draw != 0);
    if (!c) return pass;
    auto& seg = static_cast<SegmentSource&>(*c);
    const auto rows = n->arrays.find("values");
    float widths = 0.0f;
    if (rows != n->arrays.end())
      for (size_t i = 0; i + 1 < rows->second.size(); i += 2) widths += rows->second[i];
    const float mode = the_setting(*n, "timeMode", 0.0f);
    pass.seconds = mode == 2.0f || (mode == 0.0f && rows != n->arrays.end() && !rows->second.empty() &&
                                    rows->second[0] < 1.0f);
    const float width = param_value(*n, "width", pins), gap = param_value(*n, "gap", pins);
    pass.length = widths * width + gap;
    const RenderContext ctx = context_of(patch);
    const long long count = std::llround(double(pass.length) * (pass.seconds ? ctx.sampleRate : 1));
    seg.prepare(ctx);
    seg.start(int(std::min<long long>(count, 1 << 30)));
    pass.values = pulled(seg, count, points);
  } catch (const std::exception&) {
    pass = {};
  }
  return pass;
}

std::vector<PartialLevel> partial_levels(const Patch& patch, std::string_view node, const Pins& pins) {
  std::vector<PartialLevel> levels;
  try {
    auto c = made_of(patch, node, {"FullPartials", "SequencePartials", "ExplicitPartials"}, pins);
    if (!c) return levels;
    auto& set = static_cast<Partials&>(*c);
    set.prepare(context_of(patch));
    const Node& n = *find_node(patch, node);
    const float multE = param_value(n, "multEnv", pins), amplE = param_value(n, "amplEnv", pins),
                roE = param_value(n, "roEnv", pins);
    for (int i = 0; i < set.partial_count(); ++i) {
      const Partials::Level l = set.partial_level(i, multE, amplE, roE);
      levels.push_back({l.multiplier, l.level});
    }
  } catch (const std::exception&) {
    levels.clear();
  }
  return levels;
}

std::vector<float> formant_gains(const Patch& patch, std::string_view node, std::span<const float> hz,
                                 const Pins& pins) {
  std::vector<float> gains;
  try {
    auto c = made_of(patch, node, {"FormantPeaks", "FormantBands", "FormantSequence"}, pins);
    if (!c) return gains;
    auto& formant = static_cast<Formant&>(*c);
    formant.prepare(context_of(patch));
    formant.next();   // a FormantSequence takes its blend here
    for (float f : hz) gains.push_back(formant.gain(f));
  } catch (const std::exception&) {
    gains.clear();
  }
  return gains;
}

} // namespace mforce
