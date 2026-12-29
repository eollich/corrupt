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

} // namespace corrupt
