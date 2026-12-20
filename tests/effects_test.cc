#include "effects.h"
#include "image.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

using namespace corrupt;

TEST_CASE("Inversion modifies RGB and preserves alpha", "[effects][invert]") {
  auto image = Image::create(1, 1, {100, 150, 200, 128});

  invert(image);

  const std::vector<std::uint8_t> expected{
      155,
      105,
      55,
      128,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Double inversion restores original pixels", "[effects][invert]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 128, 255, 0, 50, 255,
  };

  auto image = Image::create(2, 1, pixels);

  invert(image);
  invert(image);

  REQUIRE(image.data() == pixels);
}

TEST_CASE("Bit corruption with zero probability preserves pixels",
          "[effects][flip-bits]") {
  const std::vector<std::uint8_t> pixels{
      100,
      150,
      200,
      128,
  };

  auto image = Image::create(1, 1, pixels);

  flip_bits(image, 0.0, 58);

  REQUIRE(image.data() == pixels);
}

TEST_CASE("Bit corruption with full probability flips all RGB bits",
          "[effects][flip-bits]") {
  auto image = Image::create(1, 1, {100, 150, 200, 128});

  flip_bits(image, 1.0, 58);

  const std::vector<std::uint8_t> expected{
      155,
      105,
      55,
      128,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Bit corruption is reproducible with identical seeds",
          "[effects][flip-bits]") {
  auto first = Image::create(8, 8, std::vector<std::uint8_t>(256, 128));
  auto second = first;

  flip_bits(first, 0.25, 58);
  flip_bits(second, 0.25, 58);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Bit corruption rejects invalid probabilities",
          "[effects][flip-bits]") {
  auto image = Image::create(1, 1, {0, 0, 0, 255});

  REQUIRE_THROWS_AS(flip_bits(image, -0.1, 58), std::invalid_argument);

  REQUIRE_THROWS_AS(flip_bits(image, 1.1, 58), std::invalid_argument);
}

TEST_CASE("Channel displacement shifts red and blue independently",
          "[effects][shift-rb]") {
  auto image = Image::create(3, 1,
                             {
                                 10,
                                 20,
                                 30,
                                 255,
                                 40,
                                 50,
                                 60,
                                 128,
                                 70,
                                 80,
                                 90,
                                 64,
                             });

  shift_rb_channels(image, 1);

  const std::vector<std::uint8_t> expected{
      40, 20, 30, 255, 70, 50, 30, 128, 70, 80, 60, 64,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Channel displacement with zero offset preserves pixels",
          "[effects][shift-rb]") {
  const std::vector<std::uint8_t> pixels{
      10, 20, 30, 255, 40, 50, 60, 128,
  };

  auto image = Image::create(2, 1, pixels);

  shift_rb_channels(image, 0);

  REQUIRE(image.data() == pixels);
}

TEST_CASE("Channel displacement clamps oversized offsets",
          "[effects][shift-rb]") {
  auto image = Image::create(2, 1,
                             {
                                 10,
                                 20,
                                 30,
                                 255,
                                 40,
                                 50,
                                 60,
                                 128,
                             });

  shift_rb_channels(image, 100);

  const std::vector<std::uint8_t> expected{
      40, 20, 30, 255, 40, 50, 30, 128,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Channel displacement rejects negative offsets",
          "[effects][shift-rb]") {
  auto image = Image::create(1, 1, {0, 0, 0, 255});

  REQUIRE_THROWS_AS(shift_rb_channels(image, -1), std::invalid_argument);
}

TEST_CASE("Scanline displacement with zero probability preserves pixels",
          "[effects][scanlines]") {
  const std::vector<std::uint8_t> pixels{
      10, 20, 30, 255, 40, 50, 60, 128, 70, 80, 90, 64, 100, 110, 120, 255,
  };

  auto image = Image::create(2, 2, pixels);

  shift_scanlines(image, 0.0, 10, 1, 58, ScanlineDirection::Both);

  REQUIRE(image.data() == pixels);
}

TEST_CASE("Scanline displacement with zero offset preserves pixels",
          "[effects][scanlines]") {
  const std::vector<std::uint8_t> pixels{
      10, 20, 30, 255, 40, 50, 60, 128, 70, 80, 90, 64, 100, 110, 120, 255,
  };

  auto image = Image::create(2, 2, pixels);

  shift_scanlines(image, 1.0, 0, 1, 58, ScanlineDirection::Both);

  REQUIRE(image.data() == pixels);
}

TEST_CASE("Scanline displacement is reproducible with identical seeds",
          "[effects][scanlines]") {
  std::vector<std::uint8_t> pixels(256);

  for (std::size_t i = 0; i < pixels.size(); ++i) {
    pixels[i] = static_cast<std::uint8_t>(i);
  }

  auto first = Image::create(8, 8, pixels);
  auto second = first;

  shift_scanlines(first, 0.75, 4, 2, 58, ScanlineDirection::Both);

  shift_scanlines(second, 0.75, 4, 2, 58, ScanlineDirection::Both);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Scanline displacement rejects invalid parameters",
          "[effects][scanlines]") {
  auto image = Image::create(1, 1, {0, 0, 0, 255});

  REQUIRE_THROWS_AS(
      shift_scanlines(image, -0.1, 10, 1, 58, ScanlineDirection::Horizontal),
      std::invalid_argument);

  REQUIRE_THROWS_AS(
      shift_scanlines(image, 1.1, 10, 1, 58, ScanlineDirection::Horizontal),
      std::invalid_argument);

  REQUIRE_THROWS_AS(
      shift_scanlines(image, 0.5, -1, 1, 58, ScanlineDirection::Horizontal),
      std::invalid_argument);

  REQUIRE_THROWS_AS(
      shift_scanlines(image, 0.5, 10, 0, 58, ScanlineDirection::Horizontal),
      std::invalid_argument);
}

TEST_CASE("Pixel sorting orders pixels by ascending luma",
          "[effects][pixel-sort]") {
  auto image = Image::create(3, 1,
                             {
                                 200,
                                 200,
                                 200,
                                 255,
                                 50,
                                 50,
                                 50,
                                 128,
                                 100,
                                 100,
                                 100,
                                 64,
                             });

  sort_pixels(image, 0.0, 255.0, true, ScanlineDirection::Horizontal);

  const std::vector<std::uint8_t> expected{
      50, 50, 50, 128, 100, 100, 100, 64, 200, 200, 200, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Pixel sorting orders pixels by descending luma",
          "[effects][pixel-sort]") {
  auto image = Image::create(3, 1,
                             {
                                 100,
                                 100,
                                 100,
                                 64,
                                 200,
                                 200,
                                 200,
                                 255,
                                 50,
                                 50,
                                 50,
                                 128,
                             });

  sort_pixels(image, 0.0, 255.0, false, ScanlineDirection::Horizontal);

  const std::vector<std::uint8_t> expected{
      200, 200, 200, 255, 100, 100, 100, 64, 50, 50, 50, 128,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Pixel sorting supports vertical direction",
          "[effects][pixel-sort]") {
  auto image = Image::create(1, 3,
                             {
                                 200,
                                 200,
                                 200,
                                 255,
                                 50,
                                 50,
                                 50,
                                 128,
                                 100,
                                 100,
                                 100,
                                 64,
                             });

  sort_pixels(image, 0.0, 255.0, true, ScanlineDirection::Vertical);

  const std::vector<std::uint8_t> expected{
      50, 50, 50, 128, 100, 100, 100, 64, 200, 200, 200, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Pixel sorting respects luma segment boundaries",
          "[effects][pixel-sort]") {
  auto image =
      Image::create(5, 1,
                    {
                        150, 150, 150, 255, 50,  50,  50, 255, 255, 255,
                        255, 255, 120, 120, 120, 255, 80, 80,  80,  255,
                    });

  sort_pixels(image, 20.0, 200.0, true, ScanlineDirection::Horizontal);

  const std::vector<std::uint8_t> expected{
      50,  50,  50, 255, 150, 150, 150, 255, 255, 255,
      255, 255, 80, 80,  80,  255, 120, 120, 120, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Pixel sorting rejects invalid luma ranges",
          "[effects][pixel-sort]") {
  auto image = Image::create(1, 1, {0, 0, 0, 255});

  REQUIRE_THROWS_AS(
      sort_pixels(image, -1.0, 255.0, true, ScanlineDirection::Horizontal),
      std::invalid_argument);

  REQUIRE_THROWS_AS(
      sort_pixels(image, 0.0, 256.0, true, ScanlineDirection::Horizontal),
      std::invalid_argument);

  REQUIRE_THROWS_AS(
      sort_pixels(image, 200.0, 100.0, true, ScanlineDirection::Horizontal),
      std::invalid_argument);
}
