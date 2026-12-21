#pragma once

#include "image.h"

#include <cstdint>
#include <string>
#include <vector>

namespace corrupt {

class EncodedImage {
public:
  static EncodedImage load(const std::string &path);

  static EncodedImage create(std::vector<std::uint8_t> data);

  void save(const std::string &path) const;

  Image decode() const;

  std::vector<std::uint8_t> &data() noexcept;
  const std::vector<std::uint8_t> &data() const noexcept;

private:
  std::vector<std::uint8_t> data_;
  EncodedImage(std::vector<std::uint8_t> data);
};

} // namespace corrupt
