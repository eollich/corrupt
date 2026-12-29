#include "common.h"
#include "effects.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace corrupt {
namespace {

// clang-format off
constexpr std::array<int, 4> bayer_2{
  0, 2,
  3, 1
};

constexpr std::array<int, 16> bayer_4{
   0,  8,  2, 10,
  12,  4, 14,  6,
   3, 11,  1,  9,
  15,  7, 13,  5,
};
constexpr std::array<int, 64> bayer_8{
   0, 32,  8, 40,  2, 34, 10, 42,
  48, 16, 56, 24, 50, 18, 58, 26,
  12, 44,  4, 36, 14, 46,  6, 38,
  60, 28, 52, 20, 62, 30, 54, 22,
   3, 35, 11, 43,  1, 33,  9, 41,
  51, 19, 59, 27, 49, 17, 57, 25,
  15, 47,  7, 39, 13, 45,  5, 37,
  63, 31, 55, 23, 61, 29, 53, 21
};

struct DiffusionTap {
  int dx;
  int dy;
  double weight;
};

constexpr std::array<DiffusionTap, 4> floyd_steinberg_kernel{{
    { 1, 0, 7.0 / 16.0},
    {-1, 1, 3.0 / 16.0},
    { 0, 1, 5.0 / 16.0},
    { 1, 1, 1.0 / 16.0},
}};

constexpr std::array<DiffusionTap, 6> atkinson_kernel{{
    { 1, 0, 1.0 / 8.0},
    { 2, 0, 1.0 / 8.0},
    {-1, 1, 1.0 / 8.0},
    { 0, 1, 1.0 / 8.0},
    { 1, 1, 1.0 / 8.0},
    { 0, 2, 1.0 / 8.0},
}};
// clang-format on

std::span<const int> get_bayer_matrix(int matrix_size) {
  switch (matrix_size) {
  case 2:
    return bayer_2;
  case 4:
    return bayer_4;
  case 8:
    return bayer_8;
  default:
    throw std::invalid_argument("matrix size must be 2, 4, or 8");
  }
}

void ordered_dither(Image &image, int levels, bool monochrome,
                    int matrix_size) {
  const auto matrix = get_bayer_matrix(matrix_size);

  const int width = image.width();
  const int height = image.height();

  const double step = 255.0 / (levels - 1);
  const double matrix_area = matrix_size * matrix_size;

  auto &data = image.data();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto index =
          (static_cast<std::size_t>(y) * width + x) * Image::channels;

      const auto matrix_index =
          (y % matrix_size) * matrix_size + (x % matrix_size);

      const double threshold = (matrix[matrix_index] + 0.5) / matrix_area - 0.5;

      const double adjustment = threshold * step;

      if (monochrome) {
        const detail::Pixel pixel{
            data[index],
            data[index + 1],
            data[index + 2],
            data[index + 3],
        };

        const auto value =
            detail::quantize_channel(detail::luma(pixel) + adjustment, levels);

        for (int channel = 0; channel < Image::color_channels; ++channel) {
          data[index + channel] = value;
        }
      } else {
        for (int channel = 0; channel < Image::color_channels; ++channel) {
          data[index + channel] = detail::quantize_channel(
              data[index + channel] + adjustment, levels);
        }
      }
    }
  }
}

void error_diffusion_dither(Image &image, int levels, bool monochrome,
                            std::span<const DiffusionTap> kernel) {
  const int width = image.width();
  const int height = image.height();

  const int channels = monochrome ? 1 : Image::color_channels;

  int row_count = 1;

  for (const auto &tap : kernel) {
    row_count = std::max(row_count, tap.dy + 1);
  }

  const auto row_size = static_cast<std::size_t>(width) * channels;

  std::vector<double> errors(row_size * row_count, 0.0);

  auto &data = image.data();

  const auto error_index = [&](int x, int y, int channel) {
    return static_cast<std::size_t>(y % row_count) * row_size +
           static_cast<std::size_t>(x) * channels + channel;
  };

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto index =
          (static_cast<std::size_t>(y) * width + x) * Image::channels;

      const detail::Pixel pixel{data[index], data[index + 1], data[index + 2],
                                data[index + 3]};

      for (int channel = 0; channel < channels; ++channel) {
        const auto current_error_index = error_index(x, y, channel);

        const double original =
            monochrome ? detail::luma(pixel) : pixel[channel];

        const double adjusted = original + errors[current_error_index];

        const auto quantized = detail::quantize_channel(adjusted, levels);

        const double error = adjusted - quantized;

        errors[current_error_index] = 0.0;

        if (monochrome) {
          for (int c = 0; c < Image::color_channels; ++c) {
            data[index + c] = quantized;
          }
        } else {
          data[index + channel] = quantized;
        }
        for (const auto &tap : kernel) {
          const auto nx = static_cast<std::int64_t>(x) + tap.dx;

          const auto ny = static_cast<std::int64_t>(y) + tap.dy;

          if (nx < 0 || nx >= width || ny < 0 || ny >= height) {
            continue;
          }

          const auto neighbor_index =
              error_index(static_cast<int>(nx), static_cast<int>(ny), channel);

          errors[neighbor_index] += error * tap.weight;
        }
      }
    }
  }
}

} // namespace

void dither(Image &image, DitherAlgorithm algorithm, int levels,
            bool monochrome, int matrix_size) {
  detail::validate_levels(levels);

  switch (algorithm) {
  case DitherAlgorithm::Ordered: {
    ordered_dither(image, levels, monochrome, matrix_size);
    return;
  }
  case DitherAlgorithm::FloydSteinberg: {
    error_diffusion_dither(image, levels, monochrome, floyd_steinberg_kernel);
    return;
  }
  case DitherAlgorithm::Atkinson: {
    error_diffusion_dither(image, levels, monochrome, atkinson_kernel);
    return;
  }
  }
  throw std::invalid_argument("invalid dithering algorithm");
}

} // namespace corrupt
