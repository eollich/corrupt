#include "effects.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

namespace corrupt {

void shift_scanlines(Image &image, double probability, int max_offset,
                     int thickness, std::uint32_t seed,
                     ScanlineDirection direction) {
  if (!(probability >= 0.0 && probability <= 1.0)) {
    throw std::invalid_argument("probability must be between 0 and 1");
  }

  if (max_offset < 0) {
    throw std::invalid_argument("max offset must be non-negative");
  }

  if (thickness <= 0) {
    throw std::invalid_argument("thickness must be positive");
  }

  const int width = image.width();
  const int height = image.height();

  std::mt19937 rng(seed);
  std::bernoulli_distribution shift(probability);

  auto &data = image.data();

  const auto displace = [&](bool horizontal) {
    const auto source = data;

    const int line_count = horizontal ? height : width;
    const int line_length = horizontal ? width : height;
    const int limit = std::min(max_offset, line_length - 1);

    std::uniform_int_distribution<int> displacement(-limit, limit);

    for (int start = 0; start < line_count;) {
      const int end = start + std::min(thickness, line_count - start);

      if (!shift(rng)) {
        start = end;
        continue;
      }

      const int offset = displacement(rng);

      for (int line = start; line < end; ++line) {
        for (int pos = 0; pos < line_length; ++pos) {
          const auto source_pos =
              (static_cast<std::int64_t>(pos) - offset + line_length) %
              line_length;

          const auto x = horizontal ? pos : line;
          const auto y = horizontal ? line : pos;

          const auto source_x = horizontal ? source_pos : line;
          const auto source_y = horizontal ? line : source_pos;

          const auto index =
              (static_cast<std::size_t>(y) * width + x) * Image::channels;

          const auto source_index =
              (static_cast<std::size_t>(source_y) * width + source_x) *
              Image::channels;

          for (int channel = 0; channel < Image::channels; ++channel) {
            data[index + channel] = source[source_index + channel];
          }
        }
      }
      start = end;
    }
  };

  switch (direction) {
  case ScanlineDirection::Horizontal: {
    displace(true);
    break;
  }

  case ScanlineDirection::Vertical: {
    displace(false);
    break;
  }

  case ScanlineDirection::Both: {
    displace(true);
    displace(false);
    break;
  }
  }
}

} // namespace corrupt
