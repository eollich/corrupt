#include "image.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

using corrupt::Image;

TEST_CASE("Image can be constructed with RGBA data", "[image]") {
  const std::vector<std::uint8_t> pixels{
      255, 0,   0, 255,
      0,   255, 0, 255,
  };

  const auto image = Image::create(2, 1, pixels);

  REQUIRE(image.width() == 2);
  REQUIRE(image.height() == 1);
  REQUIRE(image.data().size() == 8);
  REQUIRE(image.data() == pixels);
};
