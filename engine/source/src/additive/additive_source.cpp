#include "mforce/source/additive/additive_source.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace mforce {

AdditiveSource::AdditiveSource(uint32_t seed)
: noiseRng_(seed) {}

void AdditiveSource::on_prepare(const RenderContext& ctx) {
  if (auto* p = partials.get()) p->prepare(ctx);
  if (auto* f = formant.get()) f->prepare(ctx);
  formantWeight.prepare(ctx);
  formantFloor.prepare(ctx);
}

void AdditiveSource::on_start(int frames) noexcept {
  WaveSource::on_start(frames);

  if (auto* p = partials.get()) p->start(frames);
  if (auto* f = formant.get()) f->start(frames);
  formantWeight.start(frames);
  formantFloor.start(frames);

  // --- NoiseBed per-note state. The noise runs from sample 0 of the note;
  // it's the TONE that is delayed (bedDelaySamples_) and then faded in.
  const float rate = float(sample_rate());
  bedDelaySamples_ = noiseBedDelay.value * rate;
  bedFadeSamples_  = std::max(1.0f, noiseBedFade.value * rate);
  bedZ1_ = bedZ2_ = 0.0f;
  if (noiseBedLevel.value > 0.0f) {
    // RBJ constant-peak-gain bandpass, Q = center / width.
    const float f  = std::clamp(noiseBedFreq.value, 10.0f, 0.45f * rate);
    const float q  = std::max(0.05f, f / std::max(1.0f, noiseBedWidth.value));
    const float w0 = 2.0f * 3.14159265358979323846f * f / rate;
    const float sn = std::sin(w0), cs = std::cos(w0);
    const float alpha = sn / (2.0f * q);
    const float a0 = 1.0f + alpha;
    bedB0_ =  alpha / a0;           // b1 = 0
    bedB2_ = -alpha / a0;
    bedA1_ = -2.0f * cs / a0;
    bedA2_ = (1.0f - alpha) / a0;
  }
}

float AdditiveSource::wave() noexcept {
  PartialSet* parts = partials.get();
  if (!parts) return 0.0f;

  // Advance partials envelopes
  parts->next();

  float fmtWt = 0.0f;
  float fmtFloor = 1.0f;
  Formant* fmt = formant.get();
  if (fmt) {
    fmt->next();
    formantWeight.next();
    fmtWt = formantWeight.current();
    formantFloor.next();
    fmtFloor = formantFloor.current();
  }

  float phaseDiff = currPhase_ - lastPhase_;

  // One virtual call per sample; the per-partial loop lives inside Partials so
  // it can inline and hoist. Partials past CUTOFF are gated individually
  // there: a jittering partial near cutoff must not kill everything above it,
  // as a `break` at the first one past cutoff would (it assumes static
  // ascending frequencies, and chatters).
  float val = parts->sum_partials(0.0f, currAmpl_, currFreq_, phaseDiff,
                                  fmt, fmtWt, fmtFloor);

  // NoiseBed tone delay: gate the PARTIAL SUM (not the noise) until the
  // delay elapses, then smoothstep-fade over noiseBedFade. Partial phases
  // keep advancing above, so partials enter already-running — same principle
  // as onset dispersion. Inert at noiseBedDelay == 0.
  if (bedDelaySamples_ > 0.0f) {
    float t = (float(ptr_) - bedDelaySamples_) / bedFadeSamples_;
    if (t <= 0.0f)      val = 0.0f;
    else if (t < 1.0f) {
      float s = t * t * (3.0f - 2.0f * t);
      // fadePow shapes PERCEIVED attack: smoothstep rises fast early, so
      // even long fades sound quick. pow > 1 keeps the tone low longer
      // (time-to-audible scales with the exponent), same total fade length.
      if (noiseBedFadePow.value != 1.0f) s = std::pow(s, noiseBedFadePow.value);
      val *= s;
    }
  }

  // Normalization, as the C# AdditiveSource has it
  float out = val / 5.0f;

  // NoiseBed: white noise -> single 2nd-order bandpass, scaled by
  // noiseBedLevel * the amplitude param's current value (tone-referenced
  // level — the same amplitude factor the partial sum carries, so the bed
  // tracks the tone's level law rather than being an independent hiss).
  if (noiseBedLevel.value > 0.0f) {
    float white = noiseRng_.valuePN();
    float y = bedB0_ * white + bedZ1_;
    bedZ1_ = bedZ2_ - bedA1_ * y;          // b1 == 0
    bedZ2_ = bedB2_ * white - bedA2_ * y;
    out += y * noiseBedLevel.value * currAmpl_;
  }

  return out;
}

} // namespace mforce
