#pragma once

#include "effects.h"
#include "image.h"
#include <cstdint>
#include <variant>
#include <vector>
namespace corrupt {

struct InvertEffect {};

struct FlipBitsEffect {
  double probability;
  std::uint32_t seed;
};

struct ShiftRBEffect {
  int offset;
};

struct ScanlineEffect {

  double probability;
  int max_offset;
  int thickness;
  std::uint32_t seed;
  ScanlineDirection direction;
};

struct PixelSortEffect {
  double min_luma;
  double max_luma;
  bool ascending;
  ScanlineDirection direction;
};

struct DitherEffect {
  DitherAlgorithm algorithm = DitherAlgorithm::Ordered;
  int levels = 2;
  bool monochrome = true;
  int matrix_size = 4;
};

using Effect = std::variant<InvertEffect, FlipBitsEffect, ShiftRBEffect,
                            ScanlineEffect, PixelSortEffect, DitherEffect>;

using Pipeline = std::vector<Effect>;

void apply_effect(Image &image, const Effect &effect);
void apply_pipeline(Image &image, const Pipeline &pipeline);

} // namespace corrupt
