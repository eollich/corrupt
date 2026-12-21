#pragma once

#include "encoded_image.h"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace corrupt {
struct ByteRange {
  std::size_t begin;
  std::size_t end;
};

void flip_encoded_bits(EncodedImage &image, double probability,
                       std::uint32_t seed,
                       std::optional<ByteRange> range = std::nullopt);

void replace_bytes(EncodedImage &image, double probability, std::uint32_t seed,
                   std::optional<ByteRange> range = std::nullopt);

} // namespace corrupt
