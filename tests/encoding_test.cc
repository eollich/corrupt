#include "encoded_image.h"
#include "image.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

using namespace corrupt;

TEST_CASE("PNG encoding produces a valid PNG signature", "[encoding][png]") {
  const auto image = Image::create(1, 1, {100, 150, 200, 255});

  const auto encoded = image.encode(PngEncoding{});

  const std::vector<std::uint8_t> signature{
      0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
  };

  REQUIRE(encoded.data().size() >= signature.size());

  REQUIRE(
      std::equal(signature.begin(), signature.end(), encoded.data().begin()));
}

TEST_CASE("JPEG encoding produces valid JPEG boundary markers",
          "[encoding][jpeg]") {
  const auto image = Image::create(1, 1, {100, 150, 200, 255});

  const auto encoded = image.encode(JpegEncoding{});
  const auto &bytes = encoded.data();

  REQUIRE(bytes.size() >= 4);

  REQUIRE(bytes[0] == 0xFF);
  REQUIRE(bytes[1] == 0xD8);

  REQUIRE(bytes[bytes.size() - 2] == 0xFF);
  REQUIRE(bytes[bytes.size() - 1] == 0xD9);
}

TEST_CASE("PNG encoding preserves dimensions and pixel values",
          "[encoding][png]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 128, 255, 0,   50,  255, 10, 20, 30, 64,
      0,   0,   0,   0,   255, 255, 255, 255, 20, 40, 60, 100,
  };

  const auto image = Image::create(3, 2, pixels);

  const auto encoded = image.encode(PngEncoding{});
  const auto decoded = encoded.decode();

  REQUIRE(decoded.width() == 3);
  REQUIRE(decoded.height() == 2);
  REQUIRE(decoded.data() == pixels);
}

TEST_CASE("PNG encoding preserves alpha channel values", "[encoding][png]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 0,   100, 150, 200, 64,
      100, 150, 200, 128, 100, 150, 200, 255,
  };

  const auto image = Image::create(4, 1, pixels);

  const auto decoded = image.encode(PngEncoding{}).decode();

  REQUIRE(decoded.data()[3] == 0);
  REQUIRE(decoded.data()[7] == 64);
  REQUIRE(decoded.data()[11] == 128);
  REQUIRE(decoded.data()[15] == 255);
}

TEST_CASE("JPEG encoding preserves image dimensions", "[encoding][jpeg]") {
  const std::vector<std::uint8_t> pixels(17 * 13 * Image::channels, 128);

  const auto image = Image::create(17, 13, pixels);

  const auto encoded = image.encode(JpegEncoding{});
  const auto decoded = encoded.decode();

  REQUIRE(decoded.width() == 17);
  REQUIRE(decoded.height() == 13);
  REQUIRE(decoded.data().size() == pixels.size());
}

TEST_CASE("JPEG encoding approximately preserves solid colors",
          "[encoding][jpeg]") {
  constexpr int width = 16;
  constexpr int height = 16;

  std::vector<std::uint8_t> pixels(width * height * Image::channels);

  for (std::size_t i = 0; i < pixels.size(); i += Image::channels) {
    pixels[i] = 100;
    pixels[i + 1] = 150;
    pixels[i + 2] = 200;
    pixels[i + 3] = 255;
  }

  const auto image = Image::create(width, height, pixels);

  const auto decoded = image.encode(JpegEncoding{.quality = 100}).decode();

  constexpr int tolerance = 5;

  REQUIRE(decoded.data().size() == pixels.size());

  for (std::size_t i = 0; i < pixels.size(); i += Image::channels) {
    for (int channel = 0; channel < Image::color_channels; ++channel) {
      const auto difference =
          std::abs(static_cast<int>(decoded.data()[i + channel]) -
                   static_cast<int>(pixels[i + channel]));

      REQUIRE(difference <= tolerance);
    }
  }
}

TEST_CASE("JPEG encoding discards alpha channel", "[encoding][jpeg]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 0,   100, 150, 200, 64,
      100, 150, 200, 128, 100, 150, 200, 255,
  };

  const auto image = Image::create(4, 1, pixels);

  const auto decoded = image.encode(JpegEncoding{}).decode();

  REQUIRE(decoded.data().size() == pixels.size());

  for (std::size_t i = 3; i < decoded.data().size(); i += Image::channels) {
    REQUIRE(decoded.data()[i] == 255);
  }
}

TEST_CASE("JPEG encoding ignores original alpha values", "[encoding][jpeg]") {
  const auto transparent = Image::create(1, 1, {100, 150, 200, 0});

  const auto opaque = Image::create(1, 1, {100, 150, 200, 255});

  const auto first = transparent.encode(JpegEncoding{});
  const auto second = opaque.encode(JpegEncoding{});

  REQUIRE(first.data() == second.data());
}

TEST_CASE("JPEG encoding uses the default quality of 90", "[encoding][jpeg]") {
  const auto image = Image::create(1, 1, {100, 150, 200, 255});

  const auto implicit = image.encode(JpegEncoding{});
  const auto explicit_quality = image.encode(JpegEncoding{.quality = 90});

  REQUIRE(implicit.data() == explicit_quality.data());
}

TEST_CASE("JPEG encoding accepts quality boundaries", "[encoding][jpeg]") {
  const auto image = Image::create(1, 1, {100, 150, 200, 255});

  SECTION("Minimum quality") {
    const auto encoded = image.encode(JpegEncoding{.quality = 1});

    REQUIRE_FALSE(encoded.data().empty());

    const auto decoded = encoded.decode();

    REQUIRE(decoded.width() == 1);
    REQUIRE(decoded.height() == 1);
  }

  SECTION("Maximum quality") {
    const auto encoded = image.encode(JpegEncoding{.quality = 100});

    REQUIRE_FALSE(encoded.data().empty());

    const auto decoded = encoded.decode();

    REQUIRE(decoded.width() == 1);
    REQUIRE(decoded.height() == 1);
  }
}

TEST_CASE("JPEG encoding rejects invalid quality values",
          "[encoding][jpeg][validation]") {
  const auto image = Image::create(1, 1, {100, 150, 200, 255});

  SECTION("Negative quality") {
    REQUIRE_THROWS_AS(image.encode(JpegEncoding{.quality = -1}),
                      std::invalid_argument);
  }

  SECTION("Zero quality") {
    REQUIRE_THROWS_AS(image.encode(JpegEncoding{.quality = 0}),
                      std::invalid_argument);
  }

  SECTION("Quality above maximum") {
    REQUIRE_THROWS_AS(image.encode(JpegEncoding{.quality = 101}),
                      std::invalid_argument);
  }
}

TEST_CASE("JPEG quality affects encoded output", "[encoding][jpeg]") {
  constexpr int width = 16;
  constexpr int height = 16;

  std::vector<std::uint8_t> pixels(width * height * Image::channels);

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto i = static_cast<std::size_t>(y * width + x) * Image::channels;

      pixels[i] = static_cast<std::uint8_t>(x * 16);
      pixels[i + 1] = static_cast<std::uint8_t>(y * 16);
      pixels[i + 2] = static_cast<std::uint8_t>((x + y) * 8);
      pixels[i + 3] = 255;
    }
  }

  const auto image = Image::create(width, height, pixels);

  const auto low = image.encode(JpegEncoding{.quality = 10});
  const auto high = image.encode(JpegEncoding{.quality = 100});

  REQUIRE(low.data() != high.data());
}

TEST_CASE("JPEG encoding rejects dimensions exceeding format limits",
          "[encoding][jpeg][validation]") {
  SECTION("Width exceeds maximum") {
    constexpr int width = 65536;

    const auto image = Image::create(
        width, 1, std::vector<std::uint8_t>(width * Image::channels));

    REQUIRE_THROWS_AS(image.encode(JpegEncoding{}), std::overflow_error);
  }

  SECTION("Height exceeds maximum") {
    constexpr int height = 65536;

    const auto image = Image::create(
        1, height, std::vector<std::uint8_t>(height * Image::channels));

    REQUIRE_THROWS_AS(image.encode(JpegEncoding{}), std::overflow_error);
  }
}

TEST_CASE("Encoding rejects invalid pixel buffer sizes",
          "[encoding][validation]") {
  auto image = Image::create(1, 1, {100, 150, 200, 255});

  SECTION("Empty buffer") {
    image.data().clear();

    REQUIRE_THROWS_AS(image.encode(PngEncoding{}), std::runtime_error);

    REQUIRE_THROWS_AS(image.encode(JpegEncoding{}), std::runtime_error);
  }

  SECTION("Undersized buffer") {
    image.data().pop_back();

    REQUIRE_THROWS_AS(image.encode(PngEncoding{}), std::runtime_error);

    REQUIRE_THROWS_AS(image.encode(JpegEncoding{}), std::runtime_error);
  }

  SECTION("Oversized buffer") {
    image.data().push_back(0);

    REQUIRE_THROWS_AS(image.encode(PngEncoding{}), std::runtime_error);

    REQUIRE_THROWS_AS(image.encode(JpegEncoding{}), std::runtime_error);
  }
}

TEST_CASE("Encoding does not modify the original image", "[encoding]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 128, 255, 0, 50, 255,
  };

  auto image = Image::create(2, 1, pixels);

  const auto png = image.encode(PngEncoding{});
  const auto jpeg = image.encode(JpegEncoding{});

  REQUIRE_FALSE(png.data().empty());
  REQUIRE_FALSE(jpeg.data().empty());

  REQUIRE(image.width() == 2);
  REQUIRE(image.height() == 1);
  REQUIRE(image.data() == pixels);
}

TEST_CASE("Encoded image owns an independent byte buffer", "[encoding]") {
  const std::vector<std::uint8_t> pixels{
      100,
      150,
      200,
      128,
  };

  auto image = Image::create(1, 1, pixels);

  const auto encoded = image.encode(PngEncoding{});

  image.data().clear();

  const auto decoded = encoded.decode();

  REQUIRE(decoded.width() == 1);
  REQUIRE(decoded.height() == 1);
  REQUIRE(decoded.data() == pixels);
}

TEST_CASE("Repeated encoding produces identical output", "[encoding]") {
  const auto image = Image::create(1, 1, {100, 150, 200, 255});

  SECTION("PNG") {
    const auto first = image.encode(PngEncoding{});
    const auto second = image.encode(PngEncoding{});

    REQUIRE(first.data() == second.data());
  }

  SECTION("JPEG") {
    const auto first = image.encode(JpegEncoding{});
    const auto second = image.encode(JpegEncoding{});

    REQUIRE(first.data() == second.data());
  }
}

TEST_CASE("PNG supports repeated encoding and decoding",
          "[encoding][roundtrip]") {
  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 128, 255, 0, 50, 255, 10, 20, 30, 64, 0, 0, 0, 0,
  };

  auto image = Image::create(2, 2, pixels);

  for (int i = 0; i < 5; ++i) {
    image = image.encode(PngEncoding{}).decode();

    REQUIRE(image.width() == 2);
    REQUIRE(image.height() == 2);
    REQUIRE(image.data() == pixels);
  }
}

TEST_CASE("Images can be converted between encoding formats",
          "[encoding][roundtrip]") {
  const auto original = Image::create(1, 1, {100, 150, 200, 128});

  const auto png = original.encode(PngEncoding{});

  const auto jpeg = png.decode().encode(JpegEncoding{.quality = 90});

  const auto jpeg_decoded = jpeg.decode();

  const auto reencoded = jpeg_decoded.encode(PngEncoding{});

  const auto final_image = reencoded.decode();

  REQUIRE(final_image.width() == original.width());
  REQUIRE(final_image.height() == original.height());

  REQUIRE(final_image.data() == jpeg_decoded.data());
  REQUIRE(final_image.data()[3] == 255);
}
