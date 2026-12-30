#include "effects.h"
#include "pipeline.h"
#include <type_traits>

namespace corrupt {
void apply_effect(Image &image, const Effect &effect) {
  std::visit(
      [&](const auto &config) {
        using T = std::decay_t<decltype(config)>;
        if constexpr (std::is_same_v<T, InvertEffect>) {
          invert(image);
        } else if constexpr (std::is_same_v<T, FlipBitsEffect>) {
          flip_bits(image, config.probability, config.seed);
        } else if constexpr (std::is_same_v<T, ShiftRBEffect>) {
          shift_rb_channels(image, config.offset);
        } else if constexpr (std::is_same_v<T, ScanlineEffect>) {
          shift_scanlines(image, config.probability, config.max_offset,
                          config.thickness, config.seed, config.direction);
        } else if constexpr (std::is_same_v<T, PixelSortEffect>) {
          sort_pixels(image, config.min_luma, config.max_luma, config.ascending,
                      config.direction);
        } else if constexpr (std::is_same_v<T, DitherEffect>) {
          dither(image, config.algorithm, config.levels, config.monochrome,
                 config.matrix_size);
        }
      },
      effect);
}

void apply_pipeline(Image &image, const Pipeline &pipeline) {
  for (const auto &effect : pipeline) {
    apply_effect(image, effect);
  }
}

} // namespace corrupt
