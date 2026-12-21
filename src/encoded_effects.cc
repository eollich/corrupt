#include "encoded_effects.h"
#include "encoded_image.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <stdexcept>

namespace corrupt {

namespace {

ByteRange resolve_range(const EncodedImage &image,
                        std::optional<ByteRange> range) {
  const auto size = image.data().size();

  const auto resolved = range.value_or(ByteRange{0, size});

  if (resolved.begin > resolved.end) {
    throw std::invalid_argument("Byte range begin must not exceed end");
  }

  if (resolved.end > size) {
    throw std::out_of_range("Byte range exceeds encoded image size");
  }

  return resolved;
}

} // namespace

void flip_encoded_bits(EncodedImage &image, double probability,
                       std::uint32_t seed, std::optional<ByteRange> range) {
  if (!std::isfinite(probability) || probability < 0.0 || probability > 1.0) {
    throw std::invalid_argument("Probability must be between 0 and 1");
  }

  const auto [begin, end] = resolve_range(image, range);

  if (probability == 0.0 || begin == end) {
    return;
  }

  std::mt19937 generator(seed);
  std::bernoulli_distribution flip(probability);

  auto &data = image.data();

  for (std::size_t i = begin; i < end; ++i) {
    for (int bit = 0; bit < 8; ++bit) {
      if (flip(generator)) {
        data[i] ^= static_cast<std::uint8_t>(1u << bit);
      }
    }
  }
}

} // namespace corrupt
