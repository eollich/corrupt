#include "encoded_image.h"
#include "image.h"
#include "jpeg.h"
#include "jpeg_effects.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

using namespace corrupt;

namespace {

EncodedImage make_scan_image() {
  return EncodedImage::create({
      0xFF,
      0xD8,

      // APP0 segment.
      0xFF,
      0xE0,
      0x00,
      0x04,
      0xAA,
      0xBB,

      // SOS segment.
      0xFF,
      0xDA,
      0x00,
      0x02,

      // Scan data.
      0x11,
      0x22,
      0xFF,
      0x00,
      0x33,
      0xFF,
      0xD0,
      0x44,
      0xFF,
      0xFF,
      0xD1,
      0x55,

      // EOI.
      0xFF,
      0xD9,
  });
}

EncodedImage make_large_scan_image() {
  std::vector<std::uint8_t> data{
      0xFF, 0xD8, 0xFF, 0xDA, 0x00, 0x02,
  };

  for (std::size_t i = 0; i < 1024; ++i) {
    data.push_back(static_cast<std::uint8_t>(i % 255));
  }

  data.push_back(0xFF);
  data.push_back(0xD9);

  return EncodedImage::create(data);
}

EncodedImage make_multiple_scan_image() {
  return EncodedImage::create({
      0xFF,
      0xD8,

      // First scan.
      0xFF,
      0xDA,
      0x00,
      0x02,
      0x11,
      0x22,
      0x33,

      // Intermediate segment.
      0xFF,
      0xC4,
      0x00,
      0x04,
      0xAA,
      0xBB,

      // Second scan.
      0xFF,
      0xDA,
      0x00,
      0x02,
      0x44,
      0x55,
      0x66,

      0xFF,
      0xD9,
  });
}

EncodedImage make_real_jpeg() {
  constexpr int width = 32;
  constexpr int height = 32;

  std::vector<std::uint8_t> data;

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      data.push_back(static_cast<std::uint8_t>(x * 8));

      data.push_back(static_cast<std::uint8_t>(y * 8));

      data.push_back(static_cast<std::uint8_t>((x + y) * 4));

      data.push_back(255);
    }
  }

  return Image::create(width, height, data).encode(JpegEncoding{90});
}

void require_same_range(const ByteRange &first, const ByteRange &second) {
  REQUIRE(first.begin == second.begin);
  REQUIRE(first.end == second.end);
}

void require_same_structure(const EncodedImage &before,
                            const EncodedImage &after) {
  REQUIRE(before.data().size() == after.data().size());

  const auto first = parse_jpeg(before);
  const auto second = parse_jpeg(after);

  REQUIRE(first.segments.size() == second.segments.size());
  REQUIRE(first.scans.size() == second.scans.size());

  for (std::size_t i = 0; i < first.segments.size(); ++i) {
    const auto &a = first.segments[i];
    const auto &b = second.segments[i];

    REQUIRE(a.marker == b.marker);

    require_same_range(a.range, b.range);
    require_same_range(a.payload, b.payload);
  }

  for (std::size_t i = 0; i < first.scans.size(); ++i) {
    const auto &a = first.scans[i];
    const auto &b = second.scans[i];

    require_same_range(a.header, b.header);
    require_same_range(a.data, b.data);
  }
}

void require_protected_bytes(const EncodedImage &before,
                             const EncodedImage &after) {
  REQUIRE(before.data().size() == after.data().size());

  const auto structure = parse_jpeg(before);

  const auto &original = before.data();
  const auto &modified = after.data();

  // Every byte starts as protected.
  std::vector<bool> eligible(original.size(), false);

  for (const auto &scan : structure.scans) {
    auto offset = scan.data.begin;

    while (offset < scan.data.end) {
      if (original[offset] == 0xFF) {
        while (offset < scan.data.end && original[offset] == 0xFF) {
          ++offset;
        }

        if (offset < scan.data.end) {
          ++offset;
        }

        continue;
      }

      eligible[offset] = true;
      ++offset;
    }
  }

  for (std::size_t i = 0; i < original.size(); ++i) {
    if (eligible[i]) {
      REQUIRE(modified[i] != 0xFF);
    } else {
      REQUIRE(modified[i] == original[i]);
    }
  }
}

} // namespace

// ============================================================
// JPEG bit flipping: probability and basic behavior
// ============================================================

TEST_CASE("JPEG bit flipping with zero probability preserves bytes",
          "[jpeg-effects][flip-jpeg-bits][probability]") {
  auto image = make_scan_image();
  const auto original = image.data();

  flip_jpeg_bits(image, 0.0, 58);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG bit flipping with probability one inverts eligible bytes",
          "[jpeg-effects][flip-jpeg-bits][probability]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0x22,
      0x33,
      0x44,

      0xFF,
      0xD9,
  });

  flip_jpeg_bits(image, 1.0, 58);

  const std::vector<std::uint8_t> expected{
      0xFF, 0xD8, 0xFF, 0xDA, 0x00, 0x02,

      0xEE, 0xDD, 0xCC, 0xBB,

      0xFF, 0xD9,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("JPEG bit flipping rejects mutations producing FF",
          "[jpeg-effects][flip-jpeg-bits][protection]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,

      0x00,
      0x01,
      0x00,
      0xFE,

      0xFF,
      0xD9,
  });

  flip_jpeg_bits(image, 1.0, 58);

  const std::vector<std::uint8_t> expected{
      0xFF, 0xD8, 0xFF, 0xDA, 0x00, 0x02,

      0x00, 0xFE, 0x00, 0x01,

      0xFF, 0xD9,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("JPEG bit flipping follows seeded per-bit decisions",
          "[jpeg-effects][flip-jpeg-bits][probability]") {
  auto image = make_large_scan_image();
  auto expected = image.data();

  const auto structure = parse_jpeg(image);
  const auto &range = structure.scans.front().data;

  std::mt19937 generator(58);
  std::bernoulli_distribution flip(0.25);

  for (auto i = range.begin; i < range.end; ++i) {
    auto value = expected[i];

    for (int bit = 0; bit < 8; ++bit) {
      if (flip(generator)) {
        value ^= static_cast<std::uint8_t>(1u << bit);
      }
    }

    if (value != 0xFF) {
      expected[i] = value;
    }
  }

  flip_jpeg_bits(image, 0.25, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("JPEG bit flipping changes eligible scan bytes",
          "[jpeg-effects][flip-jpeg-bits]") {
  auto image = make_large_scan_image();
  const auto original = image.data();

  flip_jpeg_bits(image, 0.25, 58);

  REQUIRE(image.data() != original);
}

TEST_CASE("JPEG bit flipping preserves buffer size",
          "[jpeg-effects][flip-jpeg-bits][invariants]") {
  auto image = make_large_scan_image();
  const auto size = image.data().size();

  flip_jpeg_bits(image, 0.5, 58);

  REQUIRE(image.data().size() == size);
}

// ============================================================
// JPEG bit flipping: structural protection
// ============================================================

TEST_CASE("JPEG bit flipping preserves headers and protected scan bytes",
          "[jpeg-effects][flip-jpeg-bits][protection]") {
  auto image = make_scan_image();

  flip_jpeg_bits(image, 1.0, 58);

  const std::vector<std::uint8_t> expected{
      0xFF, 0xD8,

      0xFF, 0xE0, 0x00, 0x04, 0xAA, 0xBB,

      0xFF, 0xDA, 0x00, 0x02,

      0xEE, 0xDD, 0xFF, 0x00, 0xCC, 0xFF, 0xD0, 0xBB, 0xFF, 0xFF, 0xD1, 0xAA,

      0xFF, 0xD9,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("JPEG bit flipping preserves all restart marker types",
          "[jpeg-effects][flip-jpeg-bits][restart]") {
  std::vector<std::uint8_t> data{
      0xFF, 0xD8, 0xFF, 0xDA, 0x00, 0x02,
  };

  for (int marker = 0xD0; marker <= 0xD7; ++marker) {
    data.push_back(0x11);
    data.push_back(0xFF);
    data.push_back(static_cast<std::uint8_t>(marker));
  }

  data.push_back(0xFF);
  data.push_back(0xD9);

  auto image = EncodedImage::create(data);

  flip_jpeg_bits(image, 1.0, 58);

  for (std::size_t i = 0; i < 8; ++i) {
    const auto offset = 6 + i * 3;

    REQUIRE(image.data()[offset] == 0xEE);
    REQUIRE(image.data()[offset + 1] == 0xFF);

    REQUIRE(image.data()[offset + 2] == static_cast<std::uint8_t>(0xD0 + i));
  }
}

TEST_CASE("JPEG bit flipping preserves consecutive stuffed bytes",
          "[jpeg-effects][flip-jpeg-bits][stuffing]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,

      0xFF,
      0x00,
      0xFF,
      0x00,
      0xFF,
      0x00,

      0xFF,
      0xD9,
  });

  const auto original = image.data();

  flip_jpeg_bits(image, 1.0, 58);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG bit flipping preserves terminating marker fill bytes",
          "[jpeg-effects][flip-jpeg-bits][fill]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0x22,

      0xFF,
      0xFF,
      0xFF,
      0xD9,
  });

  const auto before = image;

  flip_jpeg_bits(image, 1.0, 58);

  REQUIRE(image.data()[6] == 0xEE);
  REQUIRE(image.data()[7] == 0xDD);

  require_protected_bytes(before, image);
  require_same_structure(before, image);
}

TEST_CASE("JPEG bit flipping preserves bytes after EOI",
          "[jpeg-effects][flip-jpeg-bits][protection]") {
  auto image = make_scan_image();

  image.data().insert(image.data().end(), {0x11, 0x22, 0xFF, 0xD8});

  const auto before = image;

  flip_jpeg_bits(image, 1.0, 58);

  require_protected_bytes(before, image);
}

TEST_CASE("JPEG bit flipping preserves JPEG structure",
          "[jpeg-effects][flip-jpeg-bits][invariants]") {
  auto image = make_scan_image();
  const auto before = image;

  flip_jpeg_bits(image, 0.5, 58);

  require_same_structure(before, image);
  require_protected_bytes(before, image);
}

// ============================================================
// JPEG bit flipping: reproducibility
// ============================================================

TEST_CASE("JPEG bit flipping is reproducible with the same seed",
          "[jpeg-effects][flip-jpeg-bits][reproducibility]") {
  auto first = make_large_scan_image();
  auto second = first;

  flip_jpeg_bits(first, 0.25, 58);
  flip_jpeg_bits(second, 0.25, 58);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("JPEG bit flipping produces different results with different seeds",
          "[jpeg-effects][flip-jpeg-bits][reproducibility]") {
  auto first = make_large_scan_image();
  auto second = first;

  flip_jpeg_bits(first, 0.25, 58);
  flip_jpeg_bits(second, 0.25, 123);

  REQUIRE(first.data() != second.data());
}

TEST_CASE("JPEG bit flipping with probability one is seed independent",
          "[jpeg-effects][flip-jpeg-bits][reproducibility]") {
  auto first = make_large_scan_image();
  auto second = first;

  flip_jpeg_bits(first, 1.0, 58);
  flip_jpeg_bits(second, 1.0, 123);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("JPEG bit flipping twice with probability one restores bytes",
          "[jpeg-effects][flip-jpeg-bits]") {
  auto image = make_large_scan_image();
  const auto original = image.data();

  flip_jpeg_bits(image, 1.0, 58);
  flip_jpeg_bits(image, 1.0, 58);

  REQUIRE(image.data() == original);
}

// ============================================================
// JPEG bit flipping: multiple and empty scans
// ============================================================

TEST_CASE("JPEG bit flipping modifies every scan",
          "[jpeg-effects][flip-jpeg-bits][multiple]") {
  auto image = make_multiple_scan_image();
  const auto before = image;

  flip_jpeg_bits(image, 1.0, 58);

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 2);

  const auto &first = structure.scans[0].data;
  const auto &second = structure.scans[1].data;

  REQUIRE(image.data()[first.begin] == 0xEE);
  REQUIRE(image.data()[first.begin + 1] == 0xDD);
  REQUIRE(image.data()[first.begin + 2] == 0xCC);

  REQUIRE(image.data()[second.begin] == 0xBB);
  REQUIRE(image.data()[second.begin + 1] == 0xAA);
  REQUIRE(image.data()[second.begin + 2] == 0x99);

  require_same_structure(before, image);
  require_protected_bytes(before, image);
}

TEST_CASE("JPEG bit flipping preserves images without scans",
          "[jpeg-effects][flip-jpeg-bits][empty]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xD9,
  });

  const auto original = image.data();

  flip_jpeg_bits(image, 1.0, 58);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG bit flipping handles empty scans",
          "[jpeg-effects][flip-jpeg-bits][empty]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,
      0xFF,
      0xD9,
  });

  const auto original = image.data();

  flip_jpeg_bits(image, 1.0, 58);

  REQUIRE(image.data() == original);
}

// ============================================================
// JPEG bit flipping: validation
// ============================================================

TEST_CASE("JPEG bit flipping rejects invalid probabilities",
          "[jpeg-effects][flip-jpeg-bits][validation]") {
  auto image = make_scan_image();
  const auto original = image.data();

  for (const double probability : {
           -0.01,
           1.01,
           std::numeric_limits<double>::quiet_NaN(),
           std::numeric_limits<double>::infinity(),
           -std::numeric_limits<double>::infinity(),
       }) {
    REQUIRE_THROWS_AS(flip_jpeg_bits(image, probability, 58),
                      std::invalid_argument);

    REQUIRE(image.data() == original);
  }
}

TEST_CASE("JPEG bit flipping rejects invalid signatures",
          "[jpeg-effects][flip-jpeg-bits][validation]") {
  auto image = EncodedImage::create({
      0x11,
      0x22,
      0x33,
  });

  const auto original = image.data();

  REQUIRE_THROWS_AS(flip_jpeg_bits(image, 0.5, 58), std::invalid_argument);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG bit flipping rejects empty encoded images",
          "[jpeg-effects][flip-jpeg-bits][validation]") {
  auto image = EncodedImage::create({});

  REQUIRE_THROWS_AS(flip_jpeg_bits(image, 0.5, 58), std::invalid_argument);

  REQUIRE(image.data().empty());
}

TEST_CASE("JPEG bit flipping rejects malformed JPEGs before mutation",
          "[jpeg-effects][flip-jpeg-bits][validation]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0x22,
      0xFF,
  });

  const auto original = image.data();

  REQUIRE_THROWS_AS(flip_jpeg_bits(image, 1.0, 58), std::runtime_error);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG bit flipping validates structure at zero probability",
          "[jpeg-effects][flip-jpeg-bits][validation]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
  });

  REQUIRE_THROWS_AS(flip_jpeg_bits(image, 0.0, 58), std::runtime_error);
}

TEST_CASE("JPEG bit flipping does not modify earlier scans if parsing fails",
          "[jpeg-effects][flip-jpeg-bits][validation]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,
      0x11,
      0x22,

      0xFF,
      0xDA,
      0x00,
      0x02,
      0x33,
      0x44,
  });

  const auto original = image.data();

  REQUIRE_THROWS_AS(flip_jpeg_bits(image, 1.0, 58), std::runtime_error);

  REQUIRE(image.data() == original);
}

// ============================================================
// JPEG byte replacement: probability and basic behavior
// ============================================================

TEST_CASE("JPEG byte replacement with zero probability preserves bytes",
          "[jpeg-effects][replace-jpeg-bytes][probability]") {
  auto image = make_scan_image();
  const auto original = image.data();

  replace_jpeg_bytes(image, 0.0, 58);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG byte replacement follows seeded per-byte decisions",
          "[jpeg-effects][replace-jpeg-bytes][probability]") {
  auto image = make_large_scan_image();
  auto expected = image.data();

  const auto structure = parse_jpeg(image);
  const auto &range = structure.scans.front().data;

  std::mt19937 generator(58);
  std::bernoulli_distribution replace(0.25);
  std::uniform_int_distribution<int> byte(0, 254);

  for (auto i = range.begin; i < range.end; ++i) {
    if (replace(generator)) {
      expected[i] = static_cast<std::uint8_t>(byte(generator));
    }
  }

  replace_jpeg_bytes(image, 0.25, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE(
    "JPEG byte replacement with probability one selects every eligible byte",
    "[jpeg-effects][replace-jpeg-bytes][probability]") {
  auto image = make_large_scan_image();
  auto expected = image.data();

  const auto structure = parse_jpeg(image);
  const auto &range = structure.scans.front().data;

  std::mt19937 generator(58);
  std::bernoulli_distribution replace(1.0);
  std::uniform_int_distribution<int> byte(0, 254);

  for (auto i = range.begin; i < range.end; ++i) {
    REQUIRE(replace(generator));

    expected[i] = static_cast<std::uint8_t>(byte(generator));
  }

  replace_jpeg_bytes(image, 1.0, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("JPEG byte replacement changes eligible scan bytes",
          "[jpeg-effects][replace-jpeg-bytes]") {
  auto image = make_large_scan_image();
  const auto original = image.data();

  replace_jpeg_bytes(image, 0.5, 58);

  REQUIRE(image.data() != original);
}

TEST_CASE("JPEG byte replacement never introduces FF bytes",
          "[jpeg-effects][replace-jpeg-bytes][protection]") {
  auto image = make_large_scan_image();

  const auto structure = parse_jpeg(image);
  const auto &range = structure.scans.front().data;

  replace_jpeg_bytes(image, 1.0, 58);

  for (auto i = range.begin; i < range.end; ++i) {
    REQUIRE(image.data()[i] != 0xFF);
  }
}

TEST_CASE("JPEG byte replacement preserves buffer size",
          "[jpeg-effects][replace-jpeg-bytes][invariants]") {
  auto image = make_large_scan_image();
  const auto size = image.data().size();

  replace_jpeg_bytes(image, 1.0, 58);

  REQUIRE(image.data().size() == size);
}

// ============================================================
// JPEG byte replacement: structural protection
// ============================================================

TEST_CASE("JPEG byte replacement preserves headers and protected scan bytes",
          "[jpeg-effects][replace-jpeg-bytes][protection]") {
  auto image = make_scan_image();
  const auto before = image;

  replace_jpeg_bytes(image, 1.0, 58);

  require_protected_bytes(before, image);
  require_same_structure(before, image);
}

TEST_CASE(
    "JPEG byte replacement skips protected bytes without consuming randomness",
    "[jpeg-effects][replace-jpeg-bytes][protection]") {
  auto image = make_scan_image();
  auto expected = image.data();

  // Ordinary scan byte offsets in make_scan_image().
  const std::vector<std::size_t> eligible{
      12, 13, 16, 19, 23,
  };

  std::mt19937 generator(58);
  std::bernoulli_distribution replace(1.0);
  std::uniform_int_distribution<int> byte(0, 254);

  for (const auto offset : eligible) {
    REQUIRE(replace(generator));

    expected[offset] = static_cast<std::uint8_t>(byte(generator));
  }

  replace_jpeg_bytes(image, 1.0, 58);

  REQUIRE(image.data() == expected);
}

TEST_CASE("JPEG byte replacement preserves all restart marker types",
          "[jpeg-effects][replace-jpeg-bytes][restart]") {
  std::vector<std::uint8_t> data{
      0xFF, 0xD8, 0xFF, 0xDA, 0x00, 0x02,
  };

  for (int marker = 0xD0; marker <= 0xD7; ++marker) {
    data.push_back(0x11);
    data.push_back(0xFF);
    data.push_back(static_cast<std::uint8_t>(marker));
  }

  data.push_back(0xFF);
  data.push_back(0xD9);

  auto image = EncodedImage::create(data);
  const auto before = image;

  replace_jpeg_bytes(image, 1.0, 58);

  for (std::size_t i = 0; i < 8; ++i) {
    const auto offset = 6 + i * 3;

    REQUIRE(image.data()[offset + 1] == 0xFF);

    REQUIRE(image.data()[offset + 2] == static_cast<std::uint8_t>(0xD0 + i));
  }

  require_same_structure(before, image);
}

TEST_CASE("JPEG byte replacement preserves consecutive stuffed bytes",
          "[jpeg-effects][replace-jpeg-bytes][stuffing]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,

      0xFF,
      0x00,
      0xFF,
      0x00,
      0xFF,
      0x00,

      0xFF,
      0xD9,
  });

  const auto original = image.data();

  replace_jpeg_bytes(image, 1.0, 58);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG byte replacement preserves terminating marker fill bytes",
          "[jpeg-effects][replace-jpeg-bytes][fill]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0x22,

      0xFF,
      0xFF,
      0xFF,
      0xD9,
  });

  const auto before = image;

  replace_jpeg_bytes(image, 1.0, 58);

  require_protected_bytes(before, image);
  require_same_structure(before, image);
}

TEST_CASE("JPEG byte replacement preserves bytes after EOI",
          "[jpeg-effects][replace-jpeg-bytes][protection]") {
  auto image = make_scan_image();

  image.data().insert(image.data().end(), {0x11, 0x22, 0xFF, 0xD8});

  const auto before = image;

  replace_jpeg_bytes(image, 1.0, 58);

  require_protected_bytes(before, image);
}

// ============================================================
// JPEG byte replacement: reproducibility
// ============================================================

TEST_CASE("JPEG byte replacement is reproducible with the same seed",
          "[jpeg-effects][replace-jpeg-bytes][reproducibility]") {
  auto first = make_large_scan_image();
  auto second = first;

  replace_jpeg_bytes(first, 0.25, 58);
  replace_jpeg_bytes(second, 0.25, 58);

  REQUIRE(first.data() == second.data());
}

TEST_CASE(
    "JPEG byte replacement produces different results with different seeds",
    "[jpeg-effects][replace-jpeg-bytes][reproducibility]") {
  auto first = make_large_scan_image();
  auto second = first;

  replace_jpeg_bytes(first, 0.25, 58);
  replace_jpeg_bytes(second, 0.25, 123);

  REQUIRE(first.data() != second.data());
}

TEST_CASE("JPEG byte replacement remains seed dependent at probability one",
          "[jpeg-effects][replace-jpeg-bytes][reproducibility]") {
  auto first = make_large_scan_image();
  auto second = first;

  replace_jpeg_bytes(first, 1.0, 58);
  replace_jpeg_bytes(second, 1.0, 123);

  REQUIRE(first.data() != second.data());
}

// ============================================================
// JPEG byte replacement: multiple and empty scans
// ============================================================

TEST_CASE("JPEG byte replacement operates across all scans",
          "[jpeg-effects][replace-jpeg-bytes][multiple]") {
  auto image = make_multiple_scan_image();
  const auto before = image;
  auto expected = image.data();

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 2);

  std::mt19937 generator(58);
  std::bernoulli_distribution replace(1.0);
  std::uniform_int_distribution<int> byte(0, 254);

  for (const auto &scan : structure.scans) {
    for (auto i = scan.data.begin; i < scan.data.end; ++i) {
      REQUIRE(replace(generator));

      expected[i] = static_cast<std::uint8_t>(byte(generator));
    }
  }

  replace_jpeg_bytes(image, 1.0, 58);

  REQUIRE(image.data() == expected);

  require_same_structure(before, image);
  require_protected_bytes(before, image);
}

TEST_CASE("JPEG byte replacement preserves images without scans",
          "[jpeg-effects][replace-jpeg-bytes][empty]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xD9,
  });

  const auto original = image.data();

  replace_jpeg_bytes(image, 1.0, 58);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG byte replacement handles empty scans",
          "[jpeg-effects][replace-jpeg-bytes][empty]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,
      0xFF,
      0xD9,
  });

  const auto original = image.data();

  replace_jpeg_bytes(image, 1.0, 58);

  REQUIRE(image.data() == original);
}

// ============================================================
// JPEG byte replacement: validation
// ============================================================

TEST_CASE("JPEG byte replacement rejects invalid probabilities",
          "[jpeg-effects][replace-jpeg-bytes][validation]") {
  auto image = make_scan_image();
  const auto original = image.data();

  for (const double probability : {
           -0.01,
           1.01,
           std::numeric_limits<double>::quiet_NaN(),
           std::numeric_limits<double>::infinity(),
           -std::numeric_limits<double>::infinity(),
       }) {
    REQUIRE_THROWS_AS(replace_jpeg_bytes(image, probability, 58),
                      std::invalid_argument);

    REQUIRE(image.data() == original);
  }
}

TEST_CASE("JPEG byte replacement rejects invalid signatures",
          "[jpeg-effects][replace-jpeg-bytes][validation]") {
  auto image = EncodedImage::create({
      0x11,
      0x22,
      0x33,
  });

  const auto original = image.data();

  REQUIRE_THROWS_AS(replace_jpeg_bytes(image, 0.5, 58), std::invalid_argument);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG byte replacement rejects empty encoded images",
          "[jpeg-effects][replace-jpeg-bytes][validation]") {
  auto image = EncodedImage::create({});

  REQUIRE_THROWS_AS(replace_jpeg_bytes(image, 0.5, 58), std::invalid_argument);

  REQUIRE(image.data().empty());
}

TEST_CASE("JPEG byte replacement rejects malformed JPEGs before mutation",
          "[jpeg-effects][replace-jpeg-bytes][validation]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0x22,
      0xFF,
  });

  const auto original = image.data();

  REQUIRE_THROWS_AS(replace_jpeg_bytes(image, 1.0, 58), std::runtime_error);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG byte replacement validates structure at zero probability",
          "[jpeg-effects][replace-jpeg-bytes][validation]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,
  });

  REQUIRE_THROWS_AS(replace_jpeg_bytes(image, 0.0, 58), std::runtime_error);
}

TEST_CASE(
    "JPEG byte replacement does not modify earlier scans if parsing fails",
    "[jpeg-effects][replace-jpeg-bytes][validation]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,
      0x11,
      0x22,

      0xFF,
      0xDA,
      0x00,
      0x02,
      0x33,
      0x44,
  });

  const auto original = image.data();

  REQUIRE_THROWS_AS(replace_jpeg_bytes(image, 1.0, 58), std::runtime_error);

  REQUIRE(image.data() == original);
}

// ============================================================
// Real JPEG integration
// ============================================================

TEST_CASE("JPEG bit flipping preserves real JPEG structure",
          "[jpeg-effects][flip-jpeg-bits][integration]") {
  auto image = make_real_jpeg();
  const auto before = image;

  flip_jpeg_bits(image, 0.1, 58);

  REQUIRE(is_jpeg(image));
  REQUIRE(image.data() != before.data());

  require_same_structure(before, image);
  require_protected_bytes(before, image);
}

TEST_CASE("JPEG byte replacement preserves real JPEG structure",
          "[jpeg-effects][replace-jpeg-bytes][integration]") {
  auto image = make_real_jpeg();
  const auto before = image;

  replace_jpeg_bytes(image, 0.5, 58);

  REQUIRE(is_jpeg(image));
  REQUIRE(image.data() != before.data());

  require_same_structure(before, image);
  require_protected_bytes(before, image);
}

TEST_CASE(
    "JPEG bit flipping preserves real JPEG structure at maximum probability",
    "[jpeg-effects][flip-jpeg-bits][integration]") {
  auto image = make_real_jpeg();
  const auto before = image;

  flip_jpeg_bits(image, 1.0, 58);

  require_same_structure(before, image);
  require_protected_bytes(before, image);
}

TEST_CASE("JPEG byte replacement preserves real JPEG structure at maximum "
          "probability",
          "[jpeg-effects][replace-jpeg-bytes][integration]") {
  auto image = make_real_jpeg();
  const auto before = image;

  replace_jpeg_bytes(image, 1.0, 58);

  require_same_structure(before, image);
  require_protected_bytes(before, image);
}

TEST_CASE("Zero probability JPEG effects preserve decodable image data",
          "[jpeg-effects][integration][probability]") {
  auto image = make_real_jpeg();

  const auto original = image.data();
  const auto before = image.decode();

  flip_jpeg_bits(image, 0.0, 58);
  replace_jpeg_bytes(image, 0.0, 58);

  const auto after = image.decode();

  REQUIRE(image.data() == original);
  REQUIRE(after.width() == before.width());
  REQUIRE(after.height() == before.height());
  REQUIRE(after.data() == before.data());
}

TEST_CASE("JPEG bit flipping rejects real PNG images",
          "[jpeg-effects][flip-jpeg-bits][integration][validation]") {
  auto image = Image::create(1, 1, {100, 150, 200, 255}).encode(PngEncoding{});

  const auto original = image.data();

  REQUIRE_THROWS_AS(flip_jpeg_bits(image, 0.5, 58), std::invalid_argument);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG byte replacement rejects real PNG images",
          "[jpeg-effects][replace-jpeg-bytes][integration][validation]") {
  auto image = Image::create(1, 1, {100, 150, 200, 255}).encode(PngEncoding{});

  const auto original = image.data();

  REQUIRE_THROWS_AS(replace_jpeg_bytes(image, 0.5, 58), std::invalid_argument);

  REQUIRE(image.data() == original);
}

// ============================================================
// Effect composition
// ============================================================

TEST_CASE("JPEG bit flipping and byte replacement can be composed",
          "[jpeg-effects][composition]") {
  auto image = make_real_jpeg();
  const auto before = image;

  flip_jpeg_bits(image, 0.1, 58);
  replace_jpeg_bytes(image, 0.25, 58);

  REQUIRE(image.data() != before.data());

  require_same_structure(before, image);
  require_protected_bytes(before, image);
}

TEST_CASE("JPEG effects can be composed in reverse order",
          "[jpeg-effects][composition]") {
  auto image = make_real_jpeg();
  const auto before = image;

  replace_jpeg_bytes(image, 0.25, 58);
  flip_jpeg_bits(image, 0.1, 58);

  REQUIRE(image.data() != before.data());

  require_same_structure(before, image);
  require_protected_bytes(before, image);
}

TEST_CASE("Composed JPEG effects are reproducible",
          "[jpeg-effects][composition][reproducibility]") {
  auto first = make_real_jpeg();
  auto second = first;

  flip_jpeg_bits(first, 0.1, 58);
  replace_jpeg_bytes(first, 0.25, 123);

  flip_jpeg_bits(second, 0.1, 58);
  replace_jpeg_bytes(second, 0.25, 123);

  REQUIRE(first.data() == second.data());
}

TEST_CASE("Repeated JPEG effects preserve structural invariants",
          "[jpeg-effects][composition][invariants]") {
  auto image = make_real_jpeg();
  const auto before = image;

  for (int i = 0; i < 10; ++i) {
    flip_jpeg_bits(image, 0.25, 58);
    replace_jpeg_bytes(image, 0.5, 123);

    require_same_structure(before, image);
    require_protected_bytes(before, image);
  }
}
