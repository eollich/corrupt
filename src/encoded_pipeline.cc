#include "encoded_pipeline.h"
#include "encoded_effects.h"
#include "encoded_image.h"
#include "jpeg_effects.h"

#include <type_traits>
#include <variant>

namespace corrupt {

void apply_effect(EncodedImage &image, const EncodedEffect &effect) {
  std::visit(
      [&image](const auto &config) {
        using T = std::decay_t<decltype(config)>;

        if constexpr (std::is_same_v<T, FlipEncodedBitsEffect>) {
          flip_encoded_bits(image, config.probability, config.seed,
                            config.range);
        } else if constexpr (std::is_same_v<T, ReplaceBytesEffect>) {
          replace_bytes(image, config.probability, config.seed, config.range);
        } else if constexpr (std::is_same_v<T, SwapBlocksEffect>) {
          swap_blocks(image, config.block_size, config.count, config.seed,
                      config.range);
        } else if constexpr (std::is_same_v<T, DuplicateBlocksEffect>) {
          duplicate_blocks(image, config.block_size, config.count, config.seed,
                           config.range);
        } else if constexpr (std::is_same_v<T, DeleteBlocksEffect>) {
          delete_blocks(image, config.block_size, config.count, config.seed,
                        config.range);
        } else if constexpr (std::is_same_v<T, FlipJpegBitsEffect>) {
          flip_jpeg_bits(image, config.probability, config.seed);
        } else if constexpr (std::is_same_v<T, ReplaceJpegBytesEffect>) {
          replace_jpeg_bytes(image, config.probability, config.seed);
        }
      },
      effect);
}

void apply_pipeline(EncodedImage &image, const EncodedPipeline &pipeline) {
  for (const auto &effect : pipeline) {
    apply_effect(image, effect);
  }
}

} // namespace corrupt
