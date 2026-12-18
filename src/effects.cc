#include "effects.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>

namespace corrupt {

void invert(Image &image) {
  auto &data = image.data();

  for (std::size_t i = 0; i < data.size(); i += Image::channels) {
    for (int channel = 0; channel < Image::color_channels; ++channel) {
      data[i + channel] = 255 - data[i + channel];
    }
  }
}

void flip_bits(Image &image, double probability, std::uint32_t seed) {

  if (!(probability >= 0.0 && probability <= 1.0)) {
    throw std::invalid_argument("probability must be between 0 and 1");
  }

  std::mt19937 rng(seed);
  std::bernoulli_distribution flip(probability);

  auto &data = image.data();

  for (std::size_t i = 0; i < data.size(); i += Image::channels) {
    for (int channel = 0; channel < Image::color_channels; ++channel) {
      for (int bit = 0; bit < 8; ++bit) {
        if (flip(rng)) {
          data[i + channel] ^= (1 << bit);
        }
      }
    }
  }
}

void shift_rb_channels(Image &image, int offset) {
  if (offset < 0) {
    throw std::invalid_argument("offset must be non-negative");
  }

  const int width = image.width();
  const int height = image.height();

  auto &data = image.data();
  const auto source = data;

  offset = std::min(offset, width - 1);

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const int red_x = std::min(x, width - 1 - offset) + offset;
      const int blue_x = std::max(0, x - offset);

      const auto row = static_cast<std::size_t>(y) * width;

      const auto index = (row + x) * Image::channels;
      const auto red_index = (row + red_x) * Image::channels;
      const auto blue_index = (row + blue_x) * Image::channels;

      data[index] = source[red_index];
      data[index + 2] = source[blue_index + 2];
    }
  }
}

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
