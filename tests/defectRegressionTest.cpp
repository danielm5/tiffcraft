// BSD 2-Clause License
// Copyright (c) 2026 Daniel Moreno
//
// Regression tests for defects recorded in CODE_REVIEW.md.
//
// These tests encode the behaviour the fixed code is expected to have.  They
// are intentionally red against the current `main`: each one fails because the
// corresponding defect is still present.  Once a defect is fixed the matching
// test should pass.
//
// Crash-only cases (out-of-bounds reads/writes, SIGFPE, huge allocations) live
// in defectCrashCases.cpp and are built as one executable per case so that a
// crash cannot take down the rest of the test run.
//
// Coverage notes
// --------------
// The following findings cannot be turned into a meaningful runtime test and
// are deliberately not represented here:
//
// - TC-08 and TC-17 are performance problems (a redundant copy of a strip or
//   of the whole image).  They have no observable behaviour to assert on
//   without measuring allocations or timing, which would be flaky.
// - TC-13 is only a use-after-move code smell whose current behaviour is well
//   defined because the moved-from members are scalars.
// - TC-18 is a documentation/ownership question: a second `takeImage()`
//   already returns an empty image, which is safe; whether to also reset the
//   member is not observable.
// - TC-19 and TC-20 are compile-time hygiene problems (`<limits>` is reached
//   transitively today, and the `std::byteswap` fallback is formally undefined
//   but works in practice).  Neither can be detected by running a test.
// - TC-22 is dead code.  The expected fix removes `writeAt`, so a test that
//   referenced it would break the build after the fix.
// - TC-10 and TC-11 only trigger on layouts that the TIFF specification does
//   not allow (truncated edge tiles, and a `RowsPerStrip` that is not a
//   multiple of the vertical subsampling factor while still being smaller
//   than the image).  Their safety is covered by TC-03 and TC-01; asserting
//   acceptance of the non-conforming layouts would codify undefined input.
//
// TC-06 and TC-21 live elsewhere: TC-06 is a crash-style case in
// defectCrashCases.cpp (an allocation intercept keeps it safe to run), and
// TC-21 is the application-level test in defectAppTest.cmake.

#include <tiffcraft/TiffCraft.hpp>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "defectTestUtils.hpp"

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

using namespace TiffCraft;

namespace {

  Image loadAny(const std::string& tiff) {
    std::stringstream stream(tiff);
    TiffExporterAny exporter;
    load(stream, std::ref(exporter), LoadParams{ .ifdIndex = 0 });
    return exporter.takeImage();
  }

} // namespace

// ---------------------------------------------------------------------------
// Harness sanity check (expected to pass)
// ---------------------------------------------------------------------------
//
// This is not a defect test.  It verifies that the in-memory TIFF builder used
// by the rest of this file produces a file that TiffCraft can read, so that a
// failure in the tests below is attributable to the defect and not to the
// builder.
//
// The image is a 2x2, 8-bit, uncompressed grayscale image.  The expected
// result is the exact byte sequence written into the single strip.

TEST_CASE("sanity: in-memory TIFF builder round-trips a minimal image") {
  const std::string tiff = defect::buildTiff({
    defect::shortField(0x0100, { 2 }), // ImageWidth
    defect::shortField(0x0101, { 2 }), // ImageLength
    defect::shortField(0x0102, { 8 }), // BitsPerSample
    defect::shortField(0x0103, { 1 }), // Compression = none
    defect::shortField(0x0106, { 1 }), // Photometric = BlackIsZero
    defect::longField (0x0111, { }),   // StripOffsets (generated)
    defect::shortField(0x0115, { 1 }), // SamplesPerPixel
    defect::shortField(0x0116, { 2 }), // RowsPerStrip (single strip)
    defect::longField (0x0117, { }),   // StripByteCounts (generated)
  }, {
    defect::bytes({ 1, 2, 3, 4 }),
  });

  const Image image = loadAny(tiff);
  REQUIRE(image.width == 2);
  REQUIRE(image.height == 2);
  REQUIRE(image.channels == 1);
  REQUIRE(image.bitDepth == 8);
  REQUIRE(image.dataSize() == 4);
  CHECK(image.dataPtr<uint8_t>()[0] == 1);
  CHECK(image.dataPtr<uint8_t>()[1] == 2);
  CHECK(image.dataPtr<uint8_t>()[2] == 3);
  CHECK(image.dataPtr<uint8_t>()[3] == 4);
}

// ---------------------------------------------------------------------------
// TC-02: readValue must reject a short read
// ---------------------------------------------------------------------------
//
// `readValue` first checks that the stream is good, then calls `read` without
// checking how many bytes were actually transferred.  When the stream is
// shorter than `sizeof(T)` the function returns with `failbit` set and an
// unspecified (uninitialised, for the by-value overload) value.  Header and
// IFD parsing then continue with that value, which is undefined behaviour and
// makes truncated files behave arbitrarily.
//
// Assumption: the fix is to throw `std::runtime_error` when
// `gcount() != sizeof(T)`, matching the existing behaviour of `readAt`.
//
// Expected after fix: both calls throw.  Current behaviour: neither throws, so
// this test fails.

TEST_CASE("TC-02: readValue rejects a truncated read") {
  {
    std::stringstream stream(std::string("\x01\x02", 2));
    std::uint32_t value = 0;
    CHECK_THROWS_AS(readValue(stream, value, false), std::runtime_error);
  }
  {
    std::stringstream stream(std::string("\x01\x02\x03", 3));
    std::uint64_t value = 0;
    CHECK_THROWS_AS(readValue(stream, value, false), std::runtime_error);
  }
}

// ---------------------------------------------------------------------------
// TC-14: unsigned TIFF values must not silently narrow to negative int
// ---------------------------------------------------------------------------
//
// `getWidth`/`getHeight` read the 32-bit unsigned TIFF fields through
// `getValue<int>`, which performs a plain `static_cast<int>`.  Values above
// INT_MAX become negative.  That negative value then flows into image-size and
// strip-count arithmetic, where it can turn into a huge `size_t` or feed the
// division-by-zero path.
//
// Assumption: the fix range-checks at the parsing boundary and throws
// `std::runtime_error` for values that do not fit the signed internal type.
//
// Expected after fix: both calls throw.  Current behaviour: `getWidth` returns
// -1 and `getHeight` returns INT_MIN, so this test fails.

TEST_CASE("TC-14: oversized dimensions are rejected instead of narrowed") {
  const std::string tiff = defect::buildTiff({
    defect::longField(0x0100, { 0xFFFFFFFFu }), // ImageWidth = 4294967295
    defect::longField(0x0101, { 0x80000000u }), // ImageLength = 2147483648
  });

  std::stringstream stream(tiff);
  const TiffImage image = TiffImage::read(stream);
  REQUIRE(image.ifds().size() == 1);
  const auto& ifd = image.ifds().at(0);

  CHECK(TiffExporter::getWidth(ifd) == 0xFFFFFFFFu);
  CHECK(TiffExporter::getHeight(ifd) == 0x80000000u);

  CHECK_THROWS_AS(TiffExporter::getWidth(ifd), std::runtime_error);
  CHECK_THROWS_AS(TiffExporter::getHeight(ifd), std::runtime_error);
}

// ---------------------------------------------------------------------------
// TC-12: a zero green YCbCr coefficient must be rejected
// ---------------------------------------------------------------------------
//
// `YCbCrCoefficients` only checks that each coefficient is in [0, 1] and that
// the three sum to 1.  The set {1, 0, 0} passes, yet `Lg` is then zero and
// `computeConversionTables_` divides by it (`Lbg = -Lb*Lbb/Lg`), producing a
// NaN that is later cast to int32_t.
//
// Assumption: the constructor rejects any set whose green coefficient is zero,
// using `std::invalid_argument` like its other validation failures.
//
// Expected after fix: both constructions throw.  Current behaviour: both are
// accepted, so this test fails.

TEST_CASE("TC-12: YCbCr coefficients with Lg == 0 are rejected") {
  CHECK_THROWS_AS(YCbCrCoefficients({ 1.0f, 0.0f, 0.0f }), std::invalid_argument);
  CHECK_THROWS_AS(YCbCrCoefficients({ 0.5f, 0.0f, 0.5f }), std::invalid_argument);
}

// ---------------------------------------------------------------------------
// TC-16: non-unsigned sample formats must not be decoded as integers
// ---------------------------------------------------------------------------
//
// The exporters select `SrcType` from `BitsPerSample` only and ignore
// `SampleFormat`.  A 32-bit grayscale image tagged as IEEE float
// (`SampleFormat = 3`) or signed integer (`SampleFormat = 2`) is therefore
// reinterpreted as unsigned integer bits instead of being rejected.
//
// Assumption: the current exporters support only `SampleFormat = 1`
// (unsigned integer); any other value must raise `FormatNotSupportedError`, so
// that `TiffExporterAny` reports the image as unsupported.
//
// Expected after fix: both loads throw.  Current behaviour: both decode
// successfully, so this test fails.

TEST_CASE("TC-16: unsupported SampleFormat is rejected") {
  auto makeGray32 = [](std::uint16_t sampleFormat) {
    return defect::buildTiff({
      defect::shortField(0x0100, { 2 }),  // ImageWidth
      defect::shortField(0x0101, { 2 }),  // ImageLength
      defect::shortField(0x0102, { 32 }), // BitsPerSample
      defect::shortField(0x0103, { 1 }),  // Compression = none
      defect::shortField(0x0106, { 1 }),  // Photometric = BlackIsZero
      defect::longField (0x0111, { }),    // StripOffsets (generated)
      defect::shortField(0x0115, { 1 }),  // SamplesPerPixel
      defect::shortField(0x0116, { 2 }),  // RowsPerStrip
      defect::longField (0x0117, { }),    // StripByteCounts (generated)
      defect::shortField(0x0153, { sampleFormat }), // SampleFormat
    }, {
      defect::bytes({
        0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0,
      }),
    });
  };

  for (std::uint16_t sampleFormat : { std::uint16_t(2), std::uint16_t(3) }) {
    std::stringstream stream(makeGray32(sampleFormat));
    TiffExporterAny exporter;
    CHECK_THROWS_AS(
      load(stream, std::ref(exporter), LoadParams{ .ifdIndex = 0 }),
      FormatNotSupportedError);
  }
}

// ---------------------------------------------------------------------------
// TC-09: chunky 4x subsampling must map partial blocks correctly
// ---------------------------------------------------------------------------
//
// For chunky YCbCr the decoder derives the subsampling factor from the rounded
// image dimensions (`roundUpDiv(width, subsampledWidth)`) instead of using the
// `YCbCrSubSampling` tag.  For 4x subsampling and widths such as 5, 6, 9 or 10
// the derived factor is 3, not 4.  Pixel-to-block mapping then reads the wrong
// block, so some pixels take their Y value (and Cb/Cr) from a neighbouring
// block.
//
// The test image is 6x1, `YCbCrSubSampling = 4,1`.  It contains two blocks:
//
//   block 0: Y = 10, 20, 30, 40   Cb = 128   Cr = 128
//   block 1: Y = 50, 60, 70, 80   Cb = 128   Cr = 128
//
// With Cb = Cr = 128 the conversion is neutral, so each output pixel equals its
// Y value regardless of the colour matrix.  The expected row is
// 10, 20, 30, 40, 50, 60.
//
// With the current defect, pixel index 3 is taken from block 1 instead of
// block 0, so it reads 80 instead of 40.
//
// Expected after fix: the whole row matches.  Current behaviour: pixel 3 is
// wrong, so this test fails.

TEST_CASE("TC-09: chunky 4x1 subsampling maps the last partial block correctly") {
  const std::string tiff = defect::buildTiff({
    defect::shortField(0x0100, { 6 }),           // ImageWidth
    defect::shortField(0x0101, { 1 }),           // ImageLength
    defect::shortField(0x0102, { 8, 8, 8 }),     // BitsPerSample
    defect::shortField(0x0103, { 1 }),           // Compression = none
    defect::shortField(0x0106, { 6 }),           // Photometric = YCbCr
    defect::longField (0x0111, { }),             // StripOffsets (generated)
    defect::shortField(0x0115, { 3 }),           // SamplesPerPixel
    defect::shortField(0x0116, { 1 }),           // RowsPerStrip
    defect::longField (0x0117, { }),             // StripByteCounts (generated)
    defect::shortField(0x011C, { 1 }),           // PlanarConfiguration = chunky
    defect::shortField(0x0212, { 4, 1 }),        // YCbCrSubSampling
    defect::shortField(0x0213, { 1 }),           // YCbCrPositioning = centered
  }, {
    defect::bytes({
      10, 20, 30, 40, 128, 128,
      50, 60, 70, 80, 128, 128,
    }),
  });

  std::stringstream stream(tiff);
  TiffExporterYCbCr<std::uint8_t> exporter;
  load(stream, std::ref(exporter), LoadParams{ .ifdIndex = 0 });

  const Image& image = exporter.image();
  REQUIRE(image.width == 6);
  REQUIRE(image.height == 1);
  REQUIRE(image.channels == 3);
  REQUIRE(image.bitDepth == 8);

  const std::uint8_t expected[] = { 10, 20, 30, 40, 50, 60 };
  const auto* pixels = image.dataPtr<std::uint8_t>();
  for (size_t x = 0; x < image.width; ++x) {
    const auto* pixel = pixels + x * image.colStride;
    INFO("pixel " << x);
    CHECK(static_cast<int>(pixel[0 * image.chanStride]) == expected[x]);
    CHECK(static_cast<int>(pixel[1 * image.chanStride]) == expected[x]);
    CHECK(static_cast<int>(pixel[2 * image.chanStride]) == expected[x]);
  }
}

// ---------------------------------------------------------------------------
// TC-15: YCbCrPositioning must not be silently ignored
// ---------------------------------------------------------------------------
//
// Deferred.  The decoder and the reference fixture set are built around
// centered chroma (the positioning check is commented out in
// `TiffExporterYCbCr`).  Enforcing cosited handling would require either a
// full cosited implementation or regenerating the ground-truth reference PPMs
// (e.g. `dscf0013.tif` is cosited and its reference was produced with the
// centered decode).  Tracked as an open item in CODE_REVIEW.md.
