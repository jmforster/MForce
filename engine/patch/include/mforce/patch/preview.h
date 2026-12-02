#pragma once
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "mforce/patch/patch.h"

namespace mforce {

// What a node's shape is, asked of the engine object the build would make of
// it: the node built from its record alone, filled as the build fills it
// (its numbers, then its settings, then its arrays), with the nodes its
// slots name where it has slots, and prepared at the patch's rate. A pin
// stands at `pins[name]` when the caller gives it, else at the number the
// record holds, else (a pin a wire feeds) at its declared default.
//
// A name that is no node, a node of a type the function does not serve, or a
// record the build would refuse gives an empty answer, never a throw. Each
// call builds the node afresh and allocates: none is for the audio thread.

// A pin's value by name, where the caller knows what the record does not.
using Pins = std::map<std::string, float>;

// A CurveNode's or a Shaper's y at each x: CurveNode::map, or ShaperSource::map
// after the one pull that sets its smoothness and morph (x is the Shaper's
// input after its drive). A morphing Shaper with {{"morph", 0}} gives curve A
// alone, with {{"morph", 1}} curve B (on A's segment kinds, as the engine
// blends them).
std::vector<float> curve_values(const Patch& patch, std::string_view node, std::span<const float> xs,
                                const Pins& pins = Pins());

// An Envelope run as a note held `seconds` runs it at the patch's rate:
// started for that many samples and pulled to its end, which is the note's
// end (a sustaining shape holds its expand stage until then; a release, as a
// part of the note or in seconds, lies inside it; past its last stage the
// envelope gives its minValue), its output as a render has it: time mode,
// clamps, timeScale, minValue and maxValue. `values` is the sample at each
// of `points` times from the first sample to the last; `seconds` is how
// long the run is.
struct EnvelopeRun {
  std::vector<float> values;
  float seconds{0};
};
EnvelopeRun envelope_shape(const Patch& patch, std::string_view node, int points, float seconds,
                           const Pins& pins = Pins());

// A SegmentSource's first pass at the patch's rate: `values` at each of
// `points` times across it, `length` how long the pass is in the unit its
// rows are in (samples, or seconds when `seconds`): its rows' widths summed,
// times its width, plus its gap. `draw` 0 is the node as it is; another
// number builds it with its seed changed as a MultiplexSource changes a
// clone's (seed XOR draw times 0x9E3779B9), its randomness drawn afresh.
struct SegmentPass {
  std::vector<float> values;
  float length{0};
  bool seconds{false};
};
SegmentPass segment_shape(const Patch& patch, std::string_view node, int points, int draw = 0,
                          const Pins& pins = Pins());

// A FullPartials', a SequencePartials' or an ExplicitPartials' partials, in
// order: each one's multiplier and its level before the formant, the fade,
// the decay and the note's amplitude (Partials::partial_level), with
// multEnv, amplEnv and roEnv standing as the pins say. Empty for any other
// type, a CompositePartials among them.
struct PartialLevel {
  float multiplier{0}, level{0};
};
std::vector<PartialLevel> partial_levels(const Patch& patch, std::string_view node, const Pins& pins = Pins());

// A FormantPeaks', a FormantBands' or a FormantSequence's gain at each
// frequency, after the one advance that sets a FormantSequence's blend (its
// members built from the nodes it names).
std::vector<float> formant_gains(const Patch& patch, std::string_view node, std::span<const float> hz,
                                 const Pins& pins = Pins());

} // namespace mforce
