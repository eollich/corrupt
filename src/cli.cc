#include "cli.h"
#include "effects.h"
#include "pipeline.h"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace corrupt {

namespace {

using Arguments = std::unordered_map<std::string_view, std::string_view>;

template <typename T> T parse_number(std::string_view value) {
  if constexpr (std::is_floating_point_v<T>) {
    std::size_t pos = 0;
    T result{};

    try {
      result = static_cast<T>(std::stod(std::string(value), &pos));
    } catch (const std::invalid_argument &) {
      throw std::invalid_argument("Invalid numeric value " +
                                  std::string(value));
    } catch (const std::out_of_range &) {
      throw std::invalid_argument("Numeric value out of range " +
                                  std::string(value));
    }

    if (pos != value.size() || !std::isfinite(result)) {
      throw std::invalid_argument("Invalid numeric value: " +
                                  std::string(value));
    }

    return result;
  } else {
    T result{};
    const auto *begin = value.data();
    const auto *end = begin + value.size();

    const auto [ptr, ec] = std::from_chars(begin, end, result);

    if (ec != std::errc{} || ptr != end) {
      throw std::invalid_argument("Invalid numeric value: " +
                                  std::string(value));
    }
    return result;
  }
}

template <typename T>
T get_number(Arguments &args, std::string_view key, T default_value) {
  const auto it = args.find(key);

  if (it == args.end()) {
    return default_value;
  }

  const auto value = parse_number<T>(it->second);

  args.erase(it);

  return value;
}

std::string_view get_string(Arguments &args, std::string_view key,
                            std::string_view default_value) {
  const auto it = args.find(key);

  if (it == args.end()) {
    return default_value;
  }

  const auto value = it->second;

  args.erase(it);

  return value;
}

ScanlineDirection parse_direction(std::string_view value) {
  if (value == "horizontal") {
    return ScanlineDirection::Horizontal;
  }
  if (value == "vertical") {
    return ScanlineDirection::Vertical;
  }
  if (value == "both") {
    return ScanlineDirection::Both;
  }

  throw std::invalid_argument("Invalid direction " + std::string(value));
}

bool parse_order(std::string_view value) {
  if (value == "ascending") {
    return true;
  }

  if (value == "descending") {
    return false;
  }

  throw std::invalid_argument("Invalid sort order: " + std::string(value));
}

Effect parse_effect(std::string_view name, Arguments args) {
  Effect effect;

  if (name == "invert") {
    effect = InvertEffect{};
  } else if (name == "flip-bits") {
    effect =
        FlipBitsEffect{.probability = get_number(args, "--probability", 0.02),
                       .seed = get_number<std::uint32_t>(args, "--seed", 58)

        };
  } else if (name == "shift-rb") {
    effect = ShiftRBEffect{.offset = get_number(args, "--offset", 20)};
  } else if (name == "scanlines") {
    effect = ScanlineEffect{
        .probability = get_number(args, "--probability", 0.25),
        .max_offset = get_number(args, "--max-offset", 100),
        .thickness = get_number(args, "--thickness", 10),
        .seed = get_number<std::uint32_t>(args, "--seed", 58),
        .direction =
            parse_direction(get_string(args, "--direction", "horizontal")),
    };
  } else if (name == "pixel-sort") {
    effect = PixelSortEffect{
        .min_luma = get_number(args, "--min-luma", 0.0),
        .max_luma = get_number(args, "--max-luma", 255.0),
        .ascending = parse_order(get_string(args, "--order", "ascending")),
        .direction =
            parse_direction(get_string(args, "--direction", "horizontal"))};
  } else {
    throw std::invalid_argument("Unknown effect: " + std::string(name));
  }

  if (!args.empty()) {
    throw std::invalid_argument("Unknown option for " + std::string(name) +
                                ": " + std::string(args.begin()->first));
  }
  return effect;
}

} // namespace

CliOptions parse_cli(int argc, char **argv) {
  if (argc < 4) {
    throw std::invalid_argument(
        "Expected input, output, and at least one effect");
  }

  CliOptions options{.input = argv[1], .output = argv[2], .pipeline = {}};

  int i = 3;

  while (i < argc) {
    const std::string_view name = argv[i++];

    Arguments args;

    while (i < argc) {
      const std::string_view key = argv[i];

      if (key == "--then") {
        break;
      }

      if (!key.starts_with("--")) {
        throw std::invalid_argument("Expected option, received: " +
                                    std::string(key));
      }
      ++i;

      if (i >= argc || std::string_view(argv[i]).starts_with("--")) {
        throw std::invalid_argument("Missing value for " + std::string(key));
      }

      const std::string_view value = argv[i++];

      if (!args.emplace(key, value).second) {
        throw std::invalid_argument("Duplicate option: " + std::string(key));
      }
    }

    options.pipeline.push_back(parse_effect(name, std::move(args)));

    if (i < argc) {
      ++i;

      if (i == argc) {
        throw std::invalid_argument("Expected effect after --then");
      }
    }
  }
  return options;
}

void print_usage() {
  std::cout << R"(CORRUPT - Experimental data corruption toolkit

Usage:
  corrupt <input> <output> <effect> [options]
  corrupt <input> <output> <effect> [options] --then <effect> [options]

Effects:
  invert

  flip-bits
    --probability <number>   Default: 0.02
    --seed <integer>         Default: 58

  shift-rb
    --offset <integer>       Default: 20

  scanlines
    --probability <number>   Default: 0.25
    --max-offset <integer>   Default: 100
    --thickness <integer>    Default: 10
    --seed <integer>         Default: 58
    --direction <direction>  Default: horizontal

  pixel-sort
    --min-luma <number>      Default: 0
    --max-luma <number>      Default: 255
    --order <order>          Default: ascending
    --direction <direction>  Default: horizontal

Directions:
  horizontal, vertical, both

Sort orders:
  ascending, descending

Options:
  --help, -h                Show this message

)";
}

} // namespace corrupt
