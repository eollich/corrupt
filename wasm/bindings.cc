#include "effects.h"
#include "encoded_effects.h"
#include "encoded_image.h"
#include "encoded_pipeline.h"
#include "image.h"
#include "jpeg_effects.h"
#include "pipeline.h"
#include "unified_pipeline.h"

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
#include <utility>
#include <variant>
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

std::string parse_string(const emscripten::val &value) {
  if (value.typeOf().as<std::string>() != "string") {
    throw std::invalid_argument("expected a string");
  }
  return value.as<std::string>();
}

double parse_number(const emscripten::val &value) {
  if (value.typeOf().as<std::string>() != "number") {
    throw std::invalid_argument("expected a number");
  }
  const auto number = value.as<double>();

  if (!std::isfinite(number)) {
    throw std::invalid_argument("expected a finite number");
  }

  return number;
}

int parse_int(const emscripten::val &value) {
  const auto number = parse_number(value);

  if (std::floor(number) != number ||
      number < std::numeric_limits<int>::min() ||
      number > std::numeric_limits<int>::max()) {
    throw std::invalid_argument("invalid integer");
  }
  return static_cast<int>(number);
}

std::uint32_t parse_seed(const emscripten::val &value) {
  const auto number = parse_size(value);

  if (number > std::numeric_limits<std::uint32_t>::max()) {
    throw std::invalid_argument("invalid seed");
  }

  return static_cast<std::uint32_t>(number);
}

bool parse_bool(const emscripten::val &value) {
  if (value.typeOf().as<std::string>() != "boolean") {
    throw std::invalid_argument("expected a boolean");
  }
  return value.as<bool>();
}

ScanlineDirection parse_direction(const emscripten::val &value) {
  const auto direction = parse_string(value);

  if (direction == "horizontal") {
    return ScanlineDirection::Horizontal;
  }

  if (direction == "vertical") {
    return ScanlineDirection::Vertical;
  }

  if (direction == "both") {
    return ScanlineDirection::Both;
  }

  throw std::invalid_argument("invalid scanline direction");
}

DitherAlgorithm parse_dither_algorithm(const emscripten::val &value) {
  const auto algorithm = parse_string(value);

  if (algorithm == "ordered") {
    return DitherAlgorithm::Ordered;
  }

  if (algorithm == "floyd-steinberg") {
    return DitherAlgorithm::FloydSteinberg;
  }

  if (algorithm == "atkinson") {
    return DitherAlgorithm::Atkinson;
  }

  throw std::invalid_argument("Invalid dithering algorithm: " + algorithm);
}

Encoding parse_encoding(const emscripten::val &config) {
  const auto format = parse_string(config["format"]);

  if (format == "png") {
    return PngEncoding{};
  }

  if (format == "jpeg") {
    const auto quality = config["quality"];

    return JpegEncoding{quality.isUndefined() ? 90 : parse_int(quality)};
  }
  throw std::invalid_argument("unknown encoding format: " + format);
}

PipelineStep parse_step(const emscripten::val &config) {
  if (config.isNull() || config.typeOf().as<std::string>() != "object") {
    throw std::invalid_argument("expected a pipeline step object");
  }
  const auto type = parse_string(config["type"]);

  // representation transitions
  if (type == "decode") {
    return DecodeStep{};
  }
  if (type == "encode") {
    return EncodeStep{parse_encoding(config)};
  }

  // decoded effects
  if (type == "invert") {
    return Effect{InvertEffect{}};
  }

  if (type == "flip-bits") {
    return Effect{FlipBitsEffect{
        parse_number(config["probability"]),
        parse_seed(config["seed"]),
    }};
  }

  if (type == "shift-rb") {
    return Effect{ShiftRBEffect{
        parse_int(config["offset"]),
    }};
  }

  if (type == "scanlines") {
    return Effect{ScanlineEffect{
        parse_number(config["probability"]),
        parse_int(config["maxOffset"]),
        parse_int(config["thickness"]),
        parse_seed(config["seed"]),
        parse_direction(config["direction"]),
    }};
  }
  if (type == "pixel-sort") {
    return Effect{PixelSortEffect{
        parse_number(config["minLuma"]),
        parse_number(config["maxLuma"]),
        parse_bool(config["ascending"]),
        parse_direction(config["direction"]),
    }};
  }

  if (type == "dither") {
    return Effect{DitherEffect{
        .algorithm = parse_dither_algorithm(config["algorithm"]),
        .levels = parse_int(config["levels"]),
        .monochrome = parse_bool(config["monochrome"]),
        .matrix_size = parse_int(config["matrixSize"]),
    }};
  }

  // encoded effects
  if (type == "flip-encoded-bits") {
    return EncodedEffect{FlipEncodedBitsEffect{
        parse_number(config["probability"]),
        parse_seed(config["seed"]),
        parse_range(config["range"]),
    }};
  }

  if (type == "replace-bytes") {
    return EncodedEffect{ReplaceBytesEffect{
        parse_number(config["probability"]),
        parse_seed(config["seed"]),
        parse_range(config["range"]),
    }};
  }

  if (type == "swap-blocks") {
    return EncodedEffect{SwapBlocksEffect{
        parse_size(config["blockSize"]),
        parse_size(config["count"]),
        parse_seed(config["seed"]),
        parse_range(config["range"]),
    }};
  }

  if (type == "duplicate-blocks") {
    return EncodedEffect{DuplicateBlocksEffect{
        parse_size(config["blockSize"]),
        parse_size(config["count"]),
        parse_seed(config["seed"]),
        parse_range(config["range"]),
    }};
  }

  if (type == "delete-blocks") {
    return EncodedEffect{DeleteBlocksEffect{
        parse_size(config["blockSize"]),
        parse_size(config["count"]),
        parse_seed(config["seed"]),
        parse_range(config["range"]),
    }};
  }

  // jpeg aware effects
  if (type == "flip-jpeg-bits") {
    return EncodedEffect{FlipJpegBitsEffect{parse_number(config["probability"]),
                                            parse_seed(config["seed"])}};
  }

  if (type == "replace-jpeg-bytes") {
    return EncodedEffect{ReplaceJpegBytesEffect{
        parse_number(config["probability"]), parse_seed(config["seed"])}};
  }
  throw std::invalid_argument("unknown pipeline step: " + type);
}

UnifiedPipeline parse_pipeline(const emscripten::val &steps) {
  if (!emscripten::val::global("Array").call<bool>("isArray", steps)) {
    throw std::invalid_argument("expected a pipeline array");
  }
  const auto length = parse_size(steps["length"]);

  UnifiedPipeline pipeline;
  pipeline.reserve(length);

  for (std::size_t i = 0; i < length; ++i) {
    pipeline.push_back(parse_step(steps[i]));
  }
  return pipeline;
}

emscripten::val run_pipeline_js(const emscripten::val &bytes,
                                const emscripten::val &steps) {
  const auto pipeline = parse_pipeline(steps);

  PipelineState state{
      EncodedImage::create(copy_from_js(bytes)),
  };

  apply_pipeline(state, pipeline);

  auto result = emscripten::val::object();

  if (const auto *image = std::get_if<Image>(&state)) {
    result.set("type", std::string("decoded"));
    result.set("width", image->width());
    result.set("height", image->height());
    result.set("data", copy_to_js(image->data()));
  } else {
    const auto &encoded = std::get<EncodedImage>(state);

    result.set("type", std::string("encoded"));
    result.set("data", copy_to_js(encoded.data()));
  }
  return result;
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
      .class_function("create", &create_encoded_image)
      .function("data", &encoded_image_data)
      .function("save", &EncodedImage::save)
      .function("decode", &EncodedImage::decode);

  enum_<ScanlineDirection>("ScanlineDirection")
      .value("Horizontal", ScanlineDirection::Horizontal)
      .value("Vertical", ScanlineDirection::Vertical)
      .value("Both", ScanlineDirection::Both);

  enum_<DitherAlgorithm>("DitherAlgorithm")
      .value("Ordered", DitherAlgorithm::Ordered)
      .value("FloydSteinberg", DitherAlgorithm::FloydSteinberg)
      .value("Atkinson", DitherAlgorithm::Atkinson);

  function("invert", &invert);
  function("flipBits", &flip_bits);
  function("shiftRBChannels", &shift_rb_channels);
  function("shiftScanlines", &shift_scanlines);
  function("sortPixels", &sort_pixels);
  function("dither", &dither);
  function("flipEncodedBits", &flip_encoded_bits_js);
  function("replaceBytes", &replace_bytes_js);
  function("swapBlocks", &swap_blocks_js);
  function("duplicateBlocks", &duplicate_blocks_js);
  function("deleteBlocks", &delete_blocks_js);
  function("flipJpegBits", &flip_jpeg_bits);
  function("replaceJpegBytes", &replace_jpeg_bytes);
  function("runPipeline", &run_pipeline_js);
}
