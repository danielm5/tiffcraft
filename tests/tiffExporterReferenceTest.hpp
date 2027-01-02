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
// tiffExporterReferenceTest.hpp
// =========================
// Shared helpers for the exporter tests: reference-image comparison and the
// TestExporter drivers (per-file/IFD test cases against decoded references).
// ---------------------------------------------------------------------------

#pragma once

#include <tiffcraft/TiffExporter.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <functional>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "netpbm.hpp"

using namespace TiffCraft;

inline std::filesystem::path getFilePath(std::filesystem::path relativePath) {
  std::filesystem::path test_file_path(__FILE__);
  std::filesystem::path test_dir = test_file_path.parent_path();
  return test_dir / relativePath;
}

template <typename PixelType>
void compareToReference(
  const Image& image,
  const std::filesystem::path& refFilePath,
  int margin = 0)
{
  auto refImg = netpbm::read<PixelType>(refFilePath.string());
  const int channels = netpbm::is_rgb_v<PixelType> ? 3 : 1;
  const int bitDepth = 8 * sizeof(PixelType) / channels;
  // Integer absolute difference: exact for every sample width, including
  // 64-bit samples.
  const uint64_t maxMargin = static_cast<uint64_t>(margin);
  auto diff = [](uint64_t a, uint64_t b) { return a > b ? a - b : b - a; };
  REQUIRE (image.width == refImg.width);
  REQUIRE (image.height == refImg.height);
  REQUIRE (image.channels == channels);
  REQUIRE (image.bitDepth == bitDepth);
  REQUIRE (image.dataSize() >= channels * refImg.width * refImg.height * (bitDepth / 8));
  REQUIRE (image.dataSize<PixelType>() >= refImg.pixels.size());
  REQUIRE (image.dataPtr() != nullptr);
  size_t numErrors = 0;
  if constexpr (netpbm::is_rgb_v<PixelType>) {
    using T = typename PixelType::value_type;
    const auto* pixels = image.dataPtr<T>();
    const auto* refPixels = refImg.pixels.data();
    for (size_t h = 0; h < image.height; ++h) {
      const auto* row = pixels + h * image.rowStride / sizeof(T);
      const auto* refRow = refPixels + h * refImg.width;
      for (size_t col = 0; col < image.width; ++col) {
        const auto* pixel = row + col * image.colStride / sizeof(T);
        const auto red = pixel[0 * image.chanStride / sizeof(T)];
        const auto green = pixel[1 * image.chanStride / sizeof(T)];
        const auto blue = pixel[2 * image.chanStride / sizeof(T)];
        const uint64_t rDiff = diff(refRow[col].r, red);
        const uint64_t gDiff = diff(refRow[col].g, green);
        const uint64_t bDiff = diff(refRow[col].b, blue);
        if (rDiff > maxMargin || gDiff > maxMargin || bDiff > maxMargin) {
          ++numErrors;
          if (numErrors <= 10) {
            std::cerr << "Pixel mismatch at (" << col << ", " << h << "): "
                      << "ref=(" << refRow[col].r << ", " << refRow[col].g << ", " << refRow[col].b << "), "
                      << "img=(" << red << ", " << green << ", " << blue << "), "
                      << "diff=(" << rDiff << ", " << gDiff << ", " << bDiff << ")\n";
          }
        }
      }
    }
  } else if constexpr (std::is_same_v<PixelType, bool>) {
    const uint8_t* pixels = image.dataPtr<uint8_t>();
    for (size_t h = 0; h < image.height; ++h) {
      const uint8_t* row = pixels + h * image.rowStride / sizeof(uint8_t);
      for (size_t col = 0; col < image.width; ++col) {
        const uint8_t* pixel = row + col * image.colStride / sizeof(uint8_t);
        const int refPixel = refImg.pixels[h * refImg.width + col] ? 0x00 : 0xff; // false = white, true = black
        if (refPixel != *pixel) {
          ++numErrors;
          if (numErrors <= 10) {
            std::cerr << "Pixel mismatch at (" << col << ", " << h << "): "
                      << "ref=" << refPixel << ", "
                      << "img=" << static_cast<int>(*pixel) << "\n";
          }
        }
      }
    }
  } else {
    using T = PixelType;
    const auto* pixels = image.dataPtr<T>();
    const auto* refPixels = refImg.pixels.data();
    for (size_t h = 0; h < image.height; ++h) {
      const auto* row = pixels + h * image.rowStride / sizeof(T);
      const auto* refRow = refPixels + h * refImg.width;
      for (size_t col = 0; col < image.width; ++col) {
        const auto* pixel = row + col * image.colStride / sizeof(T);
        if (diff(refRow[col], pixel[0]) > maxMargin) {
          ++numErrors;
          if (numErrors <= 10) {
            std::cerr << "Pixel mismatch at (" << col << ", " << h << "): "
                      << "ref=" << refRow[col] << ", "
                      << "img=" << pixel[0] << "\n";
          }
        }
      }
    }
  }
  REQUIRE(numErrors == 0);
}

struct TestFileCase {
  std::string tiffFile;
  std::string referenceFile;
  uint16_t ifdIndex = 0;
  std::optional<int> margin;
};

template <typename Exporter>
void TestExporter(const std::vector<TestFileCase>& testCases,
                  std::optional<int> margin = std::nullopt)
{
  Exporter exporter;
  for (const auto& testCase : testCases) {
    const auto tiffFilePath = getFilePath(testCase.tiffFile);
    const auto refFilePath = getFilePath(testCase.referenceFile);
    const std::optional<int> effectiveMargin =
      testCase.margin.has_value() ? testCase.margin : margin;
    LoadParams loadParams{ .ifdIndex = testCase.ifdIndex };
    INFO(("Test file: " + tiffFilePath.string()));
    INFO(("Reference file: " + refFilePath.string()));
    INFO(("IFD " + std::to_string(testCase.ifdIndex)));
    load(tiffFilePath.string(), std::ref(exporter), loadParams);

    const auto& image = exporter.image();

    // Check if the reference file exists
    if (!std::filesystem::exists(refFilePath)) {
      FAIL(("Reference file not found: " + refFilePath.string()));
    }

    try { // Gray 8bits
      compareToReference<uint8_t>(image, refFilePath, effectiveMargin.value_or(1));
      continue;
    } catch (const std::exception&) { /* ignore */ }

    try { // Gray 16bits
      compareToReference<uint16_t>(image, refFilePath, effectiveMargin.value_or(1));
      continue;
    } catch (const std::exception&) { /* ignore */ }

    try { // Gray 32bits
      compareToReference<uint32_t>(image, refFilePath, effectiveMargin.value_or(0));
      continue;
    } catch (const std::exception&) { /* ignore */ }

    try { // Gray 64bits
      compareToReference<uint64_t>(image, refFilePath, effectiveMargin.value_or(0));
      continue;
    } catch (const std::exception&) { /* ignore */ }

    try { // RGB 8bits
      compareToReference<netpbm::RGB8>(image, refFilePath, effectiveMargin.value_or(1));
      continue;
    } catch (const std::exception&) { /* ignore */ }

    try { // RGB 16bits
      compareToReference<netpbm::RGB16>(image, refFilePath, effectiveMargin.value_or(1));
      continue;
    } catch (const std::exception&) { /* ignore */ }

    try { // RGB 32bits
      compareToReference<netpbm::RGB32>(image, refFilePath, effectiveMargin.value_or(0));
      continue;
    } catch (const std::exception&) { /* ignore */ }

    try { // RGB 64bits
      compareToReference<netpbm::RGB64>(image, refFilePath, effectiveMargin.value_or(0));
      continue;
    } catch (const std::exception&) { /* ignore */ }

    try { // Bitmap 1bit
      compareToReference<bool>(image, refFilePath, effectiveMargin.value_or(0));
      continue;
    } catch (const std::exception&) { /* ignore */ }

    FAIL(("Unsupported reference file format: " + refFilePath.string()));
  }
}

// This function takes an exporter as template parameter and a list of files.
// The list of files must be set in pairs: first a TIFF file to test, then a
// PPM, PGM, or PBM file to compare against.
template <typename Exporter>
void TestExporter(const std::vector<std::string>& testFiles,
                  std::optional<int> margin = std::nullopt)
{
  if (testFiles.size() % 2 != 0) {
    throw std::runtime_error("Test files must be in pairs.");
  }
  std::vector<TestFileCase> testCases;
  testCases.reserve(testFiles.size() / 2);
  for (size_t i = 0; i < testFiles.size() / 2; ++i) {
    testCases.push_back(TestFileCase{testFiles[2*i + 0], testFiles[2*i + 1],
                                     uint16_t{0}, std::nullopt});
  }
  TestExporter<Exporter>(testCases, margin);
}
