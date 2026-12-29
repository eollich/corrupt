#include "jpeg_effects.h"
#include "jpeg.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>

namespace corrupt {

namespace {

void validate_probability(double probability) {
  if (!std::isfinite(probability) || probability < 0.0 || probability > 1.0) {
    throw std::invalid_argument("probability must be between 0 and 1");
  }
}

template <typename Mutation>
void mutate_scan_bytes(EncodedImage &image, Mutation mutation) {
  const auto structure = parse_jpeg(image);
  auto &data = image.data();

  for (const auto &scan : structure.scans) {
    auto offset = scan.data.begin;

    while (offset < scan.data.end) {
      if (data[offset] == 0xFF) {
        while (offset < scan.data.end && data[offset] == 0xFF) {
          ++offset;
        }
        if (offset < scan.data.end) {
          ++offset;
        }
        continue;
      }

      const auto value = mutation(data[offset]);

      if (value != 0xFF) {
        data[offset] = value;
      }

      ++offset;
    }
  }
}

} // namespace

void flip_jpeg_bits(EncodedImage &image, double probability,
                    std::uint32_t seed) {
  validate_probability(probability);

  std::mt19937 generator(seed);
  std::bernoulli_distribution flip(probability);

  mutate_scan_bytes(image, [&](std::uint8_t value) {
    for (int bit = 0; bit < 8; ++bit) {
      if (flip(generator)) {
        value ^= static_cast<std::uint8_t>(1u << bit);
      }
    }
    return value;
  });
}

void replace_jpeg_bytes(EncodedImage &image, double probability,
                        std::uint32_t seed) {

  validate_probability(probability);

  std::mt19937 generator(seed);
  std::bernoulli_distribution replace(probability);
  std::uniform_int_distribution<int> byte(0, 254);

  mutate_scan_bytes(image, [&](std::uint8_t value) {
    if (replace(generator)) {
      return static_cast<std::uint8_t>(byte(generator));
    }
    return value;
  });
}

} // namespace corrupt
