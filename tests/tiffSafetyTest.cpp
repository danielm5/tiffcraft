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
// tiffSafetyTest.cpp
// ====================
// Unit tests focused on testing unexpected or hostile TIFF inputs that could
// cause crashes, out-of-bounds reads/writes, or huge allocations.
//

#include <tiffcraft/TiffExporter.hpp>

#include <doctest/doctest.h>

#include "defectTestUtils.hpp"

#include <cstdint>
#include <limits>
#include <sstream>

using namespace TiffCraft;

TEST_CASE("Image::make() rejects huge dimensions") {
  // This test should fail because the dimensions are too large
  // and will cause an overflow in the internal calculations.
  constexpr size_t hugeWidth = std::numeric_limits<size_t>::max() / 2;
  constexpr size_t hugeHeight = 2;
  CHECK_THROWS_AS(Image::make<std::uint8_t>(hugeWidth, hugeHeight, 3),
                  std::overflow_error);
}

TEST_CASE("oversized dimensions are read back without narrowing") {
  // ImageWidth/ImageLength are 32-bit unsigned TIFF fields.  Values above
  // INT32_MAX must be surfaced faithfully as unsigned (never silently
  // narrowed to negative ints or truncated).
  const std::string tiff = defect::buildTiff({
    defect::longField(0x0100, { 0xFFFFFFFFu }), // ImageWidth = 4294967295
    defect::longField(0x0101, { 0x80000000u }), // ImageLength = 2147483648
  });

  std::stringstream stream(tiff);
  const TiffImage image = TiffImage::read(stream);
  REQUIRE(image.ifds().size() == 1);
  const auto& ifd = image.ifds().at(0);

  CHECK(TiffExporter::get<ImageWidth>(ifd).value() == 0xFFFFFFFFu);
  CHECK(TiffExporter::get<ImageLength>(ifd).value() == 0x80000000u);
}

TEST_CASE("planar YCbCr with RowsPerStrip not a multiple of vs is safely rejected") {
  // TIFF 6.0 requires RowsPerStrip to be an integer multiple of the vertical
  // subsampling factor.  A file violating that (here vs=2, RowsPerStrip=3)
  // is malformed but must be rejected with an exception, never crash or read
  // out of bounds.  The reader detects the inconsistent strip layout via the
  // expected-rectangle-count check.
  const std::string tiff = defect::buildTiff({
    defect::shortField(0x0100, { 4 }),        // ImageWidth
    defect::shortField(0x0101, { 4 }),        // ImageLength
    defect::shortField(0x0102, { 8, 8, 8 }), // BitsPerSample
    defect::shortField(0x0103, { 1 }),        // Compression = none
    defect::shortField(0x0106, { 6 }),        // Photometric = YCbCr
    defect::longField (0x0111, { }),          // StripOffsets (generated)
    defect::shortField(0x0115, { 3 }),        // SamplesPerPixel
    defect::shortField(0x0116, { 3 }),        // RowsPerStrip (invalid: not multiple of vs)
    defect::longField (0x0117, { }),          // StripByteCounts (generated)
    defect::shortField(0x011C, { 2 }),        // PlanarConfiguration = separate
    defect::shortField(0x0212, { 2, 2 }),     // YCbCrSubSampling
    defect::shortField(0x0213, { 1 }),        // YCbCrPositioning = centered
  }, {
    defect::bytes({ 1, 2, 3, 4, 5, 6, 7, 8 }), // luma strip 0
    defect::bytes({ 9, 10, 11, 12 }),            // luma strip 1
    defect::bytes({ 13, 14 }),                   // Cb strip
    defect::bytes({ 15, 16 }),                   // Cr strip
  });

  std::stringstream stream(tiff);
  TiffExporterAny exporter;
  CHECK_THROWS_AS(
    load(stream, std::ref(exporter), LoadParams{ .ifdIndex = uint16_t{0} }),
    std::invalid_argument);
}

TEST_CASE("strip byte count beyond the file is rejected") {
  // A minimal 1x1 grayscale TIFF whose strip claims 16 MiB of data while the
  // file is only a few dozen bytes long.  Reading it must fail cleanly with
  // a runtime_error (short read) instead of corrupting memory.
  const std::string tiff = defect::buildTiff({
    defect::shortField(0x0100, { 1 }),          // ImageWidth
    defect::shortField(0x0101, { 1 }),          // ImageLength
    defect::shortField(0x0102, { 8 }),          // BitsPerSample
    defect::shortField(0x0103, { 1 }),          // Compression = none
    defect::shortField(0x0106, { 1 }),          // Photometric = BlackIsZero
    defect::longField (0x0111, { 100 }),        // StripOffsets
    defect::shortField(0x0115, { 1 }),          // SamplesPerPixel
    defect::shortField(0x0116, { 1 }),          // RowsPerStrip
    defect::longField (0x0117, { 0x01000000u }), // StripByteCounts (bogus)
  });

  std::stringstream stream(tiff);
  CHECK_THROWS_AS(
    load(stream, [](const TiffImage::Header&, const TiffImage::IFD&,
                    TiffImage::ImageData) {}),
    std::runtime_error);
}
