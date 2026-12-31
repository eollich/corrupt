#include "cli.h"
#include "effects.h"
#include "encoded_pipeline.h"
#include "pipeline.h"
#include "unified_pipeline.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace {

corrupt::CliOptions parse(std::initializer_list<std::string_view> arguments) {
  std::vector<std::string> storage{
      "corrupt",
      "input.png",
      "output.png",
  };

  for (const auto argument : arguments) {
    storage.emplace_back(argument);
  }

  std::vector<char *> argv;
  argv.reserve(storage.size());

  for (auto &argument : storage) {
    argv.push_back(argument.data());
  }

  return corrupt::parse_cli(static_cast<int>(argv.size()), argv.data());
}

template <typename T>
T decoded_config(const corrupt::CliOptions &options, std::size_t index = 0) {
  return std::get<T>(std::get<corrupt::Effect>(options.pipeline.at(index)));
}

template <typename T>
T encoded_config(const corrupt::CliOptions &options, std::size_t index = 0) {
  return std::get<T>(
      std::get<corrupt::EncodedEffect>(options.pipeline.at(index)));
}

class CoutCapture {
public:
  CoutCapture() : original_(std::cout.rdbuf(buffer_.rdbuf())) {}

  ~CoutCapture() { std::cout.rdbuf(original_); }

  CoutCapture(const CoutCapture &) = delete;
  CoutCapture &operator=(const CoutCapture &) = delete;

  std::string str() const { return buffer_.str(); }

private:
  std::ostringstream buffer_;
  std::streambuf *original_;
};

} // namespace

TEST_CASE("Generated CLI preserves decoded effect defaults",
          "[cli][cli-integration]") {
  const auto flip =
      decoded_config<corrupt::FlipBitsEffect>(parse({"flip-bits"}));

  REQUIRE(flip.probability == 0.02);
  REQUIRE(flip.seed == 58);

  const auto shift =
      decoded_config<corrupt::ShiftRBEffect>(parse({"shift-rb"}));

  REQUIRE(shift.offset == 20);

  const auto scanlines =
      decoded_config<corrupt::ScanlineEffect>(parse({"scanlines"}));

  REQUIRE(scanlines.probability == 0.25);
  REQUIRE(scanlines.max_offset == 100);
  REQUIRE(scanlines.thickness == 10);
  REQUIRE(scanlines.seed == 58);
  REQUIRE(scanlines.direction == corrupt::ScanlineDirection::Horizontal);

  const auto sort =
      decoded_config<corrupt::PixelSortEffect>(parse({"pixel-sort"}));

  REQUIRE(sort.min_luma == 0.0);
  REQUIRE(sort.max_luma == 255.0);
  REQUIRE(sort.ascending);
  REQUIRE(sort.direction == corrupt::ScanlineDirection::Horizontal);

  const auto dither = decoded_config<corrupt::DitherEffect>(parse({"dither"}));

  REQUIRE(dither.algorithm == corrupt::DitherAlgorithm::Ordered);
  REQUIRE(dither.levels == 2);
  REQUIRE(dither.monochrome);
  REQUIRE(dither.matrix_size == 4);
}

TEST_CASE("Generated CLI preserves encoded effect defaults",
          "[cli][cli-integration]") {
  const auto flip = encoded_config<corrupt::FlipEncodedBitsEffect>(
      parse({"flip-encoded-bits"}));

  REQUIRE(flip.probability == 0.0001);
  REQUIRE(flip.seed == 58);
  REQUIRE_FALSE(flip.range.has_value());

  const auto replace =
      encoded_config<corrupt::ReplaceBytesEffect>(parse({"replace-bytes"}));

  REQUIRE(replace.probability == 0.001);
  REQUIRE(replace.seed == 58);
  REQUIRE_FALSE(replace.range.has_value());

  const auto swap =
      encoded_config<corrupt::SwapBlocksEffect>(parse({"swap-blocks"}));

  REQUIRE(swap.block_size == 16);
  REQUIRE(swap.count == 1);
  REQUIRE(swap.seed == 58);
  REQUIRE_FALSE(swap.range.has_value());

  const auto duplicate = encoded_config<corrupt::DuplicateBlocksEffect>(
      parse({"duplicate-blocks"}));

  REQUIRE(duplicate.block_size == 16);
  REQUIRE(duplicate.count == 1);
  REQUIRE(duplicate.seed == 58);
  REQUIRE_FALSE(duplicate.range.has_value());

  const auto remove =
      encoded_config<corrupt::DeleteBlocksEffect>(parse({"delete-blocks"}));

  REQUIRE(remove.block_size == 16);
  REQUIRE(remove.count == 1);
  REQUIRE(remove.seed == 58);
  REQUIRE_FALSE(remove.range.has_value());

  const auto jpeg_flip =
      encoded_config<corrupt::FlipJpegBitsEffect>(parse({"flip-jpeg-bits"}));

  REQUIRE(jpeg_flip.probability == 0.0001);
  REQUIRE(jpeg_flip.seed == 58);

  const auto jpeg_replace = encoded_config<corrupt::ReplaceJpegBytesEffect>(
      parse({"replace-jpeg-bytes"}));

  REQUIRE(jpeg_replace.probability == 0.001);
  REQUIRE(jpeg_replace.seed == 58);
}

TEST_CASE("Generated CLI preserves explicit zero values",
          "[cli][cli-integration]") {
  const auto config = decoded_config<corrupt::FlipBitsEffect>(parse({
      "flip-bits",
      "--probability",
      "0",
      "--seed",
      "0",
  }));

  REQUIRE(config.probability == 0.0);
  REQUIRE(config.seed == 0);
}

TEST_CASE("Generated CLI preserves explicit false values",
          "[cli][cli-integration]") {
  const auto config = decoded_config<corrupt::DitherEffect>(parse({
      "dither",
      "--monochrome",
      "false",
  }));

  REQUIRE_FALSE(config.monochrome);
}

TEST_CASE("Generated CLI converts direction values", "[cli][cli-integration]") {
  const auto horizontal = decoded_config<corrupt::ScanlineEffect>(
      parse({"scanlines", "--direction", "horizontal"}));

  const auto vertical = decoded_config<corrupt::ScanlineEffect>(
      parse({"scanlines", "--direction", "vertical"}));

  const auto both = decoded_config<corrupt::ScanlineEffect>(
      parse({"scanlines", "--direction", "both"}));

  REQUIRE(horizontal.direction == corrupt::ScanlineDirection::Horizontal);

  REQUIRE(vertical.direction == corrupt::ScanlineDirection::Vertical);

  REQUIRE(both.direction == corrupt::ScanlineDirection::Both);
}

TEST_CASE("Generated CLI converts dithering algorithm values",
          "[cli][cli-integration]") {
  const auto ordered = decoded_config<corrupt::DitherEffect>(
      parse({"dither", "--algorithm", "ordered"}));

  const auto floyd = decoded_config<corrupt::DitherEffect>(
      parse({"dither", "--algorithm", "floyd-steinberg"}));

  const auto atkinson = decoded_config<corrupt::DitherEffect>(
      parse({"dither", "--algorithm", "atkinson"}));

  REQUIRE(ordered.algorithm == corrupt::DitherAlgorithm::Ordered);

  REQUIRE(floyd.algorithm == corrupt::DitherAlgorithm::FloydSteinberg);

  REQUIRE(atkinson.algorithm == corrupt::DitherAlgorithm::Atkinson);
}

TEST_CASE("Generated CLI converts mapped sort orders",
          "[cli][cli-integration]") {
  const auto ascending = decoded_config<corrupt::PixelSortEffect>(
      parse({"pixel-sort", "--order", "ascending"}));

  const auto descending = decoded_config<corrupt::PixelSortEffect>(
      parse({"pixel-sort", "--order", "descending"}));

  REQUIRE(ascending.ascending);
  REQUIRE_FALSE(descending.ascending);
}

TEST_CASE("Generated CLI preserves explicit byte ranges",
          "[cli][cli-integration]") {
  const auto config = encoded_config<corrupt::SwapBlocksEffect>(parse({
      "swap-blocks",
      "--block-size",
      "32",
      "--count",
      "2",
      "--seed",
      "123",
      "--begin",
      "64",
      "--end",
      "256",
  }));

  REQUIRE(config.block_size == 32);
  REQUIRE(config.count == 2);
  REQUIRE(config.seed == 123);
  REQUIRE(config.range.has_value());
  REQUIRE(config.range->begin == 64);
  REQUIRE(config.range->end == 256);
}

TEST_CASE("Generated CLI rejects incomplete byte ranges",
          "[cli][cli-integration]") {
  REQUIRE_THROWS_AS(parse({"swap-blocks", "--begin", "32"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"swap-blocks", "--end", "128"}),
                    std::invalid_argument);
}

TEST_CASE("Generated CLI rejects reversed byte ranges",
          "[cli][cli-integration]") {
  REQUIRE_THROWS_AS(parse({
                        "swap-blocks",
                        "--begin",
                        "128",
                        "--end",
                        "32",
                    }),
                    std::invalid_argument);
}

TEST_CASE("Generated CLI rejects ranges on JPEG-aware effects",
          "[cli][cli-integration]") {
  REQUIRE_THROWS_AS(parse({
                        "flip-jpeg-bits",
                        "--begin",
                        "32",
                        "--end",
                        "128",
                    }),
                    std::invalid_argument);
}

TEST_CASE("Generated CLI rejects invalid serialized values",
          "[cli][cli-integration]") {
  REQUIRE_THROWS_AS(parse({"scanlines", "--direction", "invalid"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"pixel-sort", "--order", "invalid"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"dither", "--algorithm", "invalid"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"dither", "--monochrome", "invalid"}),
                    std::invalid_argument);
}

TEST_CASE("Generated CLI rejects invalid numeric values",
          "[cli][cli-integration]") {
  REQUIRE_THROWS_AS(parse({"flip-bits", "--probability", "nan"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"flip-bits", "--probability", "inf"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"flip-bits", "--seed", "-1"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"flip-bits", "--seed", "4294967296"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"shift-rb", "--offset", "1.5"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"swap-blocks", "--block-size", "-1"}),
                    std::invalid_argument);
}

TEST_CASE("Generated CLI rejects unknown effect options",
          "[cli][cli-integration]") {
  REQUIRE_THROWS_AS(parse({"invert", "--seed", "58"}), std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"flip-bits", "--offset", "20"}),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"swap-blocks", "--probability", "0.5"}),
                    std::invalid_argument);
}

TEST_CASE("Generated CLI rejects unknown effects", "[cli][cli-integration]") {
  REQUIRE_THROWS_AS(parse({"unknown-effect"}), std::invalid_argument);
}

TEST_CASE("Generated CLI preserves duplicate option validation",
          "[cli][cli-integration]") {
  REQUIRE_THROWS_AS(parse({
                        "flip-bits",
                        "--seed",
                        "58",
                        "--seed",
                        "123",
                    }),
                    std::invalid_argument);
}

TEST_CASE("Generated CLI preserves representation transitions",
          "[cli][cli-integration]") {
  const auto options = parse({
      "invert",
      "--then",
      "encode",
      "--format",
      "jpeg",
      "--then",
      "flip-jpeg-bits",
      "--then",
      "decode",
      "--then",
      "dither",
  });

  REQUIRE(options.pipeline.size() == 5);

  REQUIRE(std::holds_alternative<corrupt::Effect>(options.pipeline.at(0)));

  REQUIRE(std::holds_alternative<corrupt::EncodeStep>(options.pipeline.at(1)));

  REQUIRE(
      std::holds_alternative<corrupt::EncodedEffect>(options.pipeline.at(2)));

  REQUIRE(std::holds_alternative<corrupt::DecodeStep>(options.pipeline.at(3)));

  REQUIRE(std::holds_alternative<corrupt::Effect>(options.pipeline.at(4)));

  const auto &encode = std::get<corrupt::EncodeStep>(options.pipeline.at(1));

  const auto &jpeg = std::get<corrupt::JpegEncoding>(encode.encoding);

  REQUIRE(jpeg.quality == 90);
}

TEST_CASE("Generated CLI keeps options local to each pipeline step",
          "[cli][cli-integration]") {
  const auto options = parse({
      "flip-bits",
      "--seed",
      "123",
      "--then",
      "flip-bits",
  });

  REQUIRE(options.pipeline.size() == 2);

  const auto first = decoded_config<corrupt::FlipBitsEffect>(options, 0);

  const auto second = decoded_config<corrupt::FlipBitsEffect>(options, 1);

  REQUIRE(first.seed == 123);
  REQUIRE(second.seed == 58);
}

TEST_CASE("Generated CLI leaves algorithm validation to native code",
          "[cli][cli-integration]") {
  const auto flip = decoded_config<corrupt::FlipBitsEffect>(
      parse({"flip-bits", "--probability", "2"}));

  const auto dither =
      decoded_config<corrupt::DitherEffect>(parse({"dither", "--levels", "1"}));

  REQUIRE(flip.probability == 2.0);
  REQUIRE(dither.levels == 1);
}

TEST_CASE("Generated CLI help documents existing effects",
          "[cli][cli-integration]") {
  CoutCapture capture;

  corrupt::print_usage();

  const auto usage = capture.str();

  for (const std::string_view effect : {
           "invert",
           "flip-bits",
           "shift-rb",
           "scanlines",
           "pixel-sort",
           "dither",
           "flip-encoded-bits",
           "replace-bytes",
           "swap-blocks",
           "duplicate-blocks",
           "delete-blocks",
           "flip-jpeg-bits",
           "replace-jpeg-bytes",
       }) {
    REQUIRE(usage.find("\n  " + std::string(effect) + "\n") !=
            std::string::npos);
  }
}

TEST_CASE("Generated CLI help preserves general instructions",
          "[cli][cli-integration]") {
  CoutCapture capture;

  corrupt::print_usage();

  const auto usage = capture.str();

  REQUIRE(usage.find("Usage:") != std::string::npos);

  REQUIRE(usage.find("--then") != std::string::npos);

  REQUIRE(usage.find("Representation transitions:") != std::string::npos);

  REQUIRE(usage.find("--format") != std::string::npos);

  REQUIRE(usage.find("--quality") != std::string::npos);

  REQUIRE(usage.find("Encoded corruption may produce an undecodable image.") !=
          std::string::npos);

  REQUIRE(usage.find("--help") != std::string::npos);
}

TEST_CASE("Generated CLI help documents parameter defaults and constraints",
          "[cli][cli-integration]") {
  CoutCapture capture;

  corrupt::print_usage();

  const auto usage = capture.str();

  REQUIRE(usage.find("Default: 58.") != std::string::npos);

  REQUIRE(usage.find("--order <ascending|descending>") != std::string::npos);

  REQUIRE(usage.find("--direction <horizontal|vertical|both>") !=
          std::string::npos);

  REQUIRE(usage.find("Allowed values when --algorithm ordered: 2, 4, 8.") !=
          std::string::npos);

  REQUIRE(usage.find("Both options must be supplied together.") !=
          std::string::npos);
}
