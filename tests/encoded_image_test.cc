#include "encoded_image.h"
#include "image.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

using namespace corrupt;

namespace {

class TemporaryDirectory {
public:
  TemporaryDirectory() {
    std::random_device rng;

    const auto base = std::filesystem::temp_directory_path();

    for (int attempt = 0; attempt < 100; ++attempt) {
      const auto candidate =
          base / ("corrupt-test-" + std::to_string(rng()));

      if (std::filesystem::create_directory(candidate)) {
        path_ = candidate;
        return;
      }
    }

    throw std::runtime_error("Failed to create temporary directory");
  }

  ~TemporaryDirectory() {
    std::error_code error;
    std::filesystem::remove_all(path_, error);
  }

  TemporaryDirectory(const TemporaryDirectory &) = delete;
  TemporaryDirectory &operator=(const TemporaryDirectory &) = delete;

  const std::filesystem::path &path() const noexcept { return path_; }

private:
  std::filesystem::path path_;
};

} // namespace

TEST_CASE("Encoded image construction preserves original bytes",
          "[encoded-image][create]") {
  const std::vector<std::uint8_t> bytes{
      0xFF, 0xD8, 0x00, 0x12, 0x80, 0xFF, 0xD9,
  };

  auto image = EncodedImage::create(bytes);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded image supports empty buffers",
          "[encoded-image][create]") {
  auto image = EncodedImage::create({});

  REQUIRE(image.data().empty());
}

TEST_CASE("Encoded image accepts arbitrary binary data",
          "[encoded-image][create]") {
  const std::vector<std::uint8_t> bytes{
      0x12, 0x34, 0x56, 0x78,
  };

  auto image = EncodedImage::create(bytes);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded image exposes mutable byte data",
          "[encoded-image][data]") {
  auto image = EncodedImage::create({0x12, 0x34, 0x56});

  image.data()[1] = 0xFF;

  const std::vector<std::uint8_t> expected{
      0x12, 0xFF, 0x56,
  };

  REQUIRE(image.data() == expected);
}

TEST_CASE("Encoded image supports const byte access",
          "[encoded-image][data]") {
  const std::vector<std::uint8_t> bytes{
      0x12, 0x34, 0x56,
  };

  const auto image = EncodedImage::create(bytes);

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded image copies own independent byte buffers",
          "[encoded-image][copy]") {
  const std::vector<std::uint8_t> bytes{
      0x12, 0x34, 0x56,
  };

  auto first = EncodedImage::create(bytes);
  auto second = first;

  second.data()[0] = 0xFF;

  REQUIRE(first.data() == bytes);
  REQUIRE(second.data()[0] == 0xFF);
}

TEST_CASE("Encoded image loads exact file bytes",
          "[encoded-image][load]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "input.bin";

  const std::vector<std::uint8_t> bytes{
      0x00, 0x0A, 0x0D, 0x80, 0xFF,
  };

  {
    std::ofstream file(path, std::ios::binary);

    REQUIRE(file.is_open());

    file.write(reinterpret_cast<const char *>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));

    file.close();

    REQUIRE(file.good());
  }

  const auto image = EncodedImage::load(path.string());

  REQUIRE(image.data() == bytes);
}

TEST_CASE("Encoded image saves exact file bytes",
          "[encoded-image][save]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "output.bin";

  const std::vector<std::uint8_t> bytes{
      0x00, 0x0A, 0x0D, 0x80, 0xFF,
  };

  const auto image = EncodedImage::create(bytes);

  image.save(path.string());

  std::ifstream file(path, std::ios::binary);

  REQUIRE(file.is_open());
  REQUIRE(std::filesystem::file_size(path) == bytes.size());

  std::vector<std::uint8_t> actual(bytes.size());

  file.read(reinterpret_cast<char *>(actual.data()),
            static_cast<std::streamsize>(actual.size()));

  REQUIRE(file.good());
  REQUIRE(actual == bytes);
}

TEST_CASE("Encoded image preserves bytes across save and load",
          "[encoded-image][io]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "roundtrip.bin";

  const std::vector<std::uint8_t> bytes{
      0xFF, 0xD8, 0x00, 0x12, 0x80, 0xFF, 0xD9,
  };

  const auto original = EncodedImage::create(bytes);

  original.save(path.string());

  const auto loaded = EncodedImage::load(path.string());

  REQUIRE(loaded.data() == original.data());
}

TEST_CASE("Encoded image supports empty file round trips",
          "[encoded-image][io]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "empty.bin";

  const auto original = EncodedImage::create({});

  original.save(path.string());

  REQUIRE(std::filesystem::file_size(path) == 0);

  const auto loaded = EncodedImage::load(path.string());

  REQUIRE(loaded.data().empty());
}

TEST_CASE("Encoded image overwrites existing file contents",
          "[encoded-image][save]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "output.bin";

  const auto first = EncodedImage::create({
      0x12, 0x34, 0x56, 0x78,
  });

  const auto second = EncodedImage::create({
      0xAB, 0xCD,
  });

  first.save(path.string());
  second.save(path.string());

  const auto loaded = EncodedImage::load(path.string());

  REQUIRE(std::filesystem::file_size(path) == second.data().size());
  REQUIRE(loaded.data() == second.data());
}

TEST_CASE("Encoded image rejects nonexistent input files",
          "[encoded-image][load]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "nonexistent.bin";

  REQUIRE_THROWS_AS(EncodedImage::load(path.string()),
                    std::runtime_error);
}

TEST_CASE("Encoded image rejects invalid output paths",
          "[encoded-image][save]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "nonexistent" / "output.bin";

  const auto image = EncodedImage::create({0x12, 0x34});

  REQUIRE_THROWS_AS(image.save(path.string()), std::runtime_error);
}

TEST_CASE("Encoded image decodes valid PNG data",
          "[encoded-image][decode]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "input.png";

  const std::vector<std::uint8_t> pixels{
      100, 150, 200, 128,
      255, 0,   50,  255,
      10,  20,  30,  64,
      0,   0,   0,   0,
  };

  const auto original = Image::create(2, 2, pixels);

  original.save_png(path.string());

  const auto encoded = EncodedImage::load(path.string());
  const auto decoded = encoded.decode();

  REQUIRE(decoded.width() == 2);
  REQUIRE(decoded.height() == 2);
  REQUIRE(decoded.data() == pixels);
}

TEST_CASE("Decoding preserves the original encoded bytes",
          "[encoded-image][decode]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "input.png";

  const auto original = Image::create(1, 1, {100, 150, 200, 128});

  original.save_png(path.string());

  const auto encoded = EncodedImage::load(path.string());
  const auto bytes = encoded.data();

  const auto decoded = encoded.decode();

  REQUIRE(decoded.data() == original.data());
  REQUIRE(encoded.data() == bytes);
}

TEST_CASE("Decoded image owns an independent pixel buffer",
          "[encoded-image][decode]") {
  TemporaryDirectory directory;

  const auto path = directory.path() / "input.png";

  const auto original = Image::create(1, 1, {100, 150, 200, 128});

  original.save_png(path.string());

  auto encoded = EncodedImage::load(path.string());
  auto decoded = encoded.decode();

  encoded.data().clear();

  REQUIRE(decoded.width() == 1);
  REQUIRE(decoded.height() == 1);
  REQUIRE(decoded.data() == original.data());
}

TEST_CASE("Encoded image rejects decoding empty buffers",
          "[encoded-image][decode]") {
  const auto image = EncodedImage::create({});

  REQUIRE_THROWS_AS(image.decode(), std::runtime_error);
}

TEST_CASE("Encoded image rejects decoding invalid binary data",
          "[encoded-image][decode]") {
  const auto image = EncodedImage::create({
      0x12, 0x34, 0x56, 0x78,
  });

  REQUIRE_THROWS_AS(image.decode(), std::runtime_error);
}
