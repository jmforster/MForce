// The part strips (a partial set's levels, a formant's gains), the partial
// sets as they stood at a place in the take, the pane's order, and the cache.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>
#include "mforce/patch/preview.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_control/waveforms.h"

namespace mforce::ui {

namespace {

enum class Part { None, Partials, Formant };

Part part_of(const std::string& type) {
  if (type == "FullPartials" || type == "SequencePartials" || type == "ExplicitPartials") return Part::Partials;
  if (type == "FormantPeaks" || type == "FormantBands" || type == "FormantSequence") return Part::Formant;
  return Part::None;
}

// The three pins a partial's multiplier and level read.
constexpr const char* kEnvelopePins[] = {"multEnv", "amplEnv", "roEnv"};
constexpr float kLowestHz = 20.0f, kHighestHz = 20000.0f;

Pins envelopes_at(float v) { return Pins{{"multEnv", v}, {"amplEnv", v}, {"roEnv", v}}; }

bool differs(const std::vector<PartialLevel>& a, const std::vector<PartialLevel>& b) {
  if (a.size() != b.size()) return true;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (a[i].multiplier != b[i].multiplier || a[i].level != b[i].level) return true;
  return false;
}

// `n` frequencies from 20 Hz to 20 kHz, evenly spaced on a log scale.
std::vector<float> log_spaced(int n) {
  const float lo = std::log10(kLowestHz), hi = std::log10(kHighestHz);
  std::vector<float> hz(static_cast<std::size_t>(n));
  for (int i = 0; i < n; ++i) hz[std::size_t(i)] = std::pow(10.0f, lo + float(i) / float(n - 1) * (hi - lo));
  return hz;
}

PartStrip partials_strip(const Patch& p, const Node& n) {
  PartStrip strip{n.id, n.id, PartStrip::Kind::Partials, {}, {}, {}, {}, {}};
  strip.levels = partial_levels(p, n.id, envelopes_at(0.0f));
  if (std::vector<PartialLevel> at1 = partial_levels(p, n.id, envelopes_at(1.0f)); differs(strip.levels, at1))
    strip.evolved = std::move(at1);
  return strip;
}

PartStrip formant_strip(const Patch& p, const Node& n, int points) {
  PartStrip strip{n.id, n.id, PartStrip::Kind::Formant, {}, {}, {}, {}, {}};
  strip.hz = log_spaced(std::max(points, kLeastFormantPoints));
  Pins pins;
  if (n.type == "FormantSequence" && n.wires.count("blend")) {
    pins["blend"] = 0.0f;
    strip.label += "  (shown at blend 0: its blend is wired)";
  }
  if (n.type == "FormantBands")                  // the two pins its gains read, at their defaults when wired
    for (const char* pin : {"startFreq", "freqIncrement"})
      if (n.wires.count(pin)) strip.label += std::string("  (shown at its default ") + pin + ": its " + pin + " is wired)";
  strip.gains = formant_gains(p, n.id, strip.hz, pins);
  return strip;
}

// The take's strip of `node`; empty when the take did not capture it.
std::span<const float> strip_in_take(const Take& t, const std::string& node) {
  for (std::size_t i = 0; i < t.stripIds.size() && i < t.strips.size(); ++i)
    if (t.stripIds[i] == node) return t.strips[i];
  return {};
}

// The pins of a partial set at `at` of the take, or why they cannot be known.
std::string pins_at(const Session& s, const Node& n, float at, Pins& pins) {
  for (const char* pin : kEnvelopePins) {
    if (const auto w = n.wires.find(pin); w != n.wires.end() && !w->second.empty()) {
      const std::string& feed = w->second.front().source;
      const std::span<const float> samples = strip_in_take(s.take, feed);
      if (samples.empty())
        return std::string("nothing at the scrub: '") + pin + "' is fed by '" + feed + "', which has no strip in the take";
      const int last = int(samples.size()) - 1;
      const int i = std::clamp(int(at * float(last)), 0, last);
      pins[pin] = std::clamp(samples[std::size_t(i)], 0.0f, 1.0f);
    } else if (const auto v = n.values.find(pin); v != n.values.end()) {
      pins[pin] = v->second;
    }
  }
  return {};
}

}  // namespace

std::vector<PartStrip> part_strips(const Session& s, int formantPoints) {
  const Patch& p = s.open.patch;
  std::vector<PartStrip> strips;
  for (const auto& n : p.graph.nodes) {
    const Part part = part_of(n.type);
    if (part == Part::Partials) strips.push_back(partials_strip(p, n));
    else if (part == Part::Formant) strips.push_back(formant_strip(p, n, formantPoints));
  }
  return strips;
}

std::vector<PartStrip> part_strips_at(const Session& s, float at) {
  std::vector<PartStrip> strips;
  if (!(at > 0.0f)) return strips;               // at 0 the strips show their two ends only
  const Patch& p = s.open.patch;
  for (const auto& n : p.graph.nodes) {
    if (part_of(n.type) != Part::Partials) continue;
    PartStrip strip{n.id, n.id, PartStrip::Kind::Partials, {}, {}, {}, {}, {}};
    Pins pins;
    strip.why = pins_at(s, n, std::min(at, 1.0f), pins);
    if (strip.why.empty()) strip.levels = partial_levels(p, n.id, pins);
    strips.push_back(std::move(strip));
  }
  return strips;
}

std::vector<PaneStrip> pane_order(const Session& s, std::span<const Strip> strips, std::span<const PartStrip> parts) {
  std::vector<PaneStrip> order;
  std::map<std::string, std::size_t> signal, part;
  for (std::size_t i = 0; i < strips.size(); ++i) {
    if (strips[i].node.empty()) order.push_back(PaneStrip{false, i});   // the Output, first
    else signal.emplace(strips[i].node, i);
  }
  for (std::size_t i = 0; i < parts.size(); ++i) part.emplace(parts[i].node, i);
  for (const auto& n : s.open.patch.graph.nodes) {
    if (const auto at = signal.find(n.id); at != signal.end()) order.push_back(PaneStrip{false, at->second});
    if (const auto at = part.find(n.id); at != part.end()) order.push_back(PaneStrip{true, at->second});
  }
  return order;
}

const std::vector<PartStrip>& PartStripCache::strips(const Session& s, int formantPoints) {
  keep_up(s, formantPoints);
  return strips_;
}

const std::vector<PartStrip>& PartStripCache::at_scrub(const Session& s, int formantPoints) {
  keep_up(s, formantPoints);
  return atScrub_;
}

void PartStripCache::keep_up(const Session& s, int formantPoints) {
  const Key now{s.changes, s.takes, std::max(formantPoints, kLeastFormantPoints), s.waves.scrub};
  if (now == key_) return;
  strips_ = part_strips(s, now.points);
  atScrub_ = part_strips_at(s, now.scrub);
  key_ = now;
  ++made_;
}

}  // namespace mforce::ui
