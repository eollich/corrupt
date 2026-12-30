#include "cli.h"
#include "encoded_effects.h"
#include "encoded_pipeline.h"
#include "image.h"
#include "pipeline.h"
#include "unified_pipeline.h"

#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

using namespace corrupt;

namespace {

CliOptions parse(std::vector<std::string> args) {
  std::vector<char *> argv;

  argv.reserve(args.size() + 1);

  for (auto &arg : args) {
    argv.push_back(arg.data());
  }

  argv.push_back(nullptr);

  return parse_cli(static_cast<int>(args.size()), argv.data());
}

template <typename T> const T &get_decoded_effect(const PipelineStep &step) {
  REQUIRE(std::holds_alternative<Effect>(step));

  const auto &effect = std::get<Effect>(step);

  REQUIRE(std::holds_alternative<T>(effect));

  return std::get<T>(effect);
}

template <typename T> const T &get_encoded_effect(const PipelineStep &step) {
  REQUIRE(std::holds_alternative<EncodedEffect>(step));

  const auto &effect = std::get<EncodedEffect>(step);

  REQUIRE(std::holds_alternative<T>(effect));

  return std::get<T>(effect);
}

} // namespace

// -----------------------------------------------------------------------------
// Basic argument parsing
// -----------------------------------------------------------------------------

TEST_CASE("CLI parses input and output paths", "[cli]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "invert",
  });

  REQUIRE(options.input == "input.png");
  REQUIRE(options.output == "output.png");
}

TEST_CASE("CLI preserves paths containing spaces", "[cli]") {
  const auto options = parse({
      "corrupt",
      "input directory/input image.png",
      "output directory/output image.png",
      "invert",
  });

  REQUIRE(options.input == "input directory/input image.png");
  REQUIRE(options.output == "output directory/output image.png");
}

// -----------------------------------------------------------------------------
// Decoded effects
// -----------------------------------------------------------------------------

TEST_CASE("CLI parses inversion effect", "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "invert",
  });

  REQUIRE(options.pipeline.size() == 1);

  get_decoded_effect<InvertEffect>(options.pipeline[0]);
}

TEST_CASE("CLI applies default bit corruption parameters", "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "flip-bits",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<FlipBitsEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.02);
  REQUIRE(effect.seed == 58);
}

TEST_CASE("CLI parses custom bit corruption parameters", "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "flip-bits",
      "--probability",
      "0.25",
      "--seed",
      "123",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<FlipBitsEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.25);
  REQUIRE(effect.seed == 123);
}

TEST_CASE("CLI applies default channel displacement parameters",
          "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "shift-rb",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<ShiftRBEffect>(options.pipeline[0]);

  REQUIRE(effect.offset == 20);
}

TEST_CASE("CLI parses custom channel displacement parameters",
          "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "shift-rb",
      "--offset",
      "15",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<ShiftRBEffect>(options.pipeline[0]);

  REQUIRE(effect.offset == 15);
}

TEST_CASE("CLI parses negative channel displacement", "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "shift-rb",
      "--offset",
      "-15",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<ShiftRBEffect>(options.pipeline[0]);

  REQUIRE(effect.offset == -15);
}

TEST_CASE("CLI applies default scanline parameters", "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "scanlines",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<ScanlineEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.25);
  REQUIRE(effect.max_offset == 100);
  REQUIRE(effect.thickness == 10);
  REQUIRE(effect.seed == 58);
  REQUIRE(effect.direction == ScanlineDirection::Horizontal);
}

TEST_CASE("CLI parses custom scanline parameters", "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "scanlines",
      "--probability",
      "0.75",
      "--max-offset",
      "50",
      "--thickness",
      "5",
      "--seed",
      "123",
      "--direction",
      "both",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<ScanlineEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.75);
  REQUIRE(effect.max_offset == 50);
  REQUIRE(effect.thickness == 5);
  REQUIRE(effect.seed == 123);
  REQUIRE(effect.direction == ScanlineDirection::Both);
}

TEST_CASE("CLI parses all scanline directions", "[cli][decoded]") {
  const auto horizontal = parse({
      "corrupt",
      "input.png",
      "output.png",
      "scanlines",
      "--direction",
      "horizontal",
  });

  const auto vertical = parse({
      "corrupt",
      "input.png",
      "output.png",
      "scanlines",
      "--direction",
      "vertical",
  });

  const auto both = parse({
      "corrupt",
      "input.png",
      "output.png",
      "scanlines",
      "--direction",
      "both",
  });

  REQUIRE(horizontal.pipeline.size() == 1);
  REQUIRE(vertical.pipeline.size() == 1);
  REQUIRE(both.pipeline.size() == 1);

  REQUIRE(
      get_decoded_effect<ScanlineEffect>(horizontal.pipeline[0]).direction ==
      ScanlineDirection::Horizontal);

  REQUIRE(get_decoded_effect<ScanlineEffect>(vertical.pipeline[0]).direction ==
          ScanlineDirection::Vertical);

  REQUIRE(get_decoded_effect<ScanlineEffect>(both.pipeline[0]).direction ==
          ScanlineDirection::Both);
}

TEST_CASE("CLI applies default pixel sorting parameters", "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "pixel-sort",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<PixelSortEffect>(options.pipeline[0]);

  REQUIRE(effect.min_luma == 0.0);
  REQUIRE(effect.max_luma == 255.0);
  REQUIRE(effect.ascending);
  REQUIRE(effect.direction == ScanlineDirection::Horizontal);
}

TEST_CASE("CLI parses custom pixel sorting parameters", "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "pixel-sort",
      "--min-luma",
      "20",
      "--max-luma",
      "200",
      "--order",
      "descending",
      "--direction",
      "vertical",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<PixelSortEffect>(options.pipeline[0]);

  REQUIRE(effect.min_luma == 20.0);
  REQUIRE(effect.max_luma == 200.0);
  REQUIRE_FALSE(effect.ascending);
  REQUIRE(effect.direction == ScanlineDirection::Vertical);
}

TEST_CASE("CLI parses explicit ascending pixel sorting", "[cli][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "pixel-sort",
      "--order",
      "ascending",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<PixelSortEffect>(options.pipeline[0]);

  REQUIRE(effect.ascending);
}

// -----------------------------------------------------------------------------
// Encoded bit flipping
// -----------------------------------------------------------------------------

TEST_CASE("CLI applies default encoded bit flipping parameters",
          "[cli][encoded][flip-encoded-bits]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-encoded-bits",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.0001);
  REQUIRE(effect.seed == 58);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses custom encoded bit flipping parameters",
          "[cli][encoded][flip-encoded-bits]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-encoded-bits",
      "--probability",
      "0.125",
      "--seed",
      "123",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.125);
  REQUIRE(effect.seed == 123);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses encoded bit flipping byte range",
          "[cli][encoded][flip-encoded-bits][range]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-encoded-bits",
      "--begin",
      "100",
      "--end",
      "500",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[0]);

  REQUIRE(effect.range.has_value());
  REQUIRE(effect.range->begin == 100);
  REQUIRE(effect.range->end == 500);
}

// -----------------------------------------------------------------------------
// Encoded byte replacement
// -----------------------------------------------------------------------------

TEST_CASE("CLI applies default byte replacement parameters",
          "[cli][encoded][replace-bytes]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "replace-bytes",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.001);
  REQUIRE(effect.seed == 58);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses custom byte replacement parameters",
          "[cli][encoded][replace-bytes]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "replace-bytes",
      "--probability",
      "0.25",
      "--seed",
      "123",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.25);
  REQUIRE(effect.seed == 123);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses byte replacement range",
          "[cli][encoded][replace-bytes][range]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "replace-bytes",
      "--begin",
      "20",
      "--end",
      "100",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[0]);

  REQUIRE(effect.range.has_value());
  REQUIRE(effect.range->begin == 20);
  REQUIRE(effect.range->end == 100);
}

// -----------------------------------------------------------------------------
// Encoded block swapping
// -----------------------------------------------------------------------------

TEST_CASE("CLI applies default block swapping parameters",
          "[cli][encoded][swap-blocks]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "swap-blocks",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<SwapBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.block_size == 16);
  REQUIRE(effect.count == 1);
  REQUIRE(effect.seed == 58);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses custom block swapping parameters",
          "[cli][encoded][swap-blocks]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "swap-blocks",
      "--block-size",
      "32",
      "--count",
      "5",
      "--seed",
      "123",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<SwapBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.block_size == 32);
  REQUIRE(effect.count == 5);
  REQUIRE(effect.seed == 123);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses block swapping range",
          "[cli][encoded][swap-blocks][range]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "swap-blocks",
      "--begin",
      "100",
      "--end",
      "1000",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<SwapBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.range.has_value());
  REQUIRE(effect.range->begin == 100);
  REQUIRE(effect.range->end == 1000);
}

// -----------------------------------------------------------------------------
// Encoded block duplication
// -----------------------------------------------------------------------------

TEST_CASE("CLI applies default block duplication parameters",
          "[cli][encoded][duplicate-blocks]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "duplicate-blocks",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<DuplicateBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.block_size == 16);
  REQUIRE(effect.count == 1);
  REQUIRE(effect.seed == 58);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses custom block duplication parameters",
          "[cli][encoded][duplicate-blocks]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "duplicate-blocks",
      "--block-size",
      "64",
      "--count",
      "3",
      "--seed",
      "123",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<DuplicateBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.block_size == 64);
  REQUIRE(effect.count == 3);
  REQUIRE(effect.seed == 123);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses block duplication range",
          "[cli][encoded][duplicate-blocks][range]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "duplicate-blocks",
      "--begin",
      "200",
      "--end",
      "800",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<DuplicateBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.range.has_value());
  REQUIRE(effect.range->begin == 200);
  REQUIRE(effect.range->end == 800);
}

// -----------------------------------------------------------------------------
// Encoded block deletion
// -----------------------------------------------------------------------------

TEST_CASE("CLI applies default block deletion parameters",
          "[cli][encoded][delete-blocks]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "delete-blocks",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<DeleteBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.block_size == 16);
  REQUIRE(effect.count == 1);
  REQUIRE(effect.seed == 58);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses custom block deletion parameters",
          "[cli][encoded][delete-blocks]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "delete-blocks",
      "--block-size",
      "8",
      "--count",
      "4",
      "--seed",
      "123",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<DeleteBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.block_size == 8);
  REQUIRE(effect.count == 4);
  REQUIRE(effect.seed == 123);
  REQUIRE_FALSE(effect.range.has_value());
}

TEST_CASE("CLI parses block deletion range",
          "[cli][encoded][delete-blocks][range]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "delete-blocks",
      "--begin",
      "50",
      "--end",
      "250",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<DeleteBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.range.has_value());
  REQUIRE(effect.range->begin == 50);
  REQUIRE(effect.range->end == 250);
}

// -----------------------------------------------------------------------------
// Byte range parsing
// -----------------------------------------------------------------------------

TEST_CASE("CLI accepts byte ranges beginning at zero",
          "[cli][encoded][range]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "replace-bytes",
      "--begin",
      "0",
      "--end",
      "100",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[0]);

  REQUIRE(effect.range.has_value());
  REQUIRE(effect.range->begin == 0);
  REQUIRE(effect.range->end == 100);
}

TEST_CASE("CLI accepts empty byte ranges", "[cli][encoded][range]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-encoded-bits",
      "--begin",
      "100",
      "--end",
      "100",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[0]);

  REQUIRE(effect.range.has_value());
  REQUIRE(effect.range->begin == 100);
  REQUIRE(effect.range->end == 100);
}

TEST_CASE("CLI accepts range options in reverse argument order",
          "[cli][encoded][range]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "swap-blocks",
      "--end",
      "500",
      "--begin",
      "100",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<SwapBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.range.has_value());
  REQUIRE(effect.range->begin == 100);
  REQUIRE(effect.range->end == 500);
}

TEST_CASE("CLI rejects incomplete byte ranges for all encoded effects",
          "[cli][encoded][range][validation]") {
  for (const auto *name : {
           "flip-encoded-bits",
           "replace-bytes",
           "swap-blocks",
           "duplicate-blocks",
           "delete-blocks",
       }) {
    CAPTURE(name);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--begin",
                          "100",
                      }),
                      std::invalid_argument);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--end",
                          "500",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects reversed byte ranges",
          "[cli][encoded][range][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-bytes",
                        "--begin",
                        "500",
                        "--end",
                        "100",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects negative byte range boundaries",
          "[cli][encoded][range][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-bytes",
                        "--begin",
                        "-1",
                        "--end",
                        "100",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-bytes",
                        "--begin",
                        "0",
                        "--end",
                        "-1",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects noninteger byte range boundaries",
          "[cli][encoded][range][validation]") {
  for (const auto *value : {"abc", "1.5", "10abc"}) {
    CAPTURE(value);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          "replace-bytes",
                          "--begin",
                          value,
                          "--end",
                          "100",
                      }),
                      std::invalid_argument);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          "replace-bytes",
                          "--begin",
                          "0",
                          "--end",
                          value,
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects overflowing byte range boundaries",
          "[cli][encoded][range][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-bytes",
                        "--begin",
                        "0",
                        "--end",
                        "999999999999999999999999999999",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects duplicate byte range boundaries",
          "[cli][encoded][range][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-bytes",
                        "--begin",
                        "0",
                        "--begin",
                        "10",
                        "--end",
                        "100",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-bytes",
                        "--begin",
                        "0",
                        "--end",
                        "100",
                        "--end",
                        "200",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects byte ranges on decoded effects",
          "[cli][decoded][range][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "flip-bits",
                        "--begin",
                        "0",
                        "--end",
                        "100",
                    }),
                    std::invalid_argument);
}

// -----------------------------------------------------------------------------
// Encoding and decoding transitions
// -----------------------------------------------------------------------------

TEST_CASE("CLI parses decode step", "[cli][transition]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.png",
      "decode",
  });

  REQUIRE(options.pipeline.size() == 1);

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[0]));
}

TEST_CASE("CLI parses PNG encoding step", "[cli][transition]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.png",
      "encode",
      "--format",
      "png",
  });

  REQUIRE(options.pipeline.size() == 1);

  REQUIRE(std::holds_alternative<EncodeStep>(options.pipeline[0]));

  const auto &step = std::get<EncodeStep>(options.pipeline[0]);

  REQUIRE(std::holds_alternative<PngEncoding>(step.encoding));
}

TEST_CASE("CLI parses JPEG encoding with default quality",
          "[cli][transition]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--format",
      "jpeg",
  });

  REQUIRE(options.pipeline.size() == 1);

  REQUIRE(std::holds_alternative<EncodeStep>(options.pipeline[0]));

  const auto &step = std::get<EncodeStep>(options.pipeline[0]);

  REQUIRE(std::holds_alternative<JpegEncoding>(step.encoding));

  const auto &encoding = std::get<JpegEncoding>(step.encoding);

  REQUIRE(encoding.quality == 90);
}

TEST_CASE("CLI parses JPEG encoding with custom quality", "[cli][transition]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--format",
      "jpeg",
      "--quality",
      "75",
  });

  REQUIRE(options.pipeline.size() == 1);

  REQUIRE(std::holds_alternative<EncodeStep>(options.pipeline[0]));

  const auto &step = std::get<EncodeStep>(options.pipeline[0]);

  REQUIRE(std::holds_alternative<JpegEncoding>(step.encoding));

  REQUIRE(std::get<JpegEncoding>(step.encoding).quality == 75);
}

TEST_CASE("CLI parses JPEG encoding quality boundaries", "[cli][transition]") {
  const auto minimum = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--format",
      "jpeg",
      "--quality",
      "1",
  });

  const auto maximum = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--format",
      "jpeg",
      "--quality",
      "100",
  });

  REQUIRE(minimum.pipeline.size() == 1);
  REQUIRE(maximum.pipeline.size() == 1);

  const auto &min_encoding = std::get<EncodeStep>(minimum.pipeline[0]).encoding;

  const auto &max_encoding = std::get<EncodeStep>(maximum.pipeline[0]).encoding;

  REQUIRE(std::get<JpegEncoding>(min_encoding).quality == 1);
  REQUIRE(std::get<JpegEncoding>(max_encoding).quality == 100);
}

TEST_CASE("CLI accepts encoding options in arbitrary order",
          "[cli][transition]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--quality",
      "80",
      "--format",
      "jpeg",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &step = std::get<EncodeStep>(options.pipeline[0]);

  REQUIRE(std::get<JpegEncoding>(step.encoding).quality == 80);
}

TEST_CASE("CLI does not infer encoding from output extension",
          "[cli][transition]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--format",
      "png",
  });

  REQUIRE(options.pipeline.size() == 1);
  REQUIRE(options.output == "output.jpg");

  const auto &step = std::get<EncodeStep>(options.pipeline[0]);

  REQUIRE(std::holds_alternative<PngEncoding>(step.encoding));
}

TEST_CASE("CLI rejects encode without a format",
          "[cli][transition][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.jpg",
                        "encode",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.jpg",
                        "encode",
                        "--quality",
                        "80",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects unsupported encoding formats",
          "[cli][transition][validation]") {
  for (const auto *format : {"gif", "webp", "bmp", "unknown"}) {
    CAPTURE(format);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.png",
                          "output.png",
                          "encode",
                          "--format",
                          format,
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects empty encoding format",
          "[cli][transition][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "encode",
                        "--format",
                        "",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects JPEG quality option for PNG encoding",
          "[cli][transition][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "encode",
                        "--format",
                        "png",
                        "--quality",
                        "90",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects unknown encoding options",
          "[cli][transition][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.jpg",
                        "encode",
                        "--format",
                        "jpeg",
                        "--unknown",
                        "10",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects options on decode step",
          "[cli][transition][validation]") {
  for (const auto *option : {
           "--format",
           "--quality",
           "--seed",
           "--probability",
           "--begin",
           "--end",
       }) {
    CAPTURE(option);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.png",
                          "decode",
                          option,
                          "10",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects malformed JPEG quality values",
          "[cli][transition][validation]") {
  for (const auto *value : {
           "abc",
           "90.5",
           "90abc",
           "999999999999999999999",
       }) {
    CAPTURE(value);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.png",
                          "output.jpg",
                          "encode",
                          "--format",
                          "jpeg",
                          "--quality",
                          value,
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects duplicate encoding options",
          "[cli][transition][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.jpg",
                        "encode",
                        "--format",
                        "png",
                        "--format",
                        "jpeg",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.jpg",
                        "encode",
                        "--format",
                        "jpeg",
                        "--quality",
                        "80",
                        "--quality",
                        "90",
                    }),
                    std::invalid_argument);
}

// -----------------------------------------------------------------------------
// Pipeline ordering and composition
// -----------------------------------------------------------------------------

TEST_CASE("CLI preserves chained decoded effect order",
          "[cli][pipeline][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "invert",
      "--then",
      "shift-rb",
      "--offset",
      "15",
      "--then",
      "flip-bits",
      "--probability",
      "0.25",
  });

  REQUIRE(options.pipeline.size() == 3);

  get_decoded_effect<InvertEffect>(options.pipeline[0]);

  const auto &shift = get_decoded_effect<ShiftRBEffect>(options.pipeline[1]);

  const auto &flip = get_decoded_effect<FlipBitsEffect>(options.pipeline[2]);

  REQUIRE(shift.offset == 15);
  REQUIRE(flip.probability == 0.25);
  REQUIRE(flip.seed == 58);
}

TEST_CASE("CLI supports repeated decoded effects with independent parameters",
          "[cli][pipeline][decoded]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "shift-rb",
      "--offset",
      "10",
      "--then",
      "shift-rb",
      "--offset",
      "30",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(get_decoded_effect<ShiftRBEffect>(options.pipeline[0]).offset == 10);

  REQUIRE(get_decoded_effect<ShiftRBEffect>(options.pipeline[1]).offset == 30);
}

TEST_CASE("CLI preserves chained encoded effect order",
          "[cli][pipeline][encoded]") {
  const auto options = parse({
      "corrupt",       "input.jpg", "output.jpg", "flip-encoded-bits",
      "--probability", "0.125",     "--then",     "replace-bytes",
      "--probability", "0.25",      "--then",     "swap-blocks",
      "--block-size",  "32",        "--then",     "duplicate-blocks",
      "--count",       "3",         "--then",     "delete-blocks",
      "--count",       "2",
  });

  REQUIRE(options.pipeline.size() == 5);

  const auto &flip =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[0]);

  const auto &replace =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[1]);

  const auto &swap = get_encoded_effect<SwapBlocksEffect>(options.pipeline[2]);

  const auto &duplicate =
      get_encoded_effect<DuplicateBlocksEffect>(options.pipeline[3]);

  const auto &remove =
      get_encoded_effect<DeleteBlocksEffect>(options.pipeline[4]);

  REQUIRE(flip.probability == 0.125);
  REQUIRE(replace.probability == 0.25);
  REQUIRE(swap.block_size == 32);
  REQUIRE(duplicate.count == 3);
  REQUIRE(remove.count == 2);
}

TEST_CASE("CLI supports repeated encoded effects with independent parameters",
          "[cli][pipeline][encoded]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "swap-blocks",
      "--block-size",
      "8",
      "--count",
      "2",
      "--seed",
      "58",
      "--then",
      "swap-blocks",
      "--block-size",
      "32",
      "--count",
      "5",
      "--seed",
      "123",
  });

  REQUIRE(options.pipeline.size() == 2);

  const auto &first = get_encoded_effect<SwapBlocksEffect>(options.pipeline[0]);

  const auto &second =
      get_encoded_effect<SwapBlocksEffect>(options.pipeline[1]);

  REQUIRE(first.block_size == 8);
  REQUIRE(first.count == 2);
  REQUIRE(first.seed == 58);

  REQUIRE(second.block_size == 32);
  REQUIRE(second.count == 5);
  REQUIRE(second.seed == 123);
}

TEST_CASE("CLI preserves independent ranges across pipeline steps",
          "[cli][pipeline][encoded][range]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "replace-bytes",
      "--begin",
      "10",
      "--end",
      "100",
      "--then",
      "replace-bytes",
      "--begin",
      "200",
      "--end",
      "500",
      "--then",
      "replace-bytes",
  });

  REQUIRE(options.pipeline.size() == 3);

  const auto &first =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[0]);

  const auto &second =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[1]);

  const auto &third =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[2]);

  REQUIRE(first.range.has_value());
  REQUIRE(first.range->begin == 10);
  REQUIRE(first.range->end == 100);

  REQUIRE(second.range.has_value());
  REQUIRE(second.range->begin == 200);
  REQUIRE(second.range->end == 500);

  REQUIRE_FALSE(third.range.has_value());
}

TEST_CASE("CLI parses encoded to decoded pipeline", "[cli][pipeline][mixed]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.png",
      "flip-encoded-bits",
      "--probability",
      "0.0001",
      "--then",
      "decode",
      "--then",
      "invert",
  });

  REQUIRE(options.pipeline.size() == 3);

  const auto &flip =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[0]);

  REQUIRE(flip.probability == 0.0001);

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[1]));

  get_decoded_effect<InvertEffect>(options.pipeline[2]);
}

TEST_CASE("CLI parses decoded to encoded pipeline", "[cli][pipeline][mixed]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "invert",
      "--then",
      "encode",
      "--format",
      "jpeg",
      "--quality",
      "80",
      "--then",
      "replace-bytes",
      "--probability",
      "0.001",
  });

  REQUIRE(options.pipeline.size() == 3);

  get_decoded_effect<InvertEffect>(options.pipeline[0]);

  REQUIRE(std::holds_alternative<EncodeStep>(options.pipeline[1]));

  const auto &encoding = std::get<EncodeStep>(options.pipeline[1]).encoding;

  REQUIRE(std::holds_alternative<JpegEncoding>(encoding));
  REQUIRE(std::get<JpegEncoding>(encoding).quality == 80);

  const auto &replace =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[2]);

  REQUIRE(replace.probability == 0.001);
}

TEST_CASE("CLI parses multiple representation transitions",
          "[cli][pipeline][mixed][transition]") {
  const auto options = parse({
      "corrupt",       "input.jpg",
      "output.png",    "decode",
      "--then",        "invert",
      "--then",        "encode",
      "--format",      "jpeg",
      "--quality",     "75",
      "--then",        "flip-encoded-bits",
      "--probability", "0",
      "--then",        "decode",
      "--then",        "shift-rb",
      "--offset",      "10",
      "--then",        "encode",
      "--format",      "png",
  });

  REQUIRE(options.pipeline.size() == 7);

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[0]));

  get_decoded_effect<InvertEffect>(options.pipeline[1]);

  const auto &jpeg = std::get<EncodeStep>(options.pipeline[2]).encoding;

  REQUIRE(std::holds_alternative<JpegEncoding>(jpeg));
  REQUIRE(std::get<JpegEncoding>(jpeg).quality == 75);

  const auto &flip =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[3]);

  REQUIRE(flip.probability == 0.0);

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[4]));

  const auto &shift = get_decoded_effect<ShiftRBEffect>(options.pipeline[5]);

  REQUIRE(shift.offset == 10);

  const auto &png = std::get<EncodeStep>(options.pipeline[6]).encoding;

  REQUIRE(std::holds_alternative<PngEncoding>(png));
}

TEST_CASE("CLI preserves independent encoding configurations",
          "[cli][pipeline][transition]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--format",
      "jpeg",
      "--quality",
      "25",
      "--then",
      "decode",
      "--then",
      "encode",
      "--format",
      "jpeg",
      "--quality",
      "100",
  });

  REQUIRE(options.pipeline.size() == 3);

  const auto &first = std::get<EncodeStep>(options.pipeline[0]).encoding;

  const auto &second = std::get<EncodeStep>(options.pipeline[2]).encoding;

  REQUIRE(std::get<JpegEncoding>(first).quality == 25);

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[1]));

  REQUIRE(std::get<JpegEncoding>(second).quality == 100);
}

TEST_CASE("CLI parses transition-only pipelines",
          "[cli][pipeline][transition]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.png",
      "decode",
      "--then",
      "encode",
      "--format",
      "png",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[0]));

  const auto &encoding = std::get<EncodeStep>(options.pipeline[1]).encoding;

  REQUIRE(std::holds_alternative<PngEncoding>(encoding));
}

TEST_CASE("CLI does not insert implicit representation transitions",
          "[cli][pipeline][mixed]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "invert",
      "--then",
      "flip-encoded-bits",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(std::holds_alternative<Effect>(options.pipeline[0]));

  REQUIRE(std::holds_alternative<EncodedEffect>(options.pipeline[1]));
}

TEST_CASE("CLI preserves explicitly repeated transitions",
          "[cli][pipeline][transition]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.png",
      "decode",
      "--then",
      "decode",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[0]));

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[1]));
}

TEST_CASE("CLI does not leak options between steps", "[cli][pipeline]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "flip-bits",
      "--probability",
      "0.75",
      "--seed",
      "123",
      "--then",
      "encode",
      "--format",
      "jpeg",
      "--then",
      "flip-encoded-bits",
  });

  REQUIRE(options.pipeline.size() == 3);

  const auto &decoded = get_decoded_effect<FlipBitsEffect>(options.pipeline[0]);

  const auto &encoded =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[2]);

  REQUIRE(decoded.probability == 0.75);
  REQUIRE(decoded.seed == 123);

  REQUIRE(encoded.probability == 0.0001);
  REQUIRE(encoded.seed == 58);
  REQUIRE_FALSE(encoded.range.has_value());
}

// -----------------------------------------------------------------------------
// General CLI validation
// -----------------------------------------------------------------------------

TEST_CASE("CLI rejects missing required arguments", "[cli][validation]") {
  REQUIRE_THROWS_AS(parse({"corrupt"}), std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"corrupt", "input.png"}), std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"corrupt", "input.png", "output.png"}),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects unknown effects", "[cli][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "unknown",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects unknown steps within pipelines",
          "[cli][pipeline][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "invert",
                        "--then",
                        "unknown",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects unknown effect options", "[cli][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "invert",
                        "--unknown",
                        "10",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects options belonging to other effects",
          "[cli][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "invert",
                        "--offset",
                        "10",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects unknown encoded effect options",
          "[cli][encoded][validation]") {
  for (const auto *name : {
           "flip-encoded-bits",
           "replace-bytes",
           "swap-blocks",
           "duplicate-blocks",
           "delete-blocks",
       }) {
    CAPTURE(name);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--unknown",
                          "10",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects incompatible encoded effect options",
          "[cli][encoded][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "swap-blocks",
                        "--probability",
                        "0.25",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-bytes",
                        "--block-size",
                        "16",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "flip-encoded-bits",
                        "--count",
                        "5",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "delete-blocks",
                        "--direction",
                        "horizontal",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects duplicate options", "[cli][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "shift-rb",
                        "--offset",
                        "10",
                        "--offset",
                        "20",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects duplicate encoded effect options",
          "[cli][encoded][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-bytes",
                        "--seed",
                        "58",
                        "--seed",
                        "123",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "swap-blocks",
                        "--count",
                        "2",
                        "--count",
                        "5",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects missing option values", "[cli][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "shift-rb",
                        "--offset",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "shift-rb",
                        "--offset",
                        "--then",
                        "invert",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects missing encoded option values",
          "[cli][encoded][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "swap-blocks",
                        "--block-size",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-bytes",
                        "--seed",
                        "--then",
                        "decode",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects missing encoding option values",
          "[cli][transition][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.jpg",
                        "encode",
                        "--format",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.jpg",
                        "encode",
                        "--format",
                        "jpeg",
                        "--quality",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects unexpected positional arguments", "[cli][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "invert",
                        "shift-rb",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects incomplete effect chains",
          "[cli][pipeline][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "invert",
                        "--then",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "invert",
                        "--then",
                        "--then",
                        "invert",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects leading pipeline separator",
          "[cli][pipeline][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "--then",
                        "invert",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects incomplete transition chains",
          "[cli][pipeline][transition][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.png",
                        "decode",
                        "--then",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.jpg",
                        "encode",
                        "--format",
                        "jpeg",
                        "--then",
                    }),
                    std::invalid_argument);
}

// -----------------------------------------------------------------------------
// Numeric validation
// -----------------------------------------------------------------------------

TEST_CASE("CLI rejects invalid integer values", "[cli][validation]") {
  for (const auto *value : {
           "abc",
           "10.5",
           "10abc",
           "999999999999999999999",
       }) {
    CAPTURE(value);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.png",
                          "output.png",
                          "shift-rb",
                          "--offset",
                          value,
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects invalid unsigned seed values", "[cli][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "flip-bits",
                        "--seed",
                        "-1",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "flip-bits",
                        "--seed",
                        "4294967296",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects invalid encoded effect seeds",
          "[cli][encoded][validation]") {
  for (const auto *name : {
           "flip-encoded-bits",
           "replace-bytes",
           "swap-blocks",
           "duplicate-blocks",
           "delete-blocks",
       }) {
    CAPTURE(name);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--seed",
                          "-1",
                      }),
                      std::invalid_argument);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--seed",
                          "4294967296",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI accepts unsigned seed boundaries", "[cli]") {
  const auto minimum = parse({
      "corrupt",
      "input.png",
      "output.png",
      "flip-bits",
      "--seed",
      "0",
  });

  const auto maximum = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "replace-bytes",
      "--seed",
      "4294967295",
  });

  REQUIRE(minimum.pipeline.size() == 1);
  REQUIRE(maximum.pipeline.size() == 1);

  REQUIRE(get_decoded_effect<FlipBitsEffect>(minimum.pipeline[0]).seed == 0);

  REQUIRE(get_encoded_effect<ReplaceBytesEffect>(maximum.pipeline[0]).seed ==
          4294967295u);
}

TEST_CASE("CLI rejects invalid floating-point values", "[cli][validation]") {
  for (const auto *value : {
           "abc",
           "0.25abc",
           "nan",
           "inf",
           "1e999",
       }) {
    CAPTURE(value);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.png",
                          "output.png",
                          "flip-bits",
                          "--probability",
                          value,
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects invalid encoded probabilities",
          "[cli][encoded][validation]") {
  for (const auto *name : {
           "flip-encoded-bits",
           "replace-bytes",
       }) {
    for (const auto *value : {
             "abc",
             "0.25abc",
             "nan",
             "inf",
             "-inf",
             "1e999",
         }) {
      CAPTURE(name, value);

      REQUIRE_THROWS_AS(parse({
                            "corrupt",
                            "input.jpg",
                            "output.jpg",
                            name,
                            "--probability",
                            value,
                        }),
                        std::invalid_argument);
    }
  }
}

TEST_CASE("CLI parses probabilities expressed in scientific notation",
          "[cli][encoded]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-encoded-bits",
      "--probability",
      "1e-4",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.0001);
}

TEST_CASE("CLI rejects negative block sizes", "[cli][encoded][validation]") {
  for (const auto *name : {
           "swap-blocks",
           "duplicate-blocks",
           "delete-blocks",
       }) {
    CAPTURE(name);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--block-size",
                          "-1",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects negative block counts", "[cli][encoded][validation]") {
  for (const auto *name : {
           "swap-blocks",
           "duplicate-blocks",
           "delete-blocks",
       }) {
    CAPTURE(name);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--count",
                          "-1",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects malformed block sizes and counts",
          "[cli][encoded][validation]") {
  for (const auto *name : {
           "swap-blocks",
           "duplicate-blocks",
           "delete-blocks",
       }) {
    for (const auto *value : {"abc", "1.5", "10abc"}) {
      CAPTURE(name, value);

      REQUIRE_THROWS_AS(parse({
                            "corrupt",
                            "input.jpg",
                            "output.jpg",
                            name,
                            "--block-size",
                            value,
                        }),
                        std::invalid_argument);

      REQUIRE_THROWS_AS(parse({
                            "corrupt",
                            "input.jpg",
                            "output.jpg",
                            name,
                            "--count",
                            value,
                        }),
                        std::invalid_argument);
    }
  }
}

TEST_CASE("CLI rejects overflowing block sizes and counts",
          "[cli][encoded][validation]") {
  for (const auto *name : {
           "swap-blocks",
           "duplicate-blocks",
           "delete-blocks",
       }) {
    CAPTURE(name);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--block-size",
                          "999999999999999999999999999999",
                      }),
                      std::invalid_argument);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--count",
                          "999999999999999999999999999999",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI accepts zero block count", "[cli][encoded]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "swap-blocks",
      "--count",
      "0",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<SwapBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.count == 0);
}

TEST_CASE("CLI rejects invalid directions", "[cli][decoded][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "scanlines",
                        "--direction",
                        "diagonal",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "pixel-sort",
                        "--direction",
                        "diagonal",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects invalid pixel sorting orders",
          "[cli][decoded][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "pixel-sort",
                        "--order",
                        "random",
                    }),
                    std::invalid_argument);
}

// -----------------------------------------------------------------------------
// Validation delegated to the core library
// -----------------------------------------------------------------------------

TEST_CASE("CLI delegates probability bounds validation to core",
          "[cli][validation][delegation]") {
  const auto decoded = parse({
      "corrupt",
      "input.png",
      "output.png",
      "flip-bits",
      "--probability",
      "1.5",
  });

  const auto encoded = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "replace-bytes",
      "--probability",
      "-0.5",
  });

  REQUIRE(decoded.pipeline.size() == 1);
  REQUIRE(encoded.pipeline.size() == 1);

  REQUIRE(get_decoded_effect<FlipBitsEffect>(decoded.pipeline[0]).probability ==
          1.5);

  REQUIRE(
      get_encoded_effect<ReplaceBytesEffect>(encoded.pipeline[0]).probability ==
      -0.5);
}

TEST_CASE("CLI delegates JPEG quality bounds validation to core",
          "[cli][transition][validation][delegation]") {
  const auto minimum = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--format",
      "jpeg",
      "--quality",
      "0",
  });

  const auto maximum = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--format",
      "jpeg",
      "--quality",
      "101",
  });

  REQUIRE(minimum.pipeline.size() == 1);
  REQUIRE(maximum.pipeline.size() == 1);

  const auto &min_encoding = std::get<EncodeStep>(minimum.pipeline[0]).encoding;

  const auto &max_encoding = std::get<EncodeStep>(maximum.pipeline[0]).encoding;

  REQUIRE(std::get<JpegEncoding>(min_encoding).quality == 0);
  REQUIRE(std::get<JpegEncoding>(max_encoding).quality == 101);
}

TEST_CASE("CLI delegates zero block size validation to core",
          "[cli][encoded][validation][delegation]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "swap-blocks",
      "--block-size",
      "0",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<SwapBlocksEffect>(options.pipeline[0]);

  REQUIRE(effect.block_size == 0);
}

TEST_CASE("CLI delegates buffer-dependent range validation to core",
          "[cli][encoded][range][validation][delegation]") {
  const auto options = parse({
      "corrupt",
      "nonexistent-input.jpg",
      "output.jpg",
      "replace-bytes",
      "--begin",
      "1000000",
      "--end",
      "2000000",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<ReplaceBytesEffect>(options.pipeline[0]);

  REQUIRE(effect.range.has_value());
  REQUIRE(effect.range->begin == 1000000);
  REQUIRE(effect.range->end == 2000000);
}

TEST_CASE("CLI parses JPEG bit flipping defaults", "[cli][jpeg][encoded]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
  });

  REQUIRE(options.input == "input.jpg");
  REQUIRE(options.output == "output.jpg");
  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline.front());

  REQUIRE(effect.probability == 0.0001);
  REQUIRE(effect.seed == 58);
}

TEST_CASE("CLI parses custom JPEG bit flipping options",
          "[cli][jpeg][encoded]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
      "--probability",
      "0.025",
      "--seed",
      "123",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline.front());

  REQUIRE(effect.probability == 0.025);
  REQUIRE(effect.seed == 123);
}

TEST_CASE("CLI parses JPEG byte replacement defaults", "[cli][jpeg][encoded]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "replace-jpeg-bytes",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline.front());

  REQUIRE(effect.probability == 0.001);
  REQUIRE(effect.seed == 58);
}

TEST_CASE("CLI parses custom JPEG byte replacement options",
          "[cli][jpeg][encoded]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "replace-jpeg-bytes",
      "--probability",
      "0.05",
      "--seed",
      "123",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect =
      get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline.front());

  REQUIRE(effect.probability == 0.05);
  REQUIRE(effect.seed == 123);
}

TEST_CASE("CLI accepts JPEG effect options in arbitrary order",
          "[cli][jpeg][configuration]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
      "--seed",
      "123",
      "--probability",
      "0.25",
  });

  const auto &effect =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline.front());

  REQUIRE(effect.probability == 0.25);
  REQUIRE(effect.seed == 123);
}

TEST_CASE("CLI parses zero probability JPEG effects",
          "[cli][jpeg][configuration]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
      "--probability",
      "0",
      "--then",
      "replace-jpeg-bytes",
      "--probability",
      "0",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[0]).probability ==
      0.0);

  REQUIRE(get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[1])
              .probability == 0.0);
}

TEST_CASE("CLI parses maximum probability JPEG effects",
          "[cli][jpeg][configuration]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
      "--probability",
      "1",
      "--then",
      "replace-jpeg-bytes",
      "--probability",
      "1",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[0]).probability ==
      1.0);

  REQUIRE(get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[1])
              .probability == 1.0);
}

TEST_CASE("CLI parses scientific notation for JPEG probabilities",
          "[cli][jpeg][configuration]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
      "--probability",
      "1e-5",
      "--then",
      "replace-jpeg-bytes",
      "--probability",
      "2e-4",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[0]).probability ==
      0.00001);

  REQUIRE(get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[1])
              .probability == 0.0002);
}

TEST_CASE("CLI parses multiple JPEG effects", "[cli][jpeg][pipeline]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
      "--probability",
      "0.01",
      "--seed",
      "58",
      "--then",
      "replace-jpeg-bytes",
      "--probability",
      "0.02",
      "--seed",
      "123",
      "--then",
      "flip-jpeg-bits",
      "--probability",
      "0.03",
  });

  REQUIRE(options.pipeline.size() == 3);

  const auto &first =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[0]);

  const auto &second =
      get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[1]);

  const auto &third =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[2]);

  REQUIRE(first.probability == 0.01);
  REQUIRE(first.seed == 58);

  REQUIRE(second.probability == 0.02);
  REQUIRE(second.seed == 123);

  REQUIRE(third.probability == 0.03);
  REQUIRE(third.seed == 58);
}

TEST_CASE("CLI combines raw and JPEG-aware encoded effects",
          "[cli][jpeg][mixed]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-encoded-bits",
      "--probability",
      "0.001",
      "--begin",
      "100",
      "--end",
      "200",
      "--then",
      "flip-jpeg-bits",
      "--probability",
      "0.01",
      "--then",
      "replace-jpeg-bytes",
      "--probability",
      "0.02",
  });

  REQUIRE(options.pipeline.size() == 3);

  const auto &raw =
      get_encoded_effect<FlipEncodedBitsEffect>(options.pipeline[0]);

  const auto &flip =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[1]);

  const auto &replace =
      get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[2]);

  REQUIRE(raw.probability == 0.001);
  REQUIRE(raw.range.has_value());
  REQUIRE(raw.range->begin == 100);
  REQUIRE(raw.range->end == 200);

  REQUIRE(flip.probability == 0.01);
  REQUIRE(replace.probability == 0.02);
}

TEST_CASE("CLI parses JPEG encoding followed by JPEG corruption",
          "[cli][jpeg][transition]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "encode",
      "--format",
      "jpeg",
      "--quality",
      "85",
      "--then",
      "flip-jpeg-bits",
      "--probability",
      "0.01",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(std::holds_alternative<EncodeStep>(options.pipeline[0]));

  const auto &step = std::get<EncodeStep>(options.pipeline[0]);

  REQUIRE(std::holds_alternative<JpegEncoding>(step.encoding));
  REQUIRE(std::get<JpegEncoding>(step.encoding).quality == 85);

  const auto &effect =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[1]);

  REQUIRE(effect.probability == 0.01);
  REQUIRE(effect.seed == 58);
}

TEST_CASE("CLI parses JPEG corruption followed by decoding",
          "[cli][jpeg][transition]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.png",
      "replace-jpeg-bytes",
      "--probability",
      "0.001",
      "--then",
      "decode",
  });

  REQUIRE(options.pipeline.size() == 2);

  const auto &effect =
      get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.001);
  REQUIRE(effect.seed == 58);

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[1]));
}

TEST_CASE("CLI combines decoded and JPEG-aware effects", "[cli][jpeg][mixed]") {
  const auto options = parse({
      "corrupt",       "input.png", "output.jpg", "invert",
      "--then",        "shift-rb",  "--offset",   "10",
      "--then",        "encode",    "--format",   "jpeg",
      "--quality",     "90",        "--then",     "flip-jpeg-bits",
      "--probability", "0.001",     "--then",     "replace-jpeg-bytes",
      "--probability", "0.002",     "--seed",     "123",
  });

  REQUIRE(options.pipeline.size() == 5);

  REQUIRE(std::holds_alternative<Effect>(options.pipeline[0]));

  REQUIRE(std::holds_alternative<InvertEffect>(
      std::get<Effect>(options.pipeline[0])));

  const auto &shift = get_decoded_effect<ShiftRBEffect>(options.pipeline[1]);

  REQUIRE(shift.offset == 10);

  REQUIRE(std::holds_alternative<EncodeStep>(options.pipeline[2]));

  const auto &encoding = std::get<EncodeStep>(options.pipeline[2]).encoding;

  REQUIRE(std::holds_alternative<JpegEncoding>(encoding));
  REQUIRE(std::get<JpegEncoding>(encoding).quality == 90);

  const auto &flip =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[3]);

  const auto &replace =
      get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[4]);

  REQUIRE(flip.probability == 0.001);
  REQUIRE(flip.seed == 58);

  REQUIRE(replace.probability == 0.002);
  REQUIRE(replace.seed == 123);
}

TEST_CASE("CLI supports JPEG corruption between representation transitions",
          "[cli][jpeg][mixed]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "encode",
      "--format",
      "jpeg",
      "--then",
      "flip-jpeg-bits",
      "--then",
      "decode",
      "--then",
      "invert",
      "--then",
      "encode",
      "--format",
      "png",
  });

  REQUIRE(options.pipeline.size() == 5);

  REQUIRE(std::holds_alternative<EncodeStep>(options.pipeline[0]));

  REQUIRE(std::holds_alternative<JpegEncoding>(
      std::get<EncodeStep>(options.pipeline[0]).encoding));

  REQUIRE(
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[1]).probability ==
      0.0001);

  REQUIRE(std::holds_alternative<DecodeStep>(options.pipeline[2]));

  REQUIRE(std::holds_alternative<Effect>(options.pipeline[3]));

  REQUIRE(std::holds_alternative<InvertEffect>(
      std::get<Effect>(options.pipeline[3])));

  REQUIRE(std::holds_alternative<EncodeStep>(options.pipeline[4]));

  REQUIRE(std::holds_alternative<PngEncoding>(
      std::get<EncodeStep>(options.pipeline[4]).encoding));
}

TEST_CASE("CLI isolates options between JPEG effects",
          "[cli][jpeg][pipeline]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
      "--probability",
      "0.5",
      "--seed",
      "123",
      "--then",
      "replace-jpeg-bytes",
      "--then",
      "flip-jpeg-bits",
  });

  REQUIRE(options.pipeline.size() == 3);

  const auto &first =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[0]);

  const auto &second =
      get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[1]);

  const auto &third =
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[2]);

  REQUIRE(first.probability == 0.5);
  REQUIRE(first.seed == 123);

  REQUIRE(second.probability == 0.001);
  REQUIRE(second.seed == 58);

  REQUIRE(third.probability == 0.0001);
  REQUIRE(third.seed == 58);
}

TEST_CASE("CLI rejects byte ranges for JPEG bit flipping",
          "[cli][jpeg][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "flip-jpeg-bits",
                        "--begin",
                        "100",
                        "--end",
                        "200",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects byte ranges for JPEG byte replacement",
          "[cli][jpeg][validation]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.jpg",
                        "output.jpg",
                        "replace-jpeg-bytes",
                        "--begin",
                        "100",
                        "--end",
                        "200",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects individual byte range options for JPEG effects",
          "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--begin",
                          "100",
                      }),
                      std::invalid_argument);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--end",
                          "200",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects unknown JPEG effect options",
          "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--unknown",
                          "1",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects block options for JPEG effects",
          "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--block-size",
                          "16",
                      }),
                      std::invalid_argument);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--count",
                          "2",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects encoding options for JPEG effects",
          "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--quality",
                          "90",
                      }),
                      std::invalid_argument);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--format",
                          "jpeg",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects duplicate JPEG probability options",
          "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--probability",
                          "0.1",
                          "--probability",
                          "0.2",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects duplicate JPEG seed options",
          "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--seed",
                          "58",
                          "--seed",
                          "123",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects missing JPEG probability values",
          "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--probability",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects missing JPEG seed values", "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--seed",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects malformed JPEG probabilities",
          "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    for (const auto *value : {"abc", "0.1abc", "", "0.1.2"}) {
      REQUIRE_THROWS_AS(parse({
                            "corrupt",
                            "input.jpg",
                            "output.jpg",
                            name,
                            "--probability",
                            value,
                        }),
                        std::invalid_argument);
    }
  }
}

TEST_CASE("CLI rejects nonfinite JPEG probabilities",
          "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    for (const auto *value : {"nan", "inf", "-inf", "1e999"}) {
      REQUIRE_THROWS_AS(parse({
                            "corrupt",
                            "input.jpg",
                            "output.jpg",
                            name,
                            "--probability",
                            value,
                        }),
                        std::invalid_argument);
    }
  }
}

TEST_CASE("CLI rejects malformed JPEG seeds", "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    for (const auto *value : {"abc", "58abc", "58.5", ""}) {
      REQUIRE_THROWS_AS(parse({
                            "corrupt",
                            "input.jpg",
                            "output.jpg",
                            name,
                            "--seed",
                            value,
                        }),
                        std::invalid_argument);
    }
  }
}

TEST_CASE("CLI rejects negative JPEG seeds", "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--seed",
                          "-1",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects overflowing JPEG seeds", "[cli][jpeg][validation]") {
  for (const auto *name : {"flip-jpeg-bits", "replace-jpeg-bytes"}) {
    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.jpg",
                          "output.jpg",
                          name,
                          "--seed",
                          "4294967296",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI accepts JPEG seed boundaries", "[cli][jpeg][configuration]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
      "--seed",
      "0",
      "--then",
      "replace-jpeg-bytes",
      "--seed",
      "4294967295",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[0]).seed ==
          0);

  REQUIRE(
      get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[1]).seed ==
      4294967295u);
}

TEST_CASE("CLI delegates JPEG probability bounds to core validation",
          "[cli][jpeg][delegation]") {
  const auto options = parse({
      "corrupt",
      "input.jpg",
      "output.jpg",
      "flip-jpeg-bits",
      "--probability",
      "-0.1",
      "--then",
      "replace-jpeg-bytes",
      "--probability",
      "1.1",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[0]).probability ==
      -0.1);

  REQUIRE(get_encoded_effect<ReplaceJpegBytesEffect>(options.pipeline[1])
              .probability == 1.1);
}

TEST_CASE("CLI delegates JPEG format validation to core execution",
          "[cli][jpeg][delegation]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "flip-jpeg-bits",
  });

  REQUIRE(options.input == "input.png");
  REQUIRE(options.pipeline.size() == 1);

  REQUIRE(
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[0]).probability ==
      0.0001);
}

TEST_CASE("CLI does not insert implicit JPEG encoding transitions",
          "[cli][jpeg][delegation]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.jpg",
      "invert",
      "--then",
      "flip-jpeg-bits",
  });

  REQUIRE(options.pipeline.size() == 2);

  REQUIRE(std::holds_alternative<Effect>(options.pipeline[0]));

  REQUIRE(std::holds_alternative<InvertEffect>(
      std::get<Effect>(options.pipeline[0])));

  REQUIRE(std::holds_alternative<EncodedEffect>(options.pipeline[1]));

  REQUIRE(
      get_encoded_effect<FlipJpegBitsEffect>(options.pipeline[1]).probability ==
      0.0001);
}

// -----------------------------------------------------------------------------
// Dithering
// -----------------------------------------------------------------------------

TEST_CASE("CLI applies default dithering parameters",
          "[cli][decoded][dither]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "dither",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<DitherEffect>(options.pipeline[0]);

  REQUIRE(effect.algorithm == DitherAlgorithm::Ordered);
  REQUIRE(effect.levels == 2);
  REQUIRE(effect.monochrome);
  REQUIRE(effect.matrix_size == 4);
}

TEST_CASE("CLI parses custom dithering parameters", "[cli][decoded][dither]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "dither",
      "--algorithm",
      "ordered",
      "--levels",
      "4",
      "--monochrome",
      "false",
      "--matrix-size",
      "8",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<DitherEffect>(options.pipeline[0]);

  REQUIRE(effect.algorithm == DitherAlgorithm::Ordered);
  REQUIRE(effect.levels == 4);
  REQUIRE_FALSE(effect.monochrome);
  REQUIRE(effect.matrix_size == 8);
}

TEST_CASE("CLI parses all dithering algorithms", "[cli][decoded][dither]") {
  const auto ordered = parse({
      "corrupt",
      "input.png",
      "output.png",
      "dither",
      "--algorithm",
      "ordered",
  });

  const auto floyd = parse({
      "corrupt",
      "input.png",
      "output.png",
      "dither",
      "--algorithm",
      "floyd-steinberg",
  });

  const auto atkinson = parse({
      "corrupt",
      "input.png",
      "output.png",
      "dither",
      "--algorithm",
      "atkinson",
  });

  REQUIRE(ordered.pipeline.size() == 1);
  REQUIRE(floyd.pipeline.size() == 1);
  REQUIRE(atkinson.pipeline.size() == 1);

  REQUIRE(get_decoded_effect<DitherEffect>(ordered.pipeline[0]).algorithm ==
          DitherAlgorithm::Ordered);

  REQUIRE(get_decoded_effect<DitherEffect>(floyd.pipeline[0]).algorithm ==
          DitherAlgorithm::FloydSteinberg);

  REQUIRE(get_decoded_effect<DitherEffect>(atkinson.pipeline[0]).algorithm ==
          DitherAlgorithm::Atkinson);
}

TEST_CASE("CLI parses both dithering monochrome values",
          "[cli][decoded][dither]") {
  const auto monochrome = parse({
      "corrupt",
      "input.png",
      "output.png",
      "dither",
      "--monochrome",
      "true",
  });

  const auto color = parse({
      "corrupt",
      "input.png",
      "output.png",
      "dither",
      "--monochrome",
      "false",
  });

  REQUIRE(monochrome.pipeline.size() == 1);
  REQUIRE(color.pipeline.size() == 1);

  REQUIRE(get_decoded_effect<DitherEffect>(monochrome.pipeline[0]).monochrome);

  REQUIRE_FALSE(get_decoded_effect<DitherEffect>(color.pipeline[0]).monochrome);
}

TEST_CASE("CLI parses dithering level boundaries", "[cli][decoded][dither]") {
  for (int levels : {2, 256}) {
    CAPTURE(levels);

    const auto options = parse({
        "corrupt",
        "input.png",
        "output.png",
        "dither",
        "--levels",
        std::to_string(levels),
    });

    REQUIRE(options.pipeline.size() == 1);

    REQUIRE(get_decoded_effect<DitherEffect>(options.pipeline[0]).levels ==
            levels);
  }
}

TEST_CASE("CLI parses supported Bayer matrix sizes", "[cli][decoded][dither]") {
  for (int matrix_size : {2, 4, 8}) {
    CAPTURE(matrix_size);

    const auto options = parse({
        "corrupt",
        "input.png",
        "output.png",
        "dither",
        "--matrix-size",
        std::to_string(matrix_size),
    });

    REQUIRE(options.pipeline.size() == 1);

    REQUIRE(get_decoded_effect<DitherEffect>(options.pipeline[0]).matrix_size ==
            matrix_size);
  }
}

TEST_CASE("CLI accepts dithering options in arbitrary order",
          "[cli][decoded][dither]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "dither",
      "--matrix-size",
      "8",
      "--monochrome",
      "false",
      "--levels",
      "4",
      "--algorithm",
      "atkinson",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<DitherEffect>(options.pipeline[0]);

  REQUIRE(effect.algorithm == DitherAlgorithm::Atkinson);
  REQUIRE(effect.levels == 4);
  REQUIRE_FALSE(effect.monochrome);
  REQUIRE(effect.matrix_size == 8);
}

TEST_CASE("CLI defers dithering level validation to execution",
          "[cli][decoded][dither][validation]") {
  for (int levels : {-1, 0, 1, 257}) {
    CAPTURE(levels);

    const auto options = parse({
        "corrupt",
        "input.png",
        "output.png",
        "dither",
        "--levels",
        std::to_string(levels),
    });

    REQUIRE(options.pipeline.size() == 1);

    const auto &effect = get_decoded_effect<DitherEffect>(options.pipeline[0]);

    REQUIRE(effect.levels == levels);

    auto image = Image::create(1, 1, {100, 150, 200, 58});

    REQUIRE_THROWS_AS(apply_effect(image, Effect{effect}),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI defers dithering matrix validation to execution",
          "[cli][decoded][dither][validation]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "dither",
      "--matrix-size",
      "3",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = get_decoded_effect<DitherEffect>(options.pipeline[0]);

  REQUIRE(effect.matrix_size == 3);

  auto image = Image::create(1, 1, {100, 150, 200, 58});

  REQUIRE_THROWS_AS(apply_effect(image, Effect{effect}), std::invalid_argument);
}

TEST_CASE("CLI rejects unsupported dithering algorithms",
          "[cli][decoded][dither][validation]") {
  for (const auto *value : {
           "",
           "unknown",
           "bayer",
           "floyd",
           "ORDERED",
       }) {
    CAPTURE(value);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.png",
                          "output.png",
                          "dither",
                          "--algorithm",
                          value,
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects malformed dithering boolean values",
          "[cli][decoded][dither][validation]") {
  for (const auto *value : {
           "",
           "yes",
           "no",
           "1",
           "0",
           "TRUE",
           "unknown",
       }) {
    CAPTURE(value);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.png",
                          "output.png",
                          "dither",
                          "--monochrome",
                          value,
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects malformed dithering integer parameters",
          "[cli][decoded][dither][validation]") {
  for (const auto *option : {
           "--levels",
           "--matrix-size",
       }) {
    for (const auto *value : {
             "",
             "abc",
             "2.5",
             "4abc",
             "999999999999999999999",
         }) {
      CAPTURE(option, value);

      REQUIRE_THROWS_AS(parse({
                            "corrupt",
                            "input.png",
                            "output.png",
                            "dither",
                            option,
                            value,
                        }),
                        std::invalid_argument);
    }
  }
}

TEST_CASE("CLI rejects unknown dithering options",
          "[cli][decoded][dither][validation]") {
  for (const auto *option : {
           "--unknown",
           "--seed",
           "--probability",
           "--direction",
       }) {
    CAPTURE(option);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.png",
                          "output.png",
                          "dither",
                          option,
                          "10",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects duplicate dithering options",
          "[cli][decoded][dither][validation]") {
  for (const auto *option : {
           "--algorithm",
           "--levels",
           "--monochrome",
           "--matrix-size",
       }) {
    CAPTURE(option);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.png",
                          "output.png",
                          "dither",
                          option,
                          "2",
                          option,
                          "4",
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI rejects missing dithering option values",
          "[cli][decoded][dither][validation]") {
  for (const auto *option : {
           "--algorithm",
           "--levels",
           "--monochrome",
           "--matrix-size",
       }) {
    CAPTURE(option);

    REQUIRE_THROWS_AS(parse({
                          "corrupt",
                          "input.png",
                          "output.png",
                          "dither",
                          option,
                      }),
                      std::invalid_argument);
  }
}

TEST_CASE("CLI preserves independent dithering configurations",
          "[cli][pipeline][decoded][dither]") {
  const auto options = parse({
      "corrupt",      "input.png", "output.png",    "dither",
      "--algorithm",  "ordered",   "--levels",      "4",
      "--monochrome", "false",     "--matrix-size", "8",
      "--then",       "invert",    "--then",        "dither",
      "--algorithm",  "atkinson",  "--levels",      "2",
      "--monochrome", "true",
  });

  REQUIRE(options.pipeline.size() == 3);

  const auto &first = get_decoded_effect<DitherEffect>(options.pipeline[0]);

  get_decoded_effect<InvertEffect>(options.pipeline[1]);

  const auto &second = get_decoded_effect<DitherEffect>(options.pipeline[2]);

  REQUIRE(first.algorithm == DitherAlgorithm::Ordered);
  REQUIRE(first.levels == 4);
  REQUIRE_FALSE(first.monochrome);
  REQUIRE(first.matrix_size == 8);

  REQUIRE(second.algorithm == DitherAlgorithm::Atkinson);
  REQUIRE(second.levels == 2);
  REQUIRE(second.monochrome);
  REQUIRE(second.matrix_size == 4);
}
