#include "unified_pipeline.h"
#include "encoded_image.h"
#include "encoded_pipeline.h"
#include "image.h"
#include "pipeline.h"

#include <stdexcept>
#include <type_traits>
#include <variant>

namespace corrupt {
void apply_step(PipelineState &state, const PipelineStep &step) {
  std::visit(
      [&state](const auto &config) {
        using T = std::decay_t<decltype(config)>;

        if constexpr (std::is_same_v<T, Effect>) {
          auto *image = std::get_if<Image>(&state);

          if (!image) {
            throw std::invalid_argument(
                "Decoded effect requires a decoded image");
          }
          apply_effect(*image, config);
        } else if constexpr (std::is_same_v<T, EncodedEffect>) {
          auto *image = std::get_if<EncodedImage>(&state);

          if (!image) {
            throw std::invalid_argument(
                "Encoded effect requires an encoded image");
          }
          apply_effect(*image, config);
        } else if constexpr (std::is_same_v<T, EncodeStep>) {
          auto *image = std::get_if<Image>(&state);

          if (!image) {
            throw std::invalid_argument("Encode step requires a decoded image");
          }
          state = image->encode(config.encoding);
        } else if constexpr (std::is_same_v<T, DecodeStep>) {
          auto *image = std::get_if<EncodedImage>(&state);

          if (!image) {
            throw std::invalid_argument(
                "Decode step requires an encoded image");
          }
          state = image->decode();
        }
      },
      step);
}

void apply_pipeline(PipelineState &state, const UnifiedPipeline &pipeline) {
  for (const auto &step : pipeline) {
    apply_step(state, step);
  }
}

} // namespace corrupt
