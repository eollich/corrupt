#include "cli.h"
#include "effects.h"
#include "encoded_effects.h"
#include "encoded_pipeline.h"
#include "image.h"
#include "pipeline.h"
#include "unified_pipeline.h"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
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

void validate_options(std::string_view name, const Arguments &args) {
  if (!args.empty()) {
    throw std::invalid_argument("Unknown option for " + std::string(name) +
                                ": " + std::string(args.begin()->first));
  }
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

DitherAlgorithm parse_dither_algorithm(std::string_view value) {
  if (value == "ordered") {
    return DitherAlgorithm::Ordered;
  }
  if (value == "floyd-steinberg") {
    return DitherAlgorithm::FloydSteinberg;
  }
  if (value == "atkinson") {
    return DitherAlgorithm::Atkinson;
  }
  throw std::invalid_argument("Invalid dithering algorithm: " +
                              std::string(value));
}

bool parse_bool(std::string_view value) {
  if (value == "true") {
    return true;
  }
  if (value == "false") {
    return false;
  }
  throw std::invalid_argument("Invalid boolean value: " + std::string(value));
}

std::optional<ByteRange> parse_range(Arguments &args) {
  const bool has_begin = args.contains("--begin");
  const bool has_end = args.contains("--end");

  if (!has_begin && !has_end) {
    return std::nullopt;
  }

  if (!has_begin || !has_end) {
    throw std::invalid_argument("Byte range requires both --begin and --end");
  }

  const auto begin = get_number<std::size_t>(args, "--begin", 0);
  const auto end = get_number<std::size_t>(args, "--end", 0);

  if (begin > end) {
    throw std::invalid_argument("Byte range begin must not exceed end");
  }

  return ByteRange{begin, end};
}

Encoding parse_encoding(Arguments &args) {
  if (!args.contains("--format")) {
    throw std::invalid_argument("Encode step requires --format");
  }

  const auto format = get_string(args, "--format", "");

  Encoding encoding;

  if (format == "png") {
    encoding = PngEncoding{};
  } else if (format == "jpeg") {
    encoding = JpegEncoding{
        .quality = get_number(args, "--quality", 90),
    };
  } else {
    throw std::invalid_argument("Unknown encoding format: " +
                                std::string(format));
  }
  validate_options("encode", args);

  return encoding;
}

Effect parse_effect(std::string_view name, Arguments &args) {
  Effect effect;

  if (name == "invert") {
    effect = InvertEffect{};
  } else if (name == "flip-bits") {
    effect = FlipBitsEffect{
        .probability = get_number(args, "--probability", 0.02),
        .seed = get_number<std::uint32_t>(args, "--seed", 58),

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
  } else if (name == "dither") {
    effect = DitherEffect{
        .algorithm =
            parse_dither_algorithm(get_string(args, "--algorithm", "ordered")),
        .levels = get_number(args, "--levels", 2),
        .monochrome = parse_bool(get_string(args, "--monochrome", "true")),
        .matrix_size = get_number(args, "--matrix-size", 4),
    };
  } else {
    throw std::invalid_argument("Unknown effect: " + std::string(name));
  }

  validate_options(name, args);

  return effect;
}

EncodedEffect parse_encoded_effect(std::string_view name, Arguments &args) {
  EncodedEffect effect;

  if (name == "flip-encoded-bits") {
    effect = FlipEncodedBitsEffect{
        .probability = get_number(args, "--probability", 0.0001),
        .seed = get_number<std::uint32_t>(args, "--seed", 58),
        .range = parse_range(args),
    };
  } else if (name == "replace-bytes") {
    effect = ReplaceBytesEffect{
        .probability = get_number(args, "--probability", 0.001),
        .seed = get_number<std::uint32_t>(args, "--seed", 58),
        .range = parse_range(args),
    };
  } else if (name == "swap-blocks") {
    effect = SwapBlocksEffect{
        .block_size = get_number<std::size_t>(args, "--block-size", 16),
        .count = get_number<std::size_t>(args, "--count", 1),
        .seed = get_number<std::uint32_t>(args, "--seed", 58),
        .range = parse_range(args),
    };
  } else if (name == "duplicate-blocks") {
    effect = DuplicateBlocksEffect{
        .block_size = get_number<std::size_t>(args, "--block-size", 16),
        .count = get_number<std::size_t>(args, "--count", 1),
        .seed = get_number<std::uint32_t>(args, "--seed", 58),
        .range = parse_range(args),
    };
  } else if (name == "delete-blocks") {
    effect = DeleteBlocksEffect{
        .block_size = get_number<std::size_t>(args, "--block-size", 16),
        .count = get_number<std::size_t>(args, "--count", 1),
        .seed = get_number<std::uint32_t>(args, "--seed", 58),
        .range = parse_range(args),
    };
  } else if (name == "flip-jpeg-bits") {
    effect = FlipJpegBitsEffect{
        .probability = get_number(args, "--probability", 0.0001),
        .seed = get_number<std::uint32_t>(args, "--seed", 58),
    };
  } else if (name == "replace-jpeg-bytes") {
    effect = ReplaceJpegBytesEffect{
        .probability = get_number(args, "--probability", 0.001),
        .seed = get_number<std::uint32_t>(args, "--seed", 58),
    };
  } else {
    throw std::invalid_argument("Unknown encoded effect: " + std::string(name));
  }

  validate_options(name, args);

  return effect;
}

PipelineStep parse_step(std::string_view name, Arguments args) {
  if (name == "decode") {
    validate_options(name, args);

    return DecodeStep{};
  }

  if (name == "encode") {
    return EncodeStep{
        .encoding = parse_encoding(args),
    };
  }

  if (name == "flip-encoded-bits" || name == "replace-bytes" ||
      name == "swap-blocks" || name == "duplicate-blocks" ||
      name == "delete-blocks" || name == "flip-jpeg-bits" ||
      name == "replace-jpeg-bytes") {
    return parse_encoded_effect(name, args);
  }
  return parse_effect(name, args);
}

} // namespace

CliOptions parse_cli(int argc, char **argv) {
  if (argc < 4) {
    throw std::invalid_argument(
        "Expected input, output, and at least one pipeline step");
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

    options.pipeline.push_back(parse_step(name, std::move(args)));

    if (i < argc) {
      ++i;

      if (i == argc) {
        throw std::invalid_argument("Expected pipeline step after --then");
      }
    }
  }
  return options;
}

void print_usage() {
  std::cout << R"(CORRUPT - Experimental data corruption toolkit

Usage:
  corrupt <input> <output> <step> [options]
  corrupt <input> <output> <step> [options] --then <step> [options]

Decoded effects:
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

  dither
    --algorithm <algorithm>  Default: ordered
    --levels <integer>       Default: 2 (2-256)
    --monochrome <boolean>   Default: true
    --matrix-size <integer>  Default: 4 (ordered only)

Raw encoded effects:
  flip-encoded-bits
    --probability <number>   Default: 0.0001

  replace-bytes
    --probability <number>   Default: 0.001

  swap-blocks
    --block-size <integer>   Default: 16
    --count <integer>        Default: 1

  duplicate-blocks
    --block-size <integer>   Default: 16
    --count <integer>        Default: 1

  delete-blocks
    --block-size <integer>   Default: 16
    --count <integer>        Default: 1

Shared raw encoded effect options:
    --seed <integer>         Default: 58
    --begin <integer>        Inclusive byte range start
    --end <integer>          Exclusive byte range end

  Both --begin and --end must be supplied together.
  If omitted, the entire encoded buffer is used.

JPEG-aware effects:

  flip-jpeg-bits
    --probability <double>  Bit flip probability (default: 0.0001)
    --seed <uint32>         Random seed (default: 58)

  replace-jpeg-bytes
    --probability <double>  Byte replacement probability (default: 0.001)
    --seed <uint32>         Random seed (default: 58)

  JPEG-aware effects require encoded JPEG input.
  Only eligible entropy-coded scan bytes are modified.
  JPEG headers, markers, and byte stuffing are preserved.
  Byte range options are not supported.
  Structural preservation does not guarantee successful decoding.

Representation transitions:
  decode

  encode
    --format <format>        Required
    --quality <integer>      Default: 90 (JPEG only)

Encoding formats:
  png, jpeg

Directions:
  horizontal, vertical, both

Sort orders:
  ascending, descending

Dithering algorithms:
  ordered, floyd-steinberg, atkinson

Dithering matrix sizes:
  2, 4, 8 (ordered only)

Boolean values:
  true, false

Pipeline behavior:
  The first step determines the initial image representation.
  Use encode and decode to switch between representations.
  Decoded results are saved as PNG.
  Encoded results are saved as raw bytes.
  The output extension does not determine the encoding format.

  Encoded corruption may produce an undecodable image.

Options:
  --help, -h                Show this message

)";
}

} // namespace corrupt
