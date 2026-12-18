#include "image.h"

#include <stb/stb_image.h>
#include <stb/stb_image_write.h>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <utility>

namespace corrupt {

Image Image::load(const std::string &path) {
  int width;
  int height;
  int original_channels;

  std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
      stbi_load(path.c_str(), &width, &height, &original_channels, channels),
      stbi_image_free);

  if (!pixels) {
    throw std::runtime_error("Failed to load image: " + path);
  }

  const auto size = static_cast<std::size_t>(width) * height * channels;

  return Image(width, height,
               std::vector<std::uint8_t>(pixels.get(), pixels.get() + size));
}

void Image::save_png(const std::string &path) const {
  if (!stbi_write_png(path.c_str(), width_, height_, channels, data_.data(),
                      width_ * channels)) {
    throw std::runtime_error("Failed to save image " + path);
  }
}

int Image::width() const noexcept { return width_; }

int Image::height() const noexcept { return height_; }

std::vector<std::uint8_t> &Image::data() noexcept { return data_; }

const std::vector<std::uint8_t> &Image::data() const noexcept { return data_; }

Image::Image(int width, int height, std::vector<std::uint8_t> data)
    : width_(width), height_(height), data_(std::move(data)) {}

}; // namespace corrupt
