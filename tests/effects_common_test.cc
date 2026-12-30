#include "../src/effects/decoded/common.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <stdexcept>

using corrupt::detail::clamp_channel;
using corrupt::detail::luma;
using corrupt::detail::Pixel;
using corrupt::detail::quantize_channel;
using corrupt::detail::validate_levels;

TEST_CASE("Luma estimates perceptual brightness", "[effects][common]") {
  REQUIRE(luma(Pixel{0, 0, 0, 255}) == Catch::Approx(0.0));
  REQUIRE(luma(Pixel{255, 255, 255, 255}) == Catch::Approx(255.0));

  REQUIRE(luma(Pixel{255, 0, 0, 255}) == Catch::Approx(54.213));
  REQUIRE(luma(Pixel{0, 255, 0, 255}) == Catch::Approx(182.376));
  REQUIRE(luma(Pixel{0, 0, 255, 255}) == Catch::Approx(18.411));
}

TEST_CASE("Luma ignores alpha", "[effects][common]") {
  REQUIRE(luma(Pixel{100, 150, 200, 0}) == luma(Pixel{100, 150, 200, 255}));
}

TEST_CASE("Channel values are clamped and rounded", "[effects][common]") {
  REQUIRE(clamp_channel(-10.0) == 0);
  REQUIRE(clamp_channel(0.0) == 0);
  REQUIRE(clamp_channel(100.4) == 100);
  REQUIRE(clamp_channel(100.5) == 101);
  REQUIRE(clamp_channel(255.0) == 255);
  REQUIRE(clamp_channel(300.0) == 255);
}

TEST_CASE("Quantization levels are validated", "[effects][common]") {
  REQUIRE_NOTHROW(validate_levels(2));
  REQUIRE_NOTHROW(validate_levels(4));
  REQUIRE_NOTHROW(validate_levels(256));

  REQUIRE_THROWS_AS(validate_levels(-1), std::invalid_argument);
  REQUIRE_THROWS_AS(validate_levels(0), std::invalid_argument);
  REQUIRE_THROWS_AS(validate_levels(1), std::invalid_argument);
  REQUIRE_THROWS_AS(validate_levels(257), std::invalid_argument);
}

TEST_CASE("Two-level quantization produces black or white",
          "[effects][common]") {
  REQUIRE(quantize_channel(0.0, 2) == 0);
  REQUIRE(quantize_channel(127.0, 2) == 0);
  REQUIRE(quantize_channel(127.5, 2) == 255);
  REQUIRE(quantize_channel(128.0, 2) == 255);
  REQUIRE(quantize_channel(255.0, 2) == 255);
}

TEST_CASE("Three-level quantization produces discrete values",
          "[effects][common]") {
  REQUIRE(quantize_channel(0.0, 3) == 0);
  REQUIRE(quantize_channel(63.0, 3) == 0);
  REQUIRE(quantize_channel(64.0, 3) == 128);
  REQUIRE(quantize_channel(127.5, 3) == 128);
  REQUIRE(quantize_channel(191.0, 3) == 128);
  REQUIRE(quantize_channel(192.0, 3) == 255);
  REQUIRE(quantize_channel(255.0, 3) == 255);
}

TEST_CASE("Four-level quantization produces discrete values",
          "[effects][common]") {
  REQUIRE(quantize_channel(0.0, 4) == 0);
  REQUIRE(quantize_channel(50.0, 4) == 85);
  REQUIRE(quantize_channel(100.0, 4) == 85);
  REQUIRE(quantize_channel(140.0, 4) == 170);
  REQUIRE(quantize_channel(200.0, 4) == 170);
  REQUIRE(quantize_channel(240.0, 4) == 255);
}

TEST_CASE("Quantization clamps out-of-range values", "[effects][common]") {
  REQUIRE(quantize_channel(-50.0, 4) == 0);
  REQUIRE(quantize_channel(300.0, 4) == 255);
}

TEST_CASE("256-level quantization preserves integer channel values",
          "[effects][common]") {
  for (int value = 0; value <= 255; ++value) {
    REQUIRE(quantize_channel(value, 256) == value);
  }
}

TEST_CASE("Quantization is idempotent", "[effects][common]") {
  for (int levels = 2; levels <= 256; ++levels) {
    for (int value = 0; value <= 255; ++value) {
      const auto quantized = quantize_channel(value, levels);

      REQUIRE(quantize_channel(quantized, levels) == quantized);
    }
  }
}
