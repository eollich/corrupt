#include "effects.h"
#include "encoded_image.h"
#include "image.h"

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <cstdint>
#include <emscripten/wire.h>
#include <stdexcept>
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
}
