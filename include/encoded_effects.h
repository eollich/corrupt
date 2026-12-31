#pragma once

#include "encoded_image.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace corrupt {

struct ByteRange {
  std::size_t begin;
  std::size_t end;
};

#include "generated/encoded_functions.inc"

} // namespace corrupt
