#include "encoded_effects.h"
#include "encoded_image.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <stdexcept>
#include <vector>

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

void validate_probability(double probability) {
  if (!std::isfinite(probability) || probability < 0.0 || probability > 1.0) {
    throw std::invalid_argument("Probability must be between 0 and 1");
  }
}

} // namespace

void flip_encoded_bits(EncodedImage &image, double probability,
                       std::uint32_t seed, std::optional<ByteRange> range) {
  validate_probability(probability);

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

void replace_bytes(EncodedImage &image, double probability, std::uint32_t seed,
                   std::optional<ByteRange> range) {
  validate_probability(probability);

  const auto [begin, end] = resolve_range(image, range);

  if (probability == 0.0 || begin == end) {
    return;
  }

  std::mt19937 generator(seed);
  std::bernoulli_distribution replace(probability);
  std::uniform_int_distribution<int> value(0, 255);

  auto &data = image.data();

  for (std::size_t i = begin; i < end; ++i) {
    if (replace(generator)) {
      data[i] = static_cast<std::uint8_t>(value(generator));
    }
  }
}

void swap_blocks(EncodedImage &image, std::size_t block_size, std::size_t count,
                 std::uint32_t seed, std::optional<ByteRange> range) {
  if (block_size == 0) {
    throw std::invalid_argument("Block size must be greater than zero");
  }

  const auto [begin, end] = resolve_range(image, range);
  const auto length = end - begin;

  if (count == 0) {
    return;
  }

  if (block_size > length / 2) {
    throw std::invalid_argument(
        "Byte range must accommodate two non-overlapping blocks");
  }

  std::mt19937 generator(seed);

  std::uniform_int_distribution<std::size_t> first_position(
      0, length - 2 * block_size);

  auto &data = image.data();

  for (std::size_t i = 0; i < count; ++i) {
    const auto first = first_position(generator);

    std::uniform_int_distribution<std::size_t> second_position(
        first + block_size, length - block_size);

    const auto second = second_position(generator);

    std::swap_ranges(data.begin() + begin + first,
                     data.begin() + begin + first + block_size,
                     data.begin() + begin + second);
  }
}

void duplicate_blocks(EncodedImage &image, std::size_t block_size,
                      std::size_t count, std::uint32_t seed,
                      std::optional<ByteRange> range) {
  if (block_size == 0) {
    throw std::invalid_argument("Block size must be greater than zero");
  }

  auto [begin, end] = resolve_range(image, range);

  if (count == 0) {
    return;
  }

  if (block_size > end - begin) {
    throw std::invalid_argument(
        "Byte range must accommodate at least one block");
  }

  auto &data = image.data();

  if (count > (data.max_size() - data.size()) / block_size) {
    throw std::length_error("Block duplication exceeds maximum buffer size");
  }

  const auto final_size = data.size() + count * block_size;

  std::vector<std::uint8_t> block(block_size);

  data.reserve(final_size);

  std::mt19937 generator(seed);

  for (std::size_t i = 0; i < count; ++i) {
    std::uniform_int_distribution<std::size_t> position(begin,
                                                        end - block_size);

    const auto start = position(generator);

    std::copy_n(data.begin() + start, block_size, block.begin());

    data.insert(data.begin() + start + block_size, block.begin(), block.end());

    end += block_size;
  }
}

void delete_blocks(EncodedImage &image, std::size_t block_size,
                   std::size_t count, std::uint32_t seed,
                   std::optional<ByteRange> range) {
  if (block_size == 0) {
    throw std::invalid_argument("Block size must be greater than zero");
  }

  auto [begin, end] = resolve_range(image, range);

  if (count == 0) {
    return;
  }

  const auto length = end - begin;

  if (count > length / block_size) {
    throw std::invalid_argument(
        "Byte range must accommodate all required block deletions");
  }

  auto &data = image.data();

  std::mt19937 generator(seed);

  for (std::size_t i = 0; i < count; ++i) {
    std::uniform_int_distribution<std::size_t> position(begin,
                                                        end - block_size);

    const auto start = position(generator);

    data.erase(data.begin() + start, data.begin() + start + block_size);

    end -= block_size;
  }
}

} // namespace corrupt
