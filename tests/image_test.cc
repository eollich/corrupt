#include "image.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <stdexcept>
#include <vector>

using corrupt::Image;

TEST_CASE("Image can be constructed with RGBA data", "[image]") {
  const std::vector<std::uint8_t> pixels{
      255, 0, 0, 255,
      0, 255, 0, 255,
  };

  const auto image = Image::create(2, 1, pixels);

  REQUIRE(image.width() == 2);
  REQUIRE(image.height() == 1);
  REQUIRE(image.data().size() == 8);
  REQUIRE(image.data() == pixels);
}

TEST_CASE("Image rejects invalid dimensions", "[image]") {
  REQUIRE_THROWS_AS(Image::create(0, 1, {}), std::invalid_argument);

  REQUIRE_THROWS_AS(Image::create(1, 0, {}), std::invalid_argument);

  REQUIRE_THROWS_AS(Image::create(-1, 1, {}), std::invalid_argument);

  REQUIRE_THROWS_AS(Image::create(1, -1, {}), std::invalid_argument);
}

TEST_CASE("Image rejects incorrect buffer sizes", "[image]") {
  REQUIRE_THROWS_AS(Image::create(1, 1, {}), std::invalid_argument);

  REQUIRE_THROWS_AS(Image::create(1, 1, {255, 0, 0}), std::invalid_argument);

  REQUIRE_THROWS_AS(Image::create(1, 1, {255, 0, 0, 255, 0}),
                    std::invalid_argument);
}

TEST_CASE("Image exposes mutable pixel data", "[image]") {
  auto image = Image::create(1, 1, {255, 0, 0, 255});

  image.data()[0] = 100;

  REQUIRE(image.data()[0] == 100);
  REQUIRE(image.data()[1] == 0);
  REQUIRE(image.data()[2] == 0);
  REQUIRE(image.data()[3] == 255);
}
