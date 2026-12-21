#include "encoded_effects.h"
#include "encoded_image.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

using namespace corrupt;

namespace {

std::array<std::size_t, 256>
byte_frequencies(const std::vector<std::uint8_t> &data) {
  std::array<std::size_t, 256> frequencies{};

  for (const auto byte : data) {
    ++frequencies[byte];
  }

  return frequencies;
}

} // namespace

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

TEST_CASE("Byte replacement with zero probability preserves bytes",
          "[encoded-effects][replace-bytes]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0xFF,
      0xAA,
      0x55,
  };

  auto image = EncodedImage::create(bytes);

  replace_bytes(image, 0.0, 58);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Byte replacement with full probability randomizes bytes",
          "[encoded-effects][replace-bytes]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto image = EncodedImage::create(bytes);

  replace_bytes(image, 1.0, 58);

  REQUIRE(image.data() != bytes);
  REQUIRE(image.data().size() == bytes.size());
}

TEST_CASE("Byte replacement is reproducible with the same seed",
          "[encoded-effects][replace-bytes]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  replace_bytes(first, 0.5, 58);
  replace_bytes(second, 0.5, 58);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Byte replacement produces different output with different seeds",
          "[encoded-effects][replace-bytes]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  replace_bytes(first, 0.5, 58);
  replace_bytes(second, 0.5, 123);

  REQUIRE(first.data() != second.data());
}

TEST_CASE("Byte replacement preserves buffer size",
          "[encoded-effects][replace-bytes]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto image = EncodedImage::create(bytes);

  replace_bytes(image, 0.5, 58);

  REQUIRE(image.data().size() == bytes.size());
}

TEST_CASE("Byte replacement modifies a subset at intermediate probability",
          "[encoded-effects][replace-bytes]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto image = EncodedImage::create(bytes);

  replace_bytes(image, 0.5, 58);

  std::size_t modified = 0;

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    if (image.data()[i] != bytes[i]) {
      ++modified;
    }
  }

  REQUIRE(modified > 0);
  REQUIRE(modified < bytes.size());
}

TEST_CASE("Byte replacement only modifies bytes within the given range",
          "[encoded-effects][replace-bytes][range]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t begin = 64;
  constexpr std::size_t end = 192;

  replace_bytes(image, 1.0, 58, ByteRange{begin, end});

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

TEST_CASE("Byte replacement supports a single-byte range",
          "[encoded-effects][replace-bytes][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0xAA,
      0xFF,
  };

  auto image = EncodedImage::create(bytes);
  auto isolated = EncodedImage::create({0xAA});

  replace_bytes(image, 1.0, 58, ByteRange{1, 2});
  replace_bytes(isolated, 1.0, 58);

  REQUIRE(image.data().size() == bytes.size());
  REQUIRE(image.data()[0] == bytes[0]);
  REQUIRE(image.data()[1] == isolated.data()[0]);
  REQUIRE(image.data()[2] == bytes[2]);
}

TEST_CASE("Byte replacement supports ranges at buffer boundaries",
          "[encoded-effects][replace-bytes][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("First byte") {
    auto isolated = EncodedImage::create({bytes[0]});

    replace_bytes(image, 1.0, 58, ByteRange{0, 1});
    replace_bytes(isolated, 1.0, 58);

    REQUIRE(image.data().size() == bytes.size());
    REQUIRE(image.data()[0] == isolated.data()[0]);
    REQUIRE(image.data()[1] == bytes[1]);
    REQUIRE(image.data()[2] == bytes[2]);
  }

  SECTION("Last byte") {
    auto isolated = EncodedImage::create({bytes[2]});

    replace_bytes(image, 1.0, 58, ByteRange{2, 3});
    replace_bytes(isolated, 1.0, 58);

    REQUIRE(image.data().size() == bytes.size());
    REQUIRE(image.data()[0] == bytes[0]);
    REQUIRE(image.data()[1] == bytes[1]);
    REQUIRE(image.data()[2] == isolated.data()[0]);
  }
}

TEST_CASE("Explicit full range is equivalent to default byte replacement range",
          "[encoded-effects][replace-bytes][range]") {
  const std::vector<std::uint8_t> bytes(256, 0xAA);

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  replace_bytes(first, 0.5, 58);
  replace_bytes(second, 0.5, 58, ByteRange{0, bytes.size()});

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Byte replacement supports empty ranges",
          "[encoded-effects][replace-bytes][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0xAA,
      0xFF,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Empty range at beginning") {
    replace_bytes(image, 1.0, 58, ByteRange{0, 0});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range in middle") {
    replace_bytes(image, 1.0, 58, ByteRange{1, 1});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range at end") {
    replace_bytes(image, 1.0, 58, ByteRange{3, 3});

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Byte replacement supports empty buffers",
          "[encoded-effects][replace-bytes]") {
  auto image = EncodedImage::create({});

  SECTION("Default range") {
    replace_bytes(image, 1.0, 58);

    REQUIRE(image.data().empty());
  }

  SECTION("Explicit empty range") {
    replace_bytes(image, 1.0, 58, ByteRange{0, 0});

    REQUIRE(image.data().empty());
  }
}

TEST_CASE("Byte replacement rejects invalid probabilities",
          "[encoded-effects][replace-bytes][validation]") {
  auto image = EncodedImage::create({0xAA});

  SECTION("Negative probability") {
    REQUIRE_THROWS_AS(replace_bytes(image, -0.1, 58), std::invalid_argument);
  }

  SECTION("Probability greater than one") {
    REQUIRE_THROWS_AS(replace_bytes(image, 1.1, 58), std::invalid_argument);
  }

  SECTION("NaN probability") {
    REQUIRE_THROWS_AS(
        replace_bytes(image, std::numeric_limits<double>::quiet_NaN(), 58),
        std::invalid_argument);
  }

  SECTION("Positive infinity") {
    REQUIRE_THROWS_AS(
        replace_bytes(image, std::numeric_limits<double>::infinity(), 58),
        std::invalid_argument);
  }

  SECTION("Negative infinity") {
    REQUIRE_THROWS_AS(
        replace_bytes(image, -std::numeric_limits<double>::infinity(), 58),
        std::invalid_argument);
  }
}

TEST_CASE("Byte replacement rejects reversed ranges",
          "[encoded-effects][replace-bytes][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0xAA,
      0xFF,
  });

  REQUIRE_THROWS_AS(replace_bytes(image, 0.5, 58, ByteRange{2, 1}),
                    std::invalid_argument);
}

TEST_CASE("Byte replacement rejects out-of-bounds ranges",
          "[encoded-effects][replace-bytes][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0xAA,
      0xFF,
  });

  SECTION("End exceeds buffer size") {
    REQUIRE_THROWS_AS(replace_bytes(image, 0.5, 58, ByteRange{0, 4}),
                      std::out_of_range);
  }

  SECTION("Entire range exceeds buffer size") {
    REQUIRE_THROWS_AS(replace_bytes(image, 0.5, 58, ByteRange{4, 5}),
                      std::out_of_range);
  }

  SECTION("Empty range exceeds buffer size") {
    REQUIRE_THROWS_AS(replace_bytes(image, 0.5, 58, ByteRange{4, 4}),
                      std::out_of_range);
  }

  SECTION("Maximum representable range endpoint") {
    REQUIRE_THROWS_AS(
        replace_bytes(image, 0.5, 58,
                      ByteRange{0, std::numeric_limits<std::size_t>::max()}),
        std::out_of_range);
  }
}

TEST_CASE("Byte replacement validates arguments before early returns",
          "[encoded-effects][replace-bytes][validation]") {
  SECTION("Zero probability with invalid range") {
    auto image = EncodedImage::create({0xAA});

    REQUIRE_THROWS_AS(replace_bytes(image, 0.0, 58, ByteRange{0, 2}),
                      std::out_of_range);
  }

  SECTION("Empty range with invalid probability") {
    auto image = EncodedImage::create({0xAA});

    REQUIRE_THROWS_AS(replace_bytes(image, -0.1, 58, ByteRange{0, 0}),
                      std::invalid_argument);
  }

  SECTION("Empty buffer with invalid probability") {
    auto image = EncodedImage::create({});

    REQUIRE_THROWS_AS(replace_bytes(image, 1.1, 58), std::invalid_argument);
  }

  SECTION("Empty buffer with nonempty range") {
    auto image = EncodedImage::create({});

    REQUIRE_THROWS_AS(replace_bytes(image, 0.5, 58, ByteRange{0, 1}),
                      std::out_of_range);
  }
}

TEST_CASE("Byte replacement leaves data unchanged on validation failure",
          "[encoded-effects][replace-bytes][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0xAA,
      0xFF,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Invalid probability") {
    REQUIRE_THROWS_AS(replace_bytes(image, 1.5, 58), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Reversed range") {
    REQUIRE_THROWS_AS(replace_bytes(image, 1.0, 58, ByteRange{2, 1}),
                      std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Out-of-bounds range") {
    REQUIRE_THROWS_AS(replace_bytes(image, 1.0, 58, ByteRange{0, 4}),
                      std::out_of_range);

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Block swapping exchanges two adjacent blocks",
          "[encoded-effects][swap-blocks]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
      0x44,
      0x55,
  });

  const std::vector<std::uint8_t> expected{
      0x33, 0x44, 0x55, 0x00, 0x11, 0x22,
  };

  swap_blocks(image, 3, 1, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Block swapping supports single-byte blocks",
          "[encoded-effects][swap-blocks]") {
  auto image = EncodedImage::create({
      0xAA,
      0xFF,
  });

  const std::vector<std::uint8_t> expected{
      0xFF,
      0xAA,
  };

  swap_blocks(image, 1, 1, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Swapping the same two blocks twice restores bytes",
          "[encoded-effects][swap-blocks]") {
  const std::vector<std::uint8_t> bytes{
      0x00, 0x11, 0x22, 0x33, 0x44, 0x55,
  };

  auto image = EncodedImage::create(bytes);

  swap_blocks(image, 3, 2, 58);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Block swapping with zero count preserves bytes",
          "[encoded-effects][swap-blocks]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  swap_blocks(image, 2, 0, 58);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Block swapping is reproducible with the same seed",
          "[encoded-effects][swap-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  swap_blocks(first, 8, 20, 58);
  swap_blocks(second, 8, 20, 58);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Block swapping produces different output with different seeds",
          "[encoded-effects][swap-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  swap_blocks(first, 8, 20, 58);
  swap_blocks(second, 8, 20, 123);

  REQUIRE(first.data() != second.data());
}

TEST_CASE("Block swapping preserves buffer size",
          "[encoded-effects][swap-blocks]") {
  auto image = EncodedImage::create(std::vector<std::uint8_t>(256, 0xAA));

  const auto size = image.data().size();

  swap_blocks(image, 16, 100, 58);

  REQUIRE(image.data().size() == size);
}

TEST_CASE("Block swapping preserves byte frequencies",
          "[encoded-effects][swap-blocks]") {
  std::vector<std::uint8_t> bytes(1024);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i % 256);
  }

  auto image = EncodedImage::create(bytes);

  const auto frequencies = byte_frequencies(bytes);

  swap_blocks(image, 16, 100, 58);

  REQUIRE(byte_frequencies(image.data()) == frequencies);
}

TEST_CASE("A single block swap modifies distinct bytes",
          "[encoded-effects][swap-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  swap_blocks(image, 8, 1, 58);

  REQUIRE(image.data() != bytes);
}

TEST_CASE("A single block swap modifies exactly two blocks",
          "[encoded-effects][swap-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t block_size = 16;

  swap_blocks(image, block_size, 1, 58);

  REQUIRE(image.data().size() == bytes.size());

  std::size_t modified = 0;

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    if (image.data()[i] != bytes[i]) {
      ++modified;
    }
  }

  REQUIRE(modified == 2 * block_size);
}

TEST_CASE("Block swapping preserves internal block order",
          "[encoded-effects][swap-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t block_size = 8;

  swap_blocks(image, block_size, 1, 58);

  REQUIRE(image.data().size() == bytes.size());

  const auto &data = image.data();

  const auto mismatch = std::mismatch(bytes.begin(), bytes.end(), data.begin());

  REQUIRE(mismatch.first != bytes.end());

  const auto first = static_cast<std::size_t>(mismatch.first - bytes.begin());

  const auto second = static_cast<std::size_t>(data[first]);

  REQUIRE(second >= first + block_size);
  REQUIRE(second <= bytes.size() - block_size);

  auto expected = bytes;

  std::swap_ranges(expected.begin() + first,
                   expected.begin() + first + block_size,
                   expected.begin() + second);

  REQUIRE(data == expected);
}

TEST_CASE("Block swapping only modifies bytes within the given range",
          "[encoded-effects][swap-blocks][range]") {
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

  swap_blocks(image, 2, 1, 58, ByteRange{2, 6});

  REQUIRE(image.data() == expected);
}

TEST_CASE("Repeated block swapping preserves bytes outside the range",
          "[encoded-effects][swap-blocks][range]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t begin = 64;
  constexpr std::size_t end = 192;

  swap_blocks(image, 8, 50, 58, ByteRange{begin, end});

  REQUIRE(image.data().size() == bytes.size());

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    if (i < begin || i >= end) {
      REQUIRE(image.data()[i] == bytes[i]);
    }
  }

  REQUIRE(byte_frequencies(image.data()) == byte_frequencies(bytes));
}

TEST_CASE("Block swapping supports ranges at buffer boundaries",
          "[encoded-effects][swap-blocks][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
      0x44,
      0x55,
  });

  SECTION("Range at beginning") {
    const std::vector<std::uint8_t> expected{
        0x22, 0x33, 0x00, 0x11, 0x44, 0x55,
    };

    swap_blocks(image, 2, 1, 58, ByteRange{0, 4});

    REQUIRE(image.data() == expected);
  }

  SECTION("Range at end") {
    const std::vector<std::uint8_t> expected{
        0x00, 0x11, 0x44, 0x55, 0x22, 0x33,
    };

    swap_blocks(image, 2, 1, 58, ByteRange{2, 6});

    REQUIRE(image.data() == expected);
  }
}

TEST_CASE("Explicit full range is equivalent to default block swap range",
          "[encoded-effects][swap-blocks][range]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  swap_blocks(first, 8, 20, 58);

  swap_blocks(second, 8, 20, 58, ByteRange{0, bytes.size()});

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Block swapping supports odd-length ranges",
          "[encoded-effects][swap-blocks][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00, 0x11, 0x22, 0x33, 0x44,
  };

  auto image = EncodedImage::create(bytes);

  swap_blocks(image, 2, 1, 58);

  REQUIRE(image.data().size() == bytes.size());
  REQUIRE(image.data() != bytes);
  REQUIRE(byte_frequencies(image.data()) == byte_frequencies(bytes));
}

TEST_CASE("Block swapping supports empty ranges with zero count",
          "[encoded-effects][swap-blocks][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Empty range at beginning") {
    swap_blocks(image, 1, 0, 58, ByteRange{0, 0});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range in middle") {
    swap_blocks(image, 1, 0, 58, ByteRange{1, 1});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range at end") {
    swap_blocks(image, 1, 0, 58, ByteRange{3, 3});

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Block swapping supports empty buffers with zero count",
          "[encoded-effects][swap-blocks]") {
  auto image = EncodedImage::create({});

  SECTION("Default range") {
    swap_blocks(image, 1, 0, 58);

    REQUIRE(image.data().empty());
  }

  SECTION("Explicit empty range") {
    swap_blocks(image, 1, 0, 58, ByteRange{0, 0});

    REQUIRE(image.data().empty());
  }
}

TEST_CASE("Block swapping rejects zero block size",
          "[encoded-effects][swap-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  REQUIRE_THROWS_AS(swap_blocks(image, 0, 1, 58), std::invalid_argument);
}

TEST_CASE("Block swapping rejects insufficient range capacity",
          "[encoded-effects][swap-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Block size exceeds half the buffer") {
    REQUIRE_THROWS_AS(swap_blocks(image, 3, 1, 58), std::invalid_argument);
  }

  SECTION("Block size exceeds entire buffer") {
    REQUIRE_THROWS_AS(swap_blocks(image, 5, 1, 58), std::invalid_argument);
  }

  SECTION("Explicit range is too small") {
    REQUIRE_THROWS_AS(swap_blocks(image, 2, 1, 58, ByteRange{1, 4}),
                      std::invalid_argument);
  }

  SECTION("Empty range") {
    REQUIRE_THROWS_AS(swap_blocks(image, 1, 1, 58, ByteRange{2, 2}),
                      std::invalid_argument);
  }

  SECTION("Single-byte range") {
    REQUIRE_THROWS_AS(swap_blocks(image, 1, 1, 58, ByteRange{0, 1}),
                      std::invalid_argument);
  }
}

TEST_CASE("Block swapping rejects empty buffers with nonzero count",
          "[encoded-effects][swap-blocks][validation]") {
  auto image = EncodedImage::create({});

  REQUIRE_THROWS_AS(swap_blocks(image, 1, 1, 58), std::invalid_argument);
}

TEST_CASE("Block swapping rejects reversed ranges",
          "[encoded-effects][swap-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  REQUIRE_THROWS_AS(swap_blocks(image, 1, 1, 58, ByteRange{3, 1}),
                    std::invalid_argument);
}

TEST_CASE("Block swapping rejects out-of-bounds ranges",
          "[encoded-effects][swap-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("End exceeds buffer size") {
    REQUIRE_THROWS_AS(swap_blocks(image, 1, 1, 58, ByteRange{0, 5}),
                      std::out_of_range);
  }

  SECTION("Entire range exceeds buffer size") {
    REQUIRE_THROWS_AS(swap_blocks(image, 1, 1, 58, ByteRange{5, 7}),
                      std::out_of_range);
  }

  SECTION("Empty range exceeds buffer size") {
    REQUIRE_THROWS_AS(swap_blocks(image, 1, 1, 58, ByteRange{5, 5}),
                      std::out_of_range);
  }

  SECTION("Maximum representable range endpoint") {
    REQUIRE_THROWS_AS(
        swap_blocks(image, 1, 1, 58,
                    ByteRange{0, std::numeric_limits<std::size_t>::max()}),
        std::out_of_range);
  }
}

TEST_CASE("Block swapping rejects overflowing block sizes",
          "[encoded-effects][swap-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Maximum representable block size") {
    REQUIRE_THROWS_AS(
        swap_blocks(image, std::numeric_limits<std::size_t>::max(), 1, 58),
        std::invalid_argument);
  }

  SECTION("Block size whose double would wrap to zero") {
    const auto block_size = std::numeric_limits<std::size_t>::max() / 2 + 1;

    REQUIRE_THROWS_AS(swap_blocks(image, block_size, 1, 58),
                      std::invalid_argument);
  }
}

TEST_CASE("Block swapping validates arguments before zero count return",
          "[encoded-effects][swap-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Zero block size") {
    REQUIRE_THROWS_AS(swap_blocks(image, 0, 0, 58), std::invalid_argument);
  }

  SECTION("Reversed range") {
    REQUIRE_THROWS_AS(swap_blocks(image, 1, 0, 58, ByteRange{3, 1}),
                      std::invalid_argument);
  }

  SECTION("Out-of-bounds range") {
    REQUIRE_THROWS_AS(swap_blocks(image, 1, 0, 58, ByteRange{0, 5}),
                      std::out_of_range);
  }
}

TEST_CASE("Block swapping skips capacity validation with zero count",
          "[encoded-effects][swap-blocks][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Block size exceeds range capacity") {
    swap_blocks(image, 100, 0, 58);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Maximum representable block size") {
    swap_blocks(image, std::numeric_limits<std::size_t>::max(), 0, 58);

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Block swapping leaves data unchanged on validation failure",
          "[encoded-effects][swap-blocks][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Zero block size") {
    REQUIRE_THROWS_AS(swap_blocks(image, 0, 1, 58), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Insufficient capacity") {
    REQUIRE_THROWS_AS(swap_blocks(image, 3, 1, 58), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Reversed range") {
    REQUIRE_THROWS_AS(swap_blocks(image, 1, 1, 58, ByteRange{3, 1}),
                      std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Out-of-bounds range") {
    REQUIRE_THROWS_AS(swap_blocks(image, 1, 1, 58, ByteRange{0, 5}),
                      std::out_of_range);

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Block duplication duplicates an entire buffer",
          "[encoded-effects][duplicate-blocks]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
  });

  const std::vector<std::uint8_t> expected{
      0x00, 0x11, 0x22, 0x00, 0x11, 0x22,
  };

  duplicate_blocks(image, 3, 1, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Block duplication supports single-byte blocks",
          "[encoded-effects][duplicate-blocks]") {
  auto image = EncodedImage::create({0xAA});

  const std::vector<std::uint8_t> expected{
      0xAA,
      0xAA,
  };

  duplicate_blocks(image, 1, 1, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Block duplication supports repeated insertions",
          "[encoded-effects][duplicate-blocks]") {
  auto image = EncodedImage::create({0xAA});

  const std::vector<std::uint8_t> expected{
      0xAA, 0xAA, 0xAA, 0xAA, 0xAA,
  };

  duplicate_blocks(image, 1, 4, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Block duplication with zero count preserves bytes",
          "[encoded-effects][duplicate-blocks]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  duplicate_blocks(image, 2, 0, 58);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Block duplication grows the buffer by the expected amount",
          "[encoded-effects][duplicate-blocks]") {
  auto image = EncodedImage::create(std::vector<std::uint8_t>(256, 0xAA));

  constexpr std::size_t block_size = 16;
  constexpr std::size_t count = 100;

  const auto original_size = image.data().size();

  duplicate_blocks(image, block_size, count, 58);

  REQUIRE(image.data().size() == original_size + block_size * count);
}

TEST_CASE("Block duplication is reproducible with the same seed",
          "[encoded-effects][duplicate-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  duplicate_blocks(first, 8, 20, 58);
  duplicate_blocks(second, 8, 20, 58);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Block duplication produces different output with different seeds",
          "[encoded-effects][duplicate-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  duplicate_blocks(first, 8, 20, 58);
  duplicate_blocks(second, 8, 20, 123);

  REQUIRE(first.data() != second.data());
}

TEST_CASE("Block duplication never removes original byte values",
          "[encoded-effects][duplicate-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  const auto before = byte_frequencies(bytes);

  duplicate_blocks(image, 16, 100, 58);

  const auto after = byte_frequencies(image.data());

  for (std::size_t i = 0; i < before.size(); ++i) {
    REQUIRE(after[i] >= before[i]);
  }
}

TEST_CASE("Block duplication preserves original byte order",
          "[encoded-effects][duplicate-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  duplicate_blocks(image, 8, 50, 58);

  std::size_t original_index = 0;

  for (const auto byte : image.data()) {
    if (original_index < bytes.size() && byte == bytes[original_index]) {
      ++original_index;
    }
  }

  REQUIRE(original_index == bytes.size());
}

TEST_CASE("Block duplication does not introduce new byte values",
          "[encoded-effects][duplicate-blocks]") {
  const std::vector<std::uint8_t> bytes{
      0x11,
      0x22,
      0x33,
      0x44,
  };

  auto image = EncodedImage::create(bytes);

  duplicate_blocks(image, 2, 100, 58);

  const auto before = byte_frequencies(bytes);
  const auto after = byte_frequencies(image.data());

  for (std::size_t i = 0; i < before.size(); ++i) {
    if (before[i] == 0) {
      REQUIRE(after[i] == 0);
    }
  }
}

TEST_CASE("Block duplication inserts an exact copy after the original block",
          "[encoded-effects][duplicate-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t block_size = 8;

  duplicate_blocks(image, block_size, 1, 58);

  const auto &data = image.data();

  REQUIRE(data.size() == bytes.size() + block_size);

  bool valid = false;

  for (std::size_t start = 0; start <= bytes.size() - block_size; ++start) {
    auto expected = bytes;

    expected.insert(expected.begin() + start + block_size,
                    bytes.begin() + start, bytes.begin() + start + block_size);

    if (data == expected) {
      valid = true;
      break;
    }
  }

  REQUIRE(valid);
}

TEST_CASE("Block duplication only duplicates bytes within the given range",
          "[encoded-effects][duplicate-blocks][range]") {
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

  duplicate_blocks(image, 2, 1, 58, ByteRange{2, 4});

  REQUIRE(image.data() == expected);
}

TEST_CASE("Repeated block duplication preserves bytes outside the range",
          "[encoded-effects][duplicate-blocks][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
  };

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t begin = 2;
  constexpr std::size_t end = 6;
  constexpr std::size_t block_size = 2;
  constexpr std::size_t count = 50;
  constexpr std::size_t growth = block_size * count;

  duplicate_blocks(image, block_size, count, 58, ByteRange{begin, end});

  const auto &data = image.data();

  REQUIRE(data.size() == bytes.size() + growth);

  for (std::size_t i = 0; i < begin; ++i) {
    REQUIRE(data[i] == bytes[i]);
  }

  for (std::size_t i = end; i < bytes.size(); ++i) {
    REQUIRE(data[i + growth] == bytes[i]);
  }

  for (std::size_t i = begin; i < end + growth; ++i) {
    const auto match =
        std::find(bytes.begin() + begin, bytes.begin() + end, data[i]);

    REQUIRE(match != bytes.begin() + end);
  }
}

TEST_CASE("Block duplication expands the active byte range",
          "[encoded-effects][duplicate-blocks][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t block_size = 2;
  constexpr std::size_t count = 20;

  duplicate_blocks(image, block_size, count, 58, ByteRange{1, 3});

  auto expected = bytes;

  std::mt19937 generator(58);

  std::size_t end = 3;

  for (std::size_t i = 0; i < count; ++i) {
    std::uniform_int_distribution<std::size_t> position(1, end - block_size);

    const auto start = position(generator);

    const std::vector<std::uint8_t> block(
        expected.begin() + start, expected.begin() + start + block_size);

    expected.insert(expected.begin() + start + block_size, block.begin(),
                    block.end());

    end += block_size;
  }

  REQUIRE(image.data() == expected);
}

TEST_CASE("Block duplication supports ranges at buffer boundaries",
          "[encoded-effects][duplicate-blocks][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Range at beginning") {
    const std::vector<std::uint8_t> expected{
        0x00, 0x11, 0x00, 0x11, 0x22, 0x33,
    };

    duplicate_blocks(image, 2, 1, 58, ByteRange{0, 2});

    REQUIRE(image.data() == expected);
  }

  SECTION("Range at end") {
    const std::vector<std::uint8_t> expected{
        0x00, 0x11, 0x22, 0x33, 0x22, 0x33,
    };

    duplicate_blocks(image, 2, 1, 58, ByteRange{2, 4});

    REQUIRE(image.data() == expected);
  }
}

TEST_CASE("Explicit full range is equivalent to default duplication range",
          "[encoded-effects][duplicate-blocks][range]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  duplicate_blocks(first, 8, 20, 58);

  duplicate_blocks(second, 8, 20, 58, ByteRange{0, bytes.size()});

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Block duplication supports empty ranges with zero count",
          "[encoded-effects][duplicate-blocks][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Empty range at beginning") {
    duplicate_blocks(image, 1, 0, 58, ByteRange{0, 0});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range in middle") {
    duplicate_blocks(image, 1, 0, 58, ByteRange{1, 1});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range at end") {
    duplicate_blocks(image, 1, 0, 58, ByteRange{3, 3});

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Block duplication supports empty buffers with zero count",
          "[encoded-effects][duplicate-blocks]") {
  auto image = EncodedImage::create({});

  SECTION("Default range") {
    duplicate_blocks(image, 1, 0, 58);

    REQUIRE(image.data().empty());
  }

  SECTION("Explicit empty range") {
    duplicate_blocks(image, 1, 0, 58, ByteRange{0, 0});

    REQUIRE(image.data().empty());
  }
}

TEST_CASE("Block duplication rejects zero block size",
          "[encoded-effects][duplicate-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  REQUIRE_THROWS_AS(duplicate_blocks(image, 0, 1, 58), std::invalid_argument);
}

TEST_CASE("Block duplication rejects insufficient range capacity",
          "[encoded-effects][duplicate-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Block size exceeds buffer size") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 5, 1, 58), std::invalid_argument);
  }

  SECTION("Block size exceeds explicit range size") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 3, 1, 58, ByteRange{1, 3}),
                      std::invalid_argument);
  }

  SECTION("Empty range") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 1, 58, ByteRange{2, 2}),
                      std::invalid_argument);
  }

  SECTION("Maximum representable block size") {
    REQUIRE_THROWS_AS(
        duplicate_blocks(image, std::numeric_limits<std::size_t>::max(), 1, 58),
        std::invalid_argument);
  }
}

TEST_CASE("Block duplication rejects empty buffers with nonzero count",
          "[encoded-effects][duplicate-blocks][validation]") {
  auto image = EncodedImage::create({});

  REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 1, 58), std::invalid_argument);
}

TEST_CASE("Block duplication rejects reversed ranges",
          "[encoded-effects][duplicate-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 1, 58, ByteRange{3, 1}),
                    std::invalid_argument);
}

TEST_CASE("Block duplication rejects out-of-bounds ranges",
          "[encoded-effects][duplicate-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("End exceeds buffer size") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 1, 58, ByteRange{0, 5}),
                      std::out_of_range);
  }

  SECTION("Entire range exceeds buffer size") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 1, 58, ByteRange{5, 7}),
                      std::out_of_range);
  }

  SECTION("Empty range exceeds buffer size") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 1, 58, ByteRange{5, 5}),
                      std::out_of_range);
  }

  SECTION("Maximum representable range endpoint") {
    REQUIRE_THROWS_AS(
        duplicate_blocks(image, 1, 1, 58,
                         ByteRange{0, std::numeric_limits<std::size_t>::max()}),
        std::out_of_range);
  }
}

TEST_CASE("Block duplication rejects excessive final buffer sizes",
          "[encoded-effects][duplicate-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Maximum representable count") {
    REQUIRE_THROWS_AS(
        duplicate_blocks(image, 1, std::numeric_limits<std::size_t>::max(), 58),
        std::length_error);
  }

  SECTION("Count would overflow multiplication") {
    const auto count = std::numeric_limits<std::size_t>::max() / 2 + 1;

    REQUIRE_THROWS_AS(duplicate_blocks(image, 2, count, 58), std::length_error);
  }

  SECTION("Final size exceeds vector maximum") {
    const auto count = image.data().max_size() - image.data().size() + 1;

    REQUIRE_THROWS_AS(duplicate_blocks(image, 1, count, 58), std::length_error);
  }
}

TEST_CASE("Block duplication validates arguments before zero count return",
          "[encoded-effects][duplicate-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Zero block size") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 0, 0, 58), std::invalid_argument);
  }

  SECTION("Reversed range") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 0, 58, ByteRange{3, 1}),
                      std::invalid_argument);
  }

  SECTION("Out-of-bounds range") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 0, 58, ByteRange{0, 5}),
                      std::out_of_range);
  }
}

TEST_CASE("Block duplication skips capacity validation with zero count",
          "[encoded-effects][duplicate-blocks][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Block size exceeds range capacity") {
    duplicate_blocks(image, 100, 0, 58);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Maximum representable block size") {
    duplicate_blocks(image, std::numeric_limits<std::size_t>::max(), 0, 58);

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Block duplication leaves data unchanged on validation failure",
          "[encoded-effects][duplicate-blocks][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Zero block size") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 0, 1, 58), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Insufficient capacity") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 5, 1, 58), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Reversed range") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 1, 58, ByteRange{3, 1}),
                      std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Out-of-bounds range") {
    REQUIRE_THROWS_AS(duplicate_blocks(image, 1, 1, 58, ByteRange{0, 5}),
                      std::out_of_range);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Excessive final buffer size") {
    REQUIRE_THROWS_AS(
        duplicate_blocks(image, 1, std::numeric_limits<std::size_t>::max(), 58),
        std::length_error);

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Block deletion removes an entire buffer",
          "[encoded-effects][delete-blocks]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  delete_blocks(image, 4, 1, 58);

  REQUIRE(image.data().empty());
}

TEST_CASE("Block deletion supports single-byte blocks",
          "[encoded-effects][delete-blocks]") {
  auto image = EncodedImage::create({0xAA});

  delete_blocks(image, 1, 1, 58);

  REQUIRE(image.data().empty());
}

TEST_CASE("Block deletion supports repeated deletions",
          "[encoded-effects][delete-blocks]") {
  auto image = EncodedImage::create({
      0xAA,
      0xAA,
      0xAA,
      0xAA,
      0xAA,
  });

  const std::vector<std::uint8_t> expected{
      0xAA,
      0xAA,
  };

  delete_blocks(image, 1, 3, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Repeated block deletion can remove the entire buffer",
          "[encoded-effects][delete-blocks]") {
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

  delete_blocks(image, 2, 4, 58);

  REQUIRE(image.data().empty());
}

TEST_CASE("Block deletion with zero count preserves bytes",
          "[encoded-effects][delete-blocks]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  delete_blocks(image, 2, 0, 58);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Block deletion shrinks the buffer by the expected amount",
          "[encoded-effects][delete-blocks]") {
  auto image = EncodedImage::create(std::vector<std::uint8_t>(1024, 0xAA));

  constexpr std::size_t block_size = 16;
  constexpr std::size_t count = 50;

  const auto original_size = image.data().size();

  delete_blocks(image, block_size, count, 58);

  REQUIRE(image.data().size() == original_size - block_size * count);
}

TEST_CASE("Block deletion is reproducible with the same seed",
          "[encoded-effects][delete-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  delete_blocks(first, 8, 20, 58);
  delete_blocks(second, 8, 20, 58);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Block deletion produces different output with different seeds",
          "[encoded-effects][delete-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  delete_blocks(first, 8, 20, 58);
  delete_blocks(second, 8, 20, 123);

  REQUIRE(first.data() != second.data());
}

TEST_CASE("Block deletion never increases byte frequencies",
          "[encoded-effects][delete-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  const auto before = byte_frequencies(bytes);

  delete_blocks(image, 8, 20, 58);

  const auto after = byte_frequencies(image.data());

  for (std::size_t i = 0; i < before.size(); ++i) {
    REQUIRE(after[i] <= before[i]);
  }
}

TEST_CASE("Block deletion preserves remaining byte order",
          "[encoded-effects][delete-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  delete_blocks(image, 8, 20, 58);

  const auto &data = image.data();

  std::size_t remaining_index = 0;

  for (const auto byte : bytes) {
    if (remaining_index < data.size() && byte == data[remaining_index]) {
      ++remaining_index;
    }
  }

  REQUIRE(remaining_index == data.size());
}

TEST_CASE("Block deletion does not introduce new byte values",
          "[encoded-effects][delete-blocks]") {
  const std::vector<std::uint8_t> bytes{
      0x11, 0x22, 0x33, 0x44, 0x11, 0x22, 0x33, 0x44,
  };

  auto image = EncodedImage::create(bytes);

  delete_blocks(image, 2, 2, 58);

  const auto before = byte_frequencies(bytes);
  const auto after = byte_frequencies(image.data());

  for (std::size_t i = 0; i < before.size(); ++i) {
    if (before[i] == 0) {
      REQUIRE(after[i] == 0);
    }
  }
}

TEST_CASE("Block deletion removes exactly one contiguous block",
          "[encoded-effects][delete-blocks]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t block_size = 8;

  delete_blocks(image, block_size, 1, 58);

  const auto &data = image.data();

  REQUIRE(data.size() == bytes.size() - block_size);

  bool valid = false;

  for (std::size_t start = 0; start <= bytes.size() - block_size; ++start) {
    auto expected = bytes;

    expected.erase(expected.begin() + start,
                   expected.begin() + start + block_size);

    if (data == expected) {
      valid = true;
      break;
    }
  }

  REQUIRE(valid);
}

TEST_CASE("Block deletion supports non-divisible buffer sizes",
          "[encoded-effects][delete-blocks]") {
  auto image = EncodedImage::create({
      0xAA,
      0xAA,
      0xAA,
      0xAA,
      0xAA,
      0xAA,
      0xAA,
  });

  const std::vector<std::uint8_t> expected{
      0xAA,
  };

  delete_blocks(image, 3, 2, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("Block deletion only removes bytes within the given range",
          "[encoded-effects][delete-blocks][range]") {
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

  delete_blocks(image, 2, 1, 58, ByteRange{2, 4});

  REQUIRE(image.data() == expected);
}

TEST_CASE("Repeated block deletion preserves bytes outside the range",
          "[encoded-effects][delete-blocks][range]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t begin = 32;
  constexpr std::size_t end = 224;
  constexpr std::size_t block_size = 8;
  constexpr std::size_t count = 20;
  constexpr std::size_t reduction = block_size * count;

  delete_blocks(image, block_size, count, 58, ByteRange{begin, end});

  const auto &data = image.data();

  REQUIRE(data.size() == bytes.size() - reduction);

  for (std::size_t i = 0; i < begin; ++i) {
    REQUIRE(data[i] == bytes[i]);
  }

  for (std::size_t i = end; i < bytes.size(); ++i) {
    REQUIRE(data[i - reduction] == bytes[i]);
  }

  for (std::size_t i = begin; i < end - reduction; ++i) {
    const auto match =
        std::find(bytes.begin() + begin, bytes.begin() + end, data[i]);

    REQUIRE(match != bytes.begin() + end);
  }
}

TEST_CASE("Block deletion shrinks the active byte range",
          "[encoded-effects][delete-blocks][range]") {
  std::vector<std::uint8_t> bytes(64);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto image = EncodedImage::create(bytes);

  constexpr std::size_t begin = 8;
  constexpr std::size_t initial_end = 56;
  constexpr std::size_t block_size = 4;
  constexpr std::size_t count = 10;

  delete_blocks(image, block_size, count, 58, ByteRange{begin, initial_end});

  auto expected = bytes;

  std::mt19937 generator(58);

  std::size_t end = initial_end;

  for (std::size_t i = 0; i < count; ++i) {
    std::uniform_int_distribution<std::size_t> position(begin,
                                                        end - block_size);

    const auto start = position(generator);

    expected.erase(expected.begin() + start,
                   expected.begin() + start + block_size);

    end -= block_size;
  }

  REQUIRE(image.data() == expected);
}

TEST_CASE("Repeated block deletion can remove an entire explicit range",
          "[encoded-effects][delete-blocks][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
      0x44,
      0x55,
      0x66,
      0x77,
      0x88,
      0x99,
  });

  const std::vector<std::uint8_t> expected{
      0x00,
      0x11,
      0x88,
      0x99,
  };

  delete_blocks(image, 2, 3, 58, ByteRange{2, 8});

  REQUIRE(image.data() == expected);
}

TEST_CASE("Block deletion supports ranges at buffer boundaries",
          "[encoded-effects][delete-blocks][range]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Range at beginning") {
    const std::vector<std::uint8_t> expected{
        0x22,
        0x33,
    };

    delete_blocks(image, 2, 1, 58, ByteRange{0, 2});

    REQUIRE(image.data() == expected);
  }

  SECTION("Range at end") {
    const std::vector<std::uint8_t> expected{
        0x00,
        0x11,
    };

    delete_blocks(image, 2, 1, 58, ByteRange{2, 4});

    REQUIRE(image.data() == expected);
  }
}

TEST_CASE("Explicit full range is equivalent to default deletion range",
          "[encoded-effects][delete-blocks][range]") {
  std::vector<std::uint8_t> bytes(256);

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<std::uint8_t>(i);
  }

  auto first = EncodedImage::create(bytes);
  auto second = EncodedImage::create(bytes);

  delete_blocks(first, 8, 20, 58);

  delete_blocks(second, 8, 20, 58, ByteRange{0, bytes.size()});

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Block deletion supports empty ranges with zero count",
          "[encoded-effects][delete-blocks][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Empty range at beginning") {
    delete_blocks(image, 1, 0, 58, ByteRange{0, 0});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range in middle") {
    delete_blocks(image, 1, 0, 58, ByteRange{1, 1});

    REQUIRE(image.data() == bytes);
  }

  SECTION("Empty range at end") {
    delete_blocks(image, 1, 0, 58, ByteRange{3, 3});

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Block deletion supports empty buffers with zero count",
          "[encoded-effects][delete-blocks]") {
  auto image = EncodedImage::create({});

  SECTION("Default range") {
    delete_blocks(image, 1, 0, 58);

    REQUIRE(image.data().empty());
  }

  SECTION("Explicit empty range") {
    delete_blocks(image, 1, 0, 58, ByteRange{0, 0});

    REQUIRE(image.data().empty());
  }
}

TEST_CASE("Block deletion rejects zero block size",
          "[encoded-effects][delete-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  REQUIRE_THROWS_AS(delete_blocks(image, 0, 1, 58), std::invalid_argument);
}

TEST_CASE("Block deletion rejects insufficient range capacity",
          "[encoded-effects][delete-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Block size exceeds buffer size") {
    REQUIRE_THROWS_AS(delete_blocks(image, 5, 1, 58), std::invalid_argument);
  }

  SECTION("Block size exceeds explicit range size") {
    REQUIRE_THROWS_AS(delete_blocks(image, 3, 1, 58, ByteRange{1, 3}),
                      std::invalid_argument);
  }

  SECTION("Total deletion size exceeds buffer size") {
    REQUIRE_THROWS_AS(delete_blocks(image, 2, 3, 58), std::invalid_argument);
  }

  SECTION("Total deletion size exceeds explicit range size") {
    REQUIRE_THROWS_AS(delete_blocks(image, 2, 2, 58, ByteRange{1, 3}),
                      std::invalid_argument);
  }

  SECTION("Empty range") {
    REQUIRE_THROWS_AS(delete_blocks(image, 1, 1, 58, ByteRange{2, 2}),
                      std::invalid_argument);
  }

  SECTION("Maximum representable block size") {
    REQUIRE_THROWS_AS(
        delete_blocks(image, std::numeric_limits<std::size_t>::max(), 1, 58),
        std::invalid_argument);
  }
}

TEST_CASE("Block deletion rejects empty buffers with nonzero count",
          "[encoded-effects][delete-blocks][validation]") {
  auto image = EncodedImage::create({});

  REQUIRE_THROWS_AS(delete_blocks(image, 1, 1, 58), std::invalid_argument);
}

TEST_CASE("Block deletion rejects reversed ranges",
          "[encoded-effects][delete-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  REQUIRE_THROWS_AS(delete_blocks(image, 1, 1, 58, ByteRange{3, 1}),
                    std::invalid_argument);
}

TEST_CASE("Block deletion rejects out-of-bounds ranges",
          "[encoded-effects][delete-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("End exceeds buffer size") {
    REQUIRE_THROWS_AS(delete_blocks(image, 1, 1, 58, ByteRange{0, 5}),
                      std::out_of_range);
  }

  SECTION("Entire range exceeds buffer size") {
    REQUIRE_THROWS_AS(delete_blocks(image, 1, 1, 58, ByteRange{5, 7}),
                      std::out_of_range);
  }

  SECTION("Empty range exceeds buffer size") {
    REQUIRE_THROWS_AS(delete_blocks(image, 1, 1, 58, ByteRange{5, 5}),
                      std::out_of_range);
  }

  SECTION("Maximum representable range endpoint") {
    REQUIRE_THROWS_AS(
        delete_blocks(image, 1, 1, 58,
                      ByteRange{0, std::numeric_limits<std::size_t>::max()}),
        std::out_of_range);
  }
}

TEST_CASE("Block deletion rejects overflowing deletion sizes",
          "[encoded-effects][delete-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Maximum representable count") {
    REQUIRE_THROWS_AS(
        delete_blocks(image, 1, std::numeric_limits<std::size_t>::max(), 58),
        std::invalid_argument);
  }

  SECTION("Count would overflow multiplication") {
    const auto count = std::numeric_limits<std::size_t>::max() / 2 + 1;

    REQUIRE_THROWS_AS(delete_blocks(image, 2, count, 58),
                      std::invalid_argument);
  }

  SECTION("Block size would overflow multiplication") {
    const auto block_size = std::numeric_limits<std::size_t>::max() / 2 + 1;

    REQUIRE_THROWS_AS(delete_blocks(image, block_size, 2, 58),
                      std::invalid_argument);
  }

  SECTION("Maximum block size and count") {
    const auto maximum = std::numeric_limits<std::size_t>::max();

    REQUIRE_THROWS_AS(delete_blocks(image, maximum, maximum, 58),
                      std::invalid_argument);
  }
}

TEST_CASE("Block deletion validates arguments before zero count return",
          "[encoded-effects][delete-blocks][validation]") {
  auto image = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  SECTION("Zero block size") {
    REQUIRE_THROWS_AS(delete_blocks(image, 0, 0, 58), std::invalid_argument);
  }

  SECTION("Reversed range") {
    REQUIRE_THROWS_AS(delete_blocks(image, 1, 0, 58, ByteRange{3, 1}),
                      std::invalid_argument);
  }

  SECTION("Out-of-bounds range") {
    REQUIRE_THROWS_AS(delete_blocks(image, 1, 0, 58, ByteRange{0, 5}),
                      std::out_of_range);
  }
}

TEST_CASE("Block deletion skips capacity validation with zero count",
          "[encoded-effects][delete-blocks][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Block size exceeds range capacity") {
    delete_blocks(image, 100, 0, 58);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Maximum representable block size") {
    delete_blocks(image, std::numeric_limits<std::size_t>::max(), 0, 58);

    REQUIRE(image.data() == bytes);
  }
}

TEST_CASE("Block deletion leaves data unchanged on validation failure",
          "[encoded-effects][delete-blocks][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  auto image = EncodedImage::create(bytes);

  SECTION("Zero block size") {
    REQUIRE_THROWS_AS(delete_blocks(image, 0, 1, 58), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Insufficient capacity") {
    REQUIRE_THROWS_AS(delete_blocks(image, 5, 1, 58), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Excessive deletion count") {
    REQUIRE_THROWS_AS(delete_blocks(image, 2, 3, 58), std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Excessive deletion count within explicit range") {
    REQUIRE_THROWS_AS(delete_blocks(image, 1, 3, 58, ByteRange{1, 3}),
                      std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Reversed range") {
    REQUIRE_THROWS_AS(delete_blocks(image, 1, 1, 58, ByteRange{3, 1}),
                      std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Out-of-bounds range") {
    REQUIRE_THROWS_AS(delete_blocks(image, 1, 1, 58, ByteRange{0, 5}),
                      std::out_of_range);

    REQUIRE(image.data() == bytes);
  }

  SECTION("Overflowing deletion size") {
    REQUIRE_THROWS_AS(
        delete_blocks(image, 2, std::numeric_limits<std::size_t>::max(), 58),
        std::invalid_argument);

    REQUIRE(image.data() == bytes);
  }
}
