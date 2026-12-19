#include "effects.h"
#include "image.h"
#include "pipeline.h"

#include <exception>
#include <iostream>

int main(int argc, char **argv) {
  if (argc != 3) {
    std::cerr << "Usage: corrupt <input> <output>\n";
    return 1;
  }

  try {

    auto image = corrupt::Image::load(argv[1]);

    const corrupt::Pipeline pipeline = {
        corrupt::InvertEffect{},

        corrupt::ShiftRBEffect{.offset = 25},

        corrupt::ScanlineEffect{.probability = 0.25,
                                .max_offset = 150,
                                .thickness = 20,
                                .seed = 42,
                                .direction =
                                    corrupt::ScanlineDirection::Horizontal}};

    corrupt::apply_pipeline(image, pipeline);

    image.save_png(argv[2]);

    std::cout << "Saved image: " << argv[2] << '\n';

  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }

  std::cout << "CORRUPT\n";
  return 0;
}
