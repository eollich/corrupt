#include "image.h"
#include "encoded_image.h"

#include <stb/stb_image.h>
#include <stb/stb_image_write.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace corrupt {

namespace {

struct EncodingContext {
  std::vector<std::uint8_t> data;
  std::exception_ptr error;
};

void write_encoded_data(void *context, void *data, int size) noexcept {
  auto &output = *static_cast<EncodingContext *>(context);

  if (output.error || size <= 0) {
    return;
  }

  try {
    const auto *bytes = static_cast<const std::uint8_t *>(data);

    output.data.insert(output.data.end(), bytes, bytes + size);
  } catch (...) {
    output.error = std::current_exception();
  }
}

} // namespace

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

  return create(width, height,
                std::vector<std::uint8_t>(pixels.get(), pixels.get() + size));
}

Image Image::create(int width, int height, std::vector<std::uint8_t> data) {
  if (width <= 0 || height <= 0) {
    throw std::invalid_argument("Image dimensions must be positive");
  }

  const auto w = static_cast<std::size_t>(width);
  const auto h = static_cast<std::size_t>(height);

  constexpr auto max_size = std::numeric_limits<std::size_t>::max();

  if (w > max_size / h / channels) {
    throw std::overflow_error("Image dimensions exceed maximum buffer size");
  }

  const auto expected_size = w * h * channels;

  if (data.size() != expected_size) {
    throw std::invalid_argument(
        "Pixel buffer size does not match image dimensions");
  }

  return Image(width, height, std::move(data));
}

void Image::save_png(const std::string &path) const {

  if (width_ > std::numeric_limits<int>::max() / channels) {
    throw std::overflow_error("Image row stride exceeds maximum size");
  }

  if (!stbi_write_png(path.c_str(), width_, height_, channels, data_.data(),
                      width_ * channels)) {
    throw std::runtime_error("Failed to save image " + path);
  }
}

EncodedImage Image::encode(const Encoding &encoding) const {
  if (width_ <= 0 || height_ <= 0) {
    throw std::runtime_error("Invalid image dimensions");
  }

  if (width_ > std::numeric_limits<int>::max() / channels) {
    throw std::overflow_error("Image row exceeds maximum stride");
  }

  const auto w = static_cast<std::size_t>(width_);
  const auto h = static_cast<std::size_t>(height_);

  if (w > std::numeric_limits<std::size_t>::max() / h / channels) {
    throw std::overflow_error("Image dimensions exceed maximum buffer size");
  }

  if (data_.size() != w * h * channels) {
    throw std::runtime_error("Invalid image buffer size");
  }

  EncodingContext context;

  const int result = std::visit(
      [&](const auto &config) -> int {
        using T = std::decay_t<decltype(config)>;

        if constexpr (std::is_same_v<T, PngEncoding>) {
          if (h > static_cast<std::size_t>(std::numeric_limits<int>::max()) /
                      (w * channels + 1)) {
            throw std::overflow_error("Image exceeds PNG encoder size limit");
          }
          return stbi_write_png_to_func(write_encoded_data, &context, width_,
                                        height_, channels, data_.data(),
                                        width_ * channels);
        } else if constexpr (std::is_same_v<T, JpegEncoding>) {
          if (config.quality < 1 || config.quality > 100) {
            throw std::invalid_argument(
                "JPEG quality must be between 1 and 100");
          }
          if (width_ > 65535 || height_ > 65535) {
            throw std::overflow_error("Image exceeds JPEG dimension limits");
          }

          return stbi_write_jpg_to_func(write_encoded_data, &context, width_,
                                        height_, channels, data_.data(),
                                        config.quality);
        }
      },
      encoding);

  if (context.error) {
    std::rethrow_exception(context.error);
  }

  if (!result || context.data.empty()) {
    throw std::runtime_error("Failed to encode image");
  }

  return EncodedImage::create(std::move(context.data));
}

int Image::width() const noexcept { return width_; }

int Image::height() const noexcept { return height_; }

std::vector<std::uint8_t> &Image::data() noexcept { return data_; }

const std::vector<std::uint8_t> &Image::data() const noexcept { return data_; }

Image::Image(int width, int height, std::vector<std::uint8_t> data)
    : width_(width), height_(height), data_(std::move(data)) {}

} // namespace corrupt
