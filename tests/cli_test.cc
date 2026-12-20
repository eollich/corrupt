#include "cli.h"
#include "pipeline.h"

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

} // namespace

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

TEST_CASE("CLI parses inversion effect", "[cli]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "invert",
  });

  REQUIRE(options.pipeline.size() == 1);
  REQUIRE(std::holds_alternative<InvertEffect>(options.pipeline[0]));
}

TEST_CASE("CLI applies default bit corruption parameters", "[cli]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "flip-bits",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = std::get<FlipBitsEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.02);
  REQUIRE(effect.seed == 58);
}

TEST_CASE("CLI parses custom bit corruption parameters", "[cli]") {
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

  const auto &effect = std::get<FlipBitsEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.25);
  REQUIRE(effect.seed == 123);
}

TEST_CASE("CLI applies default channel displacement parameters", "[cli]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "shift-rb",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = std::get<ShiftRBEffect>(options.pipeline[0]);

  REQUIRE(effect.offset == 20);
}

TEST_CASE("CLI parses custom channel displacement parameters", "[cli]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "shift-rb",
      "--offset",
      "15",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = std::get<ShiftRBEffect>(options.pipeline[0]);

  REQUIRE(effect.offset == 15);
}

TEST_CASE("CLI applies default scanline parameters", "[cli]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "scanlines",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = std::get<ScanlineEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.25);
  REQUIRE(effect.max_offset == 100);
  REQUIRE(effect.thickness == 10);
  REQUIRE(effect.seed == 58);
  REQUIRE(effect.direction == ScanlineDirection::Horizontal);
}

TEST_CASE("CLI parses custom scanline parameters", "[cli]") {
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

  const auto &effect = std::get<ScanlineEffect>(options.pipeline[0]);

  REQUIRE(effect.probability == 0.75);
  REQUIRE(effect.max_offset == 50);
  REQUIRE(effect.thickness == 5);
  REQUIRE(effect.seed == 123);
  REQUIRE(effect.direction == ScanlineDirection::Both);
}

TEST_CASE("CLI applies default pixel sorting parameters", "[cli]") {
  const auto options = parse({
      "corrupt",
      "input.png",
      "output.png",
      "pixel-sort",
  });

  REQUIRE(options.pipeline.size() == 1);

  const auto &effect = std::get<PixelSortEffect>(options.pipeline[0]);

  REQUIRE(effect.min_luma == 0.0);
  REQUIRE(effect.max_luma == 255.0);
  REQUIRE(effect.ascending);
  REQUIRE(effect.direction == ScanlineDirection::Horizontal);
}

TEST_CASE("CLI parses custom pixel sorting parameters", "[cli]") {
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

  const auto &effect = std::get<PixelSortEffect>(options.pipeline[0]);

  REQUIRE(effect.min_luma == 20.0);
  REQUIRE(effect.max_luma == 200.0);
  REQUIRE_FALSE(effect.ascending);
  REQUIRE(effect.direction == ScanlineDirection::Vertical);
}

TEST_CASE("CLI preserves chained effect order", "[cli]") {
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

  REQUIRE(std::holds_alternative<InvertEffect>(options.pipeline[0]));

  const auto &shift = std::get<ShiftRBEffect>(options.pipeline[1]);

  const auto &flip = std::get<FlipBitsEffect>(options.pipeline[2]);

  REQUIRE(shift.offset == 15);
  REQUIRE(flip.probability == 0.25);
  REQUIRE(flip.seed == 58);
}

TEST_CASE("CLI supports repeated effects with independent parameters",
          "[cli]") {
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

  REQUIRE(std::get<ShiftRBEffect>(options.pipeline[0]).offset == 10);

  REQUIRE(std::get<ShiftRBEffect>(options.pipeline[1]).offset == 30);
}

TEST_CASE("CLI rejects missing required arguments", "[cli]") {
  REQUIRE_THROWS_AS(parse({"corrupt"}), std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"corrupt", "input.png"}), std::invalid_argument);

  REQUIRE_THROWS_AS(parse({"corrupt", "input.png", "output.png"}),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects unknown effects", "[cli]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "unknown",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects unknown effect options", "[cli]") {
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

TEST_CASE("CLI rejects options belonging to other effects", "[cli]") {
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

TEST_CASE("CLI rejects duplicate options", "[cli]") {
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

TEST_CASE("CLI rejects missing option values", "[cli]") {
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

TEST_CASE("CLI rejects unexpected positional arguments", "[cli]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "invert",
                        "shift-rb",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects incomplete effect chains", "[cli]") {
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

TEST_CASE("CLI rejects invalid integer values", "[cli]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "shift-rb",
                        "--offset",
                        "abc",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "shift-rb",
                        "--offset",
                        "10.5",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "shift-rb",
                        "--offset",
                        "10abc",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "shift-rb",
                        "--offset",
                        "999999999999999999999",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects invalid unsigned seed values", "[cli]") {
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

TEST_CASE("CLI rejects invalid floating-point values", "[cli]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "flip-bits",
                        "--probability",
                        "abc",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "flip-bits",
                        "--probability",
                        "0.25abc",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "flip-bits",
                        "--probability",
                        "nan",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "flip-bits",
                        "--probability",
                        "inf",
                    }),
                    std::invalid_argument);

  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "flip-bits",
                        "--probability",
                        "1e999",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects invalid directions", "[cli]") {
  REQUIRE_THROWS_AS(parse({
                        "corrupt",
                        "input.png",
                        "output.png",
                        "scanlines",
                        "--direction",
                        "diagonal",
                    }),
                    std::invalid_argument);
}

TEST_CASE("CLI rejects invalid pixel sorting orders", "[cli]") {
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
