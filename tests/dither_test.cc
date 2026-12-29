#include "effects.h"
#include "image.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

using namespace corrupt;

namespace {

Image solid_image(int width, int height, std::uint8_t red, std::uint8_t green,
                  std::uint8_t blue, std::uint8_t alpha = 255) {
  std::vector<std::uint8_t> data;

  for (std::size_t i = 0; i < static_cast<std::size_t>(width) * height; ++i) {
    data.push_back(red);
    data.push_back(green);
    data.push_back(blue);
    data.push_back(alpha);
  }

  return Image::create(width, height, data);
}

} // namespace

TEST_CASE("Ordered dithering rejects invalid levels",
          "[effects][dither][ordered]") {
  auto image = solid_image(4, 4, 128, 128, 128);

  for (int levels : {-1, 0, 1, 257}) {
    REQUIRE_THROWS_AS(dither(image, DitherAlgorithm::Ordered, levels, true),
                      std::invalid_argument);
  }
}

TEST_CASE("Ordered dithering rejects invalid matrix sizes",
          "[effects][dither][ordered]") {
  auto image = solid_image(4, 4, 128, 128, 128);

  for (int size : {-1, 0, 1, 3, 5, 16}) {
    REQUIRE_THROWS_AS(dither(image, DitherAlgorithm::Ordered, 2, true, size),
                      std::invalid_argument);
  }
}

TEST_CASE("Ordered dithering supports all Bayer matrix sizes",
          "[effects][dither][ordered]") {
  for (int size : {2, 4, 8}) {
    auto image = solid_image(9, 7, 128, 128, 128);

    REQUIRE_NOTHROW(dither(image, DitherAlgorithm::Ordered, 2, true, size));
  }
}

TEST_CASE("Ordered dithering preserves black", "[effects][dither][ordered]") {
  auto image = solid_image(8, 8, 0, 0, 0);
  const auto original = image.data();

  dither(image, DitherAlgorithm::Ordered, 2, true, 4);

  REQUIRE(image.data() == original);
}

TEST_CASE("Ordered dithering preserves white", "[effects][dither][ordered]") {
  auto image = solid_image(8, 8, 255, 255, 255);
  const auto original = image.data();

  dither(image, DitherAlgorithm::Ordered, 2, true, 4);

  REQUIRE(image.data() == original);
}

TEST_CASE("Ordered dithering preserves alpha", "[effects][dither][ordered]") {
  for (bool monochrome : {true, false}) {
    auto image = solid_image(8, 8, 100, 150, 200, 58);

    dither(image, DitherAlgorithm::Ordered, 2, monochrome, 4);

    const auto &data = image.data();

    for (std::size_t i = 0; i < data.size(); i += Image::channels) {
      REQUIRE(data[i + 3] == 58);
    }
  }
}

TEST_CASE("Ordered dithering preserves image dimensions",
          "[effects][dither][ordered]") {
  auto image = solid_image(13, 7, 100, 150, 200);
  const auto original_size = image.data().size();

  dither(image, DitherAlgorithm::Ordered, 4, false, 8);

  REQUIRE(image.width() == 13);
  REQUIRE(image.height() == 7);
  REQUIRE(image.data().size() == original_size);
}

TEST_CASE("Ordered monochrome dithering produces grayscale",
          "[effects][dither][ordered]") {
  auto image = solid_image(8, 8, 100, 150, 200);

  dither(image, DitherAlgorithm::Ordered, 4, true, 4);

  const auto &data = image.data();

  for (std::size_t i = 0; i < data.size(); i += Image::channels) {
    REQUIRE(data[i] == data[i + 1]);
    REQUIRE(data[i] == data[i + 2]);
  }
}

TEST_CASE("Ordered dithering produces valid quantized values",
          "[effects][dither][ordered]") {
  auto image = solid_image(8, 8, 100, 150, 200);

  dither(image, DitherAlgorithm::Ordered, 4, false, 4);

  const auto &data = image.data();

  for (std::size_t i = 0; i < data.size(); i += Image::channels) {
    for (int channel = 0; channel < Image::color_channels; ++channel) {
      const auto value = data[i + channel];

      REQUIRE((value == 0 || value == 85 || value == 170 || value == 255));
    }
  }
}

TEST_CASE("Ordered dithering produces expected 2x2 Bayer pattern",
          "[effects][dither][ordered]") {
  auto image = solid_image(2, 2, 128, 128, 128);

  dither(image, DitherAlgorithm::Ordered, 2, true, 2);

  const std::vector<std::uint8_t> expected{
      0, 0, 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 255};

  REQUIRE(image.data() == expected);
}

TEST_CASE("Ordered dithering produces expected 4x4 Bayer pattern",
          "[effects][dither][ordered]") {
  auto image = solid_image(4, 4, 128, 128, 128);

  dither(image, DitherAlgorithm::Ordered, 2, true, 4);

  const std::vector<std::uint8_t> expected{
      0,   0,   0,   255, 255, 255, 255, 255,
      0,   0,   0,   255, 255, 255, 255, 255,

      255, 255, 255, 255, 0,   0,   0,   255,
      255, 255, 255, 255, 0,   0,   0,   255,

      0,   0,   0,   255, 255, 255, 255, 255,
      0,   0,   0,   255, 255, 255, 255, 255,

      255, 255, 255, 255, 0,   0,   0,   255,
      255, 255, 255, 255, 0,   0,   0,   255};

  REQUIRE(image.data() == expected);
}

TEST_CASE("Ordered dithering produces expected quarter-tone density",
          "[effects][dither][ordered]") {
  auto image = solid_image(8, 8, 64, 64, 64);

  dither(image, DitherAlgorithm::Ordered, 2, true, 8);

  const auto &data = image.data();

  int white_pixels = 0;

  for (std::size_t i = 0; i < data.size(); i += Image::channels) {
    if (data[i] == 255) {
      ++white_pixels;
    }
  }

  REQUIRE(white_pixels == 16);
}

TEST_CASE("Ordered dithering repeats the Bayer matrix",
          "[effects][dither][ordered]") {
  auto image = solid_image(8, 8, 100, 100, 100);

  dither(image, DitherAlgorithm::Ordered, 2, true, 4);

  const auto &data = image.data();

  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      const auto index =
          (static_cast<std::size_t>(y) * 8 + x) * Image::channels;

      const auto reference =
          (static_cast<std::size_t>(y % 4) * 8 + x % 4) * Image::channels;

      REQUIRE(data[index] == data[reference]);
    }
  }
}

TEST_CASE("Ordered RGB dithering preserves primary colors",
          "[effects][dither][ordered]") {
  auto image = solid_image(8, 8, 255, 0, 0);
  const auto original = image.data();

  dither(image, DitherAlgorithm::Ordered, 2, false, 4);

  REQUIRE(image.data() == original);
}

TEST_CASE("Ordered dithering is deterministic", "[effects][dither][ordered]") {
  auto first = solid_image(13, 9, 100, 150, 200);
  auto second = solid_image(13, 9, 100, 150, 200);

  dither(first, DitherAlgorithm::Ordered, 4, false, 8);
  dither(second, DitherAlgorithm::Ordered, 4, false, 8);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Ordered dithering supports single-pixel images",
          "[effects][dither][ordered]") {
  auto image = solid_image(1, 1, 128, 128, 128, 58);

  dither(image, DitherAlgorithm::Ordered, 2, true, 8);

  const std::vector<std::uint8_t> expected{0, 0, 0, 58};

  REQUIRE(image.data() == expected);
}

TEST_CASE("Ordered RGB dithering preserves 256-level images",
          "[effects][dither][ordered]") {
  auto image = solid_image(8, 8, 100, 150, 200);
  const auto original = image.data();

  dither(image, DitherAlgorithm::Ordered, 256, false, 8);

  REQUIRE(image.data() == original);
}

TEST_CASE("Ordered dithering uses the default 4x4 matrix",
          "[effects][dither][ordered]") {
  auto first = solid_image(8, 8, 100, 150, 200);
  auto second = solid_image(8, 8, 100, 150, 200);

  dither(first, DitherAlgorithm::Ordered, 2, false);
  dither(second, DitherAlgorithm::Ordered, 2, false, 4);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Dithering rejects unknown algorithms", "[effects][dither]") {
  auto image = solid_image(4, 4, 128, 128, 128);

  REQUIRE_THROWS_AS(dither(image, static_cast<DitherAlgorithm>(-1), 2, true),
                    std::invalid_argument);
}

TEST_CASE("Floyd-Steinberg dithering rejects invalid levels",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(4, 4, 128, 128, 128);

  for (int levels : {-1, 0, 1, 257}) {
    REQUIRE_THROWS_AS(
        dither(image, DitherAlgorithm::FloydSteinberg, levels, true),
        std::invalid_argument);
  }
}

TEST_CASE("Floyd-Steinberg dithering preserves black and white",
          "[effects][dither][floyd-steinberg]") {
  for (std::uint8_t value : {0, 255}) {
    for (bool monochrome : {true, false}) {
      auto image = solid_image(8, 8, value, value, value);
      const auto original = image.data();

      dither(image, DitherAlgorithm::FloydSteinberg, 2, monochrome);

      REQUIRE(image.data() == original);
    }
  }
}

TEST_CASE("Floyd-Steinberg dithering preserves alpha",
          "[effects][dither][floyd-steinberg]") {
  for (bool monochrome : {true, false}) {
    auto image = solid_image(8, 8, 100, 150, 200, 58);

    dither(image, DitherAlgorithm::FloydSteinberg, 2, monochrome);

    const auto &data = image.data();

    for (std::size_t i = 0; i < data.size(); i += Image::channels) {
      REQUIRE(data[i + 3] == 58);
    }
  }
}

TEST_CASE("Floyd-Steinberg dithering preserves varying alpha",
          "[effects][dither][floyd-steinberg]") {
  const std::vector<std::uint8_t> source{
      100, 150, 200, 0,   100, 150, 200, 58,
      100, 150, 200, 123, 100, 150, 200, 255,
  };

  for (bool monochrome : {true, false}) {
    auto image = Image::create(2, 2, source);

    dither(image, DitherAlgorithm::FloydSteinberg, 2, monochrome);

    for (std::size_t i = 3; i < source.size(); i += Image::channels) {
      REQUIRE(image.data()[i] == source[i]);
    }
  }
}

TEST_CASE("Floyd-Steinberg dithering preserves dimensions",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(13, 7, 100, 150, 200);
  const auto original_size = image.data().size();

  dither(image, DitherAlgorithm::FloydSteinberg, 4, false);

  REQUIRE(image.width() == 13);
  REQUIRE(image.height() == 7);
  REQUIRE(image.data().size() == original_size);
}

TEST_CASE("Floyd-Steinberg monochrome dithering produces grayscale",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(8, 8, 100, 150, 200);

  dither(image, DitherAlgorithm::FloydSteinberg, 4, true);

  const auto &data = image.data();

  for (std::size_t i = 0; i < data.size(); i += Image::channels) {
    REQUIRE(data[i] == data[i + 1]);
    REQUIRE(data[i] == data[i + 2]);
  }
}

TEST_CASE("Floyd-Steinberg dithering produces valid quantized values",
          "[effects][dither][floyd-steinberg]") {
  for (bool monochrome : {true, false}) {
    auto image = solid_image(8, 8, 100, 150, 200);

    dither(image, DitherAlgorithm::FloydSteinberg, 4, monochrome);

    const auto &data = image.data();

    for (std::size_t i = 0; i < data.size(); i += Image::channels) {
      for (int channel = 0; channel < Image::color_channels; ++channel) {
        const auto value = data[i + channel];

        REQUIRE((value == 0 || value == 85 || value == 170 || value == 255));
      }
    }
  }
}

TEST_CASE("Floyd-Steinberg dithering diffuses error horizontally",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(2, 1, 100, 100, 100);

  dither(image, DitherAlgorithm::FloydSteinberg, 2, true);

  const std::vector<std::uint8_t> expected{
      0, 0, 0, 255, 255, 255, 255, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Floyd-Steinberg dithering diffuses error vertically",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(1, 2, 100, 100, 100);

  dither(image, DitherAlgorithm::FloydSteinberg, 2, true);

  const std::vector<std::uint8_t> expected{
      0, 0, 0, 255, 255, 255, 255, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Floyd-Steinberg dithering produces expected 2x2 pattern",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(2, 2, 128, 128, 128);

  dither(image, DitherAlgorithm::FloydSteinberg, 2, true);

  const std::vector<std::uint8_t> expected{
      255, 255, 255, 255, 0,   0,   0,   255,

      0,   0,   0,   255, 255, 255, 255, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Floyd-Steinberg dithering reuses error buffer rows",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(1, 5, 128, 128, 128);

  dither(image, DitherAlgorithm::FloydSteinberg, 2, true);

  const std::vector<std::uint8_t> expected{
      255, 255, 255, 255, 0, 0,   0,   255, 255, 255,
      255, 255, 0,   0,   0, 255, 255, 255, 255, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Floyd-Steinberg RGB dithering diffuses channels independently",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(2, 1, 100, 180, 0, 58);

  dither(image, DitherAlgorithm::FloydSteinberg, 2, false);

  const std::vector<std::uint8_t> expected{
      0, 255, 0, 58, 255, 255, 0, 58,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Floyd-Steinberg RGB dithering preserves primary colors",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(8, 8, 255, 0, 0);
  const auto original = image.data();

  dither(image, DitherAlgorithm::FloydSteinberg, 2, false);

  REQUIRE(image.data() == original);
}

TEST_CASE("Floyd-Steinberg dithering is deterministic",
          "[effects][dither][floyd-steinberg]") {
  auto first = solid_image(13, 9, 100, 150, 200);
  auto second = solid_image(13, 9, 100, 150, 200);

  dither(first, DitherAlgorithm::FloydSteinberg, 4, false);
  dither(second, DitherAlgorithm::FloydSteinberg, 4, false);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Floyd-Steinberg dithering supports single-pixel images",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(1, 1, 128, 128, 128, 58);

  dither(image, DitherAlgorithm::FloydSteinberg, 2, true);

  const std::vector<std::uint8_t> expected{
      255,
      255,
      255,
      58,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Floyd-Steinberg RGB dithering preserves 256-level images",
          "[effects][dither][floyd-steinberg]") {
  auto image = solid_image(8, 8, 100, 150, 200);
  const auto original = image.data();

  dither(image, DitherAlgorithm::FloydSteinberg, 256, false);

  REQUIRE(image.data() == original);
}

TEST_CASE("Floyd-Steinberg dithering ignores matrix size",
          "[effects][dither][floyd-steinberg]") {
  auto first = solid_image(8, 8, 100, 150, 200);
  auto second = solid_image(8, 8, 100, 150, 200);

  dither(first, DitherAlgorithm::FloydSteinberg, 2, true, 4);

  dither(second, DitherAlgorithm::FloydSteinberg, 2, true, 0);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Atkinson dithering rejects invalid levels",
          "[effects][dither][atkinson]") {
  auto image = solid_image(4, 4, 128, 128, 128);
  const auto original = image.data();

  for (int levels : {-1, 0, 1, 257}) {
    REQUIRE_THROWS_AS(dither(image, DitherAlgorithm::Atkinson, levels, true),
                      std::invalid_argument);

    REQUIRE(image.data() == original);
  }
}

TEST_CASE("Atkinson dithering preserves black and white",
          "[effects][dither][atkinson]") {
  for (std::uint8_t value : {0, 255}) {
    for (bool monochrome : {true, false}) {
      auto image = solid_image(8, 8, value, value, value);
      const auto original = image.data();

      dither(image, DitherAlgorithm::Atkinson, 2, monochrome);

      REQUIRE(image.data() == original);
    }
  }
}

TEST_CASE("Atkinson dithering preserves alpha", "[effects][dither][atkinson]") {
  for (bool monochrome : {true, false}) {
    auto image = solid_image(8, 8, 100, 150, 200, 58);

    dither(image, DitherAlgorithm::Atkinson, 2, monochrome);

    const auto &data = image.data();

    for (std::size_t i = 0; i < data.size(); i += Image::channels) {
      REQUIRE(data[i + 3] == 58);
    }
  }
}

TEST_CASE("Atkinson dithering preserves varying alpha",
          "[effects][dither][atkinson]") {
  const std::vector<std::uint8_t> source{
      100, 150, 200, 0,   100, 150, 200, 58,
      100, 150, 200, 123, 100, 150, 200, 255,
  };

  for (bool monochrome : {true, false}) {
    auto image = Image::create(2, 2, source);

    dither(image, DitherAlgorithm::Atkinson, 2, monochrome);

    for (std::size_t i = 3; i < source.size(); i += Image::channels) {
      REQUIRE(image.data()[i] == source[i]);
    }
  }
}

TEST_CASE("Atkinson dithering preserves dimensions",
          "[effects][dither][atkinson]") {
  auto image = solid_image(13, 7, 100, 150, 200);
  const auto original_size = image.data().size();

  dither(image, DitherAlgorithm::Atkinson, 4, false);

  REQUIRE(image.width() == 13);
  REQUIRE(image.height() == 7);
  REQUIRE(image.data().size() == original_size);
}

TEST_CASE("Atkinson monochrome dithering produces grayscale",
          "[effects][dither][atkinson]") {
  auto image = solid_image(8, 8, 100, 150, 200);

  dither(image, DitherAlgorithm::Atkinson, 4, true);

  const auto &data = image.data();

  for (std::size_t i = 0; i < data.size(); i += Image::channels) {
    REQUIRE(data[i] == data[i + 1]);
    REQUIRE(data[i] == data[i + 2]);
  }
}

TEST_CASE("Atkinson dithering produces valid quantized values",
          "[effects][dither][atkinson]") {
  for (bool monochrome : {true, false}) {
    auto image = solid_image(8, 8, 100, 150, 200);

    dither(image, DitherAlgorithm::Atkinson, 4, monochrome);

    const auto &data = image.data();

    for (std::size_t i = 0; i < data.size(); i += Image::channels) {
      for (int channel = 0; channel < Image::color_channels; ++channel) {
        const auto value = data[i + channel];

        REQUIRE((value == 0 || value == 85 || value == 170 || value == 255));
      }
    }
  }
}

TEST_CASE("Atkinson dithering diffuses error horizontally",
          "[effects][dither][atkinson]") {
  auto image = solid_image(2, 1, 120, 120, 120);

  dither(image, DitherAlgorithm::Atkinson, 2, true);

  const std::vector<std::uint8_t> expected{
      0, 0, 0, 255, 255, 255, 255, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Atkinson dithering diffuses error vertically",
          "[effects][dither][atkinson]") {
  auto image = solid_image(1, 2, 120, 120, 120);

  dither(image, DitherAlgorithm::Atkinson, 2, true);

  const std::vector<std::uint8_t> expected{
      0, 0, 0, 255, 255, 255, 255, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Atkinson dithering diffuses error two pixels horizontally",
          "[effects][dither][atkinson]") {
  const std::vector<std::uint8_t> source{
      120, 120, 120, 255, 0, 0, 0, 255, 112, 112, 112, 255,
  };

  auto image = Image::create(3, 1, source);

  dither(image, DitherAlgorithm::Atkinson, 2, true);

  const std::vector<std::uint8_t> expected{
      0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Atkinson dithering diffuses error two rows vertically",
          "[effects][dither][atkinson]") {
  const std::vector<std::uint8_t> source{
      120, 120, 120, 255, 0, 0, 0, 255, 112, 112, 112, 255,
  };

  auto image = Image::create(1, 3, source);

  dither(image, DitherAlgorithm::Atkinson, 2, true);

  const std::vector<std::uint8_t> expected{
      0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Atkinson dithering produces expected 2x2 pattern",
          "[effects][dither][atkinson]") {
  auto image = solid_image(2, 2, 128, 128, 128);

  dither(image, DitherAlgorithm::Atkinson, 2, true);

  const std::vector<std::uint8_t> expected{
      255, 255, 255, 255, 0,   0,   0,   255,

      0,   0,   0,   255, 255, 255, 255, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Atkinson dithering reuses error buffer rows",
          "[effects][dither][atkinson]") {
  auto image = solid_image(1, 7, 120, 120, 120);

  dither(image, DitherAlgorithm::Atkinson, 2, true);

  const std::vector<std::uint8_t> expected{
      0, 0,   0,   255, 255, 255, 255, 255, 0, 0,   0, 255, 0, 0,
      0, 255, 255, 255, 255, 255, 0,   0,   0, 255, 0, 0,   0, 255,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Atkinson RGB dithering diffuses channels independently",
          "[effects][dither][atkinson]") {
  auto image = solid_image(2, 1, 120, 135, 0, 58);

  dither(image, DitherAlgorithm::Atkinson, 2, false);

  const std::vector<std::uint8_t> expected{
      0, 255, 0, 58, 255, 0, 0, 58,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Atkinson RGB dithering preserves primary colors",
          "[effects][dither][atkinson]") {
  auto image = solid_image(8, 8, 255, 0, 0);
  const auto original = image.data();

  dither(image, DitherAlgorithm::Atkinson, 2, false);

  REQUIRE(image.data() == original);
}

TEST_CASE("Atkinson dithering is deterministic",
          "[effects][dither][atkinson]") {
  auto first = solid_image(13, 9, 100, 150, 200);
  auto second = solid_image(13, 9, 100, 150, 200);

  dither(first, DitherAlgorithm::Atkinson, 4, false);
  dither(second, DitherAlgorithm::Atkinson, 4, false);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Atkinson dithering supports single-pixel images",
          "[effects][dither][atkinson]") {
  auto image = solid_image(1, 1, 128, 128, 128, 58);

  dither(image, DitherAlgorithm::Atkinson, 2, true);

  const std::vector<std::uint8_t> expected{
      255,
      255,
      255,
      58,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Atkinson RGB dithering preserves 256-level images",
          "[effects][dither][atkinson]") {
  auto image = solid_image(8, 8, 100, 150, 200);
  const auto original = image.data();

  dither(image, DitherAlgorithm::Atkinson, 256, false);

  REQUIRE(image.data() == original);
}

TEST_CASE("Atkinson dithering ignores matrix size",
          "[effects][dither][atkinson]") {
  auto first = solid_image(8, 8, 100, 150, 200);
  auto second = solid_image(8, 8, 100, 150, 200);

  dither(first, DitherAlgorithm::Atkinson, 2, true, 4);

  dither(second, DitherAlgorithm::Atkinson, 2, true, 0);

  REQUIRE(first.data() == second.data());
}
