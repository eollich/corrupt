#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace corrupt {

class EncodedImage;

struct PngEncoding {};

struct JpegEncoding {
  int quality = 90;
};

using Encoding = std::variant<PngEncoding, JpegEncoding>;

class Image {
public:
  static Image load(const std::string &path);

  static Image create(int width, int height, std::vector<std::uint8_t> data);

  void save_png(const std::string &path) const;

  EncodedImage encode(const Encoding &encoding) const;

  int width() const noexcept;
  int height() const noexcept;

  std::vector<std::uint8_t> &data() noexcept;
  const std::vector<std::uint8_t> &data() const noexcept;

  static constexpr int channels = 4;
  static constexpr int color_channels = 3;

private:
  int width_;
  int height_;
  std::vector<std::uint8_t> data_;

  Image(int width, int height, std::vector<std::uint8_t> data);
};

} // namespace corrupt
