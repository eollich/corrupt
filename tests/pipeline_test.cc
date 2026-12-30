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
      DitherEffect{
          .algorithm = DitherAlgorithm::Ordered,
          .levels = 4,
          .monochrome = false,
          .matrix_size = 8,
      },
  };

  invert(expected);
  flip_bits(expected, 0.25, 58);
  shift_rb_channels(expected, 1);
  shift_scanlines(expected, 0.75, 1, 1, 58, ScanlineDirection::Both);
  sort_pixels(expected, 0.0, 255.0, true, ScanlineDirection::Horizontal);
  dither(expected, DitherAlgorithm::Ordered, 4, false, 8);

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

TEST_CASE("Pipeline supports default dithering configuration",
          "[pipeline][dither]") {
  const DitherEffect config{};

  REQUIRE(config.algorithm == DitherAlgorithm::Ordered);
  REQUIRE(config.levels == 2);
  REQUIRE(config.monochrome);
  REQUIRE(config.matrix_size == 4);
}

TEST_CASE("Pipeline dispatches all dithering algorithms",
          "[pipeline][dither]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 58,  120, 130, 140, 123,
      50,  100, 150, 255, 200, 150, 100, 0,
  };

  for (const auto algorithm : {
           DitherAlgorithm::Ordered,
           DitherAlgorithm::FloydSteinberg,
           DitherAlgorithm::Atkinson,
       }) {
    for (bool monochrome : {true, false}) {
      auto actual = Image::create(2, 2, pixels);
      auto expected = actual;

      const Pipeline pipeline{
          DitherEffect{
              .algorithm = algorithm,
              .levels = 4,
              .monochrome = monochrome,
              .matrix_size = 8,
          },
      };

      dither(expected, algorithm, 4, monochrome, 8);
      apply_pipeline(actual, pipeline);

      REQUIRE(actual.data() == expected.data());
    }
  }
}

TEST_CASE("Pipeline forwards dithering matrix size", "[pipeline][dither]") {
  const std::vector<std::uint8_t> pixels{
      48, 48, 48, 255, 48, 48, 48, 255, 48, 48, 48, 255, 48, 48, 48, 255,
  };

  auto first = Image::create(2, 2, pixels);
  auto second = first;

  apply_pipeline(first, {
                            DitherEffect{
                                .matrix_size = 2,
                            },
                        });

  apply_pipeline(second, {
                             DitherEffect{
                                 .matrix_size = 4,
                             },
                         });

  const std::vector<std::uint8_t> first_expected{
      0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 255, 0, 0, 0, 255,
  };

  const std::vector<std::uint8_t> second_expected{
      0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255,
  };

  REQUIRE(first.data() == first_expected);
  REQUIRE(second.data() == second_expected);
  REQUIRE(first.data() != second.data());

  auto invalid = Image::create(2, 2, pixels);

  REQUIRE_THROWS_AS(apply_pipeline(invalid,
                                   {
                                       DitherEffect{
                                           .matrix_size = 3,
                                       },
                                   }),
                    std::invalid_argument);

  REQUIRE(invalid.data() == pixels);
}

TEST_CASE("Pipeline composes dithering with other effects",
          "[pipeline][dither]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 58,  120, 130, 140, 123,
      50,  100, 150, 255, 200, 150, 100, 0,
  };

  auto actual = Image::create(2, 2, pixels);
  auto expected = actual;

  const Pipeline pipeline{
      InvertEffect{},
      DitherEffect{
          .algorithm = DitherAlgorithm::Atkinson,
          .levels = 2,
          .monochrome = true,
      },
      ShiftRBEffect{1},
  };

  invert(expected);
  dither(expected, DitherAlgorithm::Atkinson, 2, true);
  shift_rb_channels(expected, 1);

  apply_pipeline(actual, pipeline);

  REQUIRE(actual.data() == expected.data());
}

TEST_CASE("Pipeline supports repeated dithering effects",
          "[pipeline][dither]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 58,  120, 130, 140, 123,
      50,  100, 150, 255, 200, 150, 100, 0,
  };

  auto actual = Image::create(2, 2, pixels);
  auto expected = actual;

  const Pipeline pipeline{
      DitherEffect{
          .algorithm = DitherAlgorithm::Ordered,
          .levels = 4,
          .monochrome = false,
          .matrix_size = 8,
      },
      DitherEffect{
          .algorithm = DitherAlgorithm::FloydSteinberg,
          .levels = 2,
          .monochrome = true,
      },
  };

  dither(expected, DitherAlgorithm::Ordered, 4, false, 8);
  dither(expected, DitherAlgorithm::FloydSteinberg, 2, true);

  apply_pipeline(actual, pipeline);

  REQUIRE(actual.data() == expected.data());
}

TEST_CASE("Pipeline propagates invalid dithering levels",
          "[pipeline][dither][validation]") {
  const std::vector<std::uint8_t> pixels{
      100,
      150,
      200,
      58,
  };

  for (const auto algorithm : {
           DitherAlgorithm::Ordered,
           DitherAlgorithm::FloydSteinberg,
           DitherAlgorithm::Atkinson,
       }) {
    for (int levels : {-1, 0, 1, 257}) {
      auto image = Image::create(1, 1, pixels);

      const Pipeline pipeline{
          DitherEffect{
              .algorithm = algorithm,
              .levels = levels,
          },
      };

      REQUIRE_THROWS_AS(apply_pipeline(image, pipeline), std::invalid_argument);

      REQUIRE(image.data() == pixels);
    }
  }
}

TEST_CASE("Pipeline propagates invalid dithering algorithms",
          "[pipeline][dither][validation]") {
  auto image = Image::create(1, 1, {100, 150, 200, 58});
  const auto original = image.data();

  const Pipeline pipeline{
      DitherEffect{
          .algorithm = static_cast<DitherAlgorithm>(-1),
      },
  };

  REQUIRE_THROWS_AS(apply_pipeline(image, pipeline), std::invalid_argument);

  REQUIRE(image.data() == original);
}
