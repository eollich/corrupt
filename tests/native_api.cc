#include "effects.h"
#include "encoded_effects.h"
#include "encoded_pipeline.h"
#include "jpeg_effects.h"
#include "pipeline.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <variant>

// Native function signatures

static_assert(
    std::is_same_v<decltype(&corrupt::invert), void (*)(corrupt::Image &)>);

static_assert(
    std::is_same_v<decltype(&corrupt::flip_bits),
                   void (*)(corrupt::Image &, double, std::uint32_t)>);

static_assert(std::is_same_v<decltype(&corrupt::shift_rb_channels),
                             void (*)(corrupt::Image &, int)>);

static_assert(
    std::is_same_v<decltype(&corrupt::shift_scanlines),
                   void (*)(corrupt::Image &, double, int, int, std::uint32_t,
                            corrupt::ScanlineDirection)>);

static_assert(std::is_same_v<decltype(&corrupt::sort_pixels),
                             void (*)(corrupt::Image &, double, double, bool,
                                      corrupt::ScanlineDirection)>);

static_assert(
    std::is_same_v<decltype(&corrupt::dither),
                   void (*)(corrupt::Image &, corrupt::DitherAlgorithm, int,
                            bool, int)>);

using RawProbabilityFunction = void (*)(corrupt::EncodedImage &, double,
                                        std::uint32_t,
                                        std::optional<corrupt::ByteRange>);

using RawBlockFunction = void (*)(corrupt::EncodedImage &, std::size_t,
                                  std::size_t, std::uint32_t,
                                  std::optional<corrupt::ByteRange>);

using JpegProbabilityFunction = void (*)(corrupt::EncodedImage &, double,
                                         std::uint32_t);

static_assert(std::is_same_v<decltype(&corrupt::flip_encoded_bits),
                             RawProbabilityFunction>);

static_assert(
    std::is_same_v<decltype(&corrupt::replace_bytes), RawProbabilityFunction>);

static_assert(
    std::is_same_v<decltype(&corrupt::swap_blocks), RawBlockFunction>);

static_assert(
    std::is_same_v<decltype(&corrupt::duplicate_blocks), RawBlockFunction>);

static_assert(
    std::is_same_v<decltype(&corrupt::delete_blocks), RawBlockFunction>);

static_assert(std::is_same_v<decltype(&corrupt::flip_jpeg_bits),
                             JpegProbabilityFunction>);

static_assert(std::is_same_v<decltype(&corrupt::replace_jpeg_bytes),
                             JpegProbabilityFunction>);

// Configuration types

static_assert(
    std::is_same_v<decltype(corrupt::FlipBitsEffect::probability), double>);

static_assert(
    std::is_same_v<decltype(corrupt::FlipBitsEffect::seed), std::uint32_t>);

static_assert(std::is_same_v<decltype(corrupt::ShiftRBEffect::offset), int>);

static_assert(std::is_same_v<decltype(corrupt::ScanlineEffect::direction),
                             corrupt::ScanlineDirection>);

static_assert(
    std::is_same_v<decltype(corrupt::PixelSortEffect::ascending), bool>);

static_assert(std::is_same_v<decltype(corrupt::DitherEffect::algorithm),
                             corrupt::DitherAlgorithm>);

static_assert(std::is_same_v<decltype(corrupt::SwapBlocksEffect::block_size),
                             std::size_t>);

static_assert(
    std::is_same_v<decltype(corrupt::SwapBlocksEffect::count), std::size_t>);

static_assert(std::is_same_v<decltype(corrupt::SwapBlocksEffect::range),
                             std::optional<corrupt::ByteRange>>);

// Aggregate initialization compatibility

static_assert(std::is_aggregate_v<corrupt::InvertEffect>);
static_assert(std::is_aggregate_v<corrupt::FlipBitsEffect>);
static_assert(std::is_aggregate_v<corrupt::ShiftRBEffect>);
static_assert(std::is_aggregate_v<corrupt::ScanlineEffect>);
static_assert(std::is_aggregate_v<corrupt::PixelSortEffect>);
static_assert(std::is_aggregate_v<corrupt::DitherEffect>);

static_assert(std::is_aggregate_v<corrupt::FlipEncodedBitsEffect>);
static_assert(std::is_aggregate_v<corrupt::ReplaceBytesEffect>);
static_assert(std::is_aggregate_v<corrupt::SwapBlocksEffect>);
static_assert(std::is_aggregate_v<corrupt::DuplicateBlocksEffect>);
static_assert(std::is_aggregate_v<corrupt::DeleteBlocksEffect>);
static_assert(std::is_aggregate_v<corrupt::FlipJpegBitsEffect>);
static_assert(std::is_aggregate_v<corrupt::ReplaceJpegBytesEffect>);

// Native variant ordering

static_assert(std::is_same_v<std::variant_alternative_t<0, corrupt::Effect>,
                             corrupt::InvertEffect>);

static_assert(std::is_same_v<std::variant_alternative_t<1, corrupt::Effect>,
                             corrupt::FlipBitsEffect>);

static_assert(std::is_same_v<std::variant_alternative_t<2, corrupt::Effect>,
                             corrupt::ShiftRBEffect>);

static_assert(std::is_same_v<std::variant_alternative_t<3, corrupt::Effect>,
                             corrupt::ScanlineEffect>);

static_assert(std::is_same_v<std::variant_alternative_t<4, corrupt::Effect>,
                             corrupt::PixelSortEffect>);

static_assert(std::is_same_v<std::variant_alternative_t<5, corrupt::Effect>,
                             corrupt::DitherEffect>);

static_assert(
    std::is_same_v<std::variant_alternative_t<0, corrupt::EncodedEffect>,
                   corrupt::FlipEncodedBitsEffect>);

static_assert(
    std::is_same_v<std::variant_alternative_t<1, corrupt::EncodedEffect>,
                   corrupt::ReplaceBytesEffect>);

static_assert(
    std::is_same_v<std::variant_alternative_t<2, corrupt::EncodedEffect>,
                   corrupt::SwapBlocksEffect>);

static_assert(
    std::is_same_v<std::variant_alternative_t<3, corrupt::EncodedEffect>,
                   corrupt::DuplicateBlocksEffect>);

static_assert(
    std::is_same_v<std::variant_alternative_t<4, corrupt::EncodedEffect>,
                   corrupt::DeleteBlocksEffect>);

static_assert(
    std::is_same_v<std::variant_alternative_t<5, corrupt::EncodedEffect>,
                   corrupt::FlipJpegBitsEffect>);

static_assert(
    std::is_same_v<std::variant_alternative_t<6, corrupt::EncodedEffect>,
                   corrupt::ReplaceJpegBytesEffect>);

// Native default argument availability

static_assert(requires(corrupt::Image &image) {
  corrupt::dither(image, corrupt::DitherAlgorithm::Ordered, 2, true);
});

static_assert(requires(corrupt::EncodedImage &image) {
  corrupt::flip_encoded_bits(image, 0.0001, 58);
  corrupt::replace_bytes(image, 0.001, 58);
  corrupt::swap_blocks(image, 16, 1, 58);
  corrupt::duplicate_blocks(image, 16, 1, 58);
  corrupt::delete_blocks(image, 16, 1, 58);
});

// Enum values

static_assert(static_cast<int>(corrupt::ScanlineDirection::Horizontal) == 0);

static_assert(static_cast<int>(corrupt::ScanlineDirection::Vertical) == 1);

static_assert(static_cast<int>(corrupt::ScanlineDirection::Both) == 2);

static_assert(static_cast<int>(corrupt::DitherAlgorithm::Ordered) == 0);

static_assert(static_cast<int>(corrupt::DitherAlgorithm::FloydSteinberg) == 1);

static_assert(static_cast<int>(corrupt::DitherAlgorithm::Atkinson) == 2);

// Runtime configuration compatibility

TEST_CASE("Native dither configuration preserves default values",
          "[native-api]") {
  const corrupt::DitherEffect config{};

  REQUIRE(config.algorithm == corrupt::DitherAlgorithm::Ordered);
  REQUIRE(config.levels == 2);
  REQUIRE(config.monochrome);
  REQUIRE(config.matrix_size == 4);
}

TEST_CASE("Native decoded configurations preserve aggregate initialization",
          "[native-api]") {
  const corrupt::FlipBitsEffect flip{0.02, 58};

  REQUIRE(flip.probability == 0.02);
  REQUIRE(flip.seed == 58);

  const corrupt::ScanlineEffect scanlines{
      0.25, 100, 10, 58, corrupt::ScanlineDirection::Vertical,
  };

  REQUIRE(scanlines.probability == 0.25);
  REQUIRE(scanlines.max_offset == 100);
  REQUIRE(scanlines.thickness == 10);
  REQUIRE(scanlines.seed == 58);
  REQUIRE(scanlines.direction == corrupt::ScanlineDirection::Vertical);
}

TEST_CASE("Native configurations preserve designated initialization",
          "[native-api]") {
  const corrupt::PixelSortEffect config{
      .min_luma = 20.0,
      .max_luma = 200.0,
      .ascending = false,
      .direction = corrupt::ScanlineDirection::Both,
  };

  REQUIRE(config.min_luma == 20.0);
  REQUIRE(config.max_luma == 200.0);
  REQUIRE_FALSE(config.ascending);
  REQUIRE(config.direction == corrupt::ScanlineDirection::Both);
}

TEST_CASE("Native encoded configurations preserve absent range defaults",
          "[native-api]") {
  const corrupt::FlipEncodedBitsEffect flip{0.0001, 58};
  const corrupt::ReplaceBytesEffect replace{0.001, 58};
  const corrupt::SwapBlocksEffect swap{16, 1, 58};
  const corrupt::DuplicateBlocksEffect duplicate{16, 1, 58};
  const corrupt::DeleteBlocksEffect remove{16, 1, 58};

  REQUIRE_FALSE(flip.range.has_value());
  REQUIRE_FALSE(replace.range.has_value());
  REQUIRE_FALSE(swap.range.has_value());
  REQUIRE_FALSE(duplicate.range.has_value());
  REQUIRE_FALSE(remove.range.has_value());
}

TEST_CASE("Native encoded configurations preserve explicit ranges",
          "[native-api]") {
  const corrupt::SwapBlocksEffect config{
      .block_size = 16,
      .count = 1,
      .seed = 58,
      .range =
          corrupt::ByteRange{
              .begin = 32,
              .end = 128,
          },
  };

  REQUIRE(config.block_size == 16);
  REQUIRE(config.count == 1);
  REQUIRE(config.seed == 58);
  REQUIRE(config.range.has_value());
  REQUIRE(config.range->begin == 32);
  REQUIRE(config.range->end == 128);
}

TEST_CASE("Native decoded variant preserves default alternative",
          "[native-api]") {
  const corrupt::Effect effect{};

  REQUIRE(effect.index() == 0);
  REQUIRE(std::holds_alternative<corrupt::InvertEffect>(effect));
}

TEST_CASE("Native encoded variant preserves default alternative",
          "[native-api]") {
  const corrupt::EncodedEffect effect{};

  REQUIRE(effect.index() == 0);
  REQUIRE(std::holds_alternative<corrupt::FlipEncodedBitsEffect>(effect));
}

TEST_CASE("Native configurations preserve value initialization",
          "[native-api]") {
  const corrupt::FlipBitsEffect flip{};
  const corrupt::ShiftRBEffect shift{};
  const corrupt::ScanlineEffect scanlines{};
  const corrupt::PixelSortEffect sort{};
  const corrupt::SwapBlocksEffect swap{};

  REQUIRE(flip.probability == 0.0);
  REQUIRE(flip.seed == 0);

  REQUIRE(shift.offset == 0);

  REQUIRE(scanlines.probability == 0.0);
  REQUIRE(scanlines.max_offset == 0);
  REQUIRE(scanlines.thickness == 0);
  REQUIRE(scanlines.seed == 0);
  REQUIRE(scanlines.direction == corrupt::ScanlineDirection::Horizontal);

  REQUIRE(sort.min_luma == 0.0);
  REQUIRE(sort.max_luma == 0.0);
  REQUIRE_FALSE(sort.ascending);
  REQUIRE(sort.direction == corrupt::ScanlineDirection::Horizontal);

  REQUIRE(swap.block_size == 0);
  REQUIRE(swap.count == 0);
  REQUIRE(swap.seed == 0);
  REQUIRE_FALSE(swap.range.has_value());
}
