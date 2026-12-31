#include "effects.h"
#include "pipeline.h"
#include <type_traits>

namespace corrupt {
void apply_effect(Image &image, const Effect &effect) {
  std::visit(
      [&](const auto &config) {
        using T = std::decay_t<decltype(config)>;
#include "generated/decoded_dispatch.inc"
      },
      effect);
}

void apply_pipeline(Image &image, const Pipeline &pipeline) {
  for (const auto &effect : pipeline) {
    apply_effect(image, effect);
  }
}

} // namespace corrupt
