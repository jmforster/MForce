// The Segment's pulse train, and what the shape window draws beside the
// points, each asked of the engine's previews.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "mforce/core/randomizer.h"
#include "mforce/patch/preview.h"
#include "mforce/ui_control/playing.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_control/shapes.h"
#include "shape_support.h"
#include "stepping.h"

namespace mforce::ui {

using namespace shape_support;   // the shared helpers by their short names (C#: a `using` directive)
using namespace stepping;

namespace {

// The blend is drawn when the morph pin holds more than this.
constexpr float kLeastMorph = 0.001f;
// A Segment's ghosts: three other draws.
constexpr int kGhosts = 3;
// A Segment's passes are drawn over its points, so at an amplitude of 1: the
// pin scales the whole pass, which the shape's own y does not show.
Pins unit_amplitude() { return Pins{{"amplitude", 1.0f}}; }

// The words for a thing not drawn because a wire feeds the pin it needs.
std::string wired_words(const char* pin) {
  return std::string("'") + pin + "' is fed by a wire: its value is known only in a render";
}

bool wired(const Node& n, const char* pin) { return n.wires.count(pin) != 0; }

float constant_of(const Node& n, const char* pin) {
  const auto it = n.values.find(pin);
  return it == n.values.end() ? 0.0f : it->second;
}

}  // namespace

// Each pulse rises to its peak and falls to zero, a point at
// zero holds through each gap; widths, spacings and peaks ramp across the
// train and are jittered by varPct from the seed.
std::vector<Point> pulse_train_points(const PulseTrain& g) {
  std::vector<Point> pts;
  Randomizer rng(g.seed);
  const int n = std::max(1, g.pulses);
  float t = 0.0f, prevEnd = 0.0f;
  for (int k = 0; k < n; ++k) {
    const float u = n > 1 ? float(k) / float(n - 1) : 0.0f;
    const float ramp = std::pow(std::max(0.01f, g.widthRamp), u);
    const float sramp = std::pow(std::max(0.01f, g.spacingRamp), u);
    float w = g.width * ramp * rng.range(1.0f - g.varPct, 1.0f + g.varPct);
    float sp = g.spacing * sramp * rng.range(1.0f - g.varPct, 1.0f + g.varPct);
    float peak = (1.0f + (g.peakEnd - 1.0f) * u) * rng.range(1.0f - g.varPct, 1.0f + g.varPct);
    peak = std::clamp(peak, -1.0f, 1.0f);
    if (g.bipolar && (k & 1)) peak = -peak;
    w = std::max(1.0f, w);
    sp = std::max(0.0f, sp);
    if (k > 0 && t > prevEnd + 1e-3f) pts.push_back(Point{t, 0.0f});   // zero through the gap
    pts.push_back(Point{t + w, peak});
    pts.push_back(Point{t + 2.0f * w, 0.0f});
    prevEnd = t + 2.0f * w;
    t = prevEnd + sp;
  }
  return pts;
}

// "Generator params are defined in samples; a seconds-authored shape must not
// reinterpret a 40-sample pulse as 40 seconds": the time
// mode becomes samples in the same step.
void make_pulse_train(Session& s, const PulseTrain& train) {
  if (s.shape.which != "values" || !shape_node(s) || refused_read_only(s)) return;
  const ShapeView v = s.shape;
  s.shape.pulse = train;
  const std::vector<Point> pts = pulse_train_points(train);
  if (step(s, "", [&](Patch& p) {
        const Change kind = set_setting(p, v.node, "timeMode", 1.0f);
        (void)write_shown(p, v, pts);
        return kind;
      }))
    sound_follows(s);
}

ShapeTrace shape_curve(const Session& s, std::span<const float> xs) {
  const Node* n = shape_node(s);
  if (!n || s.shape.which == "values") return {};
  if (s.shape.which == "knots") return {curve_values(s.open.patch, n->id, xs), {}};
  return {curve_values(s.open.patch, n->id, xs, {{"morph", s.shape.showB ? 1.0f : 0.0f}}),
          wired_default_words(*n, {"smoothness"})};
}

ShapeTrace other_curve(const Session& s, std::span<const float> xs) {
  const Node* n = shape_node(s);
  if (!n || s.shape.which != "shaper" || shaper_shape(s.open.patch, n->id).b.empty()) return {};
  return {curve_values(s.open.patch, n->id, xs, {{"morph", s.shape.showB ? 0.0f : 1.0f}}), {}};
}

ShapeTrace blend_curve(const Session& s, std::span<const float> xs) {
  const Node* n = shape_node(s);
  if (!n || s.shape.which != "shaper" || shaper_shape(s.open.patch, n->id).b.empty()) return {};
  if (wired(*n, "morph")) return {{}, "the blend is not drawn: " + wired_words("morph")};
  if (constant_of(*n, "morph") <= kLeastMorph) return {};
  return {curve_values(s.open.patch, n->id, xs), {}};
}

SegmentTraces segment_traces(const Session& s, int points) {
  const Node* n = shape_node(s);
  SegmentTraces t;
  if (!n || s.shape.which != "values") return t;
  const SegmentPass pass = segment_shape(s.open.patch, n->id, points, 0, unit_amplitude());
  t.passes.push_back(pass.values);
  t.length = pass.length;
  t.lengths.push_back(pass.length);
  t.seconds = pass.seconds;
  t.why = wired_default_words(*n, {"width", "gap"});
  if (!s.shape.showVariance) return t;
  for (const char* pin : {"widthVarPct", "valVarPct"})
    if (wired(*n, pin)) {
      t.why += (t.why.empty() ? "" : "\n") + ("the variance is not drawn: " + wired_words(pin));
      return t;
    }
  if (constant_of(*n, "widthVarPct") <= 0.0f && constant_of(*n, "valVarPct") <= 0.0f) return t;
  for (int k = 1; k <= kGhosts; ++k) {
    SegmentPass ghost = segment_shape(s.open.patch, n->id, points, k, unit_amplitude());
    t.passes.push_back(std::move(ghost.values));
    t.lengths.push_back(ghost.length);
  }
  return t;
}

std::string wired_default_words(const Node& n, std::initializer_list<const char*> pins) {
  std::string words;
  for (const char* pin : pins)
    if (wired(n, pin))
      words += (words.empty() ? "" : "\n") + ("drawn with '" + std::string(pin) + "' at its default: " + wired_words(pin));
  return words;
}

void make_pulse_train_new_seed(Session& s, PulseTrain train) {
  train.seed = std::uint32_t(s.seeds()) & 0x7fffffffu;   // a seed of 31 bits, as the field shows it
  make_pulse_train(s, train);
}

void set_pulse_train(Session& s, const PulseTrain& train) { s.shape.pulse = train; }

void show_variance(Session& s, bool on) { s.shape.showVariance = on; }

}  // namespace mforce::ui
