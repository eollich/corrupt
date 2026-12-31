#pragma once

#include "encoded_effects.h"
#include "encoded_image.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace corrupt {

#include "generated/encoded_configs.inc"
#include "generated/encoded_variant.inc"

using EncodedPipeline = std::vector<EncodedEffect>;

void apply_effect(EncodedImage &image, const EncodedEffect &effect);

void apply_pipeline(EncodedImage &image, const EncodedPipeline &pipeline);

} // namespace corrupt
