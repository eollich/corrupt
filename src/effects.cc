#include "effects.h"

#include <cstddef>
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

} // namespace corrupt
