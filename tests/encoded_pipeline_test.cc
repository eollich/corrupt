#include "encoded_effects.h"
#include "encoded_image.h"
#include "encoded_pipeline.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace corrupt;

namespace {

std::vector<std::uint8_t> make_bytes(std::size_t size) {
  std::vector<std::uint8_t> bytes(size);

  for (std::size_t i = 0; i < size; ++i) {
    bytes[i] = static_cast<std::uint8_t>(i % 256);
  }

  return bytes;
}

} // namespace

TEST_CASE("Encoded effect dispatch applies bit flipping",
          "[encoded-pipeline][dispatch]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);
  auto expected = EncodedImage::create(bytes);

  apply_effect(image, FlipEncodedBitsEffect{0.25, 58});

  flip_encoded_bits(expected, 0.25, 58);

  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Encoded effect dispatch applies byte replacement",
          "[encoded-pipeline][dispatch]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);
  auto expected = EncodedImage::create(bytes);

  apply_effect(image, ReplaceBytesEffect{0.25, 58});

  replace_bytes(expected, 0.25, 58);

  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Encoded effect dispatch applies block swapping",
          "[encoded-pipeline][dispatch]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);
  auto expected = EncodedImage::create(bytes);

  apply_effect(image, SwapBlocksEffect{8, 10, 58});

  swap_blocks(expected, 8, 10, 58);

  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Encoded effect dispatch applies block duplication",
          "[encoded-pipeline][dispatch]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);
  auto expected = EncodedImage::create(bytes);

  apply_effect(image, DuplicateBlocksEffect{8, 10, 58});

  duplicate_blocks(expected, 8, 10, 58);

  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Encoded effect dispatch applies block deletion",
          "[encoded-pipeline][dispatch]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);
  auto expected = EncodedImage::create(bytes);

  apply_effect(image, DeleteBlocksEffect{8, 10, 58});

  delete_blocks(expected, 8, 10, 58);

  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Encoded bit flipping dispatch forwards byte range",
          "[encoded-pipeline][dispatch][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
      0x44,
      0x55,
  });

  const std::vector<std::uint8_t> expected{
      0x00, 0x11, 0xDD, 0xCC, 0x44, 0x55,
  };

  apply_effect(image, FlipEncodedBitsEffect{1.0, 58, ByteRange{2, 4}});

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded byte replacement dispatch forwards byte range",
          "[encoded-pipeline][dispatch][range]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);
  auto expected = EncodedImage::create(bytes);

  const ByteRange range{32, 224};

  apply_effect(image, ReplaceBytesEffect{0.5, 58, range});

  replace_bytes(expected, 0.5, 58, range);

  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Encoded block swapping dispatch forwards byte range",
          "[encoded-pipeline][dispatch][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
      0x44,
      0x55,
      0x66,
      0x77,
  });

  const std::vector<std::uint8_t> expected{
      0x00, 0x11, 0x44, 0x55, 0x22, 0x33, 0x66, 0x77,
  };

  apply_effect(image, SwapBlocksEffect{2, 1, 58, ByteRange{2, 6}});

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded block duplication dispatch forwards byte range",
          "[encoded-pipeline][dispatch][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
      0x44,
      0x55,
  });

  const std::vector<std::uint8_t> expected{
      0x00, 0x11, 0x22, 0x33, 0x22, 0x33, 0x44, 0x55,
  };

  apply_effect(image, DuplicateBlocksEffect{2, 1, 58, ByteRange{2, 4}});

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded block deletion dispatch forwards byte range",
          "[encoded-pipeline][dispatch][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
      0x44,
      0x55,
  });

  const std::vector<std::uint8_t> expected{
      0x00,
      0x11,
      0x44,
      0x55,
  };

  apply_effect(image, DeleteBlocksEffect{2, 1, 58, ByteRange{2, 4}});

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded effect configurations default to full byte range",
          "[encoded-pipeline][configuration]") {
  const FlipEncodedBitsEffect flip{0.25, 58};
  const ReplaceBytesEffect replace{0.25, 58};
  const SwapBlocksEffect swap{8, 10, 58};
  const DuplicateBlocksEffect duplicate{8, 10, 58};
  const DeleteBlocksEffect remove{8, 10, 58};

  REQUIRE_FALSE(flip.range.has_value());
  REQUIRE_FALSE(replace.range.has_value());
  REQUIRE_FALSE(swap.range.has_value());
  REQUIRE_FALSE(duplicate.range.has_value());
  REQUIRE_FALSE(remove.range.has_value());
}

TEST_CASE("Encoded effect dispatch forwards probability",
          "[encoded-pipeline][dispatch]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  SECTION("Bit flipping") {
    apply_effect(image, FlipEncodedBitsEffect{0.0, 58});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Byte replacement") {
    apply_effect(image, ReplaceBytesEffect{0.0, 58});

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Encoded effect dispatch forwards seed",
          "[encoded-pipeline][dispatch]") {
  const auto bytes = make_bytes(256);

  const std::vector<EncodedEffect> effects{
      FlipEncodedBitsEffect{0.25, 123}, ReplaceBytesEffect{0.25, 123},
      SwapBlocksEffect{8, 10, 123},     DuplicateBlocksEffect{8, 10, 123},
      DeleteBlocksEffect{8, 10, 123},
  };

  for (std::size_t i = 0; i < effects.size(); ++i) {
    auto image = EncodedImage::create(bytes);
    auto expected = EncodedImage::create(bytes);

    apply_effect(image, effects[i]);

    switch (i) {
    case 0:
      flip_encoded_bits(expected, 0.25, 123);
      break;
    case 1:
      replace_bytes(expected, 0.25, 123);
      break;
    case 2:
      swap_blocks(expected, 8, 10, 123);
      break;
    case 3:
      duplicate_blocks(expected, 8, 10, 123);
      break;
    case 4:
      delete_blocks(expected, 8, 10, 123);
      break;
    }

    REQUIRE(image.data() == expected.data());
  }
}

TEST_CASE("Empty encoded pipeline preserves image data",
          "[encoded-pipeline][execution]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  const EncodedPipeline pipeline{};

  apply_pipeline(image, pipeline);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Empty encoded pipeline supports empty buffers",
          "[encoded-pipeline][execution]") {
  auto image = EncodedImage::create({});

  const EncodedPipeline pipeline{};

  apply_pipeline(image, pipeline);

  REQUIRE(image.data().empty());
}

TEST_CASE("Encoded pipeline applies a single effect",
          "[encoded-pipeline][execution]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  const std::vector<std::uint8_t> expected{
      0xFF,
      0xEE,
      0xDD,
      0xCC,
  };

  const EncodedPipeline pipeline{
      FlipEncodedBitsEffect{1.0, 58},
  };

  apply_pipeline(image, pipeline);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded pipeline matches sequential direct effect calls",
          "[encoded-pipeline][execution]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);
  auto expected = EncodedImage::create(bytes);

  const EncodedPipeline pipeline{
      FlipEncodedBitsEffect{0.1, 58}, ReplaceBytesEffect{0.2, 58},
      SwapBlocksEffect{8, 5, 58},     DuplicateBlocksEffect{4, 3, 58},
      DeleteBlocksEffect{2, 5, 58},
  };

  apply_pipeline(image, pipeline);

  flip_encoded_bits(expected, 0.1, 58);
  replace_bytes(expected, 0.2, 58);
  swap_blocks(expected, 8, 5, 58);
  duplicate_blocks(expected, 4, 3, 58);
  delete_blocks(expected, 2, 5, 58);

  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Encoded pipeline executes effects in declared order",
          "[encoded-pipeline][execution]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  const EncodedPipeline first_pipeline{
      DuplicateBlocksEffect{4, 1, 58},
      FlipEncodedBitsEffect{1.0, 58, ByteRange{0, 4}},
  };

  const EncodedPipeline second_pipeline{
      FlipEncodedBitsEffect{1.0, 58, ByteRange{0, 4}},
      DuplicateBlocksEffect{4, 1, 58},
  };

  const std::vector<std::uint8_t> first_expected{
      0xFF, 0xEE, 0xDD, 0xCC, 0x00, 0x11, 0x22, 0x33,
  };

  const std::vector<std::uint8_t> second_expected{
      0xFF, 0xEE, 0xDD, 0xCC, 0xFF, 0xEE, 0xDD, 0xCC,
  };

  apply_pipeline(first, first_pipeline);
  apply_pipeline(second, second_pipeline);

  REQUIRE(first.data() == first_expected);
  REQUIRE(second.data() == second_expected);
  REQUIRE(first.data() != second.data());
}

TEST_CASE("Encoded pipeline supports repeated effect types",
          "[encoded-pipeline][execution]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  const EncodedPipeline pipeline{
      FlipEncodedBitsEffect{1.0, 58},
      FlipEncodedBitsEffect{1.0, 58},
  };

  apply_pipeline(image, pipeline);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded pipeline supports buffer growth and shrinkage",
          "[encoded-pipeline][execution]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  const EncodedPipeline pipeline{
      DuplicateBlocksEffect{8, 10, 58},
      DeleteBlocksEffect{4, 5, 58},
      DuplicateBlocksEffect{2, 3, 58},
      DeleteBlocksEffect{1, 6, 58},
  };

  apply_pipeline(image, pipeline);

  REQUIRE(image.data().size() == bytes.size() + 80 - 20 + 6 - 6);
}

TEST_CASE("Encoded pipeline can remove the entire buffer",
          "[encoded-pipeline][execution]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  const EncodedPipeline pipeline{
      FlipEncodedBitsEffect{1.0, 58},
      DeleteBlocksEffect{2, 2, 58},
  };

  apply_pipeline(image, pipeline);

  REQUIRE(image.data().empty());
}

TEST_CASE("Encoded pipeline supports no-op effects on empty buffers",
          "[encoded-pipeline][execution]") {
  auto image = EncodedImage::create({});

  const EncodedPipeline pipeline{
      FlipEncodedBitsEffect{1.0, 58}, ReplaceBytesEffect{1.0, 58},
      SwapBlocksEffect{8, 0, 58},     DuplicateBlocksEffect{8, 0, 58},
      DeleteBlocksEffect{8, 0, 58},
  };

  apply_pipeline(image, pipeline);

  REQUIRE(image.data().empty());
}

TEST_CASE("Encoded pipeline resolves ranges after buffer growth",
          "[encoded-pipeline][execution][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  const std::vector<std::uint8_t> expected{
      0x00, 0x11, 0x22, 0x33, 0xFF, 0xEE, 0xDD, 0xCC,
  };

  const EncodedPipeline pipeline{
      DuplicateBlocksEffect{4, 1, 58},
      FlipEncodedBitsEffect{1.0, 58, ByteRange{4, 8}},
  };

  apply_pipeline(image, pipeline);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded pipeline resolves ranges after buffer shrinkage",
          "[encoded-pipeline][execution][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
      0x44,
      0x55,
  });

  const std::vector<std::uint8_t> expected{
      0x22,
      0x33,
      0xBB,
      0xAA,
  };

  const EncodedPipeline pipeline{
      DeleteBlocksEffect{2, 1, 58, ByteRange{0, 2}},
      FlipEncodedBitsEffect{1.0, 58, ByteRange{2, 4}},
  };

  apply_pipeline(image, pipeline);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded pipeline rejects ranges invalidated by earlier effects",
          "[encoded-pipeline][execution][range][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
      0x44,
      0x55,
  });

  const std::vector<std::uint8_t> expected{
      0x22,
      0x33,
      0x44,
      0x55,
  };

  const EncodedPipeline pipeline{
      DeleteBlocksEffect{2, 1, 58, ByteRange{0, 2}},
      FlipEncodedBitsEffect{1.0, 58, ByteRange{4, 6}},
  };

  REQUIRE_THROWS_AS(apply_pipeline(image, pipeline), std::out_of_range);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded pipeline is reproducible with identical configurations",
          "[encoded-pipeline][reproducibility]") {
  const auto bytes = make_bytes(256);

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  const EncodedPipeline pipeline{
      FlipEncodedBitsEffect{0.1, 58}, ReplaceBytesEffect{0.2, 58},
      SwapBlocksEffect{8, 5, 58},     DuplicateBlocksEffect{4, 3, 58},
      DeleteBlocksEffect{2, 5, 58},
  };

  apply_pipeline(first, pipeline);
  apply_pipeline(second, pipeline);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Encoded pipeline produces different output with different seeds",
          "[encoded-pipeline][reproducibility]") {
  const auto bytes = make_bytes(256);

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  const EncodedPipeline first_pipeline{
      FlipEncodedBitsEffect{0.1, 58},
      ReplaceBytesEffect{0.2, 58},
      SwapBlocksEffect{8, 5, 58},
  };

  const EncodedPipeline second_pipeline{
      FlipEncodedBitsEffect{0.1, 123},
      ReplaceBytesEffect{0.2, 123},
      SwapBlocksEffect{8, 5, 123},
  };

  apply_pipeline(first, first_pipeline);
  apply_pipeline(second, second_pipeline);

  REQUIRE(first.data() != second.data());
}

TEST_CASE("Encoded pipeline can be reused across independent images",
          "[encoded-pipeline][execution]") {
  const auto bytes = make_bytes(256);

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  const EncodedPipeline pipeline{
      DuplicateBlocksEffect{8, 5, 58},
      DeleteBlocksEffect{4, 3, 58},
      FlipEncodedBitsEffect{0.1, 58},
  };

  apply_pipeline(first, pipeline);

  REQUIRE(second.data() == bytes);

  apply_pipeline(second, pipeline);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Encoded pipeline can be applied repeatedly to the same image",
          "[encoded-pipeline][execution]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);
  auto expected = EncodedImage::create(bytes);

  const EncodedPipeline pipeline{
      DuplicateBlocksEffect{8, 2, 58},
      FlipEncodedBitsEffect{0.1, 58},
  };

  apply_pipeline(image, pipeline);
  apply_pipeline(image, pipeline);

  duplicate_blocks(expected, 8, 2, 58);
  flip_encoded_bits(expected, 0.1, 58);

  duplicate_blocks(expected, 8, 2, 58);
  flip_encoded_bits(expected, 0.1, 58);

  REQUIRE(image.data() == expected.data());
  REQUIRE(image.data().size() == bytes.size() + 32);
}

TEST_CASE("Encoded pipeline preserves effect configurations",
          "[encoded-pipeline][configuration]") {
  auto image = EncodedImage::create(make_bytes(256));

  const EncodedPipeline pipeline{
      DuplicateBlocksEffect{8, 5, 58, ByteRange{32, 224}},
  };

  apply_pipeline(image, pipeline);

  REQUIRE(pipeline.size() == 1);

  const auto &config = std::get<DuplicateBlocksEffect>(pipeline.front());

  REQUIRE(config.block_size == 8);
  REQUIRE(config.count == 5);
  REQUIRE(config.seed == 58);
  REQUIRE(config.range.has_value());
  REQUIRE(config.range->begin == 32);
  REQUIRE(config.range->end == 224);
}

TEST_CASE("Encoded effect dispatch propagates invalid probabilities",
          "[encoded-pipeline][dispatch][validation]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  SECTION("Bit flipping") {
    REQUIRE_THROWS_AS(apply_effect(image, FlipEncodedBitsEffect{-0.1, 58}),
                      std::invalid_argument);
  }

  SECTION("Byte replacement") {
    REQUIRE_THROWS_AS(apply_effect(image, ReplaceBytesEffect{1.1, 58}),
                      std::invalid_argument);
  }

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded effect dispatch propagates invalid block sizes",
          "[encoded-pipeline][dispatch][validation]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  SECTION("Block swapping") {
    REQUIRE_THROWS_AS(apply_effect(image, SwapBlocksEffect{0, 1, 58}),
                      std::invalid_argument);
  }

  SECTION("Block duplication") {
    REQUIRE_THROWS_AS(apply_effect(image, DuplicateBlocksEffect{0, 1, 58}),
                      std::invalid_argument);
  }

  SECTION("Block deletion") {
    REQUIRE_THROWS_AS(apply_effect(image, DeleteBlocksEffect{0, 1, 58}),
                      std::invalid_argument);
  }

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded effect dispatch propagates invalid byte ranges",
          "[encoded-pipeline][dispatch][validation]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  const ByteRange range{0, 257};

  const std::vector<EncodedEffect> effects{
      FlipEncodedBitsEffect{0.1, 58, range},
      ReplaceBytesEffect{0.1, 58, range},
      SwapBlocksEffect{8, 1, 58, range},
      DuplicateBlocksEffect{8, 1, 58, range},
      DeleteBlocksEffect{8, 1, 58, range},
  };

  for (const auto &effect : effects) {
    REQUIRE_THROWS_AS(apply_effect(image, effect), std::out_of_range);

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Encoded effect dispatch propagates reversed byte ranges",
          "[encoded-pipeline][dispatch][validation]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  const ByteRange range{100, 50};

  const std::vector<EncodedEffect> effects{
      FlipEncodedBitsEffect{0.1, 58, range},
      ReplaceBytesEffect{0.1, 58, range},
      SwapBlocksEffect{8, 1, 58, range},
      DuplicateBlocksEffect{8, 1, 58, range},
      DeleteBlocksEffect{8, 1, 58, range},
  };

  for (const auto &effect : effects) {
    REQUIRE_THROWS_AS(apply_effect(image, effect), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Encoded effect dispatch propagates buffer growth errors",
          "[encoded-pipeline][dispatch][validation]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  REQUIRE_THROWS_AS(
      apply_effect(image,
                   DuplicateBlocksEffect{
                       8, std::numeric_limits<std::size_t>::max(), 58}),
      std::length_error);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded pipeline propagates effect exceptions",
          "[encoded-pipeline][validation]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  const EncodedPipeline pipeline{
      DeleteBlocksEffect{512, 1, 58},
  };

  REQUIRE_THROWS_AS(apply_pipeline(image, pipeline), std::invalid_argument);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded pipeline preserves completed effects on failure",
          "[encoded-pipeline][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  const std::vector<std::uint8_t> expected{
      0xFF,
      0xEE,
      0xDD,
      0xCC,
  };

  const EncodedPipeline pipeline{
      FlipEncodedBitsEffect{1.0, 58},
      DeleteBlocksEffect{100, 1, 58},
  };

  REQUIRE_THROWS_AS(apply_pipeline(image, pipeline), std::invalid_argument);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded pipeline stops execution after a failed effect",
          "[encoded-pipeline][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  const std::vector<std::uint8_t> expected{
      0xFF,
      0xEE,
      0xDD,
      0xCC,
  };

  const EncodedPipeline pipeline{
      FlipEncodedBitsEffect{1.0, 58},
      DeleteBlocksEffect{100, 1, 58},
      DuplicateBlocksEffect{4, 1, 58},
      FlipEncodedBitsEffect{1.0, 58},
  };

  REQUIRE_THROWS_AS(apply_pipeline(image, pipeline), std::invalid_argument);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded pipeline leaves image unchanged if first effect fails",
          "[encoded-pipeline][validation]") {
  const auto bytes = make_bytes(256);

  auto image = EncodedImage::create(bytes);

  const EncodedPipeline pipeline{
      FlipEncodedBitsEffect{-0.1, 58},
      DuplicateBlocksEffect{8, 5, 58},
      DeleteBlocksEffect{8, 5, 58},
  };

  REQUIRE_THROWS_AS(apply_pipeline(image, pipeline), std::invalid_argument);

  REQUIRE(image.data() == bytes);
}
