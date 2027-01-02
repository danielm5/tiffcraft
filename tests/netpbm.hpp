// BSD 2-Clause License
// Copyright (c) 2025-2026 Daniel Moreno
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS “AS IS”
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
// ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
// LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
// CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
// SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
// INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
// CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
// ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
// POSSIBILITY OF SUCH DAMAGE.
// ---------------------------------------------------------------------------
//
// netpbm.hpp
// ==========
// This file contains functions to load NetPBM images (PBM, PGM, PPM).
//

#include <fstream>
#include <vector>
#include <string>
#include <stdexcept>
#include <sstream>
#include <cstdint>
#include <numeric>
#include <limits>
#include <span>
#include <type_traits>

namespace netpbm {

  template<typename T>
  struct RGB {
    T r, g, b;
    using value_type = T;
    T& operator[](size_t index) {
      return reinterpret_cast<T*>(&r)[index];
    }
  };
  using RGB8 = RGB<uint8_t>;
  using RGB16 = RGB<uint16_t>;
  using RGB32 = RGB<uint32_t>;
  using RGB64 = RGB<uint64_t>;

  template <typename T>
  struct Image {
      int width;
      int height;
      // Largest sample value; 64-bit samples carry a maxval of 2^64 - 1.
      uint64_t maxval;
      std::vector<T> pixels;
  };

  using Image8 = Image<uint8_t>;
  using Image16 = Image<uint16_t>;
  using Image32 = Image<uint32_t>;
  using Image64 = Image<uint64_t>;

  using ImageRgb8 = Image<RGB8>;
  using ImageRgb16 = Image<RGB16>;
  using ImageRgb32 = Image<RGB32>;
  using ImageRgb64 = Image<RGB64>;

  template <typename>
  struct is_rgb : std::false_type {};

  template <typename T>
  struct is_rgb<RGB<T>> : std::true_type {};

  template <typename T>
  inline constexpr bool is_rgb_v = is_rgb<T>::value;

  template<typename T>
  void readAsciiPixels(std::istream& file, std::span<T> pixels) {

    // Read the entire file into a string
    std::string data;
    const auto currPos = file.tellg();
    file.seekg(0, std::ios::end);
    const auto endPos = file.tellg();
    if (currPos < 0 || endPos < currPos) {
      throw std::runtime_error{"Failed to determine file size"};
    }
    data.resize(static_cast<size_t>(endPos - currPos));
    file.seekg(currPos);
    file.read(data.data(), static_cast<std::streamsize>(data.size()));

    const char* cursor = data.data();
    const char* end = cursor + data.size();

    auto skipSeparator = [&cursor, end]() {
      for (;;) {
        while (cursor != end &&
               (*cursor == ' ' || *cursor == '\t' || *cursor == '\r' ||
                *cursor == '\n' || *cursor == '\v' || *cursor == '\f')) {
          ++cursor;
        }
        if (cursor == end || *cursor != '#') {
          break;
        }
        while (cursor != end && *cursor != '\r' && *cursor != '\n') {
          ++cursor;
        }
      }
    };

    auto readNumber = [&cursor, end, &skipSeparator]() {
      skipSeparator();
      if (cursor == end) {
        throw std::runtime_error{"Unexpected end of pixel data"};
      }

      // Parse each pixel value as uint64_t to preserve the full 64-bit range.
      uint64_t value = 0;
      const char* start = cursor;
      while (cursor != end && *cursor >= '0' && *cursor <= '9') {
        const uint64_t digit = static_cast<uint64_t>(*cursor - '0');
        if (value > (std::numeric_limits<uint64_t>::max() - digit) / 10) {
          throw std::runtime_error{"Pixel value overflows 64 bits"};
        }
        value = value * 10 + digit;
        ++cursor;
      }
      if (cursor == start) {
        throw std::runtime_error{"Invalid ASCII pixel data"};
      }
      return value;
    };

    for (T& pixel : pixels) {
      pixel = static_cast<T>(readNumber());
    }

    skipSeparator();
    if (cursor != end) {
      throw std::runtime_error{"Unexpected extra pixel data"};
    }
  }

  template <typename PixelType>
  Image<PixelType> read(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) throw std::runtime_error("Cannot open file");

    // Helper function to read a header line, skipping blank lines and comments
    auto readLine = [&file]() {
      std::string line;
      while (std::getline(file, line)) {
        const auto first = line.find_first_not_of(" \t\r\n\v\f");
        if (first == std::string::npos) { // blank (or whitespace-only) line
          continue;
        }
        if (line[first] == '#') {         // comment, allowing leading whitespace
          continue;
        }
        const auto last = line.find_last_not_of(" \t\r\n\v\f");
        return line.substr(first, last - first + 1);
      }
      return std::string{};
    };

    // Read magic number
    const auto magicStr = readLine();
    if (magicStr.empty()) {
      throw std::runtime_error{"Failed to read magic number"};
    }
    bool isBinary = false;
    if constexpr (std::is_same_v<PixelType, bool>) {
      if (magicStr != "P1") throw std::runtime_error("Not an ASCII PBM (P1)");
    } else if constexpr (is_rgb_v<PixelType>) {
      isBinary = (magicStr == "P6");
      if (!isBinary && magicStr != "P3") {
        throw std::runtime_error("Not a valid PPM (P3 or P6)");
      }
    } else {
      if (magicStr != "P2") throw std::runtime_error("Not an ASCII PGM (P2)");
    }

    // Read width and height
    const auto whStr = readLine();
    if (whStr.empty()) {
      throw std::runtime_error{"Failed to read width and height"};
    }
    std::istringstream wh(whStr);
    int width, height;
    wh >> width >> height;

    // Read max value
    uint64_t maxval = 1;
    if constexpr (!std::is_same_v<PixelType, bool>) {
      const auto maxvalStr = readLine();
      if (maxvalStr.empty()) {
        throw std::runtime_error{"Failed to read maxval"};
      }
      std::istringstream mv(maxvalStr);
      mv >> maxval;
    }
    size_t maxValue;
    if constexpr (is_rgb_v<PixelType>) {
      maxValue = std::numeric_limits<typename PixelType::value_type>::max();
    }
    else {
      maxValue = std::numeric_limits<PixelType>::max();
    }
    if (maxval != maxValue) {
      throw std::runtime_error{"Unsupported maxval"};
    }

    // Read pixel data
    std::vector<PixelType> pixels;
    pixels.resize(width * height);
    if constexpr (is_rgb_v<PixelType>) {
      if (isBinary) {
        // Read binary PPM
        file.read(reinterpret_cast<char*>(pixels.data()),
                  static_cast<size_t>(width) * height * sizeof(PixelType));
        if (!file) {
          throw std::runtime_error{"Failed to read binary pixel data"};
        }
      } else {
        // Read ASCII PPM
        using Channel = typename PixelType::value_type;
        auto* channels = reinterpret_cast<Channel*>(pixels.data());
        readAsciiPixels<Channel>(
          file, std::span<Channel>{channels, pixels.size() * 3});
      }
    } else if constexpr (std::is_same_v<PixelType, bool>) {
      // Read ASCII PBM
      std::vector<uint8_t> values(pixels.size());
      readAsciiPixels<uint8_t>(file, std::span<uint8_t>{values});
      for (size_t i = 0; i < pixels.size(); ++i) {
        pixels[i] = values[i] != 0;
      }
    } else {
      // Read ASCII PGM
      readAsciiPixels<PixelType>(file, std::span{pixels.data(), pixels.size()});
    }

    return {width, height, maxval, std::move(pixels)};
  }

  template <typename T>
  Image<RGB<T>> readPPM(const std::string& filename) {
    return read<RGB<T>>(filename);
  }

  template <typename T>
  Image<T> readPGM(const std::string& filename) {
    return read<T>(filename);
  }

  inline Image<bool> readPBM(const std::string& filename) {
    return read<bool>(filename);
  }

  template <typename PixelType>
  void write(const std::string& filename, const Image<PixelType>& image) {
    std::ofstream file(filename);
    if (!file) throw std::runtime_error("Cannot open file");

    // Write magic number
    if constexpr (std::is_same_v<PixelType, bool>) {
      file << "P1\n";
    } else if constexpr (is_rgb_v<PixelType>) {
      file << "P3\n";
    } else {
      file << "P2\n";
    }

    // Write image dimensions
    file << image.width << " " << image.height << "\n";

    // Write max value
    file << image.maxval << "\n";

    // Write pixel data
    for (const auto& pixel : image.pixels) {
      if constexpr (is_rgb_v<PixelType>) {
        // Write through uint64_t so every sample keeps its full range.
        file << static_cast<uint64_t>(pixel.r) << " "
             << static_cast<uint64_t>(pixel.g) << " "
             << static_cast<uint64_t>(pixel.b) << "\n";
      } else {
        file << static_cast<uint64_t>(pixel) << "\n";
      }
    }
  }

  template <typename T>
  void writePPM(const std::string& filename, const Image<RGB<T>>& image) {
    write<RGB<T>>(filename, image);
  }

  template <typename T>
  void writePGM(const std::string& filename, const Image<T>& image) {
    write<T>(filename, image);
  }

  inline void writePBM(const std::string& filename, const Image<bool>& image) {
    write<bool>(filename, image);
  }

} // namespace netpbm
