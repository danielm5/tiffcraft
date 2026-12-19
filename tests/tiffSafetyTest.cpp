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

namespace {

  // Minimal identity transform for exercising copyRectangle directly.
  auto identity = [](std::uint8_t v) { return v; };

  // Copy a rectangle of `width` x `height` samples (1 channel) from rectData
  // and return the destination image buffer.
  Image copyGray(const std::vector<std::byte>& rectData, RectSize rect,
                 size_t stride, size_t bitsPerSample) {
    Image image = Image::make<std::uint8_t>(rect.width, rect.height, 1);
    TiffExporter::copyRectangle<std::uint8_t, std::uint8_t>(
      rectData, rect, 1, stride, bitsPerSample, true, image, 0, 0, 0, identity);
    return image;
  }

} // namespace

TEST_CASE("copyRectangle: word path, single row, exact fit") {
  std::vector<std::byte> rectData{
    std::byte{10}, std::byte{20}, std::byte{30}, std::byte{40}};
  const Image image = copyGray(rectData, RectSize{4, 1}, 4, 8);
  const auto* px = image.dataPtr<std::uint8_t>();
  CHECK(px[0] == 10);
  CHECK(px[1] == 20);
  CHECK(px[2] == 30);
  CHECK(px[3] == 40);
}

TEST_CASE("copyRectangle: word path, multi-row with padding") {
  // Two rows of 4 bytes each, stride 8 (4 bytes of padding between rows).
  std::vector<std::byte> rectData{
    std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4},
    std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0},
    std::byte{5}, std::byte{6}, std::byte{7}, std::byte{8}};
  const Image image = copyGray(rectData, RectSize{4, 2}, 8, 8);
  const auto* px = image.dataPtr<std::uint8_t>();
  CHECK(px[0] == 1);
  CHECK(px[1] == 2);
  CHECK(px[2] == 3);
  CHECK(px[3] == 4);
  CHECK(px[4] == 5);
  CHECK(px[5] == 6);
  CHECK(px[6] == 7);
  CHECK(px[7] == 8);
}

TEST_CASE("copyRectangle: word path, single row one byte short") {
  std::vector<std::byte> rectData{
    std::byte{10}, std::byte{20}, std::byte{30}};
  CHECK_THROWS_AS(copyGray(rectData, RectSize{4, 1}, 4, 8),
                  std::runtime_error);
}

TEST_CASE("copyRectangle: word path, multi-row stride smaller than row payload") {
  // rowBytes = 8, stride = 4.  A per-row check passes for row 1 (src=4 < 8)
  // but the row's payload extends past the end of the buffer.  The whole
  // buffer must be validated up front.
  std::vector<std::byte> rectData(8, std::byte{0});
  CHECK_THROWS_AS(copyGray(rectData, RectSize{8, 2}, 4, 8),
                  std::runtime_error);
}

TEST_CASE("copyRectangle: bit path, exact fit") {
  // Four 1-bit pixels packed MSB-first into one byte.
  std::vector<std::byte> rectData{ std::byte{0b10100000} };
  const Image image = copyGray(rectData, RectSize{4, 1}, 1, 1);
  const auto* px = image.dataPtr<std::uint8_t>();
  CHECK(px[0] == 1);
  CHECK(px[1] == 0);
  CHECK(px[2] == 1);
  CHECK(px[3] == 0);
}

TEST_CASE("copyRectangle: bit path, undersized") {
  std::vector<std::byte> rectData{};
  CHECK_THROWS_AS(copyGray(rectData, RectSize{4, 1}, 1, 1),
                  std::runtime_error);
}

TEST_CASE("copyRectangle: RGB word path, exact fit") {
  std::vector<std::byte> rectData{
    std::byte{1}, std::byte{2}, std::byte{3},
    std::byte{4}, std::byte{5}, std::byte{6}};
  Image image = Image::make<std::uint8_t>(2, 1, 3);
  REQUIRE_NOTHROW(TiffExporter::copyRectangle<std::uint8_t, std::uint8_t>(
    rectData, RectSize{2, 1}, 3, 6, 8, true, image, 0, 0, 0, identity));
  const auto* px = image.dataPtr<std::uint8_t>();
  CHECK(px[0] == 1);
  CHECK(px[1] == 2);
  CHECK(px[2] == 3);
  CHECK(px[3] == 4);
  CHECK(px[4] == 5);
  CHECK(px[5] == 6);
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
