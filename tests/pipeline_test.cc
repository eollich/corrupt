#include "image.h"
#include "pipeline.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <stdexcept>
#include <vector>

using namespace corrupt;

TEST_CASE("Pipeline supports empty effect sequences", "[pipeline]") {
  const std::vector<std::uint8_t> pixels{
      100,
      150,
      200,
      128,
  };

  auto image = Image::create(1, 1, pixels);

  apply_pipeline(image, {});

  REQUIRE(image.data() == pixels);
}

TEST_CASE("Pipeline applies a single effect", "[pipeline]") {
  auto image = Image::create(1, 1, {100, 150, 200, 128});

  const Pipeline pipeline{
      InvertEffect{},
  };

  apply_pipeline(image, pipeline);

  const std::vector<std::uint8_t> expected{
      155,
      105,
      55,
      128,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Pipeline supports repeated effects", "[pipeline]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 128, 255, 0, 50, 255,
  };

  auto image = Image::create(2, 1, pixels);

  const Pipeline pipeline{
      InvertEffect{},
      InvertEffect{},
  };

  apply_pipeline(image, pipeline);

  REQUIRE(image.data() == pixels);
}

TEST_CASE("Pipeline preserves effect execution order", "[pipeline]") {
  const std::vector<std::uint8_t> pixels{
      50, 50, 50, 255, 200, 200, 200, 128,
  };

  auto first = Image::create(2, 1, pixels);
  auto second = first;

  const PixelSortEffect sort{
      .min_luma = 0.0,
      .max_luma = 255.0,
      .ascending = true,
      .direction = ScanlineDirection::Horizontal,
  };

  const Pipeline first_pipeline{
      InvertEffect{},
      sort,
  };

  const Pipeline second_pipeline{
      sort,
      InvertEffect{},
  };

  apply_pipeline(first, first_pipeline);
  apply_pipeline(second, second_pipeline);

  const std::vector<std::uint8_t> first_expected{
      55, 55, 55, 128, 205, 205, 205, 255,
  };

  const std::vector<std::uint8_t> second_expected{
      205, 205, 205, 255, 55, 55, 55, 128,
  };

  REQUIRE(first.data() == first_expected);
  REQUIRE(second.data() == second_expected);
}

TEST_CASE("Pipeline dispatches all supported effects", "[pipeline]") {
  const std::vector<std::uint8_t> pixels{
      10, 20, 30, 255, 40, 50, 60, 128, 70, 80, 90, 64, 100, 110, 120, 255,
  };

  auto actual = Image::create(2, 2, pixels);
  auto expected = actual;

  const Pipeline pipeline{
      InvertEffect{},
      FlipBitsEffect{0.25, 58},
      ShiftRBEffect{1},
      ScanlineEffect{
          0.75,
          1,
          1,
          58,
          ScanlineDirection::Both,
      },
      PixelSortEffect{
          0.0,
          255.0,
          true,
          ScanlineDirection::Horizontal,
      },
  };

  invert(expected);
  flip_bits(expected, 0.25, 58);
  shift_rb_channels(expected, 1);
  shift_scanlines(expected, 0.75, 1, 1, 58, ScanlineDirection::Both);
  sort_pixels(expected, 0.0, 255.0, true, ScanlineDirection::Horizontal);

  apply_pipeline(actual, pipeline);

  REQUIRE(actual.data() == expected.data());
}

TEST_CASE("Pipeline propagates effect validation errors", "[pipeline]") {
  auto image = Image::create(1, 1, {0, 0, 0, 255});

  const Pipeline pipeline{
      FlipBitsEffect{-0.1, 58},
  };

  REQUIRE_THROWS_AS(apply_pipeline(image, pipeline), std::invalid_argument);
}
