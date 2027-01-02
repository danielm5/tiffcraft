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
// tiffExporterTest.cpp
// ====================
// Unit tests for <TiffExporter.hpp> functions.
//

#include <tiffcraft/TiffExporter.hpp>

#include <doctest/doctest.h>

#include <string>
#include <filesystem>
#include <iostream>
#include <functional>
#include <vector>
#include <sstream>

using namespace TiffCraft;

#include "tiffExporterReferenceTest.hpp"
#include "inMemoryTiffBuilder.hpp"

TEST_CASE("Image isPlanar with padded tiles") {
  TiffExporterRgb<uint8_t> exporter;
  load(getFilePath("compression_images/packbits-rgb-planar-tiled.tif").string(),
       std::ref(exporter));
  CHECK(exporter.image().isPlanar());

  load(getFilePath("compression_images/packbits-rgb-chunky-tiled.tif").string(),
       std::ref(exporter));
  CHECK_FALSE(exporter.image().isPlanar());

  CHECK(Image::make<uint8_t>(1, 1, 3, true).isPlanar());
  CHECK_FALSE(Image::make<uint8_t>(1, 1, 1, true).isPlanar());
}

TEST_CASE("TiffExporterRectTest") {
  auto makeIfd = [](std::optional<uint32_t> tileWidth,
                    std::optional<uint32_t> tileHeight,
                    std::optional<int64_t> rowsPerStrip = std::nullopt) {
    std::stringstream stream;
    writeValue(stream, static_cast<uint16_t>(
      2 + tileWidth.has_value() + tileHeight.has_value() + rowsPerStrip.has_value()));
    auto entry = [&](Tag tag, uint32_t value) {
      writeValue(stream, static_cast<uint16_t>(tag));
      writeValue(stream, static_cast<uint16_t>(Type::LONG));
      writeValue(stream, uint32_t{1});
      writeValue(stream, value);
    };
    entry(Tag::ImageWidth, 32);
    entry(Tag::ImageLength, 24);
    if (rowsPerStrip) {
      writeValue(stream, static_cast<uint16_t>(Tag::RowsPerStrip));
      writeValue(stream, static_cast<uint16_t>(
        *rowsPerStrip < 0 ? Type::SLONG : Type::LONG));
      writeValue(stream, uint32_t{1});
      writeValue(stream, static_cast<uint32_t>(*rowsPerStrip));
    }
    if (tileWidth) entry(Tag::TileWidth, *tileWidth);
    if (tileHeight) entry(Tag::TileLength, *tileHeight);
    return TiffImage::IFD::read(stream);
  };

  bool tiled = false;
  const auto strips = TiffExporter::getRectSize(makeIfd(std::nullopt, std::nullopt), &tiled);
  CHECK_FALSE(tiled);
  CHECK(strips.width == 32);
  CHECK(strips.height == 24);
  const auto tiles = TiffExporter::getRectSize(makeIfd(16, 16), &tiled);
  CHECK(tiled);
  CHECK(tiles.width == 16);
  CHECK(tiles.height == 16);
  CHECK_THROWS_WITH(TiffExporter::getRectSize(makeIfd(16, std::nullopt)),
                    "Invalid IFD: TileWidth and TileLength must both be present or absent");
  CHECK_THROWS_WITH(TiffExporter::getRectSize(makeIfd(std::nullopt, 16)),
                    "Invalid IFD: TileWidth and TileLength must both be present or absent");
  CHECK_THROWS_AS(TiffExporter::getRectSize(makeIfd(0, 16)), std::invalid_argument);
  CHECK_THROWS_AS(TiffExporter::getRectSize(makeIfd(16, 0)), std::invalid_argument);
  CHECK_THROWS_AS(TiffExporter::getRectSize(makeIfd(0, 0)), std::invalid_argument);

  { // Invalid strip heights must be rejected before they are used as divisors.
    CHECK_THROWS_WITH(TiffExporter::getRectSize(makeIfd(std::nullopt, std::nullopt, 0)),
                      "Invalid RowsPerStrip value");
    CHECK(TiffExporter::getRectSize(makeIfd(std::nullopt, std::nullopt, 10)).height == 10);
    CHECK(TiffExporter::getRectSize(makeIfd(std::nullopt, std::nullopt, 25)).height == 24);
    CHECK(TiffExporter::getRectSize(makeIfd(std::nullopt, std::nullopt, 2147483648LL)).height == 24);
    CHECK(TiffExporter::getRectSize(makeIfd(std::nullopt, std::nullopt, 4294967295LL)).height == 24);
  }
  { // RowsPerStrip is ignored for tiled images.
    CHECK(TiffExporter::getRectSize(makeIfd(16, 16, 0)).height == 16);
    CHECK(TiffExporter::getRectSize(makeIfd(16, 16, -1)).height == 16);
  }
  auto makeTestImage = [](uint32_t width, uint32_t height, uint32_t rowsPerStrip,
                          bool ycbcr = false, bool tiled = false, bool noTiles = false) {
    std::stringstream stream;
    auto le16 = [&](uint16_t value) {
      writeValue(stream, value, std::endian::native != std::endian::little);
    };
    auto le32 = [&](uint32_t value) {
      writeValue(stream, value, std::endian::native != std::endian::little);
    };
    auto entry = [&](Tag tag, Type type, uint32_t value, uint32_t count = 1) {
      le16(static_cast<uint16_t>(tag));
      le16(static_cast<uint16_t>(type));
      le32(count);
      le32(value);
    };
    stream.write("II", 2);
    le16(42);
    le32(8);
    le16(tiled ? 10 : 9);
    const uint32_t dataOffset = tiled ? 134 : 122;
    entry(Tag::ImageWidth, Type::LONG, width);
    entry(Tag::ImageLength, Type::LONG, height);
    entry(Tag::BitsPerSample, Type::SHORT, ycbcr ? dataOffset : 8, ycbcr ? 3 : 1);
    entry(Tag::Compression, Type::SHORT, 1);
    entry(Tag::PhotometricInterpretation, Type::SHORT, ycbcr ? 6 : 1);
    if (!tiled) entry(Tag::StripOffsets, Type::LONG, dataOffset + (ycbcr ? 6 : 0));
    entry(Tag::SamplesPerPixel, Type::SHORT, ycbcr ? 3 : 1);
    if (tiled) {
      entry(Tag::TileWidth, Type::LONG, 16);
      entry(Tag::TileLength, Type::LONG, 16);
      entry(Tag::TileOffsets, Type::LONG, noTiles ? 0 : dataOffset + (ycbcr ? 6 : 0),
            noTiles ? 0 : 1);
      entry(Tag::TileByteCounts, Type::LONG, noTiles ? 0 : 4, noTiles ? 0 : 1);
    } else {
      entry(Tag::RowsPerStrip, Type::LONG, rowsPerStrip);
      entry(Tag::StripByteCounts, Type::LONG, 4);
    }
    le32(0);
    if (ycbcr) {
      le16(8);
      le16(8);
      le16(8);
    }
    le32(0);
    return stream;
  };
  { // Loading a stripped image with RowsPerStrip = 0 must throw rather than divide by zero.
    auto stream = makeTestImage(2, 2, 0);
    TiffExporterAny exporter;
    CHECK_THROWS_WITH(load(stream, std::ref(exporter)), "Invalid RowsPerStrip value");
  }
  { // The infinite RowsPerStrip value represents a single strip.
    auto stream = makeTestImage(2, 2, uint32_t{0xffffffff});
    TiffExporterAny exporter;
    REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
    CHECK(exporter.image().width == 2);
    CHECK(exporter.image().height == 2);
    CHECK(exporter.image().data == std::vector<std::byte>(4, std::byte{0}));
  }
  { // Zero-sized stripped images contain no pixels.
    for (const auto& [width, height] :
         { std::pair{0u, 2u}, std::pair{2u, 0u}, std::pair{0u, 0u} }) {
      auto stream = makeTestImage(width, height, 2);
      TiffExporterGray<uint8_t> exporter;
      CHECK_NOTHROW(load(stream, std::ref(exporter)));
      CHECK(exporter.image().width == width);
      CHECK(exporter.image().height == height);
      CHECK(exporter.image().data.empty());
    }
  }
  { // Zero-sized YCbCr images contain no pixels.
    for (const auto& [width, height] :
         { std::pair{0u, 2u}, std::pair{2u, 0u}, std::pair{0u, 0u} }) {
      auto stream = makeTestImage(width, height, 2, true);
      TiffExporterYCbCr<uint8_t> exporter;
      CHECK_NOTHROW(load(stream, std::ref(exporter)));
      CHECK(exporter.image().width == width);
      CHECK(exporter.image().height == height);
      CHECK(exporter.image().channels == 3);
      CHECK(exporter.image().data.empty());
    }
  }
  { // Zero-sized tiled images contain no pixels.
    for (const auto& [width, height] :
         { std::pair{0u, 2u}, std::pair{2u, 0u}, std::pair{0u, 0u} }) {
      auto gray = makeTestImage(width, height, 2, false, true);
      auto ycbcr = makeTestImage(width, height, 2, true, true);
      TiffExporterGray<uint8_t> grayExporter;
      TiffExporterYCbCr<uint8_t> ycbcrExporter;
      CHECK_NOTHROW(load(gray, std::ref(grayExporter)));
      CHECK_NOTHROW(load(ycbcr, std::ref(ycbcrExporter)));
      CHECK(grayExporter.image().width == width);
      CHECK(grayExporter.image().height == height);
      CHECK(grayExporter.image().data.empty());
      CHECK(ycbcrExporter.image().width == width);
      CHECK(ycbcrExporter.image().height == height);
      CHECK(ycbcrExporter.image().channels == 3);
      CHECK(ycbcrExporter.image().data.empty());
    }
  }
  SUBCASE("Zero-sized tiled grayscale images without tiles") {
    for (const auto& [width, height] :
         { std::pair{0u, 2u}, std::pair{2u, 0u}, std::pair{0u, 0u} }) {
      auto stream = makeTestImage(width, height, 2, false, true, true);
      TiffExporterGray<uint8_t> exporter;
      REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
      CHECK(exporter.image().width == width);
      CHECK(exporter.image().height == height);
      CHECK(exporter.image().data.empty());
    }
  }
  SUBCASE("Zero-sized tiled YCbCr images without tiles") {
    for (const auto& [width, height] :
         { std::pair{0u, 2u}, std::pair{2u, 0u}, std::pair{0u, 0u} }) {
      auto stream = makeTestImage(width, height, 2, true, true, true);
      TiffExporterYCbCr<uint8_t> exporter;
      REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
      CHECK(exporter.image().width == width);
      CHECK(exporter.image().height == height);
      CHECK(exporter.image().channels == 3);
      CHECK(exporter.image().data.empty());
    }
  }
  SUBCASE("Zero-sized tiled images with TiffExporterAny") {
    for (const auto& [width, height] :
         { std::pair{0u, 2u}, std::pair{2u, 0u}, std::pair{0u, 0u} }) {
      for (const bool ycbcr : { false, true }) {
        auto stream = makeTestImage(width, height, 2, ycbcr, true, true);
        TiffExporterAny exporter;
        REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
        CHECK(exporter.image().width == width);
        CHECK(exporter.image().height == height);
        CHECK(exporter.image().channels == (ycbcr ? 3 : 1));
        CHECK(exporter.image().data.empty());
      }
    }
  }
}

TEST_CASE("TiffExporterGrayTest") {
  { // up to 8 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-minisblack-02.tif",
      "reference_images/flower-minisblack-02.pgm",
      "libtiff-pics/depth/flower-minisblack-04.tif",
      "reference_images/flower-minisblack-04.pgm",
      "libtiff-pics/depth/flower-minisblack-06.tif",
      "reference_images/flower-minisblack-06.pgm",
      "libtiff-pics/depth/flower-minisblack-08.tif",
      "reference_images/flower-minisblack-08.pgm",
    };
    using Exporter = TiffExporterGray<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 9 to 15 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-minisblack-10.tif",
      "reference_images/flower-minisblack-10.pgm",
      "libtiff-pics/depth/flower-minisblack-12.tif",
      "reference_images/flower-minisblack-12.pgm",
      "libtiff-pics/depth/flower-minisblack-14.tif",
      "reference_images/flower-minisblack-14.pgm",
    };
    using Exporter = TiffExporterGray<uint16_t,uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 16 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-minisblack-16.tif",
      "reference_images/flower-minisblack-16.pgm",
    };
    using Exporter = TiffExporterGray<uint16_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 24 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-minisblack-24.tif",
      "reference_images/flower-minisblack-24.pgm",
    };
    using Exporter = TiffExporterGray<uint32_t,uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  {
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-minisblack-32.tif",
      "reference_images/flower-minisblack-32.pgm",
    };
    using Exporter = TiffExporterGray<uint32_t>;
    TestExporter<Exporter>(testFiles);
  }
}

TEST_CASE("TiffExporterPaletteTest") {
  { // up to 8 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-palette-02.tif",
      "reference_images/flower-palette-02.ppm",
      "libtiff-pics/depth/flower-palette-04.tif",
      "reference_images/flower-palette-04.ppm",
      "libtiff-pics/depth/flower-palette-08.tif",
      "reference_images/flower-palette-08.ppm",
    };
    using Exporter = TiffExporterPalette<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 16 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-palette-16.tif",
      "reference_images/flower-palette-16.ppm",
    };
    using Exporter = TiffExporterPalette<uint16_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // Large sample depths cannot fit in a small color map.
    for (uint16_t bits : { uint16_t{30}, uint16_t{31}, uint16_t{32} }) {
      std::stringstream stream;
      writeValue(stream, uint16_t{4});
      auto entry = [&](Tag tag, uint32_t count, uint32_t value) {
        writeValue(stream, static_cast<uint16_t>(tag));
        writeValue(stream, static_cast<uint16_t>(Type::SHORT));
        writeValue(stream, count);
        writeValue(stream, value);
      };
      entry(Tag::BitsPerSample, 1, bits);
      entry(Tag::PhotometricInterpretation, 1, 3);
      entry(Tag::SamplesPerPixel, 1, 1);
      entry(Tag::ColorMap, 3, 54);
      writeValue(stream, uint32_t{0});
      writeValue(stream, uint16_t{0});
      writeValue(stream, uint16_t{0});
      writeValue(stream, uint16_t{0});

      const auto ifd = TiffImage::IFD::read(stream);
      TiffExporterPalette<uint8_t> exporter;
      CHECK_THROWS_WITH(exporter(TiffImage::Header{}, ifd, {}),
                        "Color map size does not match bits per sample");
    }
  }
}

TEST_CASE("TiffExporterRgbTest") {
  { // up to 8 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-contig-02.tif",
      "reference_images/flower-rgb-contig-02.ppm",
      "libtiff-pics/depth/flower-rgb-contig-04.tif",
      "reference_images/flower-rgb-contig-04.ppm",
      "libtiff-pics/depth/flower-rgb-contig-08.tif",
      "reference_images/flower-rgb-contig-08.ppm",
      //"libtiff-pics/depth/flower-separated-contig-08.tif", // samplesPerPixel = 4 (not supported)
      //"reference_images/flower-separated-contig-08.ppm",
    };
    using Exporter = TiffExporterRgb<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 9 to 15 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-contig-10.tif",
      "reference_images/flower-rgb-contig-10.ppm",
      "libtiff-pics/depth/flower-rgb-contig-12.tif",
      "reference_images/flower-rgb-contig-12.ppm",
      "libtiff-pics/depth/flower-rgb-contig-14.tif",
      "reference_images/flower-rgb-contig-14.ppm",
    };
    using Exporter = TiffExporterRgb<uint16_t,uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 16 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-contig-16.tif",
      "reference_images/flower-rgb-contig-16.ppm",
    };
    using Exporter = TiffExporterRgb<uint16_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 24 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-contig-24.tif",
      "reference_images/flower-rgb-contig-24.ppm",
    };
    using Exporter = TiffExporterRgb<uint32_t,uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 32 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-contig-32.tif",
      "reference_images/flower-rgb-contig-32.ppm",
    };
    using Exporter = TiffExporterRgb<uint32_t>;
    TestExporter<Exporter>(testFiles);
  }
}

TEST_CASE("TiffExporterRgbTest") {
  { // up to 8 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-planar-02.tif",
      "reference_images/flower-rgb-planar-02.ppm",
      "libtiff-pics/depth/flower-rgb-planar-04.tif",
      "reference_images/flower-rgb-planar-04.ppm",
      "libtiff-pics/depth/flower-rgb-planar-08.tif",
      "reference_images/flower-rgb-planar-08.ppm",
      // "libtiff-pics/depth/flower-separated-planar-08.tif", // samplesPerPixel = 4 (not supported)
      // "reference_images/flower-separated-planar-08.ppm",
    };
    using Exporter = TiffExporterRgb<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 9 to 15 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-planar-10.tif",
      "reference_images/flower-rgb-planar-10.ppm",
      "libtiff-pics/depth/flower-rgb-planar-12.tif",
      "reference_images/flower-rgb-planar-12.ppm",
      "libtiff-pics/depth/flower-rgb-planar-14.tif",
      "reference_images/flower-rgb-planar-14.ppm",
    };
    using Exporter = TiffExporterRgb<uint16_t,uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 16 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-planar-16.tif",
      "reference_images/flower-rgb-planar-16.ppm",
    };
    using Exporter = TiffExporterRgb<uint16_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 24 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-planar-24.tif",
      "reference_images/flower-rgb-planar-24.ppm",
    };
    using Exporter = TiffExporterRgb<uint32_t,uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 32 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-planar-32.tif",
      "reference_images/flower-rgb-planar-32.ppm",
    };
    using Exporter = TiffExporterRgb<uint32_t>;
    TestExporter<Exporter>(testFiles);
  }
}

TEST_CASE("TiffExporterYCbCrTest") {
  { // YCbCr 8 bits - Chunky images
    std::vector<std::string> testFiles = {
      "ycbcr_images/ycbcr-chunky-1x1.tif", "reference_images/ycbcr-chunky-1x1.ppm",
      "ycbcr_images/ycbcr-chunky-2x1.tif", "reference_images/ycbcr-chunky-2x1.ppm",
      "ycbcr_images/ycbcr-chunky-2x2.tif", "reference_images/ycbcr-chunky-2x2.ppm",
      "ycbcr_images/ycbcr-chunky-4x1.tif", "reference_images/ycbcr-chunky-4x1.ppm",
      "ycbcr_images/ycbcr-chunky-4x2.tif", "reference_images/ycbcr-chunky-4x2.ppm",
      "ycbcr_images/ycbcr-chunky-4x4.tif", "reference_images/ycbcr-chunky-4x4.ppm",
    };
    using Exporter = TiffExporterYCbCr<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // YCbCr 8 bits - Planar images
    std::vector<std::string> testFiles = {
      // planar images
      "ycbcr_images/ycbcr-planar-1x1.tif", "reference_images/ycbcr-planar-1x1.ppm",
      "ycbcr_images/ycbcr-planar-2x1.tif", "reference_images/ycbcr-planar-2x1.ppm",
      "ycbcr_images/ycbcr-planar-2x2.tif", "reference_images/ycbcr-planar-2x2.ppm",
      "ycbcr_images/ycbcr-planar-4x1.tif", "reference_images/ycbcr-planar-4x1.ppm",
      "ycbcr_images/ycbcr-planar-4x2.tif", "reference_images/ycbcr-planar-4x2.ppm",
      "ycbcr_images/ycbcr-planar-4x4.tif", "reference_images/ycbcr-planar-4x4.ppm",
      // Chroma varies across strip boundaries, including the final partial strip.
      "ycbcr_images/ycbcr-planar-4x4-varying.tif", "reference_images/ycbcr-planar-4x4-varying.ppm",
    };
    using Exporter = TiffExporterYCbCr<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // YCbCr 8 bits - Tile images
    std::vector<std::string> testFiles = {
      // chunky tile images
      "ycbcr_images/ycbcr-chunky-tiled-1x1.tif", "reference_images/ycbcr-chunky-tiled-1x1.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-2x1.tif", "reference_images/ycbcr-chunky-tiled-2x1.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-2x2.tif", "reference_images/ycbcr-chunky-tiled-2x2.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-4x1.tif", "reference_images/ycbcr-chunky-tiled-4x1.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-4x2.tif", "reference_images/ycbcr-chunky-tiled-4x2.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-4x4.tif", "reference_images/ycbcr-chunky-tiled-4x4.ppm",
      // planar tile images
      "ycbcr_images/ycbcr-planar-tiled-1x1.tif", "reference_images/ycbcr-planar-tiled-1x1.ppm",
      "ycbcr_images/ycbcr-planar-tiled-2x1.tif", "reference_images/ycbcr-planar-tiled-2x1.ppm",
      "ycbcr_images/ycbcr-planar-tiled-2x2.tif", "reference_images/ycbcr-planar-tiled-2x2.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x1.tif", "reference_images/ycbcr-planar-tiled-4x1.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x2.tif", "reference_images/ycbcr-planar-tiled-4x2.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x4.tif", "reference_images/ycbcr-planar-tiled-4x4.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x4-small.tif", "reference_images/ycbcr-planar-tiled-4x4-small.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x4-aligned.tif", "reference_images/ycbcr-planar-tiled-4x4-aligned.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x4-varying.tif", "reference_images/ycbcr-planar-tiled-4x4-varying.ppm",
    };
    using Exporter = TiffExporterYCbCr<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // YCbCr 8 bits - Non-default color mapping
    std::vector<std::string> testFiles = {
      "ycbcr_images/ycbcr-color-coeffs-bt709.tif", "reference_images/ycbcr-color-coeffs-bt709.ppm",
      "ycbcr_images/ycbcr-color-refbw-limited-range.tif", "reference_images/ycbcr-color-refbw-limited-range.ppm",
    };
    // We use `float` calculations when we apply reference black/white which is
    // more precise than the integer calculations used by libtiff. The reference
    // images were generated with libtiff, so we allow a small margin of error.
    constexpr int margin = 2;
    using Exporter = TiffExporterYCbCr<uint8_t>;
    TestExporter<Exporter>(testFiles, margin);
  }
}

TEST_CASE("TiffExporterLibTiffPicsTest") {
  { // 1 bit
    std::vector<std::string> testFiles = {
      "libtiff-pics/jim___ah.tif",
      "reference_images/jim___ah.pbm",
    };
    using Exporter = TiffExporterGray<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // Gray 8 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/jim___cg.tif",
      "reference_images/jim___cg.pgm",
      "libtiff-pics/jim___dg.tif",
      "reference_images/jim___dg.pgm",
      "libtiff-pics/jim___gg.tif",
      "reference_images/jim___gg.pgm",
    };
    using Exporter = TiffExporterGray<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // RGB 8 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/pc260001.tif",
      "reference_images/pc260001.ppm",
    };
    using Exporter = TiffExporterRgb<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // Tiled gray 8 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/cramps-tile.tif",
      "reference_images/cramps-tile.pgm",
    };
    using Exporter = TiffExporterGray<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // YCbCr 8 bits uncompressed
    std::vector<std::string> testFiles = {
      "libtiff-pics/dscf0013.tif",
      "reference_images/dscf0013.ppm",
    };
    using Exporter = TiffExporterYCbCr<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
}

TEST_CASE("TiffExporterPackBitsTest") {
  { // Gray up to 8 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/cramps.tif",
      "reference_images/cramps.pgm",
      "compression_images/packbits-gray-small-tile.tif",
      "reference_images/packbits-gray-small-tile.pgm",
      "compression_images/packbits-gray-edge-tile.tif",
      "reference_images/flower-minisblack-08.pgm",
      "compression_images/packbits-gray-02.tif",
      "reference_images/flower-minisblack-02.pgm",
      "compression_images/packbits-gray-04.tif",
      "reference_images/flower-minisblack-04.pgm",
    };
    using Exporter = TiffExporterGray<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // Gray 16 bits
    std::vector<std::string> testFiles = {
      "compression_images/packbits-gray-16.tif",
      "reference_images/flower-minisblack-16.pgm",
    };
    using Exporter = TiffExporterGray<uint16_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // One-bit rows with padding bits at the right edge
    std::vector<std::string> testFiles = {
      "compression_images/packbits-bilevel-unaligned.tif",
      "reference_images/packbits-bilevel-unaligned.pbm",
    };
    using Exporter = TiffExporterGray<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // Palette up to 8 bits
    std::vector<std::string> testFiles = {
      "libtiff-pics/jello.tif",
      "reference_images/jello.ppm",
      "compression_images/packbits-palette-02.tif",
      "reference_images/flower-palette-02.ppm",
      "compression_images/packbits-palette-04.tif",
      "reference_images/flower-palette-04.ppm",
      "compression_images/packbits-palette-02-tiled.tif",
      "reference_images/flower-palette-02.ppm",
    };
    using Exporter = TiffExporterPalette<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // RGB 8 bits
    std::vector<std::string> testFiles = {
    "compression_images/packbits-rgb-chunky.tif",
    "reference_images/flower-rgb-contig-08.ppm",
    "compression_images/packbits-rgb-planar.tif",
    "reference_images/flower-rgb-planar-08.ppm",
    "compression_images/packbits-rgb-planar-multistrip.tif",
    "reference_images/flower-rgb-planar-08.ppm",
    // Both layouts have partial tiles at the right and bottom edges.
    "compression_images/packbits-rgb-chunky-tiled.tif",
    "reference_images/flower-rgb-contig-08.ppm",
    "compression_images/packbits-rgb-planar-tiled.tif",
    "reference_images/flower-rgb-planar-08.ppm",
    };
    using Exporter = TiffExporterRgb<uint8_t>;
    TestExporter<Exporter>(testFiles);
  }
  { // 16-bit RGB in strips.
    std::vector<std::string> testFiles = {
      "compression_images/packbits-rgb-chunky-16.tif",
      "reference_images/flower-rgb-contig-16.ppm",
    };
    TestExporter<TiffExporterRgb<uint16_t>>(testFiles, 0);
    TestExporter<TiffExporterAny>(testFiles, 0);
  }
  { // YCbCr with full-resolution and 2x2 subsampled chroma.
    std::vector<std::string> testFiles = {
      "compression_images/packbits-ycbcr-chunky-1x1.tif",
      "reference_images/ycbcr-chunky-1x1.ppm",
      "compression_images/packbits-ycbcr-chunky-2x2.tif",
      "reference_images/ycbcr-chunky-2x2.ppm",
      "compression_images/packbits-ycbcr-chunky-tiled-1x1.tif",
      "reference_images/ycbcr-chunky-tiled-1x1.ppm",
      "compression_images/packbits-ycbcr-chunky-tiled-2x2.tif",
      "reference_images/ycbcr-chunky-tiled-2x2.ppm",
      "compression_images/packbits-ycbcr-planar-tiled-1x1.tif",
      "reference_images/ycbcr-planar-tiled-1x1.ppm",
    };
    TestExporter<TiffExporterYCbCr<uint8_t>>(testFiles);
    TestExporter<TiffExporterAny>(testFiles);
  }
}

TEST_CASE("Unsupported compression export") {
  // Build 1x1 stripped images with an invalid compression value, rather than
  // relying on a particular codec remaining unsupported.
  auto makeImage = [](uint16_t channels, uint16_t compression, uint16_t photometric) {
    std::stringstream stream;
    auto le16 = [&stream](uint16_t v) {
      const char bytes[2] = { static_cast<char>(v & 0xff), static_cast<char>((v >> 8) & 0xff) };
      stream.write(bytes, sizeof(bytes));
    };
    auto le32 = [&stream](uint32_t v) {
      const char bytes[4] = {
        static_cast<char>(v & 0xff), static_cast<char>((v >> 8) & 0xff),
        static_cast<char>((v >> 16) & 0xff), static_cast<char>((v >> 24) & 0xff)
      };
      stream.write(bytes, sizeof(bytes));
    };
    auto entry = [&le16, &le32](Tag tag, Type type, uint32_t count, uint32_t value) {
      le16(static_cast<uint16_t>(tag));
      le16(static_cast<uint16_t>(type));
      le32(count);
      le32(value);
    };
    const bool palette = photometric == 3;
    const uint16_t entryCount = palette || photometric == 6 ? 10 : 9;
    const uint32_t dataOffset = 8 + 2 + entryCount * 12 + 4;
    const uint32_t pixelOffset = dataOffset + (channels == 3 ? 6 : 0)
      + (palette ? 24 : 0);
    stream.write("II", 2);
    le16(42);
    le32(8);
    le16(entryCount);
    entry(Tag::ImageWidth, Type::LONG, 1, 1);
    entry(Tag::ImageLength, Type::LONG, 1, 1);
    entry(Tag::BitsPerSample, Type::SHORT, channels,
          channels == 3 ? dataOffset : palette ? 2 : 8);
    entry(Tag::Compression, Type::SHORT, 1, compression);
    entry(Tag::PhotometricInterpretation, Type::SHORT, 1, photometric);
    entry(Tag::StripOffsets, Type::LONG, 1, pixelOffset);
    entry(Tag::SamplesPerPixel, Type::SHORT, 1, channels);
    entry(Tag::RowsPerStrip, Type::LONG, 1, 1);
    entry(Tag::StripByteCounts, Type::LONG, 1, channels);
    if (palette) {
      entry(Tag::ColorMap, Type::SHORT, 12, dataOffset);
    }
    if (photometric == 6) {
      entry(Tag::YCbCrSubSampling, Type::SHORT, 2, 0x00010001);
    }
    le32(0);
    if (channels == 3) {
      le16(8);
      le16(8);
      le16(8);
    }
    if (palette) {
      for (int i = 0; i < 12; ++i) le16(0);
    }
    for (uint16_t i = 0; i < channels; ++i) stream.put('\0');
    return stream;
  };
  { // The same images with uncompressed data are valid.
    auto gray = makeImage(1, 1, 1);
    auto rgb = makeImage(3, 1, 2);
    auto palette = makeImage(1, 1, 3);
    auto ycbcr = makeImage(3, 1, 6);
    auto anyYCbCr = makeImage(3, 1, 6);
    TiffExporterAny grayExporter, rgbExporter, paletteExporter, anyYCbCrExporter;
    TiffExporterYCbCr<uint8_t> ycbcrExporter;
    CHECK_NOTHROW(load(gray, std::ref(grayExporter)));
    CHECK_NOTHROW(load(rgb, std::ref(rgbExporter)));
    CHECK_NOTHROW(load(palette, std::ref(paletteExporter)));
    CHECK_NOTHROW(load(ycbcr, std::ref(ycbcrExporter)));
    CHECK_NOTHROW(load(anyYCbCr, std::ref(anyYCbCrExporter)));
  }
  { // Invalid compression is rejected by the gray, YCbCr, and generic exporters.
    auto gray = makeImage(1, 0, 1);
    auto anyGray = makeImage(1, 0, 1);
    auto anyRgb = makeImage(3, 0, 2);
    auto anyPalette = makeImage(1, 0, 3);
    auto ycbcr = makeImage(3, 0, 6);
    auto anyYCbCr = makeImage(3, 0, 6);
    TiffExporterGray<uint8_t> grayExporter;
    TiffExporterYCbCr<uint8_t> ycbcrExporter;
    TiffExporterAny anyGrayExporter, anyRgbExporter, anyPaletteExporter, anyYCbCrExporter;
    CHECK_THROWS_AS(load(gray, std::ref(grayExporter)), CompressionNotSupportedError);
    CHECK_THROWS_AS(load(anyGray, std::ref(anyGrayExporter)), CompressionNotSupportedError);
    CHECK_THROWS_AS(load(anyRgb, std::ref(anyRgbExporter)), CompressionNotSupportedError);
    CHECK_THROWS_AS(load(anyPalette, std::ref(anyPaletteExporter)), CompressionNotSupportedError);
    CHECK_THROWS_AS(load(ycbcr, std::ref(ycbcrExporter)), CompressionNotSupportedError);
    CHECK_THROWS_AS(load(anyYCbCr, std::ref(anyYCbCrExporter)), CompressionNotSupportedError);
  }
}

TEST_CASE("TiffExporterAnyTest") {
  { // Grayscale images
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-minisblack-02.tif",
      "reference_images/flower-minisblack-02.pgm",
      "libtiff-pics/depth/flower-minisblack-04.tif",
      "reference_images/flower-minisblack-04.pgm",
      "libtiff-pics/depth/flower-minisblack-06.tif",
      "reference_images/flower-minisblack-06.pgm",
      "libtiff-pics/depth/flower-minisblack-08.tif",
      "reference_images/flower-minisblack-08.pgm",
      "libtiff-pics/depth/flower-minisblack-10.tif",
      "reference_images/flower-minisblack-10.pgm",
      "libtiff-pics/depth/flower-minisblack-12.tif",
      "reference_images/flower-minisblack-12.pgm",
      "libtiff-pics/depth/flower-minisblack-14.tif",
      "reference_images/flower-minisblack-14.pgm",
      "libtiff-pics/depth/flower-minisblack-16.tif",
      "reference_images/flower-minisblack-16.pgm",
      "libtiff-pics/depth/flower-minisblack-24.tif",
      "reference_images/flower-minisblack-24.pgm",
      "libtiff-pics/depth/flower-minisblack-32.tif",
      "reference_images/flower-minisblack-32.pgm",
    };
    TestExporter<TiffExporterAny>(testFiles);
  }
  { // Palette-color images
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-palette-02.tif",
      "reference_images/flower-palette-02.ppm",
      "libtiff-pics/depth/flower-palette-04.tif",
      "reference_images/flower-palette-04.ppm",
      "libtiff-pics/depth/flower-palette-08.tif",
      "reference_images/flower-palette-08.ppm",
      "libtiff-pics/depth/flower-palette-16.tif",
      "reference_images/flower-palette-16.ppm",
    };
    TestExporter<TiffExporterAny>(testFiles);
  }
  { // RGB images (flower)
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-contig-02.tif",
      "reference_images/flower-rgb-contig-02.ppm",
      "libtiff-pics/depth/flower-rgb-contig-04.tif",
      "reference_images/flower-rgb-contig-04.ppm",
      "libtiff-pics/depth/flower-rgb-contig-08.tif",
      "reference_images/flower-rgb-contig-08.ppm",
      //"libtiff-pics/depth/flower-separated-contig-08.tif", // samplesPerPixel = 4 (not supported)
      //"reference_images/flower-separated-contig-08.ppm",
      "libtiff-pics/depth/flower-rgb-contig-10.tif",
      "reference_images/flower-rgb-contig-10.ppm",
      "libtiff-pics/depth/flower-rgb-contig-12.tif",
      "reference_images/flower-rgb-contig-12.ppm",
      "libtiff-pics/depth/flower-rgb-contig-14.tif",
      "reference_images/flower-rgb-contig-14.ppm",
      "libtiff-pics/depth/flower-rgb-contig-16.tif",
      "reference_images/flower-rgb-contig-16.ppm",
      "libtiff-pics/depth/flower-rgb-contig-24.tif",
      "reference_images/flower-rgb-contig-24.ppm",
      "libtiff-pics/depth/flower-rgb-contig-32.tif",
      "reference_images/flower-rgb-contig-32.ppm",
    };
    TestExporter<TiffExporterAny>(testFiles);
  }
  { // RGB images planar (flower)
    std::vector<std::string> testFiles = {
      "libtiff-pics/depth/flower-rgb-planar-02.tif",
      "reference_images/flower-rgb-planar-02.ppm",
      "libtiff-pics/depth/flower-rgb-planar-04.tif",
      "reference_images/flower-rgb-planar-04.ppm",
      "libtiff-pics/depth/flower-rgb-planar-08.tif",
      "reference_images/flower-rgb-planar-08.ppm",
      // "libtiff-pics/depth/flower-separated-planar-08.tif", // samplesPerPixel = 4 (not supported)
      // "reference_images/flower-separated-planar-08.ppm",
      "libtiff-pics/depth/flower-rgb-planar-10.tif",
      "reference_images/flower-rgb-planar-10.ppm",
      "libtiff-pics/depth/flower-rgb-planar-12.tif",
      "reference_images/flower-rgb-planar-12.ppm",
      "libtiff-pics/depth/flower-rgb-planar-14.tif",
      "reference_images/flower-rgb-planar-14.ppm",
      "libtiff-pics/depth/flower-rgb-planar-16.tif",
      "reference_images/flower-rgb-planar-16.ppm",
      "libtiff-pics/depth/flower-rgb-planar-24.tif",
      "reference_images/flower-rgb-planar-24.ppm",
      "libtiff-pics/depth/flower-rgb-planar-32.tif",
      "reference_images/flower-rgb-planar-32.ppm",
    };
    TestExporter<TiffExporterAny>(testFiles);
  }
  { // libtiff-pics
    std::vector<std::string> testFiles = {
      "libtiff-pics/jim___ah.tif", "reference_images/jim___ah.pbm",
      "libtiff-pics/jim___cg.tif", "reference_images/jim___cg.pgm",
      "libtiff-pics/jim___dg.tif", "reference_images/jim___dg.pgm",
      "libtiff-pics/jim___gg.tif", "reference_images/jim___gg.pgm",
      "libtiff-pics/pc260001.tif", "reference_images/pc260001.ppm",
      "libtiff-pics/dscf0013.tif", "reference_images/dscf0013.ppm",
      "libtiff-pics/cramps-tile.tif", "reference_images/cramps-tile.pgm",
      "libtiff-pics/jello.tif", "reference_images/jello.ppm",
    };
    TestExporter<TiffExporterAny>(testFiles);
  }
  { // YCbCr 8 bits - Chunky images
    std::vector<std::string> testFiles = {
      "ycbcr_images/ycbcr-chunky-1x1.tif", "reference_images/ycbcr-chunky-1x1.ppm",
      "ycbcr_images/ycbcr-chunky-2x1.tif", "reference_images/ycbcr-chunky-2x1.ppm",
      "ycbcr_images/ycbcr-chunky-2x2.tif", "reference_images/ycbcr-chunky-2x2.ppm",
      "ycbcr_images/ycbcr-chunky-4x1.tif", "reference_images/ycbcr-chunky-4x1.ppm",
      "ycbcr_images/ycbcr-chunky-4x2.tif", "reference_images/ycbcr-chunky-4x2.ppm",
      "ycbcr_images/ycbcr-chunky-4x4.tif", "reference_images/ycbcr-chunky-4x4.ppm",
    };
    TestExporter<TiffExporterAny>(testFiles);
  }
  { // YCbCr 8 bits - Planar images
    std::vector<std::string> testFiles = {
      // planar images
      "ycbcr_images/ycbcr-planar-1x1.tif", "reference_images/ycbcr-planar-1x1.ppm",
      "ycbcr_images/ycbcr-planar-2x1.tif", "reference_images/ycbcr-planar-2x1.ppm",
      "ycbcr_images/ycbcr-planar-2x2.tif", "reference_images/ycbcr-planar-2x2.ppm",
      "ycbcr_images/ycbcr-planar-4x1.tif", "reference_images/ycbcr-planar-4x1.ppm",
      "ycbcr_images/ycbcr-planar-4x2.tif", "reference_images/ycbcr-planar-4x2.ppm",
      "ycbcr_images/ycbcr-planar-4x4.tif", "reference_images/ycbcr-planar-4x4.ppm",
      // Chroma varies across strip boundaries, including the final partial strip.
      "ycbcr_images/ycbcr-planar-4x4-varying.tif", "reference_images/ycbcr-planar-4x4-varying.ppm",
    };
    TestExporter<TiffExporterAny>(testFiles);
  }
  { // YCbCr 8 bits - Tile images
    std::vector<std::string> testFiles = {
      // chunky tile images
      "ycbcr_images/ycbcr-chunky-tiled-1x1.tif", "reference_images/ycbcr-chunky-tiled-1x1.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-2x1.tif", "reference_images/ycbcr-chunky-tiled-2x1.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-2x2.tif", "reference_images/ycbcr-chunky-tiled-2x2.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-4x1.tif", "reference_images/ycbcr-chunky-tiled-4x1.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-4x2.tif", "reference_images/ycbcr-chunky-tiled-4x2.ppm",
      "ycbcr_images/ycbcr-chunky-tiled-4x4.tif", "reference_images/ycbcr-chunky-tiled-4x4.ppm",
      // planar tile images
      "ycbcr_images/ycbcr-planar-tiled-1x1.tif", "reference_images/ycbcr-planar-tiled-1x1.ppm",
      "ycbcr_images/ycbcr-planar-tiled-2x1.tif", "reference_images/ycbcr-planar-tiled-2x1.ppm",
      "ycbcr_images/ycbcr-planar-tiled-2x2.tif", "reference_images/ycbcr-planar-tiled-2x2.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x1.tif", "reference_images/ycbcr-planar-tiled-4x1.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x2.tif", "reference_images/ycbcr-planar-tiled-4x2.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x4.tif", "reference_images/ycbcr-planar-tiled-4x4.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x4-small.tif", "reference_images/ycbcr-planar-tiled-4x4-small.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x4-aligned.tif", "reference_images/ycbcr-planar-tiled-4x4-aligned.ppm",
      "ycbcr_images/ycbcr-planar-tiled-4x4-varying.tif", "reference_images/ycbcr-planar-tiled-4x4-varying.ppm",
    };
    TestExporter<TiffExporterAny>(testFiles);
  }
  { // YCbCr 8 bits - Non-default color mapping
    std::vector<std::string> testFiles = {
      "ycbcr_images/ycbcr-color-coeffs-bt709.tif", "reference_images/ycbcr-color-coeffs-bt709.ppm",
      "ycbcr_images/ycbcr-color-refbw-limited-range.tif", "reference_images/ycbcr-color-refbw-limited-range.ppm",
    };
    // We use `float` calculations when we apply reference black/white which is
    // more precise than the integer calculations used by libtiff. The reference
    // images were generated with libtiff, so we allow a small margin of error.
    constexpr int margin = 2;
    TestExporter<TiffExporterAny>(testFiles, margin);
  }
}

TEST_CASE("TiffExporterAny takeImage") {
  TiffExporterAny exporter;
  load(getFilePath("libtiff-pics/jim___ah.tif").string(), std::ref(exporter));

  CHECK(exporter.image().dataSize() > 0);

  auto image = exporter.takeImage();
  CHECK(exporter.image().data.size() == 0);
  CHECK(image.dataSize() > 0);
}

TEST_CASE("TiffExporterAny multi-IFD export") {
  // Synthesize a 2-IFD 8-bit grayscale TIFF in-memory:
  //   IFD1 at offset 8,   strip pixels at offset 122 (10, 20, 30, 40)
  //   IFD2 at offset 126, strip pixels at offset 240 (200, 210, 220, 230)
  constexpr uint32_t W = 2, H = 2;
  constexpr uint32_t ifdSize = 2 + 9 * 12 + 4; // 2-byte count, 9 entries, 4-byte next IFD offset
  constexpr uint32_t ifd1Offset = 8;
  constexpr uint32_t pix1Offset = ifd1Offset + ifdSize; // 122
  constexpr uint32_t ifd2Offset = pix1Offset + 4;       // 126
  constexpr uint32_t pix2Offset = ifd2Offset + ifdSize; // 240

  const std::vector<std::byte> pix1{ std::byte{10}, std::byte{20}, std::byte{30}, std::byte{40} };
  const std::vector<std::byte> pix2{ std::byte{200}, std::byte{210}, std::byte{220}, std::byte{230} };

  std::stringstream stream;
  auto le16 = [&stream](uint16_t v) {
    const char bytes[2] = { static_cast<char>(v & 0xff), static_cast<char>((v >> 8) & 0xff) };
    stream.write(bytes, sizeof(bytes));
  };
  auto le32 = [&stream](uint32_t v) {
    const char bytes[4] = {
      static_cast<char>(v & 0xff), static_cast<char>((v >> 8) & 0xff),
      static_cast<char>((v >> 16) & 0xff), static_cast<char>((v >> 24) & 0xff)
    };
    stream.write(bytes, sizeof(bytes));
  };
  auto entry = [&le16, &le32](uint16_t tag, Type type, uint32_t count, uint32_t value) {
    le16(tag);
    le16(static_cast<uint16_t>(type));
    le32(count);
    le32(value); // Inline value, or the offset of the value for values larger than 4 bytes
  };
  auto writeIfd = [&](uint32_t pixOffset, uint32_t nextIfd) {
    le16(9); // 9 entries
    entry(256, Type::LONG, 1, W); // ImageWidth
    entry(257, Type::LONG, 1, H); // ImageLength
    entry(258, Type::SHORT, 1, 8); // BitsPerSample (inline, low 2 bytes)
    entry(259, Type::SHORT, 1, 1); // Compression = none
    entry(262, Type::SHORT, 1, 1); // PhotometricInterpretation = BlackIsZero
    entry(273, Type::LONG, 1, pixOffset); // StripOffsets
    entry(277, Type::SHORT, 1, 1); // SamplesPerPixel
    entry(278, Type::LONG, 1, H); // RowsPerStrip
    entry(279, Type::LONG, 1, 4); // StripByteCounts
    le32(nextIfd);
  };

  // Header: little-endian, magic 42, first IFD at offset 8
  stream.write("II", 2);
  le16(42);
  le32(ifd1Offset);
  // IFD1 + pixels
  writeIfd(pix1Offset, ifd2Offset);
  stream.write(reinterpret_cast<const char*>(pix1.data()),
               static_cast<std::streamsize>(pix1.size()));
  // IFD2 + pixels
  writeIfd(pix2Offset, 0);
  stream.write(reinterpret_cast<const char*>(pix2.data()),
               static_cast<std::streamsize>(pix2.size()));

  TiffExporterAny exporter;
  load(stream, std::ref(exporter));

  // Each IFD is exported in turn; the last successfully exported image wins
  CHECK(exporter.image().dataSize() == 4);
  const auto& data = exporter.image().data;
  REQUIRE(data.size() == 4);
  CHECK(static_cast<unsigned char>(data[0]) == 200);
  CHECK(static_cast<unsigned char>(data[1]) == 210);
  CHECK(static_cast<unsigned char>(data[2]) == 220);
  CHECK(static_cast<unsigned char>(data[3]) == 230);
}

namespace {

  // Packs `values` (each `bitsPerSample` bits wide) into bytes, most
  // significant bit first, matching how TiffCraft decodes sub-byte and
  // non-byte-aligned samples (process_bits).  Only single-row strips are
  // supported: the packing restarts at every row boundary.
  std::vector<std::uint8_t> packMsbFirst(const std::vector<std::uint64_t>& values,
                                         std::size_t bitsPerSample) {
    std::vector<std::uint8_t> out;
    std::uint64_t bitBuf = 0;
    std::size_t bitsAvail = 0;
    for (const std::uint64_t value : values) {
      for (std::size_t bit = bitsPerSample; bit > 0; --bit) {
        bitBuf = (bitBuf << 1) | ((value >> (bit - 1)) & 1);
        if (++bitsAvail == 8) {
          out.push_back(static_cast<std::uint8_t>(bitBuf));
          bitBuf = 0;
          bitsAvail = 0;
        }
      }
    }
    if (bitsAvail > 0) {
      out.push_back(static_cast<std::uint8_t>(bitBuf << (8 - bitsAvail)));
    }
    return out;
  }

  // Builds a single-strip grayscale TIFF with the given BitsPerSample and
  // pixel blob, for TiffExporterAny round-trip tests.
  std::string grayTiffWithBits(std::size_t bitsPerSample,
                               std::vector<std::uint8_t> pixels,
                               std::size_t photometric = 1) {
    // Compute the width before `pixels` is moved into the blob: the order
    // of evaluation of the buildTiff arguments is indeterminately sequenced.
    const std::size_t width = pixels.size() * 8 / bitsPerSample;
    return inMemoryTiffBuilder::buildTiff({
      inMemoryTiffBuilder::shortField(0x0100, { static_cast<std::uint16_t>(width) }), // ImageWidth
      inMemoryTiffBuilder::shortField(0x0101, { 1 }), // ImageLength
      inMemoryTiffBuilder::shortField(0x0102, { static_cast<std::uint16_t>(bitsPerSample) }), // BitsPerSample
      inMemoryTiffBuilder::shortField(0x0103, { 1 }), // Compression = none
      inMemoryTiffBuilder::shortField(0x0106, { static_cast<std::uint16_t>(photometric) }), // Photometric
      inMemoryTiffBuilder::longField (0x0111, { }),   // StripOffsets (generated)
      inMemoryTiffBuilder::shortField(0x0115, { 1 }), // SamplesPerPixel
      inMemoryTiffBuilder::shortField(0x0116, { 1 }), // RowsPerStrip
      inMemoryTiffBuilder::longField (0x0117, { }),   // StripByteCounts (generated)
    }, { std::move(pixels) });
  }

  // Little-endian byte encoding of a uint64_t value.
  std::vector<std::uint8_t> le64(std::uint64_t value) {
    std::vector<std::uint8_t> out(8);
    for (int i = 0; i < 8; ++i) {
      out[static_cast<std::size_t>(i)] =
        static_cast<std::uint8_t>((value >> (8 * i)) & 0xff);
    }
    return out;
  }

} // namespace

TEST_CASE("Gray 64-bit samples are copied bit-exactly") {
  // 64 bits per sample uses the identity scaling path (source and
  // destination ranges coincide): every value must survive unchanged.
  constexpr std::uint64_t max64 = ~std::uint64_t{0};
  const std::vector<std::uint64_t> values{ 0, 1, 42, (std::uint64_t{1} << 63),
                                           (std::uint64_t{1} << 63) + 12345, max64 };
  std::vector<std::uint8_t> pixels;
  for (const std::uint64_t value : values) {
    const auto bytes = le64(value);
    pixels.insert(pixels.end(), bytes.begin(), bytes.end());
  }

  std::stringstream stream(grayTiffWithBits(64, std::move(pixels)));
  TiffExporterAny exporter;
  REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
  REQUIRE(exporter.image().width == values.size());
  REQUIRE(exporter.image().height == 1);
  REQUIRE(exporter.image().channels == 1);
  const auto* data = exporter.image().dataPtr<std::uint64_t>();
  REQUIRE(data != nullptr);
  for (std::size_t i = 0; i < values.size(); ++i) {
    CHECK(data[i] == values[i]);
  }
}

TEST_CASE("Gray 64-bit WhiteIsZero samples are inverted at the extremes") {
  // Inversion is a byte-wise complement, which equals ~value for every
  // byte-aligned width including 64-bit: 0 becomes 2^64 - 1 and vice versa.
  constexpr std::uint64_t max64 = ~std::uint64_t{0};
  std::vector<std::uint8_t> pixels;
  const auto zero = le64(0);
  const auto max = le64(max64);
  pixels.insert(pixels.end(), zero.begin(), zero.end());
  pixels.insert(pixels.end(), max.begin(), max.end());

  std::stringstream stream(grayTiffWithBits(64, std::move(pixels), 0));
  TiffExporterAny exporter;
  REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
  const auto* data = exporter.image().dataPtr<std::uint64_t>();
  REQUIRE(data != nullptr);
  CHECK(data[0] == max64);
  CHECK(data[1] == 0);
}

TEST_CASE("Gray 33-bit samples are scaled exactly to 64 bits") {
  constexpr std::uint64_t max64 = ~std::uint64_t{0};
  constexpr std::uint64_t maxSrc = (std::uint64_t{1} << 33) - 1;
  const std::vector<std::uint64_t> values{
    0, 1, (std::uint64_t{1} << 32) - 1, maxSrc };
  const std::vector<std::uint64_t> expected{
    0, 2147483648ULL, 9223372035781033983ULL, max64 };

  std::stringstream stream(grayTiffWithBits(
    33, packMsbFirst(values, 33)));
  TiffExporterAny exporter;
  REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
  REQUIRE(exporter.image().width == values.size());
  const auto* data = exporter.image().dataPtr<std::uint64_t>();
  REQUIRE(data != nullptr);
  for (std::size_t i = 0; i < values.size(); ++i) {
    CHECK(data[i] == expected[i]);
  }
}

TEST_CASE("Gray 63-bit samples are scaled exactly to 64 bits") {
  constexpr std::uint64_t max64 = ~std::uint64_t{0};
  constexpr std::uint64_t maxSrc = (std::uint64_t{1} << 63) - 1;
  const std::vector<std::uint64_t> values{
    0, 1, (std::uint64_t{1} << 62) - 1, maxSrc };
  const std::vector<std::uint64_t> expected{
    0, 2, 9223372036854775806ULL, max64 };

  std::stringstream stream(grayTiffWithBits(
    63, packMsbFirst(values, 63)));
  TiffExporterAny exporter;
  REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
  REQUIRE(exporter.image().width == values.size());
  const auto* data = exporter.image().dataPtr<std::uint64_t>();
  REQUIRE(data != nullptr);
  for (std::size_t i = 0; i < values.size(); ++i) {
    CHECK(data[i] == expected[i]);
  }
}

TEST_CASE("RGB 64-bit samples are copied bit-exactly") {
  constexpr std::uint64_t max64 = ~std::uint64_t{0};
  // 2 pixels, chunky RGBRGB, 8 bytes per channel in file byte order
  const std::vector<std::uint64_t> channels{
    0, 1, 42,                            // pixel 0: R, G, B
    (std::uint64_t{1} << 63), (std::uint64_t{1} << 62), max64, // pixel 1
  };
  std::vector<std::uint8_t> pixels;
  for (const std::uint64_t value : channels) {
    const auto bytes = le64(value);
    pixels.insert(pixels.end(), bytes.begin(), bytes.end());
  }

  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::shortField(0x0100, { 2 }), // ImageWidth
    inMemoryTiffBuilder::shortField(0x0101, { 1 }), // ImageLength
    inMemoryTiffBuilder::shortField(0x0102, { 64, 64, 64 }), // BitsPerSample
    inMemoryTiffBuilder::shortField(0x0103, { 1 }), // Compression = none
    inMemoryTiffBuilder::shortField(0x0106, { 2 }), // Photometric = RGB
    inMemoryTiffBuilder::longField (0x0111, { }),   // StripOffsets (generated)
    inMemoryTiffBuilder::shortField(0x0115, { 3 }), // SamplesPerPixel
    inMemoryTiffBuilder::shortField(0x0116, { 1 }), // RowsPerStrip
    inMemoryTiffBuilder::longField (0x0117, { }),   // StripByteCounts (generated)
  }, { std::move(pixels) });

  std::stringstream stream(tiff);
  TiffExporterAny exporter;
  REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
  REQUIRE(exporter.image().width == 2);
  REQUIRE(exporter.image().channels == 3);
  const auto* data = exporter.image().dataPtr<std::uint64_t>();
  REQUIRE(data != nullptr);
  for (std::size_t i = 0; i < channels.size(); ++i) {
    CHECK(data[i] == channels[i]);
  }
}
