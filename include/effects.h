#pragma once
#include "image.h"

namespace corrupt {

enum class DitherAlgorithm { Ordered, FloydSteinberg, Atkinson };

enum class ScanlineDirection { Horizontal, Vertical, Both };

void invert(Image &image);

void flip_bits(Image &image, double probability, std::uint32_t seed);

void shift_rb_channels(Image &image, int offset);

void shift_scanlines(Image &image, double probability, int max_offset,
                     int thickness, std::uint32_t seed,
                     ScanlineDirection direction);

void sort_pixels(Image &image, double min_luma, double max_luma, bool ascending,
                 ScanlineDirection direction);

void dither(Image &image, DitherAlgorithm algorithm, int levels,
            bool monochrome, int matrix_size = 4);

} // namespace corrupt
