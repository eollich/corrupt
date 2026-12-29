#pragma once

#include "image.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace corrupt::detail {

using Pixel = std::array<std::uint8_t, Image::channels>;

// estimate perceptual brightness using Rec. 709 luma coefficients
inline double luma(const Pixel &pixel) {
  return 0.2126 * pixel[0] + 0.7152 * pixel[1] + 0.0722 * pixel[2];
}

inline std::uint8_t clamp_channel(double value) {
  return static_cast<std::uint8_t>(std::round(std::clamp(value, 0.0, 255.0)));
}

inline void validate_levels(int levels) {
  if (levels < 2 || levels > 256) {
    throw std::invalid_argument("levels must be between 2 and 256");
  }
}

inline std::uint8_t quantize_channel(double value, int levels) {
  const double clamped = std::clamp(value, 0.0, 255.0);
  const double step = 255.0 / (levels - 1);

  return clamp_channel(std::round(clamped / step) * step);
}

} // namespace corrupt::detail
