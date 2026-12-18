#include "image.h"

namespace corrupt {

void invert(Image &image);

void flip_bits(Image &image, double probability, std::uint32_t seed);

void shift_rb_channels(Image &image, int offset);

} // namespace corrupt

