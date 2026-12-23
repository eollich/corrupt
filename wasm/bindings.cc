#include "effects.h"
#include "encoded_effects.h"
#include "encoded_image.h"
#include "image.h"
#include "jpeg_effects.h"

#include <emscripten/bind.h>
#include <emscripten/val.h>
#include <emscripten/wire.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace corrupt {
namespace {
std::vector<std::uint8_t> copy_from_js(const emscripten::val &bytes) {
  if (!bytes.instanceof(emscripten::val::global("Uint8Array"))) {
    throw std::invalid_argument("expected a Uint8Array");
  }
  return emscripten::convertJSArrayToNumberVector<std::uint8_t>(bytes);
}

emscripten::val copy_to_js(const std::vector<std::uint8_t> &bytes) {
  return emscripten::val::global("Uint8Array")
      .new_(emscripten::typed_memory_view(bytes.size(), bytes.data()));
}

Image create_image(int width, int height, const emscripten::val &bytes) {
  return Image::create(width, height, copy_from_js(bytes));
}

EncodedImage create_encoded_image(const emscripten::val &bytes) {
  return EncodedImage::create(copy_from_js(bytes));
}

emscripten::val image_data(const Image &image) {
  return copy_to_js(image.data());
}

emscripten::val encoded_image_data(const EncodedImage &image) {
  return copy_to_js(image.data());
}

EncodedImage encode_png(const Image &image) {
  return image.encode(PngEncoding{});
}

EncodedImage encode_jpeg(const Image &image, int quality) {
  return image.encode(JpegEncoding{quality});
}

std::size_t parse_size(const emscripten::val &value) {
  if (value.typeOf().as<std::string>() != "number") {
    throw std::invalid_argument("expected a numeric size");
  }
  const auto number = value.as<double>();

  if (!std::isfinite(number) || number < 0.0 || std::floor(number) != number ||
      number > 9007199254740991.0 ||
      number > static_cast<double>(std::numeric_limits<std::size_t>::max())) {
    throw std::invalid_argument("invalid size");
  }
  return static_cast<std::size_t>(number);
}

std::optional<ByteRange> parse_range(const emscripten::val &range) {
  if (range.isNull() || range.isUndefined()) {
    return std::nullopt;
  }

  if (range.typeOf().as<std::string>() != "object") {
    throw std::invalid_argument("expected a byte range object");
  }

  return ByteRange{
      parse_size(range["begin"]),
      parse_size(range["end"]),
  };
}

void flip_encoded_bits_js(EncodedImage &image, double probability,
                          std::uint32_t seed, const emscripten::val &range) {
  flip_encoded_bits(image, probability, seed, parse_range(range));
}

void replace_bytes_js(EncodedImage &image, double probability,
                      std::uint32_t seed, const emscripten::val &range) {
  replace_bytes(image, probability, seed, parse_range(range));
}

void swap_blocks_js(EncodedImage &image, const emscripten::val &block_size,
                    const emscripten::val &count, std::uint32_t seed,
                    const emscripten::val &range) {
  swap_blocks(image, parse_size(block_size), parse_size(count), seed,
              parse_range(range));
}

void duplicate_blocks_js(EncodedImage &image, const emscripten::val &block_size,
                         const emscripten::val &count, std::uint32_t seed,
                         const emscripten::val &range) {
  duplicate_blocks(image, parse_size(block_size), parse_size(count), seed,
                   parse_range(range));
}

void delete_blocks_js(EncodedImage &image, const emscripten::val &block_size,
                      const emscripten::val &count, std::uint32_t seed,
                      const emscripten::val &range) {
  delete_blocks(image, parse_size(block_size), parse_size(count), seed,
                parse_range(range));
}

} // namespace

} // namespace corrupt

EMSCRIPTEN_BINDINGS(corrupt_module) {
  using namespace emscripten;
  using namespace corrupt;

  class_<Image>("Image")
      .class_function("load", &Image::load)
      .class_function("create", &create_image)
      .function("width", &Image::width)
      .function("height", &Image::height)
      .function("data", &image_data)
      .function("savePng", &Image::save_png)
      .function("encodePng", &encode_png)
      .function("encodeJpeg", &encode_jpeg);

  class_<EncodedImage>("EncodedImage")
      .class_function("load", &EncodedImage::load)
      .function("create", &create_encoded_image)
      .function("data", &encoded_image_data)
      .function("save", &EncodedImage::save)
      .function("decode", &EncodedImage::decode);

  enum_<ScanlineDirection>("ScanlineDirection")
      .value("Horizontal", ScanlineDirection::Horizontal)
      .value("Vertical", ScanlineDirection::Vertical)
      .value("Both", ScanlineDirection::Both);

  function("invert", &invert);
  function("flipBits", &flip_bits);
  function("shiftRBChannels", &shift_rb_channels);
  function("shiftScanlines", &shift_scanlines);
  function("sortPixels", &sort_pixels);
  function("flipEncodedBits", &flip_encoded_bits_js);
  function("replaceBytes", &replace_bytes_js);
  function("swapBlocks", &swap_blocks_js);
  function("duplicateBlocks", &duplicate_blocks_js);
  function("deleteBlocks", &delete_blocks_js);
  function("flipJpegBits", &flip_jpeg_bits);
  function("replaceJpegBytes", &replace_jpeg_bytes);
}
