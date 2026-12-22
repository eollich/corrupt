#include "jpeg.h"
#include "encoded_effects.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace corrupt {

namespace {

bool is_restart_marker(JpegMarker marker) noexcept {
  return marker >= JpegMarker::RST0 && marker <= JpegMarker::RST7;
}

bool is_standalone_marker(JpegMarker marker) noexcept {
  return marker == JpegMarker::SOI || marker == JpegMarker::EOI ||
         marker == JpegMarker::TEM || is_restart_marker(marker);
}

std::uint16_t read_uint16(const std::vector<std::uint8_t> &data,
                          std::size_t offset) {
  if (offset > data.size() || data.size() - offset < 2) {
    throw std::runtime_error("Truncated JPEG uint16");
  }

  return static_cast<std::uint16_t>(
      (static_cast<std::uint16_t>(data[offset]) << 8) | data[offset + 1]);
}

JpegSegment parse_segment(const std::vector<std::uint8_t> &data,
                          std::size_t &offset) {
  const auto begin = offset;

  if (offset >= data.size() || data[offset] != 0xFF) {
    throw std::runtime_error("Expected JPEG marker");
  }

  while (offset < data.size() && data[offset] == 0xFF) {
    ++offset;
  }

  if (offset == data.size()) {
    throw std::runtime_error("Truncated JPEG marker");
  }

  const auto code = data[offset++];

  if (code == 0x00) {
    throw std::runtime_error("Unexpected JPEG stuffed byte");
  }

  const auto marker = static_cast<JpegMarker>(code);

  if (is_standalone_marker(marker)) {
    return JpegSegment{marker, ByteRange{begin, offset},
                       ByteRange{offset, offset}};
  }

  const auto length = read_uint16(data, offset);

  if (length < 2) {
    throw std::runtime_error("Invalid JPEG segment length");
  }

  if (length > data.size() - offset) {
    throw std::runtime_error("Truncated JPEG segment");
  }

  const auto payload_begin = offset + 2;
  offset += length;

  return JpegSegment{marker, ByteRange{begin, offset},
                     ByteRange{payload_begin, offset}};
}

JpegScan parse_scan(const std::vector<std::uint8_t> &data,
                    const JpegSegment &segment, std::size_t &offset) {
  const auto begin = offset;

  while (offset < data.size()) {
    if (data[offset] != 0xFF) {
      ++offset;
      continue;
    }
    const auto marker_begin = offset;

    while (offset < data.size() && data[offset] == 0xFF) {
      ++offset;
    }

    if (offset == data.size()) {
      throw std::runtime_error("Truncated JPEG scan marker");
    }

    const auto code = data[offset];

    if (code == 0x00) {
      ++offset;
      continue;
    }

    const auto marker = static_cast<JpegMarker>(code);

    if (is_restart_marker(marker)) {
      ++offset;
      continue;
    }

    offset = marker_begin;

    return JpegScan{segment.range, ByteRange{begin, offset}};
  }
  throw std::runtime_error("Unterminated JPEG scan");
}

} // namespace

bool is_jpeg(const EncodedImage &image) noexcept {
  const auto &data = image.data();

  return data.size() >= 2 && data[0] == 0xFF && data[1] == 0xD8;
}

JpegStructure parse_jpeg(const EncodedImage &image) {
  if (!is_jpeg(image)) {
    throw std::invalid_argument("Invalid JPEG signature");
  }

  const auto &data = image.data();

  JpegStructure structure;
  std::size_t offset = 0;

  while (offset < data.size()) {
    const auto segment = parse_segment(data, offset);

    if (segment.marker == JpegMarker::SOI && segment.range.begin != 0) {
      throw std::runtime_error("Unexpected JPEG SOI marker");
    }

    if (is_restart_marker(segment.marker)) {
      throw std::runtime_error("Unexpected JPEG restart marker outside scan");
    }

    structure.segments.push_back(segment);

    if (segment.marker == JpegMarker::EOI) {
      return structure;
    }

    if (segment.marker == JpegMarker::SOS) {
      structure.scans.push_back(parse_scan(data, segment, offset));
    }
  }
  throw std::runtime_error("Missing JPEG EOI marker");
}

} // namespace corrupt
