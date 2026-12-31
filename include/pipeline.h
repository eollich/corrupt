#pragma once

#include "effects.h"
#include "image.h"

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace corrupt {

#include "generated/decoded_configs.inc"
#include "generated/decoded_variant.inc"

using Pipeline = std::vector<Effect>;

void apply_effect(Image &image, const Effect &effect);
void apply_pipeline(Image &image, const Pipeline &pipeline);

} // namespace corrupt
