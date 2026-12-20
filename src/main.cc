#include "cli.h"
#include "image.h"
#include "pipeline.h"

#include <exception>
#include <iostream>
#include <string_view>

int main(int argc, char **argv) {

  if (argc == 1 || (argc == 2 && (std::string_view(argv[1]) == "--help" ||
                                  std::string_view(argv[1]) == "-h"))) {
    corrupt::print_usage();
    return 0;
  }

  try {
    const auto options = corrupt::parse_cli(argc, argv);

    auto image = corrupt::Image::load(options.input);

    corrupt::apply_pipeline(image, options.pipeline);

    image.save_png(options.output);

    std::cout << "Saved image: " << options.output << '\n';
  } catch (const std::exception &e) {
    std::cerr << "Error " << e.what() << '\n';
    return 1;
  }

  return 0;
}
