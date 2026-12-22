#pragma once

#include "encoded_image.h"

#include <cstdint>

namespace corrupt {

void flip_jpeg_bits(EncodedImage &image, double probability,
                    std::uint32_t seed);

void replace_jpeg_bytes(EncodedImage &image, double probability,
                        std::uint32_t seed);

} // namespace corrupt
