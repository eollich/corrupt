#include "effects.h"

namespace corrupt {

void invert(Image &image) {
  auto &data = image.data();

  for (std::size_t i = 0; i < data.size(); i += Image::channels) {
    data[i] = 255 - data[i];
    data[i + 1] = 255 - data[i + 1];
    data[i + 2] = 255 - data[i + 2];
  }
}

} // namespace corrupt
