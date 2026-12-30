#include "effects.h"
#include "common.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace corrupt {

using detail::luma;
using detail::Pixel;

void sort_pixels(Image &image, double min_luma, double max_luma, bool ascending,
                 ScanlineDirection direction) {
  if (!(min_luma >= 0.0 && max_luma <= 255.0 && min_luma <= max_luma)) {
    throw std::invalid_argument("Invalid luma range");
  }

  const int width = image.width();
  const int height = image.height();

  auto &data = image.data();

  const auto sort_lines = [&](bool horizontal) {
    const int line_count = horizontal ? height : width;
    const int line_length = horizontal ? width : height;

    std::vector<Pixel> segment;

    for (int line = 0; line < line_count; ++line) {
      const auto pixel_index = [&](int pos) {
        const int x = horizontal ? pos : line;
        const int y = horizontal ? line : pos;

        return (static_cast<std::size_t>(y) * width + x) * Image::channels;
      };

      const auto read_pixel = [&](int pos) {
        Pixel pixel{};
        const auto index = pixel_index(pos);

        for (int channel = 0; channel < Image::channels; ++channel) {
          pixel[channel] = data[index + channel];
        }
        return pixel;
      };
      int pos = 0;

      while (pos < line_length) {
        const double brightness = luma(read_pixel(pos));

        if (brightness < min_luma || brightness > max_luma) {
          ++pos;
          continue;
        }
        const int start = pos;
        segment.clear();

        while (pos < line_length) {
          const auto pixel = read_pixel(pos);
          const double brightness = luma(pixel);

          if (brightness < min_luma || brightness > max_luma) {
            break;
          }
          segment.push_back(pixel);
          ++pos;
        }
        std::stable_sort(segment.begin(), segment.end(),
                         [ascending](const Pixel &a, const Pixel &b) {
                           return ascending ? luma(a) < luma(b)
                                            : luma(a) > luma(b);
                         });
        for (std::size_t i = 0; i < segment.size(); ++i) {
          const auto index = pixel_index(start + static_cast<int>(i));

          for (int channel = 0; channel < Image::channels; ++channel) {
            data[index + channel] = segment[i][channel];
          }
        }
      }
    }
  };

  switch (direction) {
  case ScanlineDirection::Horizontal: {
    sort_lines(true);
    break;
  }
  case ScanlineDirection::Vertical: {
    sort_lines(false);
    break;
  }
  case ScanlineDirection::Both: {
    sort_lines(true);
    sort_lines(false);
    break;
  }
  }
}
} // namespace corrupt

