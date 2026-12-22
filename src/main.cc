#include "cli.h"
#include "encoded_image.h"
#include "encoded_pipeline.h"
#include "image.h"
#include "unified_pipeline.h"

#include <exception>
#include <iostream>
#include <string_view>
#include <type_traits>
#include <variant>

int main(int argc, char **argv) {

  if (argc == 1 || (argc == 2 && (std::string_view(argv[1]) == "--help" ||
                                  std::string_view(argv[1]) == "-h"))) {
    corrupt::print_usage();
    return 0;
  }

  try {
    const auto options = corrupt::parse_cli(argc, argv);

    const auto &first = options.pipeline.front();

    const bool starts_encoded =
        std::holds_alternative<corrupt::EncodedEffect>(first) ||
        std::holds_alternative<corrupt::DecodeStep>(first);

    corrupt::PipelineState state =
        starts_encoded
            ? corrupt::PipelineState{corrupt::EncodedImage::load(options.input)}
            : corrupt::PipelineState{corrupt::Image::load(options.input)};

    corrupt::apply_pipeline(state, options.pipeline);

    std::visit(
        [&options](const auto &image) {
          using T = std::decay_t<decltype(image)>;

          if constexpr (std::is_same_v<T, corrupt::Image>) {
            image.save_png(options.output);
          } else if constexpr (std::is_same_v<T, corrupt::EncodedImage>) {
            image.save(options.output);
          }
        },
        state);

    std::cout << "Saved image: " << options.output << '\n';
  } catch (const std::exception &e) {
    std::cerr << "Error " << e.what() << '\n';
    return 1;
  }

  return 0;
}
