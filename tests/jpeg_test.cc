#include "encoded_image.h"
#include "image.h"
#include "jpeg.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

using namespace corrupt;

namespace {

void require_range(const ByteRange &range, std::size_t begin, std::size_t end) {
  REQUIRE(range.begin == begin);
  REQUIRE(range.end == end);
}

void require_segment(const JpegSegment &segment, JpegMarker marker,
                     std::size_t begin, std::size_t end,
                     std::size_t payload_begin, std::size_t payload_end) {
  REQUIRE(segment.marker == marker);

  require_range(segment.range, begin, end);
  require_range(segment.payload, payload_begin, payload_end);
}

Image make_image() {
  constexpr int width = 16;
  constexpr int height = 16;

  std::vector<std::uint8_t> data;

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      data.push_back(static_cast<std::uint8_t>(x * 16));
      data.push_back(static_cast<std::uint8_t>(y * 16));
      data.push_back(static_cast<std::uint8_t>((x + y) * 8));
      data.push_back(255);
    }
  }

  return Image::create(width, height, data);
}

} // namespace

// ============================================================
// Signature detection
// ============================================================

TEST_CASE("JPEG signature is recognized", "[jpeg][signature]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xD9,
  });

  REQUIRE(is_jpeg(image));
}

TEST_CASE("JPEG signature detection accepts SOI alone", "[jpeg][signature]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
  });

  REQUIRE(is_jpeg(image));
}

TEST_CASE("JPEG signature detection rejects empty buffers",
          "[jpeg][signature]") {
  const auto image = EncodedImage::create({});

  REQUIRE_FALSE(is_jpeg(image));
}

TEST_CASE("JPEG signature detection rejects single-byte buffers",
          "[jpeg][signature]") {
  const auto image = EncodedImage::create({
      0xFF,
  });

  REQUIRE_FALSE(is_jpeg(image));
}

TEST_CASE("JPEG signature detection rejects invalid signatures",
          "[jpeg][signature]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD9,
  });

  REQUIRE_FALSE(is_jpeg(image));
}

TEST_CASE("JPEG signature detection rejects PNG signatures",
          "[jpeg][signature]") {
  const auto image = EncodedImage::create({
      0x89,
      0x50,
      0x4E,
      0x47,
      0x0D,
      0x0A,
      0x1A,
      0x0A,
  });

  REQUIRE_FALSE(is_jpeg(image));
}

TEST_CASE("JPEG signature must appear at beginning of buffer",
          "[jpeg][signature]") {
  const auto image = EncodedImage::create({
      0x00,
      0xFF,
      0xD8,
      0xFF,
      0xD9,
  });

  REQUIRE_FALSE(is_jpeg(image));
}

// ============================================================
// Segment parsing
// ============================================================

TEST_CASE("JPEG parser handles minimal marker structure", "[jpeg][segments]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 2);
  REQUIRE(structure.scans.empty());

  require_segment(structure.segments[0], JpegMarker::SOI, 0, 2, 2, 2);

  require_segment(structure.segments[1], JpegMarker::EOI, 2, 4, 4, 4);
}

TEST_CASE("JPEG parser identifies length-prefixed segments",
          "[jpeg][segments]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDB,
      0x00,
      0x05,
      0xA1,
      0xB2,
      0xC3,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 3);

  require_segment(structure.segments[1], JpegMarker::DQT, 2, 9, 6, 9);

  require_segment(structure.segments[2], JpegMarker::EOI, 9, 11, 11, 11);
}

TEST_CASE("JPEG parser handles multiple length-prefixed segments",
          "[jpeg][segments]") {
  const auto image = EncodedImage::create({
      0xFF, 0xD8,

      0xFF, 0xE0, 0x00, 0x04, 0x11, 0x22,

      0xFF, 0xDB, 0x00, 0x05, 0x33, 0x44, 0x55,

      0xFF, 0xC4, 0x00, 0x03, 0x66,

      0xFF, 0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 5);

  require_segment(structure.segments[1], JpegMarker::APP0, 2, 8, 6, 8);

  require_segment(structure.segments[2], JpegMarker::DQT, 8, 15, 12, 15);

  require_segment(structure.segments[3], JpegMarker::DHT, 15, 20, 19, 20);

  require_segment(structure.segments[4], JpegMarker::EOI, 20, 22, 22, 22);
}

TEST_CASE("JPEG parser handles empty segment payloads", "[jpeg][segments]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xFE,
      0x00,
      0x02,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 3);

  require_segment(structure.segments[1], JpegMarker::COM, 2, 6, 6, 6);
}

TEST_CASE("JPEG parser handles TEM standalone markers", "[jpeg][segments]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0x01,
      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 3);

  require_segment(structure.segments[1], JpegMarker::TEM, 2, 4, 4, 4);
}

TEST_CASE("JPEG parser ignores marker-like bytes inside payloads",
          "[jpeg][segments]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xE1,
      0x00,
      0x08,
      0xFF,
      0xD9,
      0xFF,
      0xDA,
      0xFF,
      0xD8,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 3);
  REQUIRE(structure.scans.empty());

  require_segment(structure.segments[1], JpegMarker::APP1, 2, 12, 6, 12);

  require_segment(structure.segments[2], JpegMarker::EOI, 12, 14, 14, 14);
}

TEST_CASE("JPEG parser reads big-endian segment lengths",
          "[jpeg][segments][length]") {
  std::vector<std::uint8_t> data{
      0xFF, 0xD8,

      0xFF, 0xE0, 0x01, 0x02,
  };

  // Length = 0x0102 = 258.
  // Payload size = 258 - 2 = 256.
  data.insert(data.end(), 256, 0xAB);

  data.push_back(0xFF);
  data.push_back(0xD9);

  const auto image = EncodedImage::create(data);
  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 3);

  require_segment(structure.segments[1], JpegMarker::APP0, 2, 262, 6, 262);

  require_segment(structure.segments[2], JpegMarker::EOI, 262, 264, 264, 264);
}

TEST_CASE("JPEG parser preserves unrecognized marker codes",
          "[jpeg][segments]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xF0,
      0x00,
      0x03,
      0xAB,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 3);

  REQUIRE(static_cast<std::uint8_t>(structure.segments[1].marker) == 0xF0);

  require_range(structure.segments[1].range, 2, 7);
  require_range(structure.segments[1].payload, 6, 7);
}

// ============================================================
// Marker fill bytes
// ============================================================

TEST_CASE("JPEG parser handles fill bytes before segments", "[jpeg][fill]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xFF,
      0xFF,
      0xDB,
      0x00,
      0x03,
      0xAB,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 3);

  require_segment(structure.segments[1], JpegMarker::DQT, 2, 9, 8, 9);
}

TEST_CASE("JPEG parser handles fill bytes before EOI", "[jpeg][fill]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xFF,
      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 2);

  require_segment(structure.segments[1], JpegMarker::EOI, 2, 6, 6, 6);
}

// ============================================================
// Scan parsing
// ============================================================

TEST_CASE("JPEG parser identifies scan header and data ranges",
          "[jpeg][scan]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x08,
      0x01,
      0x01,
      0x00,
      0x00,
      0x3F,
      0x00,

      0x11,
      0x22,
      0x33,
      0x44,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 3);
  REQUIRE(structure.scans.size() == 1);

  require_segment(structure.segments[1], JpegMarker::SOS, 2, 12, 6, 12);

  require_range(structure.scans[0].header, 2, 12);
  require_range(structure.scans[0].data, 12, 16);

  require_segment(structure.segments[2], JpegMarker::EOI, 16, 18, 18, 18);
}

TEST_CASE("JPEG parser handles empty scan data", "[jpeg][scan]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);

  require_range(structure.scans[0].header, 2, 6);
  require_range(structure.scans[0].data, 6, 6);
}

TEST_CASE("JPEG parser handles stuffed bytes inside scans",
          "[jpeg][scan][stuffing]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0xFF,
      0x00,
      0x22,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);
  REQUIRE(structure.segments.size() == 3);

  require_range(structure.scans[0].data, 6, 10);
}

TEST_CASE("JPEG parser handles consecutive stuffed bytes",
          "[jpeg][scan][stuffing]") {
  const auto image = EncodedImage::create({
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

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);

  require_range(structure.scans[0].data, 6, 12);
}

TEST_CASE("JPEG parser handles restart markers inside scans",
          "[jpeg][scan][restart]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0xFF,
      0xD0,
      0x22,
      0xFF,
      0xD1,
      0x33,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);
  REQUIRE(structure.segments.size() == 3);

  require_range(structure.scans[0].data, 6, 13);
}

TEST_CASE("JPEG parser handles all eight restart markers",
          "[jpeg][scan][restart]") {
  std::vector<std::uint8_t> data{
      0xFF, 0xD8,

      0xFF, 0xDA, 0x00, 0x02,
  };

  for (int marker = 0xD0; marker <= 0xD7; ++marker) {
    data.push_back(0xAB);
    data.push_back(0xFF);
    data.push_back(static_cast<std::uint8_t>(marker));
  }

  data.push_back(0xFF);
  data.push_back(0xD9);

  const auto image = EncodedImage::create(data);
  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);
  REQUIRE(structure.segments.size() == 3);

  require_range(structure.scans[0].data, 6, 30);
}

TEST_CASE("JPEG parser handles mixed scan bytes and restart markers",
          "[jpeg][scan][stuffing][restart]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0xFF,
      0x00,
      0x22,
      0xFF,
      0xD0,
      0x33,
      0xFF,
      0x00,
      0x44,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);

  require_range(structure.scans[0].data, 6, 16);
}

TEST_CASE("JPEG parser handles fill bytes before restart markers",
          "[jpeg][scan][fill][restart]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0xFF,
      0xFF,
      0xD0,
      0x22,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);

  require_range(structure.scans[0].data, 6, 11);
}

TEST_CASE("JPEG parser excludes terminating marker fill bytes from scan",
          "[jpeg][scan][fill]") {
  const auto image = EncodedImage::create({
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

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);

  require_range(structure.scans[0].data, 6, 8);

  require_segment(structure.segments[2], JpegMarker::EOI, 8, 12, 12, 12);
}

TEST_CASE("JPEG parser distinguishes stuffed marker-like data",
          "[jpeg][scan][stuffing]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0xFF,
      0x00,
      0xD9,
      0xFF,
      0x00,
      0xDA,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);
  REQUIRE(structure.segments.size() == 3);

  require_range(structure.scans[0].data, 6, 12);
}

// ============================================================
// Multiple scans
// ============================================================

TEST_CASE("JPEG parser handles consecutive scans", "[jpeg][scan][multiple]") {
  const auto image = EncodedImage::create({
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
      0x55,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 4);
  REQUIRE(structure.scans.size() == 2);

  require_range(structure.scans[0].header, 2, 6);
  require_range(structure.scans[0].data, 6, 8);

  require_range(structure.scans[1].header, 8, 12);
  require_range(structure.scans[1].data, 12, 15);
}

TEST_CASE("JPEG parser handles segments between scans",
          "[jpeg][scan][multiple]") {
  const auto image = EncodedImage::create({
      0xFF, 0xD8,

      0xFF, 0xDA, 0x00, 0x02, 0x11, 0x22,

      0xFF, 0xC4, 0x00, 0x04, 0xAA, 0xBB,

      0xFF, 0xDA, 0x00, 0x02, 0x33, 0x44,

      0xFF, 0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 5);
  REQUIRE(structure.scans.size() == 2);

  require_range(structure.scans[0].header, 2, 6);
  require_range(structure.scans[0].data, 6, 8);

  require_segment(structure.segments[2], JpegMarker::DHT, 8, 14, 12, 14);

  require_range(structure.scans[1].header, 14, 18);
  require_range(structure.scans[1].data, 18, 20);
}

TEST_CASE("JPEG parser handles progressive-like marker structures",
          "[jpeg][scan][multiple]") {
  const auto image = EncodedImage::create({
      0xFF, 0xD8,

      0xFF, 0xC2, 0x00, 0x02,

      0xFF, 0xDA, 0x00, 0x02, 0x11,

      0xFF, 0xDA, 0x00, 0x02, 0x22,

      0xFF, 0xDA, 0x00, 0x02, 0x33,

      0xFF, 0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 6);
  REQUIRE(structure.scans.size() == 3);

  REQUIRE(structure.segments[1].marker == JpegMarker::SOF2);

  require_range(structure.scans[0].data, 10, 11);
  require_range(structure.scans[1].data, 15, 16);
  require_range(structure.scans[2].data, 20, 21);
}

TEST_CASE("JPEG parser handles empty scans between nonempty scans",
          "[jpeg][scan][multiple]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,
      0x11,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0xFF,
      0xDA,
      0x00,
      0x02,
      0x22,

      0xFF,
      0xD9,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 3);

  require_range(structure.scans[0].data, 6, 7);
  require_range(structure.scans[1].data, 11, 11);
  require_range(structure.scans[2].data, 15, 16);
}

// ============================================================
// Invalid signatures and markers
// ============================================================

TEST_CASE("JPEG parser rejects empty buffers", "[jpeg][validation]") {
  const auto image = EncodedImage::create({});

  REQUIRE_THROWS_AS(parse_jpeg(image), std::invalid_argument);
}

TEST_CASE("JPEG parser rejects invalid signatures", "[jpeg][validation]") {
  const auto image = EncodedImage::create({
      0x11,
      0x22,
      0x33,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::invalid_argument);
}

TEST_CASE("JPEG parser rejects ordinary bytes outside scans",
          "[jpeg][validation]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xAB,
      0xFF,
      0xD9,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects stuffed bytes outside scans",
          "[jpeg][validation][stuffing]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0x00,
      0xFF,
      0xD9,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects duplicate SOI markers", "[jpeg][validation]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xD8,
      0xFF,
      0xD9,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects SOI markers encountered inside scans",
          "[jpeg][validation][scan]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,
      0xAB,

      0xFF,
      0xD8,
      0xFF,
      0xD9,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects restart markers outside scans",
          "[jpeg][validation][restart]") {
  for (int marker = 0xD0; marker <= 0xD7; ++marker) {
    const auto image = EncodedImage::create({
        0xFF,
        0xD8,
        0xFF,
        static_cast<std::uint8_t>(marker),
        0xFF,
        0xD9,
    });

    REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
  }
}

TEST_CASE("JPEG parser rejects truncated markers",
          "[jpeg][validation][truncated]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects truncated marker fill sequences",
          "[jpeg][validation][truncated][fill]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xFF,
      0xFF,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

// ============================================================
// Invalid segment lengths
// ============================================================

TEST_CASE("JPEG parser rejects missing segment lengths",
          "[jpeg][validation][length]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDB,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects incomplete segment lengths",
          "[jpeg][validation][length]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xDB,
      0x00,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects zero segment lengths",
          "[jpeg][validation][length]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDB,
      0x00,
      0x00,

      0xFF,
      0xD9,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects segment lengths smaller than two",
          "[jpeg][validation][length]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDB,
      0x00,
      0x01,

      0xFF,
      0xD9,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects truncated segment payloads",
          "[jpeg][validation][length][truncated]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDB,
      0x00,
      0x08,
      0x11,
      0x22,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects excessive declared segment lengths",
          "[jpeg][validation][length]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDB,
      0xFF,
      0xFF,

      0xFF,
      0xD9,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects truncated SOS headers",
          "[jpeg][validation][scan][truncated]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x08,
      0x01,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

// ============================================================
// Invalid scan termination and missing EOI
// ============================================================

TEST_CASE("JPEG parser rejects missing EOI after SOI", "[jpeg][validation]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects missing EOI after segments",
          "[jpeg][validation]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xFE,
      0x00,
      0x03,
      0xAB,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects unterminated scans",
          "[jpeg][validation][scan]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0x22,
      0x33,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects scans ending in truncated markers",
          "[jpeg][validation][scan][truncated]") {
  const auto image = EncodedImage::create({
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

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects truncated fill sequences inside scans",
          "[jpeg][validation][scan][truncated][fill]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0xFF,
      0xFF,
      0xFF,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects scans ending after stuffed bytes",
          "[jpeg][validation][scan][stuffing]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0xFF,
      0x00,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects scans ending after restart markers",
          "[jpeg][validation][scan][restart]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0xFF,
      0xD0,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

TEST_CASE("JPEG parser rejects truncated second scans",
          "[jpeg][validation][scan][multiple]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,
      0x11,

      0xFF,
      0xDA,
      0x00,
      0x02,
      0x22,
  });

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);
}

// ============================================================
// Parser behavior and invariants
// ============================================================

TEST_CASE("JPEG parser ignores trailing bytes after EOI", "[jpeg][behavior]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,
      0xFF,
      0xD9,

      0x11,
      0x22,
      0x33,
      0xFF,
      0xD8,
  });

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.segments.size() == 2);
  REQUIRE(structure.scans.empty());

  require_range(structure.segments.back().range, 2, 4);
}

TEST_CASE("JPEG parser does not modify encoded bytes", "[jpeg][invariants]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0xFF,
      0x00,
      0x22,

      0xFF,
      0xD9,
  });

  const auto original = image.data();

  const auto structure = parse_jpeg(image);

  REQUIRE(structure.scans.size() == 1);
  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG parser preserves input after parsing failure",
          "[jpeg][invariants][validation]") {
  auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0xFF,
  });

  const auto original = image.data();

  REQUIRE_THROWS_AS(parse_jpeg(image), std::runtime_error);

  REQUIRE(image.data() == original);
}

TEST_CASE("JPEG parser produces consistent results across repeated calls",
          "[jpeg][invariants]") {
  const auto image = EncodedImage::create({
      0xFF,
      0xD8,

      0xFF,
      0xDA,
      0x00,
      0x02,

      0x11,
      0x22,

      0xFF,
      0xD9,
  });

  const auto first = parse_jpeg(image);
  const auto second = parse_jpeg(image);

  REQUIRE(first.segments.size() == second.segments.size());
  REQUIRE(first.scans.size() == second.scans.size());

  for (std::size_t i = 0; i < first.segments.size(); ++i) {
    const auto &a = first.segments[i];
    const auto &b = second.segments[i];

    REQUIRE(a.marker == b.marker);

    require_range(a.range, b.range.begin, b.range.end);
    require_range(a.payload, b.payload.begin, b.payload.end);
  }

  for (std::size_t i = 0; i < first.scans.size(); ++i) {
    const auto &a = first.scans[i];
    const auto &b = second.scans[i];

    require_range(a.header, b.header.begin, b.header.end);
    require_range(a.data, b.data.begin, b.data.end);
  }
}

// ============================================================
// Real JPEG integration
// ============================================================

TEST_CASE("JPEG parser recognizes images from JPEG encoder",
          "[jpeg][integration]") {
  const auto image = make_image();
  const auto encoded = image.encode(JpegEncoding{90});

  REQUIRE(is_jpeg(encoded));

  const auto structure = parse_jpeg(encoded);

  REQUIRE_FALSE(structure.segments.empty());
  REQUIRE_FALSE(structure.scans.empty());

  REQUIRE(structure.segments.front().marker == JpegMarker::SOI);

  REQUIRE(structure.segments.back().marker == JpegMarker::EOI);
}

TEST_CASE("JPEG parser identifies baseline encoder markers",
          "[jpeg][integration]") {
  const auto encoded = make_image().encode(JpegEncoding{90});
  const auto structure = parse_jpeg(encoded);

  const auto has_marker = [&structure](JpegMarker marker) {
    return std::any_of(structure.segments.begin(), structure.segments.end(),
                       [marker](const JpegSegment &segment) {
                         return segment.marker == marker;
                       });
  };

  REQUIRE(has_marker(JpegMarker::SOI));
  REQUIRE(has_marker(JpegMarker::SOF0));
  REQUIRE(has_marker(JpegMarker::DQT));
  REQUIRE(has_marker(JpegMarker::DHT));
  REQUIRE(has_marker(JpegMarker::SOS));
  REQUIRE(has_marker(JpegMarker::EOI));
}

TEST_CASE("JPEG parser identifies a nonempty baseline scan",
          "[jpeg][integration][scan]") {
  const auto encoded = make_image().encode(JpegEncoding{90});
  const auto structure = parse_jpeg(encoded);

  REQUIRE(structure.scans.size() == 1);

  const auto &scan = structure.scans.front();

  REQUIRE(scan.header.begin < scan.header.end);
  REQUIRE(scan.data.begin < scan.data.end);
  REQUIRE(scan.header.end == scan.data.begin);

  REQUIRE(scan.data.end == structure.segments.back().range.begin);
}

TEST_CASE("JPEG parser returns valid segment ranges for real JPEGs",
          "[jpeg][integration][invariants]") {
  const auto encoded = make_image().encode(JpegEncoding{90});
  const auto structure = parse_jpeg(encoded);

  const auto size = encoded.data().size();

  for (const auto &segment : structure.segments) {
    REQUIRE(segment.range.begin < segment.range.end);
    REQUIRE(segment.range.end <= size);

    REQUIRE(segment.payload.begin <= segment.payload.end);
    REQUIRE(segment.payload.begin >= segment.range.begin);
    REQUIRE(segment.payload.end <= segment.range.end);

    REQUIRE(encoded.data()[segment.range.begin] == 0xFF);
  }
}

TEST_CASE("JPEG parser returns valid scan ranges for real JPEGs",
          "[jpeg][integration][invariants][scan]") {
  const auto encoded = make_image().encode(JpegEncoding{90});
  const auto structure = parse_jpeg(encoded);

  const auto size = encoded.data().size();

  for (const auto &scan : structure.scans) {
    REQUIRE(scan.header.begin < scan.header.end);
    REQUIRE(scan.header.end <= size);

    REQUIRE(scan.data.begin <= scan.data.end);
    REQUIRE(scan.data.end <= size);

    REQUIRE(scan.header.end == scan.data.begin);
  }
}

TEST_CASE("JPEG parser preserves segment ordering",
          "[jpeg][integration][invariants]") {
  const auto encoded = make_image().encode(JpegEncoding{90});
  const auto structure = parse_jpeg(encoded);

  REQUIRE_FALSE(structure.segments.empty());

  for (std::size_t i = 1; i < structure.segments.size(); ++i) {
    REQUIRE(structure.segments[i - 1].range.end <=
            structure.segments[i].range.begin);
  }
}

TEST_CASE("JPEG parser associates scans with SOS segments",
          "[jpeg][integration][scan]") {
  const auto encoded = make_image().encode(JpegEncoding{90});
  const auto structure = parse_jpeg(encoded);

  std::size_t scan_index = 0;

  for (const auto &segment : structure.segments) {
    if (segment.marker != JpegMarker::SOS) {
      continue;
    }

    REQUIRE(scan_index < structure.scans.size());

    const auto &scan = structure.scans[scan_index];

    require_range(scan.header, segment.range.begin, segment.range.end);

    ++scan_index;
  }

  REQUIRE(scan_index == structure.scans.size());
}

TEST_CASE("JPEG parser handles different encoding qualities",
          "[jpeg][integration]") {
  const auto image = make_image();

  for (const int quality : {1, 25, 50, 90, 100}) {
    const auto encoded = image.encode(JpegEncoding{quality});
    const auto structure = parse_jpeg(encoded);

    REQUIRE(is_jpeg(encoded));
    REQUIRE_FALSE(structure.segments.empty());
    REQUIRE_FALSE(structure.scans.empty());

    REQUIRE(structure.segments.front().marker == JpegMarker::SOI);

    REQUIRE(structure.segments.back().marker == JpegMarker::EOI);
  }
}

TEST_CASE("JPEG parser handles single-pixel JPEGs", "[jpeg][integration]") {
  const auto image = Image::create(1, 1, {100, 150, 200, 255});

  const auto encoded = image.encode(JpegEncoding{90});
  const auto structure = parse_jpeg(encoded);

  REQUIRE(is_jpeg(encoded));
  REQUIRE(structure.scans.size() == 1);

  REQUIRE(structure.scans.front().data.begin <
          structure.scans.front().data.end);
}

TEST_CASE("JPEG parser rejects real PNG images",
          "[jpeg][integration][validation]") {
  const auto encoded = make_image().encode(PngEncoding{});

  REQUIRE_FALSE(is_jpeg(encoded));

  REQUIRE_THROWS_AS(parse_jpeg(encoded), std::invalid_argument);
}

TEST_CASE("JPEG parser preserves real JPEG bytes",
          "[jpeg][integration][invariants]") {
  auto encoded = make_image().encode(JpegEncoding{90});

  const auto original = encoded.data();
  const auto structure = parse_jpeg(encoded);

  REQUIRE_FALSE(structure.scans.empty());
  REQUIRE(encoded.data() == original);
}

TEST_CASE("JPEG remains decodable after structural parsing",
          "[jpeg][integration][invariants]") {
  const auto image = make_image();
  const auto encoded = image.encode(JpegEncoding{90});

  const auto before = encoded.decode();

  const auto structure = parse_jpeg(encoded);

  const auto after = encoded.decode();

  REQUIRE_FALSE(structure.scans.empty());

  REQUIRE(after.width() == before.width());
  REQUIRE(after.height() == before.height());
  REQUIRE(after.data() == before.data());
}

TEST_CASE("JPEG parser identifies EOI at end of generated JPEG",
          "[jpeg][integration]") {
  const auto encoded = make_image().encode(JpegEncoding{90});
  const auto structure = parse_jpeg(encoded);

  const auto size = encoded.data().size();

  REQUIRE(size >= 2);

  require_segment(structure.segments.back(), JpegMarker::EOI, size - 2, size,
                  size, size);
}

TEST_CASE("JPEG parser rejects generated JPEG with removed EOI",
          "[jpeg][integration][validation]") {
  auto encoded = make_image().encode(JpegEncoding{90});

  REQUIRE(encoded.data().size() >= 2);

  encoded.data().resize(encoded.data().size() - 2);

  REQUIRE(is_jpeg(encoded));

  REQUIRE_THROWS_AS(parse_jpeg(encoded), std::runtime_error);
}
