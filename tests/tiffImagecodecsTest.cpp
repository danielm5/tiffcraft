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
// tiffImagecodecsTest.cpp
// =======================
// Tests decoding the upstream imagecodecs-samples TIFF corpus (submodule at
// tests/imagecodecs-samples) with TiffExporterAny, against the libtiff-generated
// references in tests/reference_images/imagecodecs/. The per-file supported
// status is inventoried in tests/IMAGECODECS_TEST_IMAGES.md (manifest:
// tests/imagecodecs-manifest.tsv).
// ---------------------------------------------------------------------------

#include <tiffcraft/TiffExporter.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <set>
#include <utility>
#include <string>
#include <vector>

#include "tiffExporterReferenceTest.hpp"

using namespace TiffCraft;

TEST_CASE("TiffExporterAny imagecodecs samples") {
  const auto samplesDir = getFilePath("imagecodecs-samples/images/tiff");
  REQUIRE_MESSAGE(std::filesystem::exists(samplesDir),
    "imagecodecs-samples submodule not initialized; run: git submodule update --init tests/imagecodecs-samples (missing: ",
    samplesDir.string(), ")");
  // Multi-frame files are additionally tested on IFD 1 and their last IFD (10).
  const std::vector<TestFileCase> testCases = {
    {"imagecodecs-samples/images/tiff/gray_b1.tif", "reference_images/imagecodecs/gray_b1.pbm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_b1_tiled.tif", "reference_images/imagecodecs/gray_b1_tiled.pbm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u1.tif", "reference_images/imagecodecs/gray_frames_u1.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u1.tif", "reference_images/imagecodecs/gray_frames_u1-ifd1.pgm", 1, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u1.tif", "reference_images/imagecodecs/gray_frames_u1-ifd10.pgm", 10, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u2.tif", "reference_images/imagecodecs/gray_frames_u2.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u2.tif", "reference_images/imagecodecs/gray_frames_u2-ifd1.pgm", 1, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u2.tif", "reference_images/imagecodecs/gray_frames_u2-ifd10.pgm", 10, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u4.tif", "reference_images/imagecodecs/gray_frames_u4.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u4.tif", "reference_images/imagecodecs/gray_frames_u4-ifd1.pgm", 1, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u4.tif", "reference_images/imagecodecs/gray_frames_u4-ifd10.pgm", 10, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u8.tif", "reference_images/imagecodecs/gray_frames_u8.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u8.tif", "reference_images/imagecodecs/gray_frames_u8-ifd1.pgm", 1, 0},
    {"imagecodecs-samples/images/tiff/gray_frames_u8.tif", "reference_images/imagecodecs/gray_frames_u8-ifd10.pgm", 10, 0},
    {"imagecodecs-samples/images/tiff/gray_u1.tif", "reference_images/imagecodecs/gray_u1.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_1bits.tif", "reference_images/imagecodecs/gray_u1_1bits.pbm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_2bits.tif", "reference_images/imagecodecs/gray_u1_2bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_3bits.tif", "reference_images/imagecodecs/gray_u1_3bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_4bits.tif", "reference_images/imagecodecs/gray_u1_4bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_5bits.tif", "reference_images/imagecodecs/gray_u1_5bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_6bits.tif", "reference_images/imagecodecs/gray_u1_6bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_7bits.tif", "reference_images/imagecodecs/gray_u1_7bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_8bits.tif", "reference_images/imagecodecs/gray_u1_8bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_miniswhite.tif", "reference_images/imagecodecs/gray_u1_miniswhite.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u1_tiled.tif", "reference_images/imagecodecs/gray_u1_tiled.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2.tif", "reference_images/imagecodecs/gray_u2.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2_10bits.tif", "reference_images/imagecodecs/gray_u2_10bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2_11bits.tif", "reference_images/imagecodecs/gray_u2_11bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2_12bits.tif", "reference_images/imagecodecs/gray_u2_12bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2_13bits.tif", "reference_images/imagecodecs/gray_u2_13bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2_14bits.tif", "reference_images/imagecodecs/gray_u2_14bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2_15bits.tif", "reference_images/imagecodecs/gray_u2_15bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2_16bits.tif", "reference_images/imagecodecs/gray_u2_16bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2_9bits.tif", "reference_images/imagecodecs/gray_u2_9bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u2_tiled.tif", "reference_images/imagecodecs/gray_u2_tiled.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4.tif", "reference_images/imagecodecs/gray_u4.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_17bits.tif", "reference_images/imagecodecs/gray_u4_17bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_18bits.tif", "reference_images/imagecodecs/gray_u4_18bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_19bits.tif", "reference_images/imagecodecs/gray_u4_19bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_20bits.tif", "reference_images/imagecodecs/gray_u4_20bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_21bits.tif", "reference_images/imagecodecs/gray_u4_21bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_22bits.tif", "reference_images/imagecodecs/gray_u4_22bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_23bits.tif", "reference_images/imagecodecs/gray_u4_23bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_24bits.tif", "reference_images/imagecodecs/gray_u4_24bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_25bits.tif", "reference_images/imagecodecs/gray_u4_25bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_26bits.tif", "reference_images/imagecodecs/gray_u4_26bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_27bits.tif", "reference_images/imagecodecs/gray_u4_27bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_28bits.tif", "reference_images/imagecodecs/gray_u4_28bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_29bits.tif", "reference_images/imagecodecs/gray_u4_29bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_30bits.tif", "reference_images/imagecodecs/gray_u4_30bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_31bits.tif", "reference_images/imagecodecs/gray_u4_31bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_32bits.tif", "reference_images/imagecodecs/gray_u4_32bits.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u4_tiled.tif", "reference_images/imagecodecs/gray_u4_tiled.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u8.tif", "reference_images/imagecodecs/gray_u8.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/gray_u8_tiled.tif", "reference_images/imagecodecs/gray_u8_tiled.pgm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u1.tif", "reference_images/imagecodecs/rgb_frames_u1.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u1.tif", "reference_images/imagecodecs/rgb_frames_u1-ifd1.ppm", 1, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u1.tif", "reference_images/imagecodecs/rgb_frames_u1-ifd10.ppm", 10, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u2.tif", "reference_images/imagecodecs/rgb_frames_u2.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u2.tif", "reference_images/imagecodecs/rgb_frames_u2-ifd1.ppm", 1, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u2.tif", "reference_images/imagecodecs/rgb_frames_u2-ifd10.ppm", 10, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u4.tif", "reference_images/imagecodecs/rgb_frames_u4.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u4.tif", "reference_images/imagecodecs/rgb_frames_u4-ifd1.ppm", 1, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u4.tif", "reference_images/imagecodecs/rgb_frames_u4-ifd10.ppm", 10, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u8.tif", "reference_images/imagecodecs/rgb_frames_u8.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u8.tif", "reference_images/imagecodecs/rgb_frames_u8-ifd1.ppm", 1, 0},
    {"imagecodecs-samples/images/tiff/rgb_frames_u8.tif", "reference_images/imagecodecs/rgb_frames_u8-ifd10.ppm", 10, 0},
    {"imagecodecs-samples/images/tiff/rgb_planar_u1.tif", "reference_images/imagecodecs/rgb_planar_u1.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_planar_u1_tiled.tif", "reference_images/imagecodecs/rgb_planar_u1_tiled.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_planar_u2.tif", "reference_images/imagecodecs/rgb_planar_u2.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_planar_u2_tiled.tif", "reference_images/imagecodecs/rgb_planar_u2_tiled.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_planar_u4.tif", "reference_images/imagecodecs/rgb_planar_u4.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_planar_u4_tiled.tif", "reference_images/imagecodecs/rgb_planar_u4_tiled.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_planar_u8.tif", "reference_images/imagecodecs/rgb_planar_u8.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_planar_u8_tiled.tif", "reference_images/imagecodecs/rgb_planar_u8_tiled.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1.tif", "reference_images/imagecodecs/rgb_u1.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_1bits.tif", "reference_images/imagecodecs/rgb_u1_1bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_2bits.tif", "reference_images/imagecodecs/rgb_u1_2bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_3bits.tif", "reference_images/imagecodecs/rgb_u1_3bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_4bits.tif", "reference_images/imagecodecs/rgb_u1_4bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_5bits.tif", "reference_images/imagecodecs/rgb_u1_5bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_6bits.tif", "reference_images/imagecodecs/rgb_u1_6bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_7bits.tif", "reference_images/imagecodecs/rgb_u1_7bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_8bits.tif", "reference_images/imagecodecs/rgb_u1_8bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_packbits.tif", "reference_images/imagecodecs/rgb_u1_packbits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_palette.tif", "reference_images/imagecodecs/rgb_u1_palette.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_tiled.tif", "reference_images/imagecodecs/rgb_u1_tiled.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u1_tiled_packbits.tif", "reference_images/imagecodecs/rgb_u1_tiled_packbits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2.tif", "reference_images/imagecodecs/rgb_u2.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_10bits.tif", "reference_images/imagecodecs/rgb_u2_10bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_11bits.tif", "reference_images/imagecodecs/rgb_u2_11bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_12bits.tif", "reference_images/imagecodecs/rgb_u2_12bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_13bits.tif", "reference_images/imagecodecs/rgb_u2_13bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_14bits.tif", "reference_images/imagecodecs/rgb_u2_14bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_15bits.tif", "reference_images/imagecodecs/rgb_u2_15bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_16bits.tif", "reference_images/imagecodecs/rgb_u2_16bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_9bits.tif", "reference_images/imagecodecs/rgb_u2_9bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_packbits.tif", "reference_images/imagecodecs/rgb_u2_packbits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_palette.tif", "reference_images/imagecodecs/rgb_u2_palette.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u2_tiled.tif", "reference_images/imagecodecs/rgb_u2_tiled.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4.tif", "reference_images/imagecodecs/rgb_u4.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_17bits.tif", "reference_images/imagecodecs/rgb_u4_17bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_18bits.tif", "reference_images/imagecodecs/rgb_u4_18bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_19bits.tif", "reference_images/imagecodecs/rgb_u4_19bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_20bits.tif", "reference_images/imagecodecs/rgb_u4_20bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_21bits.tif", "reference_images/imagecodecs/rgb_u4_21bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_22bits.tif", "reference_images/imagecodecs/rgb_u4_22bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_23bits.tif", "reference_images/imagecodecs/rgb_u4_23bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_24bits.tif", "reference_images/imagecodecs/rgb_u4_24bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_25bits.tif", "reference_images/imagecodecs/rgb_u4_25bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_26bits.tif", "reference_images/imagecodecs/rgb_u4_26bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_27bits.tif", "reference_images/imagecodecs/rgb_u4_27bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_28bits.tif", "reference_images/imagecodecs/rgb_u4_28bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_29bits.tif", "reference_images/imagecodecs/rgb_u4_29bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_30bits.tif", "reference_images/imagecodecs/rgb_u4_30bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_31bits.tif", "reference_images/imagecodecs/rgb_u4_31bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_32bits.tif", "reference_images/imagecodecs/rgb_u4_32bits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_packbits.tif", "reference_images/imagecodecs/rgb_u4_packbits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u4_tiled.tif", "reference_images/imagecodecs/rgb_u4_tiled.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u8.tif", "reference_images/imagecodecs/rgb_u8.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u8_packbits.tif", "reference_images/imagecodecs/rgb_u8_packbits.ppm", 0, 0},
    {"imagecodecs-samples/images/tiff/rgb_u8_tiled.tif", "reference_images/imagecodecs/rgb_u8_tiled.ppm", 0, 0},
  };
  // Reasons are documentation-only classifications: they are not asserted
  // against exporter messages (TiffExporterAny reports unsupported formats
  // with a single generic error).
  const std::vector<std::pair<std::string, std::string>> unsupportedCases = {
    {"cmyk_alpha_planar_u1.tif", "CMYK not supported"},
    {"cmyk_alpha_u1.tif", "CMYK not supported"},
    {"cmyk_planar_u1.tif", "CMYK not supported"},
    {"cmyk_u1.tif", "CMYK not supported"},
    {"gray_alpha_f2.tif", "Alpha/extra samples; Float samples"},
    {"gray_alpha_f4.tif", "Alpha/extra samples; Float samples"},
    {"gray_alpha_f8.tif", "Alpha/extra samples; Float samples"},
    {"gray_alpha_i1.tif", "Alpha/extra samples; Signed integer samples"},
    {"gray_alpha_i2.tif", "Alpha/extra samples; Signed integer samples"},
    {"gray_alpha_i4.tif", "Alpha/extra samples; Signed integer samples"},
    {"gray_alpha_i8.tif", "Alpha/extra samples; Signed integer samples"},
    {"gray_alpha_u1.tif", "Alpha/extra samples"},
    {"gray_alpha_u2.tif", "Alpha/extra samples"},
    {"gray_alpha_u4.tif", "Alpha/extra samples"},
    {"gray_alpha_u8.tif", "Alpha/extra samples"},
    {"gray_b1_ccittfax3.tif", "CCITT G3 compression"},
    {"gray_b1_ccittfax4.tif", "CCITT G4 compression"},
    {"gray_b1_ccittrle.tif", "CCITT RLE compression"},
    {"gray_extrasamples_f2.tif", "Alpha/extra samples; Float samples"},
    {"gray_extrasamples_f4.tif", "Alpha/extra samples; Float samples"},
    {"gray_extrasamples_f8.tif", "Alpha/extra samples; Float samples"},
    {"gray_extrasamples_i1.tif", "Alpha/extra samples; Signed integer samples"},
    {"gray_extrasamples_i2.tif", "Alpha/extra samples; Signed integer samples"},
    {"gray_extrasamples_i4.tif", "Alpha/extra samples; Signed integer samples"},
    {"gray_extrasamples_i8.tif", "Alpha/extra samples; Signed integer samples"},
    {"gray_extrasamples_u1.tif", "Alpha/extra samples"},
    {"gray_extrasamples_u2.tif", "Alpha/extra samples"},
    {"gray_extrasamples_u4.tif", "Alpha/extra samples"},
    {"gray_extrasamples_u8.tif", "Alpha/extra samples"},
    {"gray_f2.tif", "Float samples"},
    {"gray_f2_tiled.tif", "Float samples"},
    {"gray_f3.tif", "Float samples"},
    {"gray_f4.tif", "Float samples"},
    {"gray_f4_tiled.tif", "Float samples"},
    {"gray_f8.tif", "Float samples"},
    {"gray_f8_tiled.tif", "Float samples"},
    {"gray_frames_f2.tif", "Float samples"},
    {"gray_frames_f4.tif", "Float samples"},
    {"gray_frames_f8.tif", "Float samples"},
    {"gray_frames_i1.tif", "Signed integer samples"},
    {"gray_frames_i2.tif", "Signed integer samples"},
    {"gray_frames_i4.tif", "Signed integer samples"},
    {"gray_frames_i8.tif", "Signed integer samples"},
    {"gray_i1.tif", "Signed integer samples"},
    {"gray_i1_tiled.tif", "Signed integer samples"},
    {"gray_i2.tif", "Signed integer samples"},
    {"gray_i2_tiled.tif", "Signed integer samples"},
    {"gray_i4.tif", "Signed integer samples"},
    {"gray_i4_tiled.tif", "Signed integer samples"},
    {"gray_i8.tif", "Signed integer samples"},
    {"gray_i8_tiled.tif", "Signed integer samples"},
    {"gray_u1_pixarlog.tif", "Unknown (32909) compression"},
    {"gray_volumetric_f2.tif", "Float samples; Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_f4.tif", "Float samples; Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_f8.tif", "Float samples; Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_i1.tif", "Signed integer samples; Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_i2.tif", "Signed integer samples; Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_i4.tif", "Signed integer samples; Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_i8.tif", "Signed integer samples; Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_u1.tif", "Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_u2.tif", "Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_u4.tif", "Volumetric depth (ImageDepth = 11)"},
    {"gray_volumetric_u8.tif", "Volumetric depth (ImageDepth = 11)"},
    {"rgb_alpha_f2.tif", "Alpha/extra samples; Float samples"},
    {"rgb_alpha_f4.tif", "Alpha/extra samples; Float samples"},
    {"rgb_alpha_f8.tif", "Alpha/extra samples; Float samples"},
    {"rgb_alpha_i1.tif", "Alpha/extra samples; Signed integer samples"},
    {"rgb_alpha_i2.tif", "Alpha/extra samples; Signed integer samples"},
    {"rgb_alpha_i4.tif", "Alpha/extra samples; Signed integer samples"},
    {"rgb_alpha_i8.tif", "Alpha/extra samples; Signed integer samples"},
    {"rgb_alpha_planar_f2.tif", "Alpha/extra samples; Float samples"},
    {"rgb_alpha_planar_f4.tif", "Alpha/extra samples; Float samples"},
    {"rgb_alpha_planar_f8.tif", "Alpha/extra samples; Float samples"},
    {"rgb_alpha_planar_i1.tif", "Alpha/extra samples; Signed integer samples"},
    {"rgb_alpha_planar_i2.tif", "Alpha/extra samples; Signed integer samples"},
    {"rgb_alpha_planar_i4.tif", "Alpha/extra samples; Signed integer samples"},
    {"rgb_alpha_planar_i8.tif", "Alpha/extra samples; Signed integer samples"},
    {"rgb_alpha_planar_u1.tif", "Alpha/extra samples"},
    {"rgb_alpha_planar_u1_deflate.tif", "Alpha/extra samples; Deflate (legacy) compression"},
    {"rgb_alpha_planar_u1_jpeg.tif", "Alpha/extra samples; JPEG compression"},
    {"rgb_alpha_planar_u1_jpeg2000.tif", "Alpha/extra samples; Unknown (34712) compression"},
    {"rgb_alpha_planar_u1_jpegll.tif", "Alpha/extra samples; JPEG compression"},
    {"rgb_alpha_planar_u1_jpegxl.tif", "Alpha/extra samples; Unknown (50002) compression"},
    {"rgb_alpha_planar_u1_jpegxr.tif", "Alpha/extra samples; Unknown (34934) compression"},
    {"rgb_alpha_planar_u1_lerc.tif", "Alpha/extra samples; Unknown (34887) compression"},
    {"rgb_alpha_planar_u1_lzma.tif", "Alpha/extra samples; Unknown (34925) compression"},
    {"rgb_alpha_planar_u1_lzw.tif", "Alpha/extra samples; LZW compression"},
    {"rgb_alpha_planar_u1_packbits.tif", "Alpha/extra samples"},
    {"rgb_alpha_planar_u1_png.tif", "Alpha/extra samples; Unknown (34933) compression"},
    {"rgb_alpha_planar_u1_zstd.tif", "Alpha/extra samples; Unknown (50000) compression"},
    {"rgb_alpha_planar_u2.tif", "Alpha/extra samples"},
    {"rgb_alpha_planar_u2_deflate.tif", "Alpha/extra samples; Deflate (legacy) compression"},
    {"rgb_alpha_planar_u4.tif", "Alpha/extra samples"},
    {"rgb_alpha_planar_u8.tif", "Alpha/extra samples"},
    {"rgb_alpha_u1.tif", "Alpha/extra samples"},
    {"rgb_alpha_u2.tif", "Alpha/extra samples"},
    {"rgb_alpha_u4.tif", "Alpha/extra samples"},
    {"rgb_alpha_u8.tif", "Alpha/extra samples"},
    {"rgb_f2.tif", "Float samples"},
    {"rgb_f2_deflate.tif", "Float samples; Deflate (legacy) compression"},
    {"rgb_f2_lzma.tif", "Float samples; Unknown (34925) compression"},
    {"rgb_f2_lzw.tif", "Float samples; LZW compression"},
    {"rgb_f2_packbits.tif", "Float samples"},
    {"rgb_f2_tiled.tif", "Float samples"},
    {"rgb_f2_zstd.tif", "Float samples; Unknown (50000) compression"},
    {"rgb_f4.tif", "Float samples"},
    {"rgb_f4_deflate.tif", "Float samples; Deflate (legacy) compression"},
    {"rgb_f4_lzma.tif", "Float samples; Unknown (34925) compression"},
    {"rgb_f4_lzw.tif", "Float samples; LZW compression"},
    {"rgb_f4_packbits.tif", "Float samples"},
    {"rgb_f4_tiled.tif", "Float samples"},
    {"rgb_f4_zstd.tif", "Float samples; Unknown (50000) compression"},
    {"rgb_f8.tif", "Float samples"},
    {"rgb_f8_deflate.tif", "Float samples; Deflate (legacy) compression"},
    {"rgb_f8_lzma.tif", "Float samples; Unknown (34925) compression"},
    {"rgb_f8_lzw.tif", "Float samples; LZW compression"},
    {"rgb_f8_packbits.tif", "Float samples"},
    {"rgb_f8_tiled.tif", "Float samples"},
    {"rgb_f8_zstd.tif", "Float samples; Unknown (50000) compression"},
    {"rgb_frames_f2.tif", "Float samples"},
    {"rgb_frames_f4.tif", "Float samples"},
    {"rgb_frames_f8.tif", "Float samples"},
    {"rgb_frames_i1.tif", "Signed integer samples"},
    {"rgb_frames_i2.tif", "Signed integer samples"},
    {"rgb_frames_i4.tif", "Signed integer samples"},
    {"rgb_frames_i8.tif", "Signed integer samples"},
    {"rgb_i1.tif", "Signed integer samples"},
    {"rgb_i1_deflate.tif", "Signed integer samples; Deflate (legacy) compression"},
    {"rgb_i1_lzma.tif", "Signed integer samples; Unknown (34925) compression"},
    {"rgb_i1_lzw.tif", "Signed integer samples; LZW compression"},
    {"rgb_i1_packbits.tif", "Signed integer samples"},
    {"rgb_i1_tiled.tif", "Signed integer samples"},
    {"rgb_i1_zstd.tif", "Signed integer samples; Unknown (50000) compression"},
    {"rgb_i2.tif", "Signed integer samples"},
    {"rgb_i2_deflate.tif", "Signed integer samples; Deflate (legacy) compression"},
    {"rgb_i2_lzma.tif", "Signed integer samples; Unknown (34925) compression"},
    {"rgb_i2_lzw.tif", "Signed integer samples; LZW compression"},
    {"rgb_i2_packbits.tif", "Signed integer samples"},
    {"rgb_i2_tiled.tif", "Signed integer samples"},
    {"rgb_i2_zstd.tif", "Signed integer samples; Unknown (50000) compression"},
    {"rgb_i4.tif", "Signed integer samples"},
    {"rgb_i4_deflate.tif", "Signed integer samples; Deflate (legacy) compression"},
    {"rgb_i4_lzma.tif", "Signed integer samples; Unknown (34925) compression"},
    {"rgb_i4_lzw.tif", "Signed integer samples; LZW compression"},
    {"rgb_i4_packbits.tif", "Signed integer samples"},
    {"rgb_i4_tiled.tif", "Signed integer samples"},
    {"rgb_i4_zstd.tif", "Signed integer samples; Unknown (50000) compression"},
    {"rgb_i8.tif", "Signed integer samples"},
    {"rgb_i8_deflate.tif", "Signed integer samples; Deflate (legacy) compression"},
    {"rgb_i8_lzma.tif", "Signed integer samples; Unknown (34925) compression"},
    {"rgb_i8_lzw.tif", "Signed integer samples; LZW compression"},
    {"rgb_i8_packbits.tif", "Signed integer samples"},
    {"rgb_i8_tiled.tif", "Signed integer samples"},
    {"rgb_i8_zstd.tif", "Signed integer samples; Unknown (50000) compression"},
    {"rgb_planar_f2.tif", "Float samples"},
    {"rgb_planar_f2_tiled.tif", "Float samples"},
    {"rgb_planar_f4.tif", "Float samples"},
    {"rgb_planar_f4_tiled.tif", "Float samples"},
    {"rgb_planar_f8.tif", "Float samples"},
    {"rgb_planar_f8_tiled.tif", "Float samples"},
    {"rgb_planar_i1.tif", "Signed integer samples"},
    {"rgb_planar_i1_tiled.tif", "Signed integer samples"},
    {"rgb_planar_i2.tif", "Signed integer samples"},
    {"rgb_planar_i2_tiled.tif", "Signed integer samples"},
    {"rgb_planar_i4.tif", "Signed integer samples"},
    {"rgb_planar_i4_tiled.tif", "Signed integer samples"},
    {"rgb_planar_i8.tif", "Signed integer samples"},
    {"rgb_planar_i8_tiled.tif", "Signed integer samples"},
    {"rgb_u1_bigtiff.tif", "BigTIFF"},
    {"rgb_u1_deflate.tif", "Deflate (legacy) compression"},
    {"rgb_u1_jpeg.tif", "JPEG compression"},
    {"rgb_u1_jpeg2000.tif", "Unknown (34712) compression"},
    {"rgb_u1_jpeg_444.tif", "JPEG compression"},
    {"rgb_u1_jpeg_rgb.tif", "JPEG compression"},
    {"rgb_u1_jpegll.tif", "JPEG compression"},
    {"rgb_u1_jpegxl.tif", "Unknown (50002) compression"},
    {"rgb_u1_jpegxr.tif", "Unknown (34934) compression"},
    {"rgb_u1_lerc.tif", "Unknown (34887) compression"},
    {"rgb_u1_lerc_deflate.tif", "Unknown (34887) compression"},
    {"rgb_u1_lerc_zstd.tif", "Unknown (34887) compression"},
    {"rgb_u1_lzma.tif", "Unknown (34925) compression"},
    {"rgb_u1_lzw.tif", "LZW compression"},
    {"rgb_u1_pixarlog.tif", "Unknown (32909) compression"},
    {"rgb_u1_png.tif", "Unknown (34933) compression"},
    {"rgb_u1_pyramid.tif", "Unknown TIFF entry type"},
    {"rgb_u1_tiled_deflate.tif", "Deflate (legacy) compression"},
    {"rgb_u1_tiled_jpeg.tif", "JPEG compression"},
    {"rgb_u1_tiled_jpeg2000.tif", "Unknown (34712) compression"},
    {"rgb_u1_tiled_jpegll.tif", "JPEG compression"},
    {"rgb_u1_tiled_jpegxl.tif", "Unknown (50002) compression"},
    {"rgb_u1_tiled_jpegxr.tif", "Unknown (34934) compression"},
    {"rgb_u1_tiled_lzma.tif", "Unknown (34925) compression"},
    {"rgb_u1_tiled_lzw.tif", "LZW compression"},
    {"rgb_u1_tiled_png.tif", "Unknown (34933) compression"},
    {"rgb_u1_tiled_webp.tif", "Unknown (50001) compression"},
    {"rgb_u1_tiled_zstd.tif", "Unknown (50000) compression"},
    {"rgb_u1_webp.tif", "Unknown (50001) compression"},
    {"rgb_u1_zstd.tif", "Unknown (50000) compression"},
    {"rgb_u2_be_deflate.tif", "Deflate (legacy) compression"},
    {"rgb_u2_deflate.tif", "Deflate (legacy) compression"},
    {"rgb_u2_jpeg.tif", "YCbCr requires 8-bit samples; JPEG compression"},
    {"rgb_u2_jpeg2000.tif", "Unknown (34712) compression"},
    {"rgb_u2_jpegll.tif", "JPEG compression"},
    {"rgb_u2_jpegxl.tif", "Unknown (50002) compression"},
    {"rgb_u2_jpegxr.tif", "Unknown (34934) compression"},
    {"rgb_u2_lerc.tif", "Unknown (34887) compression"},
    {"rgb_u2_lerc_deflate.tif", "Unknown (34887) compression"},
    {"rgb_u2_lerc_zstd.tif", "Unknown (34887) compression"},
    {"rgb_u2_lzma.tif", "Unknown (34925) compression"},
    {"rgb_u2_lzw.tif", "LZW compression"},
    {"rgb_u2_png.tif", "Unknown (34933) compression"},
    {"rgb_u2_tiled_jpeg.tif", "YCbCr requires 8-bit samples; JPEG compression"},
    {"rgb_u2_tiled_jpeg2000.tif", "Unknown (34712) compression"},
    {"rgb_u2_tiled_jpegll.tif", "JPEG compression"},
    {"rgb_u2_tiled_jpegxl.tif", "Unknown (50002) compression"},
    {"rgb_u2_tiled_jpegxr.tif", "Unknown (34934) compression"},
    {"rgb_u2_tiled_png.tif", "Unknown (34933) compression"},
    {"rgb_u2_zstd.tif", "Unknown (50000) compression"},
    {"rgb_u4_deflate.tif", "Deflate (legacy) compression"},
    {"rgb_u4_lzma.tif", "Unknown (34925) compression"},
    {"rgb_u4_lzw.tif", "LZW compression"},
    {"rgb_u4_zstd.tif", "Unknown (50000) compression"},
    {"rgb_u8_deflate.tif", "Deflate (legacy) compression"},
    {"rgb_u8_lzma.tif", "Unknown (34925) compression"},
    {"rgb_u8_lzw.tif", "LZW compression"},
    {"rgb_u8_zstd.tif", "Unknown (50000) compression"},
  };


  { // The test cases must cover every file in the submodule corpus exactly once
    // on IFD 0 (duplicates are rejected above), so a pin bump that
    // adds/removes files fails here, before any pixel comparison.
    std::set<std::pair<std::string, uint16_t>> seenCases;
    for (const auto& testCase : testCases) {
      const auto filename =
          std::filesystem::path(testCase.tiffFile).filename().string();
      REQUIRE_MESSAGE(seenCases.insert({filename, testCase.ifdIndex}).second,
                      "duplicate imagecodecs test case: ", filename, " IFD ",
                      std::to_string(testCase.ifdIndex));
    }
    std::set<std::string> seenUnsupported;
    for (const auto& unsupportedCase : unsupportedCases) {
      const auto& file = unsupportedCase.first;
      REQUIRE_MESSAGE(seenUnsupported.insert(file).second,
                      "duplicate unsupported imagecodecs case: ", file);
    }
    std::set<std::string> expectedFiles;
    for (const auto& testCase : testCases) {
      if (testCase.ifdIndex == 0) {
        expectedFiles.insert(std::filesystem::path(testCase.tiffFile).filename().string());
      }
    }
    for (const auto& unsupportedCase : unsupportedCases) {
      expectedFiles.insert(unsupportedCase.first);
    }
    std::set<std::string> actualFiles;
    for (const auto& entry : std::filesystem::directory_iterator(samplesDir)) {
      if (entry.is_regular_file()) {
        actualFiles.insert(entry.path().filename().string());
      }
    }
    REQUIRE_MESSAGE(expectedFiles == actualFiles,
      "imagecodecs-samples file list differs from the test case lists; "
      "update tests/tiffImagecodecsTest.cpp for the new submodule pin");
  }


  TestExporter<TiffExporterAny>(testCases);

  for (const auto& unsupportedCase : unsupportedCases) {
    const auto& file = unsupportedCase.first;
    const auto& reason = unsupportedCase.second;
    INFO(("Unsupported file: " + file + " (" + reason + ")"));
    TiffExporterAny exporter;
    CHECK_THROWS_AS(load(getFilePath("imagecodecs-samples/images/tiff/" + file).string(),
                              std::ref(exporter)), std::exception);
  }
}
