#pragma once

#include "encoded_effects.h"
#include "encoded_image.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace corrupt {

struct FlipEncodedBitsEffect {
  double probability;
  std::uint32_t seed;
  std::optional<ByteRange> range = std::nullopt;
};

struct ReplaceBytesEffect {
  double probability;
  std::uint32_t seed;
  std::optional<ByteRange> range = std::nullopt;
};

struct SwapBlocksEffect {
  std::size_t block_size;
  std::size_t count;
  std::uint32_t seed;
  std::optional<ByteRange> range = std::nullopt;
};

struct DuplicateBlocksEffect {
  std::size_t block_size;
  std::size_t count;
  std::uint32_t seed;
  std::optional<ByteRange> range = std::nullopt;
};

struct DeleteBlocksEffect {
  std::size_t block_size;
  std::size_t count;
  std::uint32_t seed;
  std::optional<ByteRange> range = std::nullopt;
};

struct FlipJpegBitsEffect {
  double probability;
  std::uint32_t seed;
};

struct ReplaceJpegBytesEffect {
  double probability;
  std::uint32_t seed;
};

using EncodedEffect =
    std::variant<FlipEncodedBitsEffect, ReplaceBytesEffect, SwapBlocksEffect,
                 DuplicateBlocksEffect, DeleteBlocksEffect, FlipJpegBitsEffect,
                 ReplaceJpegBytesEffect>;

using EncodedPipeline = std::vector<EncodedEffect>;

void apply_effect(EncodedImage &image, const EncodedEffect &effect);

void apply_pipeline(EncodedImage &image, const EncodedPipeline &pipeline);

} // namespace corrupt
