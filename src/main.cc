#include "effects.h"
#include "image.h"

#include <exception>
#include <iostream>

int main(int argc, char **argv) {
  if (argc != 3) {
    std::cerr << "Usage: corrupt <input> <output>\n";
    return 1;
  }

  try {
    auto image = corrupt::Image::load(argv[1]);

    std::cout << "Width: " << image.width() << '\n';
    std::cout << "Height: " << image.height() << '\n';
    std::cout << "Channels: " << corrupt::Image::channels << '\n';
    std::cout << "Bytes: " << image.data().size() << '\n';

corrupt::sort_pixels(
    image, 0.0, 255.0, true,
    corrupt::ScanlineDirection::Vertical);

    image.save_png(argv[2]);

    std::cout << "Saved image: " << argv[2] << '\n';

  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }

  std::cout << "CORRUPT\n";
  return 0;
}
