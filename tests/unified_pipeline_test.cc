#include "effects.h"
#include "encoded_effects.h"
#include "encoded_image.h"
#include "encoded_pipeline.h"
#include "image.h"
#include "jpeg.h"
#include "jpeg_effects.h"
#include "pipeline.h"
#include "unified_pipeline.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <stdexcept>
#include <variant>
#include <vector>

using namespace corrupt;

namespace {

Image make_image() {
  return Image::create(2, 2,
                       {
                           100,
                           150,
                           200,
                           128,
                           255,
                           0,
                           50,
                           255,
                           10,
                           20,
                           30,
                           64,
                           0,
                           0,
                           0,
                           0,
                       });
}

EncodedImage make_encoded_image() { return make_image().encode(PngEncoding{}); }

Image make_jpeg_unified_image() {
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

TEST_CASE("Pipeline state supports decoded images",
          "[unified-pipeline][state]") {
  PipelineState state = make_image();

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE_FALSE(std::holds_alternative<EncodedImage>(state));

  const auto &image = std::get<Image>(state);

  REQUIRE(image.width() == 2);
  REQUIRE(image.height() == 2);
  REQUIRE(image.data() == make_image().data());
}

TEST_CASE("Pipeline state supports encoded images",
          "[unified-pipeline][state]") {
  PipelineState state = make_encoded_image();

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE_FALSE(std::holds_alternative<Image>(state));

  REQUIRE(std::get<EncodedImage>(state).data() == make_encoded_image().data());
}

TEST_CASE("Unified step applies decoded effects",
          "[unified-pipeline][dispatch]") {
  PipelineState state = make_image();

  auto expected = make_image();

  apply_step(state, Effect{InvertEffect{}});

  invert(expected);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified step applies encoded effects",
          "[unified-pipeline][dispatch]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  PipelineState state = EncodedImage::create(bytes);

  auto expected = EncodedImage::create(bytes);

  apply_step(state, EncodedEffect{FlipEncodedBitsEffect{1.0, 58}});

  flip_encoded_bits(expected, 1.0, 58);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified step forwards decoded effect parameters",
          "[unified-pipeline][dispatch]") {
  PipelineState state = make_image();

  auto expected = make_image();

  apply_step(state, Effect{ShiftRBEffect{1}});

  shift_rb_channels(expected, 1);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified step forwards encoded effect parameters",
          "[unified-pipeline][dispatch]") {
  const std::vector<std::uint8_t> bytes{
      0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
  };

  PipelineState state = EncodedImage::create(bytes);

  auto expected = EncodedImage::create(bytes);

  const ByteRange range{2, 6};

  apply_step(state, EncodedEffect{DuplicateBlocksEffect{2, 3, 58, range}});

  duplicate_blocks(expected, 2, 3, 58, range);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified step decodes encoded images",
          "[unified-pipeline][transition]") {
  PipelineState state = make_encoded_image();

  const auto expected = make_image();

  apply_step(state, DecodeStep{});

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &image = std::get<Image>(state);

  REQUIRE(image.width() == expected.width());
  REQUIRE(image.height() == expected.height());
  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Unified step encodes decoded images as PNG",
          "[unified-pipeline][transition]") {
  PipelineState state = make_image();

  const auto expected = make_image().encode(PngEncoding{});

  apply_step(state, EncodeStep{PngEncoding{}});

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified step encodes decoded images as JPEG",
          "[unified-pipeline][transition]") {
  PipelineState state = make_image();

  const auto expected = make_image().encode(JpegEncoding{90});

  apply_step(state, EncodeStep{JpegEncoding{90}});

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified step forwards JPEG encoding quality",
          "[unified-pipeline][transition]") {
  PipelineState state = make_image();

  const auto expected = make_image().encode(JpegEncoding{25});

  apply_step(state, EncodeStep{JpegEncoding{25}});

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline preserves pixels through PNG round trip",
          "[unified-pipeline][transition]") {
  PipelineState state = make_image();

  const auto expected = make_image();

  const UnifiedPipeline pipeline{
      EncodeStep{PngEncoding{}},
      DecodeStep{},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &image = std::get<Image>(state);

  REQUIRE(image.width() == expected.width());
  REQUIRE(image.height() == expected.height());
  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Unified pipeline supports JPEG round trip",
          "[unified-pipeline][transition]") {
  PipelineState state = make_image();

  const auto expected = make_image().encode(JpegEncoding{90}).decode();

  const UnifiedPipeline pipeline{
      EncodeStep{JpegEncoding{90}},
      DecodeStep{},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &image = std::get<Image>(state);

  REQUIRE(image.width() == expected.width());
  REQUIRE(image.height() == expected.height());
  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Unified pipeline supports repeated representation transitions",
          "[unified-pipeline][transition]") {
  PipelineState state = make_image();

  const auto expected = make_image();

  const UnifiedPipeline pipeline{
      EncodeStep{PngEncoding{}}, DecodeStep{},
      EncodeStep{PngEncoding{}}, DecodeStep{},
      EncodeStep{PngEncoding{}}, DecodeStep{},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &image = std::get<Image>(state);

  REQUIRE(image.width() == expected.width());
  REQUIRE(image.height() == expected.height());
  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Unified pipeline supports changing image encoding formats",
          "[unified-pipeline][transition]") {
  PipelineState state = make_encoded_image();

  const auto expected = make_encoded_image()
                            .decode()
                            .encode(JpegEncoding{90})
                            .decode()
                            .encode(PngEncoding{});

  const UnifiedPipeline pipeline{
      DecodeStep{},
      EncodeStep{JpegEncoding{90}},
      DecodeStep{},
      EncodeStep{PngEncoding{}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Empty unified pipeline preserves decoded state",
          "[unified-pipeline][execution]") {
  PipelineState state = make_image();

  const auto expected = make_image();

  const UnifiedPipeline pipeline{};

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &image = std::get<Image>(state);

  REQUIRE(image.width() == expected.width());
  REQUIRE(image.height() == expected.height());
  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Empty unified pipeline preserves encoded state",
          "[unified-pipeline][execution]") {
  PipelineState state = make_encoded_image();

  const auto expected = make_encoded_image();

  const UnifiedPipeline pipeline{};

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline supports decoded-only execution",
          "[unified-pipeline][execution]") {
  PipelineState state = make_image();

  auto expected = make_image();

  const UnifiedPipeline pipeline{
      Effect{InvertEffect{}},
      Effect{ShiftRBEffect{1}},
      Effect{InvertEffect{}},
  };

  apply_pipeline(state, pipeline);

  invert(expected);
  shift_rb_channels(expected, 1);
  invert(expected);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline supports encoded-only execution",
          "[unified-pipeline][execution]") {
  const std::vector<std::uint8_t> bytes{
      0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
  };

  PipelineState state = EncodedImage::create(bytes);

  auto expected = EncodedImage::create(bytes);

  const UnifiedPipeline pipeline{
      EncodedEffect{FlipEncodedBitsEffect{0.25, 58}},
      EncodedEffect{ReplaceBytesEffect{0.5, 58}},
      EncodedEffect{SwapBlocksEffect{2, 3, 58}},
      EncodedEffect{DuplicateBlocksEffect{2, 3, 58}},
      EncodedEffect{DeleteBlocksEffect{1, 2, 58}},
  };

  apply_pipeline(state, pipeline);

  flip_encoded_bits(expected, 0.25, 58);
  replace_bytes(expected, 0.5, 58);
  swap_blocks(expected, 2, 3, 58);
  duplicate_blocks(expected, 2, 3, 58);
  delete_blocks(expected, 1, 2, 58);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline matches existing decoded pipeline",
          "[unified-pipeline][execution]") {
  PipelineState state = make_image();

  auto expected = make_image();

  const Pipeline decoded_pipeline{
      InvertEffect{},
      ShiftRBEffect{1},
      InvertEffect{},
  };

  const UnifiedPipeline unified_pipeline{
      Effect{InvertEffect{}},
      Effect{ShiftRBEffect{1}},
      Effect{InvertEffect{}},
  };

  apply_pipeline(expected, decoded_pipeline);
  apply_pipeline(state, unified_pipeline);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline matches existing encoded pipeline",
          "[unified-pipeline][execution]") {
  const std::vector<std::uint8_t> bytes{
      0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
  };

  PipelineState state = EncodedImage::create(bytes);

  auto expected = EncodedImage::create(bytes);

  const EncodedPipeline encoded_pipeline{
      FlipEncodedBitsEffect{0.25, 58},
      DuplicateBlocksEffect{2, 3, 58},
      DeleteBlocksEffect{1, 2, 58},
  };

  const UnifiedPipeline unified_pipeline{
      EncodedEffect{FlipEncodedBitsEffect{0.25, 58}},
      EncodedEffect{DuplicateBlocksEffect{2, 3, 58}},
      EncodedEffect{DeleteBlocksEffect{1, 2, 58}},
  };

  apply_pipeline(expected, encoded_pipeline);
  apply_pipeline(state, unified_pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE(
    "Unified pipeline supports decoded effects followed by encoded effects",
    "[unified-pipeline][mixed]") {
  PipelineState state = make_image();

  auto decoded = make_image();

  invert(decoded);

  auto expected = decoded.encode(PngEncoding{});

  flip_encoded_bits(expected, 1.0, 58, ByteRange{0, 4});

  const UnifiedPipeline pipeline{
      Effect{InvertEffect{}},
      EncodeStep{PngEncoding{}},
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58, ByteRange{0, 4}}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE(
    "Unified pipeline supports encoded effects followed by decoded effects",
    "[unified-pipeline][mixed]") {
  PipelineState state = make_encoded_image();

  auto expected = make_image();

  invert(expected);

  const UnifiedPipeline pipeline{
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58}},
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58}},
      DecodeStep{},
      Effect{InvertEffect{}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline supports multiple mixed representation stages",
          "[unified-pipeline][mixed]") {
  PipelineState state = make_encoded_image();

  auto decoded = make_image();

  invert(decoded);

  auto encoded = decoded.encode(PngEncoding{});

  flip_encoded_bits(encoded, 1.0, 58);
  flip_encoded_bits(encoded, 1.0, 58);

  auto expected = encoded.decode();

  shift_rb_channels(expected, 1);

  const UnifiedPipeline pipeline{
      DecodeStep{},
      Effect{InvertEffect{}},
      EncodeStep{PngEncoding{}},
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58}},
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58}},
      DecodeStep{},
      Effect{ShiftRBEffect{1}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &image = std::get<Image>(state);

  REQUIRE(image.width() == expected.width());
  REQUIRE(image.height() == expected.height());
  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Unified pipeline supports encoded buffer resizing",
          "[unified-pipeline][mixed]") {
  PipelineState state = make_image();

  auto expected = make_image().encode(PngEncoding{});

  duplicate_blocks(expected, 4, 3, 58);
  delete_blocks(expected, 2, 2, 58);

  const UnifiedPipeline pipeline{
      EncodeStep{PngEncoding{}},
      EncodedEffect{DuplicateBlocksEffect{4, 3, 58}},
      EncodedEffect{DeleteBlocksEffect{2, 2, 58}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline resolves byte ranges against current buffer",
          "[unified-pipeline][mixed][range]") {
  PipelineState state = EncodedImage::create({
      0x00,
      0x11,
      0x22,
      0x33,
  });

  const std::vector<std::uint8_t> expected{
      0x00, 0x11, 0x22, 0x33, 0xFF, 0xEE, 0xDD, 0xCC,
  };

  const UnifiedPipeline pipeline{
      EncodedEffect{DuplicateBlocksEffect{4, 1, 58}},
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58, ByteRange{4, 8}}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected);
}

TEST_CASE("Unified pipeline executes steps in declared order",
          "[unified-pipeline][execution]") {
  PipelineState first = make_image();
  PipelineState second = make_image();

  const UnifiedPipeline first_pipeline{
      Effect{InvertEffect{}},
      EncodeStep{PngEncoding{}},
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58}},
  };

  const UnifiedPipeline second_pipeline{
      EncodeStep{PngEncoding{}},
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58}},
  };

  auto first_expected = make_image();

  invert(first_expected);

  auto first_encoded = first_expected.encode(PngEncoding{});

  flip_encoded_bits(first_encoded, 1.0, 58);

  auto second_encoded = make_image().encode(PngEncoding{});

  flip_encoded_bits(second_encoded, 1.0, 58);

  apply_pipeline(first, first_pipeline);
  apply_pipeline(second, second_pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(first));
  REQUIRE(std::holds_alternative<EncodedImage>(second));

  REQUIRE(std::get<EncodedImage>(first).data() == first_encoded.data());

  REQUIRE(std::get<EncodedImage>(second).data() == second_encoded.data());

  REQUIRE(std::get<EncodedImage>(first).data() !=
          std::get<EncodedImage>(second).data());
}

TEST_CASE("Unified pipeline is reproducible with identical configurations",
          "[unified-pipeline][reproducibility]") {
  PipelineState first = make_image();
  PipelineState second = make_image();

  const UnifiedPipeline pipeline{
      Effect{InvertEffect{}},
      EncodeStep{PngEncoding{}},
      EncodedEffect{FlipEncodedBitsEffect{0.25, 58}},
      EncodedEffect{DuplicateBlocksEffect{4, 3, 58}},
  };

  apply_pipeline(first, pipeline);
  apply_pipeline(second, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(first));
  REQUIRE(std::holds_alternative<EncodedImage>(second));

  REQUIRE(std::get<EncodedImage>(first).data() ==
          std::get<EncodedImage>(second).data());
}

TEST_CASE("Unified pipeline can be reused across independent states",
          "[unified-pipeline][execution]") {
  PipelineState first = make_image();
  PipelineState second = make_image();

  const auto original = make_image();

  const UnifiedPipeline pipeline{
      Effect{InvertEffect{}},
      EncodeStep{PngEncoding{}},
  };

  apply_pipeline(first, pipeline);

  REQUIRE(std::holds_alternative<Image>(second));
  REQUIRE(std::get<Image>(second).data() == original.data());

  apply_pipeline(second, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(first));
  REQUIRE(std::holds_alternative<EncodedImage>(second));

  REQUIRE(std::get<EncodedImage>(first).data() ==
          std::get<EncodedImage>(second).data());
}

TEST_CASE("Unified step rejects decoded effects on encoded images",
          "[unified-pipeline][validation]") {
  PipelineState state = make_encoded_image();

  const auto expected = make_encoded_image();

  REQUIRE_THROWS_AS(apply_step(state, Effect{InvertEffect{}}),
                    std::invalid_argument);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified step rejects encoded effects on decoded images",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  const auto expected = make_image();

  REQUIRE_THROWS_AS(
      apply_step(state, EncodedEffect{FlipEncodedBitsEffect{1.0, 58}}),
      std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified step rejects encoding an encoded image",
          "[unified-pipeline][validation]") {
  PipelineState state = make_encoded_image();

  const auto expected = make_encoded_image();

  REQUIRE_THROWS_AS(apply_step(state, EncodeStep{PngEncoding{}}),
                    std::invalid_argument);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified step rejects decoding a decoded image",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  const auto expected = make_image();

  REQUIRE_THROWS_AS(apply_step(state, DecodeStep{}), std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline rejects consecutive encoding steps",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  const auto expected = make_image().encode(PngEncoding{});

  const UnifiedPipeline pipeline{
      EncodeStep{PngEncoding{}},
      EncodeStep{JpegEncoding{90}},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::invalid_argument);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline rejects consecutive decoding steps",
          "[unified-pipeline][validation]") {
  PipelineState state = make_encoded_image();

  const auto expected = make_image();

  const UnifiedPipeline pipeline{
      DecodeStep{},
      DecodeStep{},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified step preserves encoded state when decoding fails",
          "[unified-pipeline][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  PipelineState state = EncodedImage::create(bytes);

  REQUIRE_THROWS_AS(apply_step(state, DecodeStep{}), std::runtime_error);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == bytes);
}

TEST_CASE("Unified step preserves empty encoded state when decoding fails",
          "[unified-pipeline][validation]") {
  PipelineState state = EncodedImage::create({});

  REQUIRE_THROWS_AS(apply_step(state, DecodeStep{}), std::runtime_error);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data().empty());
}

TEST_CASE("Unified step preserves decoded state when encoding fails",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  const auto expected = make_image();

  REQUIRE_THROWS_AS(apply_step(state, EncodeStep{JpegEncoding{101}}),
                    std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &image = std::get<Image>(state);

  REQUIRE(image.width() == expected.width());
  REQUIRE(image.height() == expected.height());
  REQUIRE(image.data() == expected.data());
}

TEST_CASE("Unified step preserves invalid decoded buffer on encoding failure",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  std::get<Image>(state).data().clear();

  REQUIRE_THROWS_AS(apply_step(state, EncodeStep{PngEncoding{}}),
                    std::runtime_error);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &image = std::get<Image>(state);

  REQUIRE(image.width() == 2);
  REQUIRE(image.height() == 2);
  REQUIRE(image.data().empty());
}

TEST_CASE("Unified step propagates decoded effect validation errors",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  const auto expected = make_image();

  REQUIRE_THROWS_AS(apply_step(state, Effect{FlipBitsEffect{-0.1, 58}}),
                    std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified step propagates encoded effect validation errors",
          "[unified-pipeline][validation]") {
  PipelineState state = make_encoded_image();

  const auto expected = make_encoded_image();

  REQUIRE_THROWS_AS(
      apply_step(state, EncodedEffect{DeleteBlocksEffect{0, 1, 58}}),
      std::invalid_argument);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified step propagates encoded byte range errors",
          "[unified-pipeline][validation][range]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  PipelineState state = EncodedImage::create(bytes);

  REQUIRE_THROWS_AS(apply_step(state, EncodedEffect{FlipEncodedBitsEffect{
                                          1.0, 58, ByteRange{0, 5}}}),
                    std::out_of_range);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == bytes);
}

TEST_CASE("Unified pipeline preserves completed decoded effects on failure",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  auto expected = make_image();

  invert(expected);

  const UnifiedPipeline pipeline{
      Effect{InvertEffect{}},
      EncodeStep{JpegEncoding{101}},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline preserves completed encoded effects on failure",
          "[unified-pipeline][validation]") {
  PipelineState state = make_encoded_image();

  const UnifiedPipeline pipeline{
      EncodedEffect{DeleteBlocksEffect{
          std::get<EncodedImage>(state).data().size(), 1, 58}},
      DecodeStep{},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::runtime_error);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data().empty());
}

TEST_CASE("Unified pipeline preserves completed encoding on failure",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  const auto expected = make_image().encode(PngEncoding{});

  const UnifiedPipeline pipeline{
      EncodeStep{PngEncoding{}},
      Effect{InvertEffect{}},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::invalid_argument);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline preserves completed decoding on failure",
          "[unified-pipeline][validation]") {
  PipelineState state = make_encoded_image();

  const auto expected = make_image();

  const UnifiedPipeline pipeline{
      DecodeStep{},
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58}},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline stops execution after a failed encoding",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  auto expected = make_image();

  invert(expected);

  const UnifiedPipeline pipeline{
      Effect{InvertEffect{}},
      EncodeStep{JpegEncoding{101}},
      Effect{InvertEffect{}},
      EncodeStep{PngEncoding{}},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline stops execution after a failed decoding",
          "[unified-pipeline][validation]") {
  const std::vector<std::uint8_t> bytes{
      0x00,
      0x11,
      0x22,
      0x33,
  };

  PipelineState state = EncodedImage::create(bytes);

  const UnifiedPipeline pipeline{
      DecodeStep{},
      EncodedEffect{FlipEncodedBitsEffect{1.0, 58}},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::runtime_error);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == bytes);
}

TEST_CASE("Unified pipeline leaves state unchanged if first step fails",
          "[unified-pipeline][validation]") {
  PipelineState state = make_image();

  const auto expected = make_image();

  const UnifiedPipeline pipeline{
      DecodeStep{},
      Effect{InvertEffect{}},
      EncodeStep{PngEncoding{}},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline preserves encoding configuration",
          "[unified-pipeline][configuration]") {
  PipelineState state = make_image();

  const UnifiedPipeline pipeline{
      EncodeStep{JpegEncoding{75}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(pipeline.size() == 1);
  REQUIRE(std::holds_alternative<EncodeStep>(pipeline.front()));

  const auto &step = std::get<EncodeStep>(pipeline.front());

  REQUIRE(std::holds_alternative<JpegEncoding>(step.encoding));

  const auto &encoding = std::get<JpegEncoding>(step.encoding);

  REQUIRE(encoding.quality == 75);
}

TEST_CASE("Unified pipeline dispatches JPEG bit flipping",
          "[unified-pipeline][jpeg][dispatch]") {
  auto expected = make_jpeg_unified_image().encode(JpegEncoding{90});

  PipelineState state = expected;

  flip_jpeg_bits(expected, 0.25, 58);

  apply_step(state, EncodedEffect{FlipJpegBitsEffect{0.25, 58}});

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline dispatches JPEG byte replacement",
          "[unified-pipeline][jpeg][dispatch]") {
  auto expected = make_jpeg_unified_image().encode(JpegEncoding{90});

  PipelineState state = expected;

  replace_jpeg_bytes(expected, 0.25, 58);

  apply_step(state, EncodedEffect{ReplaceJpegBytesEffect{0.25, 58}});

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline encodes JPEG before JPEG-aware corruption",
          "[unified-pipeline][jpeg][transition]") {
  auto image = make_jpeg_unified_image();

  auto expected = image.encode(JpegEncoding{90});

  flip_jpeg_bits(expected, 0.25, 58);
  replace_jpeg_bytes(expected, 0.5, 123);

  PipelineState state = image;

  const UnifiedPipeline pipeline{
      EncodeStep{JpegEncoding{90}},
      EncodedEffect{FlipJpegBitsEffect{0.25, 58}},
      EncodedEffect{ReplaceJpegBytesEffect{0.5, 123}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline combines decoded and JPEG-aware effects",
          "[unified-pipeline][jpeg][mixed]") {
  auto image = make_jpeg_unified_image();

  auto decoded = image;

  invert(decoded);

  auto expected = decoded.encode(JpegEncoding{85});

  flip_jpeg_bits(expected, 0.1, 58);
  replace_jpeg_bytes(expected, 0.25, 123);

  PipelineState state = image;

  const UnifiedPipeline pipeline{
      Effect{InvertEffect{}},
      EncodeStep{JpegEncoding{85}},
      EncodedEffect{FlipJpegBitsEffect{0.1, 58}},
      EncodedEffect{ReplaceJpegBytesEffect{0.25, 123}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline decodes JPEG after zero probability corruption",
          "[unified-pipeline][jpeg][transition]") {
  auto encoded = make_jpeg_unified_image().encode(JpegEncoding{90});

  const auto expected = encoded.decode();

  PipelineState state = encoded;

  const UnifiedPipeline pipeline{
      EncodedEffect{FlipJpegBitsEffect{0.0, 58}},
      EncodedEffect{ReplaceJpegBytesEffect{0.0, 123}},
      DecodeStep{},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &actual = std::get<Image>(state);

  REQUIRE(actual.width() == expected.width());
  REQUIRE(actual.height() == expected.height());
  REQUIRE(actual.data() == expected.data());
}

TEST_CASE("Unified pipeline converts PNG to JPEG before JPEG corruption",
          "[unified-pipeline][jpeg][transition]") {
  auto png = make_jpeg_unified_image().encode(PngEncoding{});

  auto expected = png.decode().encode(JpegEncoding{75});

  replace_jpeg_bytes(expected, 0.25, 58);

  PipelineState state = png;

  const UnifiedPipeline pipeline{
      DecodeStep{},
      EncodeStep{JpegEncoding{75}},
      EncodedEffect{ReplaceJpegBytesEffect{0.25, 58}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));

  const auto &actual = std::get<EncodedImage>(state);

  REQUIRE(is_jpeg(actual));
  REQUIRE(actual.data() == expected.data());
}

TEST_CASE("Unified pipeline rejects JPEG effects on decoded images",
          "[unified-pipeline][jpeg][validation]") {
  auto image = make_jpeg_unified_image();

  PipelineState state = image;

  REQUIRE_THROWS_AS(
      apply_step(state, EncodedEffect{FlipJpegBitsEffect{0.25, 58}}),
      std::invalid_argument);

  REQUIRE_THROWS_AS(
      apply_step(state, EncodedEffect{ReplaceJpegBytesEffect{0.25, 58}}),
      std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == image.data());
}

TEST_CASE("Unified pipeline rejects JPEG effects on encoded PNG images",
          "[unified-pipeline][jpeg][validation]") {
  auto png = make_jpeg_unified_image().encode(PngEncoding{});

  PipelineState state = png;

  REQUIRE_THROWS_AS(
      apply_step(state, EncodedEffect{FlipJpegBitsEffect{0.25, 58}}),
      std::invalid_argument);

  REQUIRE_THROWS_AS(
      apply_step(state, EncodedEffect{ReplaceJpegBytesEffect{0.25, 58}}),
      std::invalid_argument);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == png.data());
}

TEST_CASE("Unified pipeline preserves completed transitions after JPEG effect "
          "failure",
          "[unified-pipeline][jpeg][validation]") {
  auto image = make_jpeg_unified_image();

  const auto expected = image.encode(PngEncoding{});

  PipelineState state = image;

  const UnifiedPipeline pipeline{
      EncodeStep{PngEncoding{}},
      EncodedEffect{FlipJpegBitsEffect{0.25, 58}},
      DecodeStep{},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::invalid_argument);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

// -----------------------------------------------------------------------------
// Dithering
// -----------------------------------------------------------------------------

TEST_CASE("Unified pipeline dispatches all dithering algorithms",
          "[unified-pipeline][dither][dispatch]") {
  for (const auto algorithm : {
           DitherAlgorithm::Ordered,
           DitherAlgorithm::FloydSteinberg,
           DitherAlgorithm::Atkinson,
       }) {
    for (bool monochrome : {true, false}) {
      PipelineState state = make_image();
      auto expected = make_image();

      const DitherEffect config{
          .algorithm = algorithm,
          .levels = 4,
          .monochrome = monochrome,
          .matrix_size = 8,
      };

      apply_step(state, Effect{config});

      dither(expected, algorithm, 4, monochrome, 8);

      REQUIRE(std::holds_alternative<Image>(state));
      REQUIRE(std::get<Image>(state).data() == expected.data());
    }
  }
}

TEST_CASE("Unified pipeline decodes images before dithering",
          "[unified-pipeline][dither][transition]") {
  PipelineState state = make_encoded_image();
  auto expected = make_image();

  dither(expected, DitherAlgorithm::Atkinson, 2, true);

  const UnifiedPipeline pipeline{
      DecodeStep{},
      Effect{DitherEffect{
          .algorithm = DitherAlgorithm::Atkinson,
      }},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &actual = std::get<Image>(state);

  REQUIRE(actual.width() == expected.width());
  REQUIRE(actual.height() == expected.height());
  REQUIRE(actual.data() == expected.data());
}

TEST_CASE("Unified pipeline encodes dithered images as PNG",
          "[unified-pipeline][dither][transition]") {
  PipelineState state = make_encoded_image();
  auto decoded = make_image();

  dither(decoded, DitherAlgorithm::Ordered, 4, false, 8);

  const auto expected = decoded.encode(PngEncoding{});

  const UnifiedPipeline pipeline{
      DecodeStep{},
      Effect{DitherEffect{
          .algorithm = DitherAlgorithm::Ordered,
          .levels = 4,
          .monochrome = false,
          .matrix_size = 8,
      }},
      EncodeStep{PngEncoding{}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline preserves dithered pixels through PNG round trip",
          "[unified-pipeline][dither][transition]") {
  PipelineState state = make_image();
  auto expected = make_image();

  dither(expected, DitherAlgorithm::FloydSteinberg, 2, true);

  const UnifiedPipeline pipeline{
      Effect{DitherEffect{
          .algorithm = DitherAlgorithm::FloydSteinberg,
      }},
      EncodeStep{PngEncoding{}},
      DecodeStep{},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &actual = std::get<Image>(state);

  REQUIRE(actual.width() == expected.width());
  REQUIRE(actual.height() == expected.height());
  REQUIRE(actual.data() == expected.data());
}

TEST_CASE("Unified pipeline supports JPEG round trip after dithering",
          "[unified-pipeline][dither][jpeg][transition]") {
  PipelineState state = make_jpeg_unified_image();
  auto decoded = make_jpeg_unified_image();

  dither(decoded, DitherAlgorithm::Atkinson, 4, false);

  const auto expected = decoded.encode(JpegEncoding{90}).decode();

  const UnifiedPipeline pipeline{
      Effect{DitherEffect{
          .algorithm = DitherAlgorithm::Atkinson,
          .levels = 4,
          .monochrome = false,
      }},
      EncodeStep{JpegEncoding{90}},
      DecodeStep{},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));

  const auto &actual = std::get<Image>(state);

  REQUIRE(actual.width() == expected.width());
  REQUIRE(actual.height() == expected.height());
  REQUIRE(actual.data() == expected.data());
}

TEST_CASE("Unified pipeline combines dithering with decoded effects",
          "[unified-pipeline][dither][mixed]") {
  PipelineState state = make_image();
  auto expected = make_image();

  invert(expected);
  dither(expected, DitherAlgorithm::Ordered, 4, false, 8);
  shift_rb_channels(expected, 1);

  const UnifiedPipeline pipeline{
      Effect{InvertEffect{}},
      Effect{DitherEffect{
          .algorithm = DitherAlgorithm::Ordered,
          .levels = 4,
          .monochrome = false,
          .matrix_size = 8,
      }},
      Effect{ShiftRBEffect{1}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline combines dithering with raw encoded effects",
          "[unified-pipeline][dither][mixed]") {
  PipelineState state = make_encoded_image();
  auto decoded = make_image();

  dither(decoded, DitherAlgorithm::FloydSteinberg, 2, true);

  auto expected = decoded.encode(PngEncoding{});

  flip_encoded_bits(expected, 1.0, 58, ByteRange{0, 4});

  const UnifiedPipeline pipeline{
      DecodeStep{},
      Effect{DitherEffect{
          .algorithm = DitherAlgorithm::FloydSteinberg,
      }},
      EncodeStep{PngEncoding{}},
      EncodedEffect{
          FlipEncodedBitsEffect{1.0, 58, ByteRange{0, 4}},
      },
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));
  REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
}

TEST_CASE("Unified pipeline combines dithering with JPEG-aware effects",
          "[unified-pipeline][dither][jpeg][mixed]") {
  PipelineState state = make_jpeg_unified_image();
  auto decoded = make_jpeg_unified_image();

  dither(decoded, DitherAlgorithm::Atkinson, 4, false);

  auto expected = decoded.encode(JpegEncoding{85});

  flip_jpeg_bits(expected, 0.1, 58);
  replace_jpeg_bytes(expected, 0.25, 123);

  const UnifiedPipeline pipeline{
      Effect{DitherEffect{
          .algorithm = DitherAlgorithm::Atkinson,
          .levels = 4,
          .monochrome = false,
      }},
      EncodeStep{JpegEncoding{85}},
      EncodedEffect{FlipJpegBitsEffect{0.1, 58}},
      EncodedEffect{ReplaceJpegBytesEffect{0.25, 123}},
  };

  apply_pipeline(state, pipeline);

  REQUIRE(std::holds_alternative<EncodedImage>(state));

  const auto &actual = std::get<EncodedImage>(state);

  REQUIRE(is_jpeg(actual));
  REQUIRE(actual.data() == expected.data());
}

TEST_CASE("Unified pipeline rejects dithering on encoded images",
          "[unified-pipeline][dither][validation]") {
  PipelineState state = make_encoded_image();
  const auto expected = make_encoded_image();

  for (const auto algorithm : {
           DitherAlgorithm::Ordered,
           DitherAlgorithm::FloydSteinberg,
           DitherAlgorithm::Atkinson,
       }) {
    REQUIRE_THROWS_AS(apply_step(state, Effect{DitherEffect{
                                            .algorithm = algorithm,
                                        }}),
                      std::invalid_argument);

    REQUIRE(std::holds_alternative<EncodedImage>(state));
    REQUIRE(std::get<EncodedImage>(state).data() == expected.data());
  }
}

TEST_CASE("Unified pipeline propagates invalid dithering levels",
          "[unified-pipeline][dither][validation]") {
  const auto expected = make_image();

  for (const auto algorithm : {
           DitherAlgorithm::Ordered,
           DitherAlgorithm::FloydSteinberg,
           DitherAlgorithm::Atkinson,
       }) {
    for (int levels : {-1, 0, 1, 257}) {
      PipelineState state = make_image();

      REQUIRE_THROWS_AS(apply_step(state, Effect{DitherEffect{
                                              .algorithm = algorithm,
                                              .levels = levels,
                                          }}),
                        std::invalid_argument);

      REQUIRE(std::holds_alternative<Image>(state));
      REQUIRE(std::get<Image>(state).data() == expected.data());
    }
  }
}

TEST_CASE("Unified pipeline propagates invalid dithering matrix sizes",
          "[unified-pipeline][dither][validation]") {
  const auto expected = make_image();

  for (int matrix_size : {-1, 0, 1, 3, 5, 16}) {
    PipelineState state = make_image();

    REQUIRE_THROWS_AS(apply_step(state, Effect{DitherEffect{
                                            .matrix_size = matrix_size,
                                        }}),
                      std::invalid_argument);

    REQUIRE(std::holds_alternative<Image>(state));
    REQUIRE(std::get<Image>(state).data() == expected.data());
  }
}

TEST_CASE("Unified pipeline preserves completed steps after dithering failure",
          "[unified-pipeline][dither][validation]") {
  PipelineState state = make_encoded_image();
  auto expected = make_image();

  invert(expected);

  const UnifiedPipeline pipeline{
      DecodeStep{},
      Effect{InvertEffect{}},
      Effect{DitherEffect{
          .levels = 1,
      }},
      Effect{InvertEffect{}},
      EncodeStep{PngEncoding{}},
  };

  REQUIRE_THROWS_AS(apply_pipeline(state, pipeline), std::invalid_argument);

  REQUIRE(std::holds_alternative<Image>(state));
  REQUIRE(std::get<Image>(state).data() == expected.data());
}
