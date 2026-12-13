// BSD 2-Clause License
// Copyright (c) 2026 Daniel Moreno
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
// TiffCompression.hpp
// ===================
// This file provides the implementation of some decompression algorithms for
// TIFF images. Right now it is intended to be used by the TiffExporter classes.
// It is a separate file only for organizational purposes.
//
#pragma once

#include "TiffImage.hpp"

#include <vector>
#include <stdexcept>
#include <cstddef>
#include <string>
#include <cstdint>

namespace TiffCraft
{
  class CompressionNotSupportedError : public std::runtime_error
  {
  public:
    explicit CompressionNotSupportedError(const std::string& compression)
      : std::runtime_error("Compression not supported: " + compression) {}
  };

  namespace PackBits
  {
    //! \brief Decode PackBits data for a rectangle.
    //! \param[in] rectData The compressed pixel data for the rectangle.
    //! \param[in] rectSize The size of the rectangle (width and height).
    //! \param[in] samplesPerPixel The number of samples (channels) per pixel.
    //! \param[in] bitsPerSample The number of bits per sample in the image.
    //! \param[out] unpackedData The output buffer for the unpacked pixel data.
    //! \throw std::runtime_error if a packet is truncated.
    //! \warning Packets may cross row boundaries or exceed the requested byte
    //!          count. The final packet is decoded in full; later packets are
    //!          not read.
    inline void unpackRectangle(
      const std::vector<std::byte>& rectData, // source pixel data
      const RectSize& rectSize,               // source rectangle size
      size_t samplesPerPixel,                 // source image channels
      size_t bitsPerSample,                   // source image bits per sample
      std::vector<std::byte>& unpackedData)   // output pixel data
    {
      const auto numBytesPerRow = roundUpDiv(
        rectSize.width * samplesPerPixel * bitsPerSample, 8);
      const size_t numBytes = numBytesPerRow * rectSize.height;
      unpackedData.clear();
      if (numBytes == 0) {
        // Nothing to unpack for an empty rectangle
        return;
      }
      unpackedData.reserve(numBytes);
      const auto* src = rectData.data();
      const auto* srcEnd = rectData.data() + rectData.size();
      auto checkSrcOffset = [&](size_t offset) {
        // We do compare the offset to the pointer difference instead of doing
        // `src + offset > srcEnd` because the latter is considered "undefined
        // behavior" if the pointer goes past the end of the array. Where the
        // former never forms the pointer.
        if (static_cast<ptrdiff_t>(offset) > (srcEnd - src)) {
          throw std::runtime_error{"Unexpected end of PackBits data"};
        }
      };
      while (unpackedData.size() < numBytes) {
        checkSrcOffset(1);
        const int8_t n = static_cast<int8_t>(*src++);
        if (n >= 0) {
          // Copy the next n + 1 bytes literally
          const size_t count = static_cast<size_t>(n) + 1;
          checkSrcOffset(count);
          unpackedData.insert(unpackedData.end(), src, src + count);
          src += count;
        } else if (n >= -127) {
          // Repeat the next byte (-n + 1) times
          const size_t count = static_cast<size_t>(-n) + 1;
          checkSrcOffset(1);
          unpackedData.insert(unpackedData.end(), count, *src++);
        } else {
          // n == -128 is a no-op
        }
      }
    }
  }

  //! \brief A class for unpacking compressed TIFF image data.
  class Unpacker
  {
  public:
    //! \brief Construct an Unpacker for a specific compression type.
    //! \param[in] compressionType The TIFF compression type (e.g., 1 for no
    //!                            compression, 32773 for PackBits).
    //! \param[in] samplesPerPixel The number of samples (channels) per pixel.
    //! \param[in] bitsPerSample The number of bits per sample in the image.
    Unpacker(size_t compressionType, size_t samplesPerPixel, size_t bitsPerSample)
      : compressionType_{compressionType}
      , samplesPerPixel_{samplesPerPixel}
      , bitsPerSample_{bitsPerSample}
    {}

    //! \brief Check if the compression type is packed (i.e., not uncompressed).
    //! \return true if the compression type is packed, false if it is uncompressed.
    bool isPacked() const { return compressionType_ != 1 /* no compression */; }

    //! \brief Unpack a rectangle of compressed TIFF image data.
    //! \param[in] rectData The compressed pixel data for the rectangle.
    //! \param[in] rectSize The size of the rectangle (width and height).
    //! \return A reference to the unpacked pixel data for the rectangle.
    //! \throw CompressionNotSupportedError if the compression type is unsupported.
    //! \throw std::runtime_error if the compressed data is invalid.
    const std::vector<std::byte>& unpackRectangle(
      const std::vector<std::byte>& rectData,
      const RectSize& rectSize)
    {
      switch (compressionType_) {
        case 1: // No compression
          throw std::logic_error{"Unpacker::unpackRectangle called for uncompressed data"};
        case 32773: // PackBits compression
          PackBits::unpackRectangle(
            rectData, rectSize, samplesPerPixel_, bitsPerSample_, unpackedData_);
          return unpackedData_;
        default:
          throw CompressionNotSupportedError{
            "TIFF compression type " + std::to_string(compressionType_)};
      }
    }

  private:
    const size_t compressionType_;
    const size_t samplesPerPixel_;
    const size_t bitsPerSample_;
    std::vector<std::byte> unpackedData_;
  };
}
