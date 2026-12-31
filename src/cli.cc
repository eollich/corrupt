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

#include "generated/cli_classification.inc"
#include "generated/cli_value_parsers.inc"

Effect parse_effect(std::string_view name, Arguments &args) {
#include "generated/cli_decoded_effects.inc"

  throw std::invalid_argument("Unknown effect: " + std::string(name));
}

EncodedEffect parse_encoded_effect(std::string_view name, Arguments &args) {
#include "generated/cli_encoded_effects.inc"

  throw std::invalid_argument("Unknown encoded effect: " + std::string(name));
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

  if (is_encoded_effect(name)) {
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

)";

#include "generated/cli_usage.inc"

  std::cout << R"(
JPEG-aware effect behavior:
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
