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

#include "inMemoryTiffBuilder.hpp"

#include <cstdint>
#include <limits>
#include <optional>
#include <sstream>
#include <type_traits>

using namespace TiffCraft;

namespace {

  // Exercise one checked arithmetic operation.  `expected` is the exact
  // result, or std::nullopt when the operation must report an overflow.
  template <typename T>
  void expectSum(T a, T b, std::optional<T> expected) {
    static_assert(std::is_same_v<decltype(checkedSum(a, b)), T>);
    INFO("checkedSum(" << +a << ", " << +b << ")");
    if (expected.has_value()) {
      CHECK(checkedSum(a, b) == expected.value());
    } else {
      CHECK_THROWS_AS(checkedSum(a, b), std::overflow_error);
    }
  }

  // Mixed operand types: the result has type A (the first operand's type).
  template <typename A, typename B>
    requires (!std::is_same_v<A, B>)
  void expectSum(A a, B b, std::optional<A> expected) {
    static_assert(std::is_same_v<decltype(checkedSum(a, b)), A>);
    INFO("checkedSum(" << +a << ", " << +b << ")");
    if (expected.has_value()) {
      CHECK(checkedSum(a, b) == expected.value());
    } else {
      CHECK_THROWS_AS(checkedSum(a, b), std::overflow_error);
    }
  }

  template <typename T>
  void expectMul(T a, T b, std::optional<T> expected) {
    static_assert(std::is_same_v<decltype(checkedMul(a, b)), T>);
    INFO("checkedMul(" << +a << ", " << +b << ")");
    if (expected.has_value()) {
      CHECK(checkedMul(a, b) == expected.value());
    } else {
      CHECK_THROWS_AS(checkedMul(a, b), std::overflow_error);
    }
  }

  // Mixed operand types: the result has type A (the first operand's type).
  template <typename A, typename B>
    requires (!std::is_same_v<A, B>)
  void expectMul(A a, B b, std::optional<A> expected) {
    static_assert(std::is_same_v<decltype(checkedMul(a, b)), A>);
    INFO("checkedMul(" << +a << ", " << +b << ")");
    if (expected.has_value()) {
      CHECK(checkedMul(a, b) == expected.value());
    } else {
      CHECK_THROWS_AS(checkedMul(a, b), std::overflow_error);
    }
  }

  // Exercise one checked cast.  `expected` is the exact result, or
  // std::nullopt when the cast must report an unrepresentable value.
  template <typename To, typename From>
  void expectCast(From value, std::optional<To> expected) {
    INFO("checkedCast(" << +value << ")");
    if (expected.has_value()) {
      CHECK(checkedCast<To>(value) == expected.value());
    } else {
      CHECK_THROWS_AS(checkedCast<To>(value), std::overflow_error);
    }
  }

  // The checked arithmetic helpers accept signed/unsigned integer types
  // (including signed/unsigned char), not bool or the character types.
  static_assert(checked_integer<uint8_t>);
  static_assert(checked_integer<int64_t>);
  static_assert(!checked_integer<bool>);
  static_assert(!checked_integer<char>);
  static_assert(!checked_integer<wchar_t>);
  static_assert(!checked_integer<char8_t>);
  static_assert(!checked_integer<char16_t>);
  static_assert(!checked_integer<char32_t>);
  template <typename A, typename B>
  concept canCheckedSum = requires(A a, B b) { checkedSum(a, b); };

  template <typename A, typename B>
  concept canCheckedMul = requires(A a, B b) { checkedMul(a, b); };

  template <typename A, typename B, typename C>
  concept canCheckedSum3 = requires(A a, B b, C c) { checkedSum(a, b, c); };

  template <typename A, typename B, typename C>
  concept canCheckedMul3 = requires(A a, B b, C c) { checkedMul(a, b, c); };

  static_assert(canCheckedSum<uint8_t, int>);
  static_assert(canCheckedMul<int8_t, uint8_t>);
  static_assert(!canCheckedSum<bool, bool>);
  static_assert(!canCheckedMul<bool, bool>);
  static_assert(!canCheckedSum<char, char>);
  static_assert(!canCheckedMul<char, char>);
  static_assert(!canCheckedSum3<uint8_t, int, bool>);
  static_assert(!canCheckedMul3<uint8_t, int, bool>);

} // namespace

TEST_CASE("checkedSum detects overflow at the type limits") {
  // 8-bit unsigned
  expectSum<uint8_t>(0, 0, 0);
  expectSum<uint8_t>(200, 55, 255);
  expectSum<uint8_t>(200, 56, std::nullopt);
  expectSum<uint8_t>(255, 1, std::nullopt);
  // 8-bit signed
  expectSum<int8_t>(100, 27, 127);
  expectSum<int8_t>(100, 28, std::nullopt);
  expectSum<int8_t>(-100, -28, -128);
  expectSum<int8_t>(-100, -29, std::nullopt);
  expectSum<int8_t>(-128, -1, std::nullopt);
  expectSum<int8_t>(127, 1, std::nullopt);
  // 16-bit
  expectSum<uint16_t>(65535, 0, 65535);
  expectSum<uint16_t>(65535, 1, std::nullopt);
  expectSum<int16_t>(-32768, -1, std::nullopt);
  // 32-bit
  expectSum<int32_t>(std::numeric_limits<int32_t>::max(), 1, std::nullopt);
  expectSum<int32_t>(std::numeric_limits<int32_t>::min(), -1, std::nullopt);
  expectSum<int32_t>(std::numeric_limits<int32_t>::max(),
                     std::numeric_limits<int32_t>::min(), -1);
  // 64-bit
  expectSum<int64_t>(std::numeric_limits<int64_t>::max(), 1, std::nullopt);
  expectSum<int64_t>(std::numeric_limits<int64_t>::min(), -1, std::nullopt);
  expectSum<uint64_t>(std::numeric_limits<uint64_t>::max(), 1, std::nullopt);
  // size_t (the type used by the library)
  expectSum<size_t>(std::numeric_limits<size_t>::max(), 1, std::nullopt);
  // Variadic form
  CHECK(checkedSum<size_t>(1, 2, 3) == 6);
  CHECK_THROWS_AS(checkedSum<uint8_t>(100, 100, 100), std::overflow_error);
}

TEST_CASE("checkedMul detects overflow at the type limits") {
  // 8-bit unsigned
  expectMul<uint8_t>(0, 255, 0);
  expectMul<uint8_t>(16, 15, 240);
  expectMul<uint8_t>(16, 16, std::nullopt);
  expectMul<uint8_t>(255, 1, 255);
  expectMul<uint8_t>(255, 2, std::nullopt);
  // 8-bit signed
  expectMul<int8_t>(11, 11, 121);
  expectMul<int8_t>(12, 12, std::nullopt);
  expectMul<int8_t>(-2, -3, 6);
  expectMul<int8_t>(-64, 2, -128);
  expectMul<int8_t>(-64, -2, std::nullopt); // +128 does not fit
  expectMul<int8_t>(-128, 1, -128);
  expectMul<int8_t>(-128, -1, std::nullopt);
  // 16-bit
  expectMul<uint16_t>(255, 257, 65535);
  expectMul<uint16_t>(256, 256, std::nullopt);
  // 32-bit
  expectMul<int32_t>(46340, 46340, 2147395600);
  expectMul<int32_t>(46341, 46341, std::nullopt);
  expectMul<int32_t>(-2, std::numeric_limits<int32_t>::min(), std::nullopt);
  expectMul<int32_t>(std::numeric_limits<int32_t>::min(), -1, std::nullopt);
  // 64-bit
  expectMul<int64_t>(std::numeric_limits<int64_t>::min(), 1,
                     std::numeric_limits<int64_t>::min());
  expectMul<int64_t>(std::numeric_limits<int64_t>::min(), -1, std::nullopt);
  expectMul<uint64_t>(0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFE00000001ull);
  expectMul<uint64_t>(0x100000000ull, 0x100000000ull, std::nullopt);
  // size_t (the type used by the library)
  expectMul<size_t>(std::numeric_limits<size_t>::max(), 2, std::nullopt);
  // Variadic form
  CHECK(checkedMul<size_t>(2, 3, 4) == 24);
  CHECK_THROWS_AS(checkedMul<uint8_t>(16, 8, 2), std::overflow_error);
}

TEST_CASE("checkedSum accepts mixed operand types and returns the first type") {
  // The result is always A, the first operand's type; B is not narrowed
  // before the overflow check.
  expectSum<uint8_t, int>(uint8_t{200}, 55, 255);
  expectSum<uint8_t, int>(uint8_t{200}, 56, std::nullopt);
  expectSum<uint8_t, int>(uint8_t{1}, 300, std::nullopt);
  expectSum<int, uint8_t>(200, uint8_t{55}, 255);
  expectSum<int, uint8_t>(200, uint8_t{100}, 300);
  expectSum<uint8_t, int>(uint8_t{1}, -1, 0);
  expectSum<uint8_t, int>(uint8_t{0}, -1, std::nullopt);
  expectSum<int8_t, uint16_t>(int8_t{-1}, uint16_t{128}, int8_t{127});
  expectSum<int8_t, uint16_t>(int8_t{-1}, uint16_t{129}, std::nullopt);
  expectSum<uint64_t, int>(std::numeric_limits<uint64_t>::max(), -1,
                           std::numeric_limits<uint64_t>::max() - 1);
  expectSum<int, int64_t>(1, int64_t{1} << 40, std::nullopt);
  expectSum<int64_t, int>(int64_t{1} << 40, 1, (int64_t{1} << 40) + 1);
  expectSum<uint8_t, int>(std::numeric_limits<uint8_t>::max(), 1,
                          std::nullopt);
  // Deduced literals: the first argument decides the result type.
  CHECK(checkedSum(200, uint8_t{55}) == 255);
  CHECK_THROWS_AS(checkedSum(uint8_t{200}, 56), std::overflow_error);
  CHECK_THROWS_AS(checkedSum(1, std::numeric_limits<size_t>::max()),
                  std::overflow_error);
  // The variadic fold keeps the first operand's type throughout.
  CHECK(checkedSum(uint8_t{1}, 2, 3) == 6);
  CHECK_THROWS_AS(checkedSum(uint8_t{250}, 5, 1), std::overflow_error);
  CHECK_THROWS_AS(checkedSum(uint8_t{200}, 100, -100), std::overflow_error);
  CHECK(checkedSum(250, uint8_t{5}) == 255);
  CHECK_THROWS_AS(checkedSum(uint8_t{250}, 6), std::overflow_error);
}

TEST_CASE("checkedMul accepts mixed operand types and returns the first type") {
  // The result is always A, the first operand's type; B is not narrowed
  // before the overflow check.
  expectMul<uint8_t, int>(uint8_t{16}, 15, 240);
  expectMul<uint8_t, int>(uint8_t{16}, 16, std::nullopt);
  expectMul<uint8_t, int>(uint8_t{1}, 256, std::nullopt);
  expectMul<int, uint8_t>(16, uint8_t{16}, 256);
  expectMul<uint8_t, int>(uint8_t{0}, 1000, 0);
  expectMul<uint8_t, int>(uint8_t{1}, -1, std::nullopt);
  expectMul<uint8_t, int>(uint8_t{2}, -1, std::nullopt);
  expectMul<int8_t, int>(int8_t{-1}, 128, int8_t{-128});
  expectMul<int8_t, int>(int8_t{-1}, 129, std::nullopt);
  expectMul<int8_t, uint16_t>(int8_t{-2}, uint16_t{64}, int8_t{-128});
  expectMul<int8_t, uint16_t>(int8_t{-2}, uint16_t{65}, std::nullopt);
  expectMul<int, uint32_t>(1, uint32_t{0xFFFFFFFFu}, std::nullopt);
  expectMul<uint32_t, int>(uint32_t{0xFFFFFFFFu}, 1, 0xFFFFFFFFu);
  expectMul<uint64_t, int>(uint64_t{1} << 62, 2, uint64_t{1} << 63);
  expectMul<int64_t, uint64_t>(int64_t{2}, uint64_t{1} << 62,
                               std::nullopt);
  // Deduced literals: the first argument decides the result type.
  CHECK(checkedMul(16, uint8_t{16}) == 256);
  CHECK_THROWS_AS(checkedMul(uint8_t{16}, 16), std::overflow_error);
  // The variadic fold keeps the first operand's type throughout.
  CHECK(checkedMul(uint8_t{2}, 3, 4) == 24);
  CHECK_THROWS_AS(checkedMul(uint8_t{16}, 8, 2), std::overflow_error);
  CHECK_THROWS_AS(checkedMul(uint8_t{1}, 3, -1), std::overflow_error);
  CHECK(checkedMul(16, 8, uint8_t{2}) == 256);
}

TEST_CASE("ckd_add and ckd_mul check against the result type") {
  int8_t i = 0;
  CHECK_FALSE(ckd_add(&i, uint16_t{100}, 27));
  CHECK(i == 127);
  CHECK(ckd_add(&i, uint16_t{100}, 28));
  CHECK_FALSE(ckd_mul(&i, int{-16}, int{8}));
  CHECK(i == -128);
  CHECK(ckd_mul(&i, int{16}, int{8}));

  uint8_t u = 0;
  CHECK_FALSE(ckd_add(&u, int{-1}, 2));
  CHECK(u == 1);
  CHECK(ckd_add(&u, int{-2}, 1));
  CHECK(ckd_mul(&u, int{-1}, 128));
}

#if !((defined(__cpp_lib_stdckdint_h) && __cpp_lib_stdckdint_h >= 202311L) \
      || (defined(__STDC_VERSION_STDCKDINT_H__) && __STDC_VERSION_STDCKDINT_H__ >= 202311L))
TEST_CASE("portable checked arithmetic helpers handle limits and mixed types") {
  int8_t signed8 = 0;
  CHECK_FALSE(ckd_add_portable(signed8, int16_t{100}, int16_t{27}));
  CHECK(signed8 == 127);
  CHECK(ckd_add_portable(signed8, int16_t{100}, int16_t{28}));
  CHECK_FALSE(ckd_add_portable(signed8, int16_t{-100}, int16_t{-28}));
  CHECK(signed8 == -128);
  CHECK(ckd_add_portable(signed8, int16_t{-128}, int16_t{-1}));

  uint8_t unsigned8 = 0;
  CHECK_FALSE(ckd_add_portable(unsigned8, int{-1}, int{2}));
  CHECK(unsigned8 == 1);
  CHECK(ckd_add_portable(unsigned8, int{-2}, int{1}));
  CHECK_FALSE(ckd_add_portable(unsigned8, uint16_t{200}, uint16_t{55}));
  CHECK(unsigned8 == 255);
  CHECK(ckd_add_portable(unsigned8, uint16_t{200}, uint16_t{56}));

  int64_t signed64 = 0;
  CHECK_FALSE(ckd_add_portable(signed64,
                               std::numeric_limits<int64_t>::max(), int64_t{0}));
  CHECK(signed64 == std::numeric_limits<int64_t>::max());
  CHECK(ckd_add_portable(signed64,
                         std::numeric_limits<int64_t>::max(), int64_t{1}));
  CHECK(ckd_add_portable(signed64,
                         std::numeric_limits<int64_t>::min(), int64_t{-1}));

  CHECK_FALSE(ckd_mul_portable(signed8, int16_t{-16}, int16_t{8}));
  CHECK(signed8 == -128);
  CHECK(ckd_mul_portable(signed8, int16_t{-16}, int16_t{-8}));
  CHECK(ckd_mul_portable(signed8, int16_t{-128}, int16_t{-1}));

  CHECK_FALSE(ckd_mul_portable(unsigned8, uint16_t{255}, uint16_t{1}));
  CHECK(unsigned8 == 255);
  CHECK(ckd_mul_portable(unsigned8, uint16_t{255}, uint16_t{2}));
  CHECK(ckd_mul_portable(unsigned8, int{-1}, int{128}));

  CHECK_FALSE(ckd_mul_portable(signed64,
                               std::numeric_limits<int64_t>::min(), int64_t{1}));
  CHECK(signed64 == std::numeric_limits<int64_t>::min());
  CHECK(ckd_mul_portable(signed64,
                         std::numeric_limits<int64_t>::min(), int64_t{-1}));
  CHECK(ckd_mul_portable(signed64, int64_t{3037000500}, int64_t{3037000500}));
}
#endif

TEST_CASE("checkedCast between integer types checks the range") {
  expectCast<uint8_t>(0, 0);
  expectCast<uint8_t>(255, 255);
  expectCast<uint8_t>(256, std::nullopt);
  expectCast<uint8_t>(-1, std::nullopt);
  expectCast<int8_t>(-128, -128);
  expectCast<int8_t>(127, 127);
  expectCast<int8_t>(128, std::nullopt);
  expectCast<int8_t>(-129, std::nullopt);
  expectCast<int8_t>(uint8_t{200}, std::nullopt);
  expectCast<uint32_t>(std::numeric_limits<int32_t>::max(),
                       std::numeric_limits<int32_t>::max());
  expectCast<int32_t>(std::numeric_limits<uint32_t>::max(), std::nullopt);
  expectCast<uint32_t>(-1, std::nullopt);
  expectCast<uint64_t>(std::numeric_limits<uint64_t>::max(),
                       std::numeric_limits<uint64_t>::max());
  expectCast<int64_t>(std::numeric_limits<uint64_t>::max(), std::nullopt);
  expectCast<bool>(0, false);
  expectCast<bool>(1, true);
  expectCast<bool>(2, std::nullopt);
  expectCast<bool>(-1, std::nullopt);
}

TEST_CASE("checkedCast to floating point rejects precision loss") {
  expectCast<float>(0, 0.0f);
  expectCast<float>(16777216, 16777216.0f); // 2^24, the last exact integer
  expectCast<float>(16777217, std::nullopt);
  expectCast<float>(-16777217, std::nullopt);
  expectCast<float>(std::numeric_limits<int32_t>::min(), -2147483648.0f);
  expectCast<float>(std::numeric_limits<uint32_t>::max(), std::nullopt);
  expectCast<double>(uint64_t{1} << 53, 9007199254740992.0); // 2^53
  expectCast<double>((uint64_t{1} << 53) + 1, std::nullopt);
  expectCast<double>(std::numeric_limits<uint64_t>::max(), std::nullopt);
  // bool is handled explicitly in the floating-point path
  expectCast<float>(true, 1.0f);
  expectCast<float>(false, 0.0f);
}

TEST_CASE("Image::make() rejects huge dimensions") {
  // The dimensions are too large and would overflow the internal size
  // calculations, so Image::make must throw instead of allocating a bogus
  // buffer.
  constexpr size_t hugeWidth = std::numeric_limits<size_t>::max() / 2;
  constexpr size_t hugeHeight = 2;
  CHECK_THROWS_AS(Image::make<std::uint8_t>(hugeWidth, hugeHeight, 3),
                  std::overflow_error);
}

TEST_CASE("oversized dimensions are read back without narrowing") {
  // ImageWidth/ImageLength are 32-bit unsigned TIFF fields.  Values above
  // INT32_MAX must be surfaced faithfully as unsigned (never silently
  // narrowed to negative ints or truncated).
  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::longField(0x0100, { 0xFFFFFFFFu }), // ImageWidth = 4294967295
    inMemoryTiffBuilder::longField(0x0101, { 0x80000000u }), // ImageLength = 2147483648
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
  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::shortField(0x0100, { 4 }),        // ImageWidth
    inMemoryTiffBuilder::shortField(0x0101, { 4 }),        // ImageLength
    inMemoryTiffBuilder::shortField(0x0102, { 8, 8, 8 }), // BitsPerSample
    inMemoryTiffBuilder::shortField(0x0103, { 1 }),        // Compression = none
    inMemoryTiffBuilder::shortField(0x0106, { 6 }),        // Photometric = YCbCr
    inMemoryTiffBuilder::longField (0x0111, { }),          // StripOffsets (generated)
    inMemoryTiffBuilder::shortField(0x0115, { 3 }),        // SamplesPerPixel
    inMemoryTiffBuilder::shortField(0x0116, { 3 }),        // RowsPerStrip (invalid: not multiple of vs)
    inMemoryTiffBuilder::longField (0x0117, { }),          // StripByteCounts (generated)
    inMemoryTiffBuilder::shortField(0x011C, { 2 }),        // PlanarConfiguration = separate
    inMemoryTiffBuilder::shortField(0x0212, { 2, 2 }),     // YCbCrSubSampling
    inMemoryTiffBuilder::shortField(0x0213, { 1 }),        // YCbCrPositioning = centered
  }, {
    inMemoryTiffBuilder::bytes({ 1, 2, 3, 4, 5, 6, 7, 8 }), // luma strip 0
    inMemoryTiffBuilder::bytes({ 9, 10, 11, 12 }),            // luma strip 1
    inMemoryTiffBuilder::bytes({ 13, 14 }),                   // Cb strip
    inMemoryTiffBuilder::bytes({ 15, 16 }),                   // Cr strip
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

  // Copy a rectangle into a caller-supplied destination image.
  void copyInto(const std::vector<std::byte>& rectData, RectSize rect,
                size_t stride, size_t bitsPerSample, Image& image,
                size_t dstPlane, size_t dstX, size_t dstY) {
    TiffExporter::copyRectangle<std::uint8_t, std::uint8_t>(
      rectData, rect, 1, stride, bitsPerSample, true, image,
      dstPlane, dstX, dstY, identity);
  }

  // Load a TIFF from an in-memory string via TiffExporterAny and return the
  // exported image.
  Image loadAny(const std::string& tiff) {
    std::stringstream stream(tiff);
    TiffExporterAny exporter;
    load(stream, std::ref(exporter), LoadParams{ .ifdIndex = uint16_t{0} });
    return exporter.takeImage();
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

TEST_CASE("copyRectangle: destination extent is validated") {
  // The destination buffer is smaller than the rectangle being copied.  The
  // write region would run off the end of image.data, so copyRectangle must
  // reject it even though the destination start offset is in bounds.
  std::vector<std::byte> rectData{
    std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4},
    std::byte{5}, std::byte{6}, std::byte{7}, std::byte{8}};
  Image image = Image::make<std::uint8_t>(4, 2, 1);
  image.data.resize(4); // truncate: only the first row fits
  CHECK_THROWS_AS(
    copyInto(rectData, RectSize{4, 2}, 4, 8, image, 0, 0, 0),
    std::runtime_error);
}

TEST_CASE("copyRectangle: destination offset is validated") {
  // Requesting a destination row that lies beyond the image region must be
  // rejected before writing.
  std::vector<std::byte> rectData{
    std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
  Image image = Image::make<std::uint8_t>(4, 2, 1);
  CHECK_THROWS_AS(
    copyInto(rectData, RectSize{4, 1}, 4, 8, image, 0, 0, 3),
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

TEST_CASE("copyRectangle: empty rectangles are no-ops") {
  const std::vector<std::byte> emptyData;
  Image image = Image::make<std::uint8_t>(2, 2, 1);
  const auto original = image.data;

  // copyImageData guards empty rectangles; direct calls must not underflow
  // height - 1 / width - 1.
  CHECK_NOTHROW(TiffExporter::copyRectangle<std::uint8_t, std::uint8_t>(
    emptyData, RectSize{0, 2}, 1, 0, 8, true, image, 0, 1, 1, identity));
  CHECK_NOTHROW(TiffExporter::copyRectangle<std::uint8_t, std::uint8_t>(
    emptyData, RectSize{2, 0}, 1, 0, 8, true, image, 0, 1, 1, identity));
  CHECK_NOTHROW(TiffExporter::copyRectangle<std::uint8_t, std::uint8_t>(
    emptyData, RectSize{2, 2}, 0, 0, 8, true, image, 0, 1, 1, identity));
  CHECK(image.data == original);
}

TEST_CASE("copyRectangle: non-multiple destination strides are rejected") {
  auto toWord = [](std::uint8_t v) -> std::uint16_t { return v; };
  std::vector<std::byte> rectData{ std::byte{1}, std::byte{2} };
  Image image = Image::make<std::uint8_t>(2, 2, 1); // colStride = 1
  auto copy = [&] {
    TiffExporter::copyRectangle<std::uint8_t, std::uint8_t>(
      rectData, RectSize{2, 1}, 1, 2, 8, true, image, 0, 0, 0, toWord);
  };
  CHECK_THROWS_AS(copy(), std::runtime_error);
}

TEST_CASE("strip byte count beyond the file is rejected") {
  // A minimal 1x1 grayscale TIFF whose strip claims 16 MiB of data while the
  // file is only a few dozen bytes long.  Reading it must fail cleanly with
  // a runtime_error (short read) instead of corrupting memory.
  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::shortField(0x0100, { 1 }),          // ImageWidth
    inMemoryTiffBuilder::shortField(0x0101, { 1 }),          // ImageLength
    inMemoryTiffBuilder::shortField(0x0102, { 8 }),          // BitsPerSample
    inMemoryTiffBuilder::shortField(0x0103, { 1 }),          // Compression = none
    inMemoryTiffBuilder::shortField(0x0106, { 1 }),          // Photometric = BlackIsZero
    inMemoryTiffBuilder::longField (0x0111, { 100 }),        // StripOffsets
    inMemoryTiffBuilder::shortField(0x0115, { 1 }),          // SamplesPerPixel
    inMemoryTiffBuilder::shortField(0x0116, { 1 }),          // RowsPerStrip
    inMemoryTiffBuilder::longField (0x0117, { 0x01000000u }), // StripByteCounts (bogus)
  });

  std::stringstream stream(tiff);
  CHECK_THROWS_AS(
    load(stream, [](const TiffImage::Header&, const TiffImage::IFD&,
                    TiffImage::ImageData) {}),
    std::runtime_error);
}

TEST_CASE("in-memory TIFF builder round-trips a minimal image") {
  // Verifies that the in-memory TIFF builder produces a file TiffCraft can
  // read, so failures below are attributable to the tested behavior and not to
  // the builder.  The image is a 2x2, 8-bit, uncompressed grayscale image.
  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::shortField(0x0100, { 2 }), // ImageWidth
    inMemoryTiffBuilder::shortField(0x0101, { 2 }), // ImageLength
    inMemoryTiffBuilder::shortField(0x0102, { 8 }), // BitsPerSample
    inMemoryTiffBuilder::shortField(0x0103, { 1 }), // Compression = none
    inMemoryTiffBuilder::shortField(0x0106, { 1 }), // Photometric = BlackIsZero
    inMemoryTiffBuilder::longField (0x0111, { }),   // StripOffsets (generated)
    inMemoryTiffBuilder::shortField(0x0115, { 1 }), // SamplesPerPixel
    inMemoryTiffBuilder::shortField(0x0116, { 2 }), // RowsPerStrip (single strip)
    inMemoryTiffBuilder::longField (0x0117, { }),   // StripByteCounts (generated)
  }, {
    inMemoryTiffBuilder::bytes({ 1, 2, 3, 4 }),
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

TEST_CASE("readValue rejects a truncated read") {
  // A short read must not silently produce an uninitialized value; it has to
  // throw so parsing does not continue with garbage.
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

TEST_CASE("checkCanReadAt accepts a range within the stream") {
  std::stringstream stream(std::string("0123456789"));
  CHECK_NOTHROW(checkCanReadAt(stream, 0, 10));
  CHECK_NOTHROW(checkCanReadAt(stream, 7, 3));
  CHECK_NOTHROW(checkCanReadAt(stream, 10, 0));
}

TEST_CASE("checkCanReadAt rejects a range past the end of the stream") {
  // A short file must be detected by the verification read, before any buffer
  // is allocated for the strip/tile it describes.
  std::stringstream stream(std::string("0123456789"));
  CHECK_THROWS_AS(checkCanReadAt(stream, 8, 3), std::runtime_error);
  CHECK_THROWS_AS(checkCanReadAt(stream, 0, 11), std::runtime_error);
  CHECK_THROWS_AS(checkCanReadAt(stream, 100, 1), std::runtime_error);
}

TEST_CASE("checkCanReadAt restores the stream position") {
  std::stringstream stream(std::string("0123456789"));
  stream.seekg(4);
  CHECK_NOTHROW(checkCanReadAt(stream, 0, 2));
  CHECK(stream.tellg() == std::streampos(4));
  char c = 0;
  stream.get(c);
  CHECK(c == '4');
}

TEST_CASE("strip byte count beyond the file is rejected before allocation") {
  // The strip claims 16 MiB while the file is a few dozen bytes long.  The
  // verification read must reject it with a runtime_error (the read path
  // would also fail, but only after allocating the strip buffer).
  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::shortField(0x0100, { 1 }),           // ImageWidth
    inMemoryTiffBuilder::shortField(0x0101, { 1 }),           // ImageLength
    inMemoryTiffBuilder::shortField(0x0102, { 8 }),           // BitsPerSample
    inMemoryTiffBuilder::shortField(0x0103, { 1 }),           // Compression = none
    inMemoryTiffBuilder::shortField(0x0106, { 1 }),           // Photometric = BlackIsZero
    inMemoryTiffBuilder::longField (0x0111, { 100 }),         // StripOffsets
    inMemoryTiffBuilder::shortField(0x0115, { 1 }),           // SamplesPerPixel
    inMemoryTiffBuilder::shortField(0x0116, { 1 }),           // RowsPerStrip
    inMemoryTiffBuilder::longField (0x0117, { 0x01000000u }), // StripByteCounts (bogus)
  });

  std::stringstream stream(tiff);
  try {
    load(stream, [](const TiffImage::Header&, const TiffImage::IFD&,
                    TiffImage::ImageData) {});
    FAIL("a bogus strip byte count was accepted");
  } catch (const std::runtime_error& e) {
    // The verification read reports the failure, not the buffer allocation.
    CHECK_MESSAGE(std::string(e.what()).find("ignore") != std::string::npos,
                  "unexpected error: " << e.what());
  }
}

TEST_CASE("YCbCr coefficients with zero green component are rejected") {
  // YCbCrCoefficients requires each coefficient in [0,1] summing to 1, but a
  // zero green coefficient would divide by zero during conversion (NaN/UB).
  CHECK_THROWS_AS(YCbCrCoefficients({ 1.0f, 0.0f, 0.0f }), std::invalid_argument);
  CHECK_THROWS_AS(YCbCrCoefficients({ 0.5f, 0.0f, 0.5f }), std::invalid_argument);
}

TEST_CASE("unsupported SampleFormat is rejected") {
  // The exporters support unsigned-integer samples only.  A 32-bit grayscale
  // image tagged as signed (sample format 2) or IEEE float (sample format 3)
  // must be reported as unsupported instead of decoding the raw bits.
  auto makeGray32 = [](std::uint16_t sampleFormat) {
    return inMemoryTiffBuilder::buildTiff({
      inMemoryTiffBuilder::shortField(0x0100, { 2 }),  // ImageWidth
      inMemoryTiffBuilder::shortField(0x0101, { 2 }),  // ImageLength
      inMemoryTiffBuilder::shortField(0x0102, { 32 }), // BitsPerSample
      inMemoryTiffBuilder::shortField(0x0103, { 1 }),  // Compression = none
      inMemoryTiffBuilder::shortField(0x0106, { 1 }),  // Photometric = BlackIsZero
      inMemoryTiffBuilder::longField (0x0111, { }),    // StripOffsets (generated)
      inMemoryTiffBuilder::shortField(0x0115, { 1 }),  // SamplesPerPixel
      inMemoryTiffBuilder::shortField(0x0116, { 2 }),  // RowsPerStrip
      inMemoryTiffBuilder::longField (0x0117, { }),    // StripByteCounts (generated)
      inMemoryTiffBuilder::shortField(0x0153, { sampleFormat }), // SampleFormat
    }, {
      inMemoryTiffBuilder::bytes({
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

TEST_CASE("chunky 4x1 subsampling maps the last partial block correctly") {
  // A 6x1 chunky YCbCr image with 4x1 subsampling holds two blocks:
  //   block 0: Y = 10, 20, 30, 40, Cb = Cr = 128
  //   block 1: Y = 50, 60, 70, 80, Cb = Cr = 128
  // With Cb = Cr = 128 the conversion is neutral, so each output pixel equals
  // its Y value: 10, 20, 30, 40, 50, 60.  The final partial block must map to
  // the correct block (pixel 3 reads 40, not 80).
  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::shortField(0x0100, { 6 }),           // ImageWidth
    inMemoryTiffBuilder::shortField(0x0101, { 1 }),           // ImageLength
    inMemoryTiffBuilder::shortField(0x0102, { 8, 8, 8 }),     // BitsPerSample
    inMemoryTiffBuilder::shortField(0x0103, { 1 }),           // Compression = none
    inMemoryTiffBuilder::shortField(0x0106, { 6 }),           // Photometric = YCbCr
    inMemoryTiffBuilder::longField (0x0111, { }),             // StripOffsets (generated)
    inMemoryTiffBuilder::shortField(0x0115, { 3 }),           // SamplesPerPixel
    inMemoryTiffBuilder::shortField(0x0116, { 1 }),           // RowsPerStrip
    inMemoryTiffBuilder::longField (0x0117, { }),             // StripByteCounts (generated)
    inMemoryTiffBuilder::shortField(0x011C, { 1 }),           // PlanarConfiguration = chunky
    inMemoryTiffBuilder::shortField(0x0212, { 4, 1 }),        // YCbCrSubSampling
    inMemoryTiffBuilder::shortField(0x0213, { 1 }),           // YCbCrPositioning = centered
  }, {
    inMemoryTiffBuilder::bytes({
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

TEST_CASE("entry byte-count overflow is rejected") {
  // A single RATIONAL entry declares count = 0x20000001.  On 32-bit the byte
  // count wraps and a naive reader would allocate a tiny buffer yet iterate
  // over 0x20000001 elements (out-of-bounds read/write); on 64-bit the count
  // does not overflow and the read fails instead.  Either way it must throw,
  // never overrun.
  std::string tiff;
  inMemoryTiffBuilder::put16(tiff, 0x4949); // "II"
  inMemoryTiffBuilder::put16(tiff, 42);
  inMemoryTiffBuilder::put32(tiff, 8);      // first IFD offset

  inMemoryTiffBuilder::put16(tiff, 1);      // one entry
  inMemoryTiffBuilder::put16(tiff, 0x011A); // XResolution
  inMemoryTiffBuilder::put16(tiff, 5);      // RATIONAL
  inMemoryTiffBuilder::put32(tiff, 0x20000001u); // count
  inMemoryTiffBuilder::put32(tiff, 26);     // value offset, just after the IFD
  inMemoryTiffBuilder::put32(tiff, 0);      // next IFD offset

  for (int i = 0; i < 8; ++i) {
    tiff.push_back(static_cast<char>(i));
  }

  std::stringstream stream(tiff);
  CHECK_THROWS(TiffImage::read(stream));
}

TEST_CASE("zero-width images load as empty images") {
  // ImageWidth = 0 used to reach a division by zero.  It must now be accepted
  // and produce an empty image instead of crashing.
  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::shortField(0x0100, { 0 }), // ImageWidth = 0
    inMemoryTiffBuilder::shortField(0x0101, { 1 }), // ImageLength
    inMemoryTiffBuilder::shortField(0x0102, { 8 }), // BitsPerSample
    inMemoryTiffBuilder::shortField(0x0103, { 1 }), // Compression = none
    inMemoryTiffBuilder::shortField(0x0106, { 1 }), // Photometric = BlackIsZero
    inMemoryTiffBuilder::longField (0x0111, { }),   // StripOffsets (generated)
    inMemoryTiffBuilder::shortField(0x0115, { 1 }), // SamplesPerPixel
    inMemoryTiffBuilder::shortField(0x0116, { 1 }), // RowsPerStrip
    inMemoryTiffBuilder::longField (0x0117, { }),   // StripByteCounts (generated)
  }, {
    inMemoryTiffBuilder::bytes({ 0 }),
  });

  std::stringstream stream(tiff);
  TiffExporterAny exporter;
  REQUIRE_NOTHROW(
    load(stream, std::ref(exporter), LoadParams{ .ifdIndex = uint16_t{0} }));
  CHECK(exporter.image().isEmpty());
}

TEST_CASE("TagValue::value() rejects an out-of-range index") {
  // An empty BitsPerSample container used to cause an out-of-bounds read;
  // value() must bounds-check and throw.
  const BitsPerSample bitsPerSample(std::vector<std::uint16_t>{});
  CHECK_THROWS_AS(bitsPerSample.value(), std::runtime_error);
}

namespace {

  // Build a 1x1 8-bit grayscale TIFF, replacing any field with the same tag
  // as one of `overrides`.
  std::string grayTiff(std::vector<inMemoryTiffBuilder::Field> overrides = {}) {
    std::vector<inMemoryTiffBuilder::Field> fields{
      inMemoryTiffBuilder::shortField(0x0100, { 1 }), // ImageWidth
      inMemoryTiffBuilder::shortField(0x0101, { 1 }), // ImageLength
      inMemoryTiffBuilder::shortField(0x0102, { 8 }), // BitsPerSample
      inMemoryTiffBuilder::shortField(0x0103, { 1 }), // Compression = none
      inMemoryTiffBuilder::shortField(0x0106, { 1 }), // Photometric = BlackIsZero
      inMemoryTiffBuilder::longField (0x0111, { }),   // StripOffsets (generated)
      inMemoryTiffBuilder::shortField(0x0115, { 1 }), // SamplesPerPixel
      inMemoryTiffBuilder::shortField(0x0116, { 1 }), // RowsPerStrip
      inMemoryTiffBuilder::longField (0x0117, { }),   // StripByteCounts (generated)
    };
    for (auto& o : overrides) {
      std::erase_if(fields, [&](const inMemoryTiffBuilder::Field& f) { return f.tag == o.tag; });
      fields.push_back(std::move(o));
    }
    return inMemoryTiffBuilder::buildTiff(fields, { inMemoryTiffBuilder::bytes({ 10 }) });
  }

  // Build a 1x1 RGB TIFF with the given BitsPerSample values.
  std::string rgbTiff(std::initializer_list<std::uint16_t> bits,
                      std::vector<inMemoryTiffBuilder::Field> extra = {}) {
    std::vector<inMemoryTiffBuilder::Field> fields{
      inMemoryTiffBuilder::shortField(0x0100, { 1 }), // ImageWidth
      inMemoryTiffBuilder::shortField(0x0101, { 1 }), // ImageLength
      inMemoryTiffBuilder::shortField(0x0102, bits),  // BitsPerSample
      inMemoryTiffBuilder::shortField(0x0103, { 1 }), // Compression = none
      inMemoryTiffBuilder::shortField(0x0106, { 2 }), // Photometric = RGB
      inMemoryTiffBuilder::longField (0x0111, { }),   // StripOffsets (generated)
      inMemoryTiffBuilder::shortField(0x0115, { 3 }), // SamplesPerPixel
      inMemoryTiffBuilder::shortField(0x0116, { 1 }), // RowsPerStrip
      inMemoryTiffBuilder::longField (0x0117, { }),   // StripByteCounts (generated)
    };
    fields.insert(fields.end(), extra.begin(), extra.end());
    return inMemoryTiffBuilder::buildTiff(fields, { inMemoryTiffBuilder::bytes({ 1, 2, 3 }) });
  }

} // namespace

TEST_CASE("missing PhotometricInterpretation defaults to BlackIsZero") {
  // No tag 262: the TIFF default is 1 (BlackIsZero), so the file must load.
  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::shortField(0x0100, { 2 }), // ImageWidth
    inMemoryTiffBuilder::shortField(0x0101, { 2 }), // ImageLength
    inMemoryTiffBuilder::shortField(0x0102, { 8 }), // BitsPerSample
    inMemoryTiffBuilder::shortField(0x0103, { 1 }), // Compression = none
    inMemoryTiffBuilder::longField (0x0111, { }),   // StripOffsets (generated)
    inMemoryTiffBuilder::shortField(0x0115, { 1 }), // SamplesPerPixel
    inMemoryTiffBuilder::shortField(0x0116, { 2 }), // RowsPerStrip
    inMemoryTiffBuilder::longField (0x0117, { }),   // StripByteCounts (generated)
  }, {
    inMemoryTiffBuilder::bytes({ 1, 2, 3, 4 }),
  });

  std::stringstream stream(tiff);
  TiffExporterAny exporter;
  REQUIRE_NOTHROW(
    load(stream, std::ref(exporter), LoadParams{ .ifdIndex = uint16_t{0} }));
  CHECK(exporter.image().width == 2);
  CHECK(exporter.image().height == 2);
}

TEST_CASE("missing BitsPerSample and SamplesPerPixel use the TIFF defaults") {
  // Both tags are optional in TIFF and default to 1.  The default containers
  // must not be empty, otherwise value() throws on a valid file.
  const std::string tiff = inMemoryTiffBuilder::buildTiff({
    inMemoryTiffBuilder::shortField(0x0100, { 1 }), // ImageWidth
    inMemoryTiffBuilder::shortField(0x0101, { 1 }), // ImageLength
    inMemoryTiffBuilder::shortField(0x0103, { 1 }), // Compression = none
    inMemoryTiffBuilder::shortField(0x0106, { 1 }), // Photometric = BlackIsZero
    inMemoryTiffBuilder::longField (0x0111, { }),   // StripOffsets (generated)
    inMemoryTiffBuilder::shortField(0x0116, { 1 }), // RowsPerStrip
    inMemoryTiffBuilder::longField (0x0117, { }),   // StripByteCounts (generated)
  }, {
    inMemoryTiffBuilder::bytes({ 0x80 }),
  });

  std::stringstream stream(tiff);
  TiffExporterAny exporter;
  REQUIRE_NOTHROW(
    load(stream, std::ref(exporter), LoadParams{ .ifdIndex = uint16_t{0} }));
  CHECK(exporter.image().width == 1);
  CHECK(exporter.image().height == 1);
  CHECK(exporter.image().channels == 1);
}

TEST_CASE("WhiteIsZero samples are inverted") {
  std::stringstream stream(grayTiff({ inMemoryTiffBuilder::shortField(0x0106, { 0 }) }));
  TiffExporterAny exporter;
  load(stream, std::ref(exporter));
  REQUIRE(exporter.image().width == 1);
  CHECK(exporter.image().dataPtr<std::uint8_t>()[0] == 245); // ~10
}

TEST_CASE("SamplesPerPixel with several values is rejected") {
  // A malformed entry: SamplesPerPixel is a single SHORT.  This is invalid
  // input, not an unsupported format, so it is not a FormatNotSupportedError.
  std::stringstream stream(grayTiff({ inMemoryTiffBuilder::shortField(0x0115, { 1, 1 }) }));
  TiffExporterAny exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), std::runtime_error);
}

TEST_CASE("zero SamplesPerPixel is rejected") {
  // Malformed entry: SamplesPerPixel must be at least 1.
  std::stringstream stream(grayTiff({ inMemoryTiffBuilder::shortField(0x0115, { 0 }) }));
  TiffExporterAny exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), std::invalid_argument);
}

TEST_CASE("out-of-range FillOrder is rejected for bilevel images") {
  // Malformed entry: FillOrder is 1 or 2. FillOrder is only consulted for
  // 1-bit samples, where it is meaningful.
  std::stringstream stream(grayTiff({
    inMemoryTiffBuilder::shortField(0x0102, { 1 }), // BitsPerSample = 1
    inMemoryTiffBuilder::shortField(0x010A, { 3 }), // FillOrder = invalid
  }));
  TiffExporterAny exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), std::invalid_argument);
}

TEST_CASE("unsupported FillOrder is rejected for bilevel images") {
  // FillOrder = 2 is valid TIFF for 1-bit images but not implemented by the
  // bit unpacker, which assumes MSB-first ordering.
  std::stringstream stream(grayTiff({
    inMemoryTiffBuilder::shortField(0x0102, { 1 }), // BitsPerSample = 1
    inMemoryTiffBuilder::shortField(0x010A, { 2 }), // FillOrder = LSB-to-MSB
  }));
  TiffExporterAny exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), FormatNotSupportedError);
}

TEST_CASE("FillOrder is ignored for byte-aligned samples") {
  // FillOrder only affects bit-packed data; it must not reject or alter
  // byte-aligned samples.
  for (const std::uint16_t fillOrder : { std::uint16_t{2}, std::uint16_t{3} }) {
    INFO("FillOrder = " << fillOrder);
    std::stringstream stream(grayTiff({
      inMemoryTiffBuilder::shortField(0x0102, { 8 }),          // BitsPerSample = 8
      inMemoryTiffBuilder::shortField(0x010A, { fillOrder }),
    }));
    TiffExporterAny exporter;
    REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
    REQUIRE(exporter.image().width == 1);
    CHECK(exporter.image().dataPtr<std::uint8_t>()[0] == 10);
  }
}

TEST_CASE("FillOrder is checked for 1-bit RGB images") {
  std::stringstream stream(rgbTiff({ 1, 1, 1 },
    { inMemoryTiffBuilder::shortField(0x010A, { 2 }) }));
  TiffExporterAny exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), FormatNotSupportedError);
}

TEST_CASE("unsupported PhotometricInterpretation reports FormatNotSupportedError") {
  // Photometric 5 (separated) has no exporter: the dispatcher must report it
  // as an unsupported format, not a generic runtime error.
  std::stringstream stream(grayTiff({ inMemoryTiffBuilder::shortField(0x0106, { 5 }) }));
  TiffExporterAny exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), FormatNotSupportedError);
}

TEST_CASE("grayscale exporter rejects PhotometricInterpretation 2") {
  std::stringstream stream(grayTiff({ inMemoryTiffBuilder::shortField(0x0106, { 2 }) }));
  TiffExporterGray<std::uint8_t> exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), FormatNotSupportedError);
}

TEST_CASE("RGB without SampleFormat defaults from SamplesPerPixel") {
  std::stringstream stream(rgbTiff({ 8, 8, 8 }));
  TiffExporterAny exporter;
  REQUIRE_NOTHROW(load(stream, std::ref(exporter)));
  CHECK(exporter.image().channels == 3);
  CHECK(exporter.image().dataPtr<std::uint8_t>()[0] == 1);
}

TEST_CASE("RGB with a mismatched BitsPerSample count is rejected") {
  std::stringstream stream(rgbTiff({ 8, 8 }));
  TiffExporterRgb<std::uint8_t> exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), FormatNotSupportedError);
}

TEST_CASE("RGB with unequal BitsPerSample values is rejected") {
  std::stringstream stream(rgbTiff({ 8, 8, 16 }));
  TiffExporterRgb<std::uint8_t> exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), FormatNotSupportedError);
}

TEST_CASE("RGB with a mismatched SampleFormat count is rejected") {
  std::stringstream stream(
    rgbTiff({ 8, 8, 8 }, { inMemoryTiffBuilder::shortField(0x0153, { 1 }) }));
  TiffExporterRgb<std::uint8_t> exporter;
  CHECK_THROWS_AS(load(stream, std::ref(exporter)), FormatNotSupportedError);
}

TEST_CASE("BitsPerSample accepts values from 1 to 64") {
  // Every depth from 1 to 64 bits is valid; the exporters handle depths
  // above 32 bits by scaling into 64-bit destination samples.
  for (std::uint16_t bps = 1; bps <= 64; ++bps) {
    INFO("BitsPerSample = " << bps);
    CHECK_NOTHROW(BitsPerSample{ std::vector<std::uint16_t>{ bps } });
  }
}

TEST_CASE("BitsPerSample rejects values below 1 or above 64") {
  CHECK_THROWS_AS(
    (BitsPerSample{ std::vector<std::uint16_t>{ 0 } }), std::invalid_argument);
  CHECK_THROWS_AS(
    (BitsPerSample{ std::vector<std::uint16_t>{ 65 } }), std::invalid_argument);
  CHECK_THROWS_AS(
    (BitsPerSample{ std::vector<std::uint16_t>{ 1, 0, 64 } }),
    std::invalid_argument);
}

TEST_CASE("out-of-range BitsPerSample is rejected when loading") {
  // 0 and 65 bits per sample are malformed entries, not unsupported formats.
  for (const std::uint16_t bps : { std::uint16_t{ 0 }, std::uint16_t{ 65 } }) {
    INFO("BitsPerSample = " << bps);
    std::stringstream stream(
      grayTiff({ inMemoryTiffBuilder::shortField(0x0102, { bps }) }));
    TiffExporterAny exporter;
    CHECK_THROWS_AS(load(stream, std::ref(exporter)), std::invalid_argument);
  }
}
