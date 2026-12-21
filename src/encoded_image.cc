#include "encoded_image.h"

#include <stb/stb_image.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace corrupt {

EncodedImage EncodedImage::load(const std::string &path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);

  if (!file) {
    throw std::runtime_error("Failed to open image: " + path);
  }

  const auto end = file.tellg();

  if (end < 0) {
    throw std::runtime_error("Failed to determine image size: " + path);
  }

  const auto size =
      static_cast<std::uintmax_t>(static_cast<std::streamoff>(end));

  if (size > std::numeric_limits<std::size_t>::max() ||
      size > std::numeric_limits<std::streamsize>::max()) {
    throw std::overflow_error("Encoded image exceeds maximum buffer size");
  }

  std::vector<std::uint8_t> data(static_cast<std::size_t>(size));

  file.seekg(0, std::ios::beg);

  if (!file) {
    throw std::runtime_error("Failed to seek image: " + path);
  }

  if (!data.empty()) {
    if (!file.read(reinterpret_cast<char *>(data.data()),
                   static_cast<std::streamsize>(data.size()))) {
      throw std::runtime_error("Failed to read image: " + path);
    }
  }

  return create(std::move(data));
}

EncodedImage EncodedImage::create(std::vector<std::uint8_t> data) {
  return EncodedImage(std::move(data));
}

void EncodedImage::save(const std::string &path) const {
  if (data_.size() > std::numeric_limits<std::streamsize>::max()) {
    throw std::overflow_error("Encoded image exceeds maximum stream size");
  }

  std::ofstream file(path, std::ios::binary);

  if (!file) {
    throw std::runtime_error("Failed to open output image: " + path);
  }

  if (!data_.empty()) {
    file.write(reinterpret_cast<const char *>(data_.data()),
               static_cast<std::streamsize>(data_.size()));
  }

  file.close();

  if (!file) {
    throw std::runtime_error("Failed to save image: " + path);
  }
}

Image EncodedImage::decode() const {
  if (data_.empty()) {
    throw std::runtime_error("Cannot decode an empty image");
  }

  if (data_.size() > std::numeric_limits<int>::max()) {
    throw std::overflow_error("Encoded image exceeds maximum decoder size");
  }

  int width;
  int height;
  int original_channels;

  std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
      stbi_load_from_memory(data_.data(), static_cast<int>(data_.size()),
                            &width, &height, &original_channels,
                            Image::channels),
      stbi_image_free);

  if (!pixels) {
    throw std::runtime_error("Failed to decode image");
  }

  if (width <= 0 || height <= 0) {
    throw std::runtime_error("Invalid decoded image dimensions");
  }

  const auto w = static_cast<std::size_t>(width);
  const auto h = static_cast<std::size_t>(height);

  constexpr auto max_size = std::numeric_limits<std::size_t>::max();

  if (w > max_size / h / Image::channels) {
    throw std::overflow_error("Image dimensions exceed maximum buffer size");
  }

  const auto size = w * h * Image::channels;

  return Image::create(
      width, height,
      std::vector<std::uint8_t>(pixels.get(), pixels.get() + size));
}

std::vector<std::uint8_t> &EncodedImage::data() noexcept { return data_; }

const std::vector<std::uint8_t> &EncodedImage::data() const noexcept {
  return data_;
}

EncodedImage::EncodedImage(std::vector<std::uint8_t> data)
    : data_(std::move(data)) {}

} // namespace corrupt
