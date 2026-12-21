#include "encoded_effects.h"
#include "encoded_image.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace corrupt;

TEST_CASE("Encoded bit flipping with zero probability preserves bytes",
          "[encoded-effects][flip-encoded-bits]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0xFF,
      0xAA,
      0x55,
  };

  auto image = EncodedImage::create(bytes);

  flip_encoded_bits(image, 0.0, 58);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded bit flipping with full probability inverts every bit",
          "[encoded-effects][flip-encoded-bits]") {
  auto image = EncodedImage::create({
      0x00,
      0xFF,
      0xAA,
      0x55,
      0x12,
      0x80,
  });

  const std::vector<std::uint8_t> expected{
      0xFF, 0x00, 0x55, 0xAA, 0xED, 0x7F,
  };

  flip_encoded_bits(image, 1.0, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded bit flipping twice with full probability restores bytes",
          "[encoded-effects][flip-encoded-bits]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0xFF,
      0xAA,
      0x55,
  };

  auto image = EncodedImage::create(bytes);

  flip_encoded_bits(image, 1.0, 58);
  flip_encoded_bits(image, 1.0, 123);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded bit flipping is reproducible with the same seed",
          "[encoded-effects][flip-encoded-bits]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  flip_encoded_bits(first, 0.5, 58);
  flip_encoded_bits(second, 0.5, 58);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Encoded bit flipping produces different output with different seeds",
          "[encoded-effects][flip-encoded-bits]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  flip_encoded_bits(first, 0.5, 58);
  flip_encoded_bits(second, 0.5, 123);

  REQUIRE(first.data() != second.data());
}

TEST_CASE("Encoded bit flipping preserves buffer size",
          "[encoded-effects][flip-encoded-bits]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto image = EncodedImage::create(bytes);

  flip_encoded_bits(image, 0.5, 58);

  REQUIRE(image.data().size() == bytes.size());
}

TEST_CASE("Encoded bit flipping modifies bytes at intermediate probability",
          "[encoded-effects][flip-encoded-bits]") {
  const std::vector<std::uint8_t> bytes(256, 0x00);
  const std::vector<std::uint8_t> inverted(256, 0xFF);

  auto image = EncodedImage::create(bytes);

  flip_encoded_bits(image, 0.5, 58);

  REQUIRE(image.data() != bytes);
  REQUIRE(image.data() != inverted);
}

TEST_CASE("Encoded bit flipping only modifies bytes within the given range",
          "[encoded-effects][flip-encoded-bits][range]") {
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
      0x00, 0x11, 0xDD, 0xCC, 0xBB, 0xAA, 0x66, 0x77,
  };

  flip_encoded_bits(image, 1.0, 58, ByteRange{2, 6});

  REQUIRE(image.data() == expected);
}

TEST_CASE(
    "Encoded bit flipping preserves bytes outside a random corruption range",
    "[encoded-effects][flip-encoded-bits][range]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t begin = 64;
  constexpr std::size_t end = 192;

  flip_encoded_bits(image, 0.5, 58, ByteRange{begin, end});

  REQUIRE(image.data().size() == bytes.size());

  bool modified = false;

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    if (i < begin || i >= end) {
      REQUIRE(image.data()[i] == bytes[i]);
    } else if (image.data()[i] != bytes[i]) {
      modified = true;
    }
  }

  REQUIRE(modified);
}

TEST_CASE("Encoded bit flipping supports a single-byte range",
          "[encoded-effects][flip-encoded-bits][range]") {
  auto image = EncodedImage::create({
      0x00,
      0xAA,
      0xFF,
  });

  const std::vector<std::uint8_t> expected{
      0x00,
      0x55,
      0xFF,
  };

  flip_encoded_bits(image, 1.0, 58, ByteRange{1, 2});

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded bit flipping supports ranges at buffer boundaries",
          "[encoded-effects][flip-encoded-bits][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
  });

  SECTION("First byte") {
    const std::vector<std::uint8_t> expected{
        0xFF,
        0x11,
        0x22,
    };

    flip_encoded_bits(image, 1.0, 58, ByteRange{0, 1});

    REQUIRE(image.data() == expected);
  }

  SECTION("Last byte") {
    const std::vector<std::uint8_t> expected{
        0x00,
        0x11,
        0xDD,
    };

    flip_encoded_bits(image, 1.0, 58, ByteRange{2, 3});

    REQUIRE(image.data() == expected);
  }
}

TEST_CASE("Explicit full range is equivalent to the default range",
          "[encoded-effects][flip-encoded-bits][range]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  flip_encoded_bits(first, 0.5, 58);

  flip_encoded_bits(second, 0.5, 58, ByteRange{0, bytes.size()});

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Encoded bit flipping supports empty ranges",
          "[encoded-effects][flip-encoded-bits][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0xAA,
      0xFF,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Empty range at beginning") {
    flip_encoded_bits(image, 1.0, 58, ByteRange{0, 0});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range in middle") {
    flip_encoded_bits(image, 1.0, 58, ByteRange{1, 1});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range at end") {
    flip_encoded_bits(image, 1.0, 58, ByteRange{3, 3});

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Encoded bit flipping supports empty buffers",
          "[encoded-effects][flip-encoded-bits]") {
  auto image = EncodedImage::create({});

  SECTION("Default range") {
    flip_encoded_bits(image, 1.0, 58);

    REQUIRE(image.data().empty());
  }

  SECTION("Explicit empty range") {
    flip_encoded_bits(image, 1.0, 58, ByteRange{0, 0});

    REQUIRE(image.data().empty());
  }
}

TEST_CASE("Encoded bit flipping rejects invalid probabilities",
          "[encoded-effects][flip-encoded-bits][validation]") {
  auto image = EncodedImage::create({0xAA});

  SECTION("Negative probability") {
    REQUIRE_THROWS_AS(flip_encoded_bits(image, -0.1, 58),
                      std::invalid_argument);
  }

  SECTION("Probability greater than one") {
    REQUIRE_THROWS_AS(flip_encoded_bits(image, 1.1, 58), std::invalid_argument);
  }

  SECTION("NaN probability") {
    REQUIRE_THROWS_AS(
        flip_encoded_bits(image, std::numeric_limits<double>::quiet_NaN(), 58),
        std::invalid_argument);
  }

  SECTION("Positive infinity") {
    REQUIRE_THROWS_AS(
        flip_encoded_bits(image, std::numeric_limits<double>::infinity(), 58),
        std::invalid_argument);
  }

  SECTION("Negative infinity") {
    REQUIRE_THROWS_AS(
        flip_encoded_bits(image, -std::numeric_limits<double>::infinity(), 58),
        std::invalid_argument);
  }
}

TEST_CASE("Encoded bit flipping rejects reversed ranges",
          "[encoded-effects][flip-encoded-bits][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0xAA,
      0xFF,
  });

  REQUIRE_THROWS_AS(flip_encoded_bits(image, 0.5, 58, ByteRange{2, 1}),
                    std::invalid_argument);
}

TEST_CASE("Encoded bit flipping rejects out-of-bounds ranges",
          "[encoded-effects][flip-encoded-bits][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0xAA,
      0xFF,
  });

  SECTION("End exceeds buffer size") {
    REQUIRE_THROWS_AS(flip_encoded_bits(image, 0.5, 58, ByteRange{0, 4}),
                      std::out_of_range);
  }

  SECTION("Entire range exceeds buffer size") {
    REQUIRE_THROWS_AS(flip_encoded_bits(image, 0.5, 58, ByteRange{4, 5}),
                      std::out_of_range);
  }

  SECTION("Empty range exceeds buffer size") {
    REQUIRE_THROWS_AS(flip_encoded_bits(image, 0.5, 58, ByteRange{4, 4}),
                      std::out_of_range);
  }

  SECTION("Maximum representable range endpoint") {
    REQUIRE_THROWS_AS(
        flip_encoded_bits(
            image, 0.5, 58,
            ByteRange{0, std::numeric_limits<std::size_t>::max()}),
        std::out_of_range);
  }
}

TEST_CASE("Encoded bit flipping validates arguments before early returns",
          "[encoded-effects][flip-encoded-bits][validation]") {
  SECTION("Zero probability with invalid range") {
    auto image = EncodedImage::create({0xAA});

    REQUIRE_THROWS_AS(flip_encoded_bits(image, 0.0, 58, ByteRange{0, 2}),
                      std::out_of_range);
  }

  SECTION("Empty range with invalid probability") {
    auto image = EncodedImage::create({0xAA});

    REQUIRE_THROWS_AS(flip_encoded_bits(image, -0.1, 58, ByteRange{0, 0}),
                      std::invalid_argument);
  }

  SECTION("Empty buffer with invalid probability") {
    auto image = EncodedImage::create({});

    REQUIRE_THROWS_AS(flip_encoded_bits(image, 1.1, 58), std::invalid_argument);
  }

  SECTION("Empty buffer with nonempty range") {
    auto image = EncodedImage::create({});

    REQUIRE_THROWS_AS(flip_encoded_bits(image, 0.5, 58, ByteRange{0, 1}),
                      std::out_of_range);
  }
}

TEST_CASE("Encoded bit flipping leaves data unchanged on validation failure",
          "[encoded-effects][flip-encoded-bits][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0xAA,
      0xFF,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Invalid probability") {
    REQUIRE_THROWS_AS(flip_encoded_bits(image, 1.5, 58), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Reversed range") {
    REQUIRE_THROWS_AS(flip_encoded_bits(image, 1.0, 58, ByteRange{2, 1}),
                      std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Out-of-bounds range") {
    REQUIRE_THROWS_AS(flip_encoded_bits(image, 1.0, 58, ByteRange{0, 4}),
                      std::out_of_range);

    REQUIRE(image.data() == bytes);
  }
}
