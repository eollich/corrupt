#pragma once

#include "encoded_image.h"
#include "encoded_pipeline.h"
#include "image.h"
#include "pipeline.h"

#include <variant>
#include <vector>

namespace corrupt {

struct DecodeStep {};

struct EncodeStep {
  Encoding encoding;
};

using PipelineState = std::variant<Image, EncodedImage>;

using PipelineStep =
    std::variant<Effect, EncodedEffect, DecodeStep, EncodeStep>;

using UnifiedPipeline = std::vector<PipelineStep>;

void apply_step(PipelineState &state, const PipelineStep &step);
void apply_pipeline(PipelineState &state, const UnifiedPipeline &pipeline);

} // namespace corrupt
