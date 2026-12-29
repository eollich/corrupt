#include "common.h"
#include "effects.h"

#include <array>
#include <cstddef>
#include <span>
#include <stdexcept>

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

} // namespace

void dither(Image &image, DitherAlgorithm algorithm, int levels,
            bool monochrome, int matrix_size) {
  detail::validate_levels(levels);

  switch (algorithm) {
  case DitherAlgorithm::Ordered: {
    ordered_dither(image, levels, monochrome, matrix_size);
    return;
  }
  case DitherAlgorithm::FloydSteinberg:
  case DitherAlgorithm::Atkinson: {
    throw std::invalid_argument("dithering algorithm not implemented");
  }
  }
  throw std::invalid_argument("invalid dithering algorithm");
}

} // namespace corrupt
