#include "encoded_effects.h"
#include "encoded_image.h"
#include "encoded_pipeline.h"
#include "jpeg_effects.h"

#include <type_traits>
#include <variant>

namespace corrupt {

void apply_effect(EncodedImage &image, const EncodedEffect &effect) {
  std::visit(
      [&image](const auto &config) {
        using T = std::decay_t<decltype(config)>;

#include "generated/encoded_dispatch.inc"
      },
      effect);
}

void apply_pipeline(EncodedImage &image, const EncodedPipeline &pipeline) {
  for (const auto &effect : pipeline) {
    apply_effect(image, effect);
  }
}

} // namespace corrupt
