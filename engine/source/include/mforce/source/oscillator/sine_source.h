#pragma once
#include "mforce/core/dsp_wave_source.h"
#include <cmath>

namespace mforce {

// Follows the C# MForce.Sound.Source.SineSource
// ComputeWaveValue: sin(CurrPos * 2 * PI)
struct SineSource final : WaveSource {
  const char* type_name() const override { return "SineSource"; }

protected:
  float wave() noexcept override {
    return std::sin(currPos_ * 2.0f * 3.14159265358979323846f);
  }
};

} // namespace mforce
