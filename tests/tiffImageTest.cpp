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
// tiffImageTest.cpp
// =================
// Unit tests for <TiffImage.hpp> functions.
//

#include <tiffcraft/TiffCraft.hpp>
#include <tiffcraft/TiffStdOut.hpp>

#include <doctest/doctest.h>

#include <iostream>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <initializer_list>

using namespace TiffCraft;

constexpr bool isHostLittleEndian() { return (std::endian::native == std::endian::little); }
constexpr bool isHostBigEndian() { return (std::endian::native == std::endian::big); }

namespace TiffCraft {
  template <typename T>
  bool operator==(const RationalT<T>& lhs, const RationalT<T>& rhs) {
    return lhs.numerator == rhs.numerator && lhs.denominator == rhs.denominator;
  }
}

template <typename T>
bool operator==(const std::span<const T>& lhs, const std::span<const T>& rhs) {
  return lhs.size() == rhs.size() && std::equal(lhs.begin(), lhs.end(), rhs.begin());
}

template <typename T>
std::span<const T> make_span(std::initializer_list<T> values) {
  return std::span<const T>(values.begin(), values.size());
}

std::string getTestFilePath(const std::string& filename) {
  std::filesystem::path test_file_path(__FILE__);
  std::filesystem::path test_dir = test_file_path.parent_path();
  return (test_dir / "libtiff-pics" / filename).string();
}

std::ostream& write_IFD_entry(
  std::ostream& os,
  Tag tag,
  Type type,
  uint32_t count,
  const std::byte* values,
  uint32_t valueOffset = 0,
  bool mustSwap = false)
{
  const uint32_t valueBytes = count * typeBytes(type);

  // Current position in the stream
  const uint32_t startPos = static_cast<uint32_t>(os.tellp());

  if (count < 1) {
    throw std::runtime_error("Count must be at least 1");
  }
  if (values == nullptr) {
    throw std::runtime_error("Values pointer cannot be null");
  }
  if (valueOffset - startPos < 12 && valueOffset != 0) {
    throw std::runtime_error("Value offset must be zero or greater or equal to 12");
  }
  if (valueBytes > 4 && valueOffset == 0) {
    throw std::runtime_error("Value offset must be provided if values do not fit in 4 bytes");
  }
  if (valueBytes <= 4 && valueOffset > 0) {
    throw std::runtime_error("Value offset must be zero if values fit in 4 bytes");
  }
  if (valueOffset % 2 != 0) {
    throw std::runtime_error("Value offset must be even");
  }

  writeValue(os, tag, mustSwap);
  writeValue(os, type, mustSwap);
  writeValue(os, count, mustSwap);

  if (valueBytes <= 4) {
    // Values fit in 4 bytes, write them directly
    std::vector<std::byte> valueBytesVec(4, std::byte{0});
    std::copy(values, values + valueBytes, valueBytesVec.data());
    if (mustSwap) {
      // Note that we swap values as an array, instead of as a single `uint32_t`
      // This is because the values may not be a single `uint32_t` but rather
      // a sequence of smaller types (e.g., uint16_t, uint8_t)
      swapArray(valueBytesVec.data(), type, count);
    }
    os.write(reinterpret_cast<const char*>(valueBytesVec.data()), 4);
  }
  else {
    // Values do not fit in 4 bytes, write the offset
    writeValue(os, valueOffset, mustSwap);
    std::streampos offset = static_cast<std::streampos>(valueOffset);
    if (mustSwap) {
      std::vector<std::byte> swappedValues(values, values+valueBytes);
      swapArray(swappedValues.data(), type, count);
      writeAt(os, offset, swappedValues.data(), valueBytes);
    }
    else {
      writeAt(os, offset, values, valueBytes);
    }
  }

  return os;
}

std::ostream& write_IFD(
  std::ostream& os,
  const std::vector<TiffImage::IFD::Entry>& entries,
  bool mustSwap = false)
{
  // We write the IFD first, and the entry data afterwards. Therefore, we need
  // calculate the offsets of the entries first.
  const uint32_t numEntries = static_cast<uint32_t>(entries.size());
  const uint32_t IFD_bytes = 2 + 12 * numEntries; // 2 bytes for the count,
                                                  // and 12 bytes per entry

  // Current position in the stream
  std::streampos currentPos = os.tellp();

  uint32_t nextOffset = IFD_bytes + static_cast<uint32_t>(currentPos);
  std::vector<uint32_t> offsets;
  offsets.reserve(entries.size());
  for (const auto& entry : entries) {
    if (entry.bytes() > 4) {
      // If the entry value does not fit in 4 bytes, we need to write it at a later offset
      offsets.emplace_back(nextOffset);
      nextOffset += checkedCast<uint32_t>(entry.bytes());
    }
    else {
      // If the entry value fits in 4 bytes, we can write it directly
      offsets.emplace_back(0);
    }
  }

  // Write the number of entries
  writeValue(os, static_cast<uint16_t>(entries.size()), mustSwap);

  // Write the entries
  for (const auto& entry : entries) {
    write_IFD_entry(os, entry.tag(), entry.type(), entry.count(),
      entry.values(), offsets[&entry - &entries[0]], mustSwap);
  }

  return os;
}

TEST_CASE("uint128_t multiplies and divides by 64-bit values") {
  constexpr uint64_t max64 = ~uint64_t{0};

  // (2^64 - 1)^2 = 2^128 - 2^65 + 1
  const uint128_t product = static_cast<uint128_t>(max64) * max64;
#if defined(__SIZEOF_INT128__)
  CHECK(static_cast<uint64_t>(product >> 64) == max64 - 1);
#else
  CHECK(product.high == max64 - 1);
#endif
  CHECK(static_cast<uint64_t>(product) == 1);
  CHECK(static_cast<uint64_t>(product / max64) == max64);

  // (2^128 - 1) / 2 = 2^127 - 1
#if defined(__SIZEOF_INT128__)
  const uint128_t max128 = (static_cast<uint128_t>(max64) << 64) | max64;
  const uint128_t half = max128 / 2;
  CHECK(static_cast<uint64_t>(half >> 64) == max64 / 2);
  CHECK(static_cast<uint64_t>(half) == max64);
#else
  uint128_t max128;
  max128.low = max64;
  max128.high = max64;
  const uint128_t half = max128 / 2;
  CHECK(half.high == max64 / 2);
  CHECK(half.low == max64);
  // The portable operations must agree with the operators above (which use
  // intrinsics on MSVC x64), covering both divisor sizes and the
  // high-limb-smaller-than-divisor path.
  const uint128_t portableProduct =
    static_cast<uint128_t>(max64).multiplyBy64_portable(max64);
  CHECK(portableProduct.low == 1);
  CHECK(portableProduct.high == max64 - 1);
  const uint128_t portableHalf = max128.divideBy64_portable(2);
  CHECK(portableHalf.low == half.low);
  CHECK(portableHalf.high == half.high);
  const uint128_t portableQuotient = product.divideBy64_portable(max64);
  CHECK(portableQuotient.low == max64);
  CHECK(portableQuotient.high == 0);
  const uint128_t portableMaxQuotient = max128.divideBy64_portable(max64);
  const uint128_t expectedMaxQuotient = max128 / max64;
  CHECK(portableMaxQuotient.low == expectedMaxQuotient.low);
  CHECK(portableMaxQuotient.high == expectedMaxQuotient.high);
#endif

  // The scaling composition used by the 64-bit exporters.
  const uint64_t maxSrc33 = (uint64_t{1} << 33) - 1;
  CHECK(static_cast<uint64_t>(
    static_cast<uint128_t>(1) * max64 / maxSrc33) == 2147483648ULL);
  CHECK(static_cast<uint64_t>(
    static_cast<uint128_t>((uint64_t{1} << 32) - 1) * max64 / maxSrc33) ==
    9223372035781033983ULL);
}

TEST_CASE("TiffImage Header class") {

  std::cout << "TiffCraft version: " << TiffCraft::version() << std::endl;

  // Define the expected structure of the TIFF header
  // It should be 8 bytes in total:
  struct HeaderBytes {
      uint16_t byteOrder;       // 0x4949 for "II", 0x4D4D for "MM"
      uint16_t magicNumber;     // 42
      uint32_t firstIFDOffset;  // Offset of the first IFD

      HeaderBytes(uint16_t bo = 0x4949, uint16_t mn = 42, uint32_t ifdOffset = 8)
          : byteOrder(bo), magicNumber(mn), firstIFDOffset(ifdOffset)
      {
        if ((std::endian::native == std::endian::little && bo == 0x4D4D) // "MM" big-endian
          || (std::endian::native == std::endian::big && bo == 0x4949)) { // "II" little-endian
          magicNumber = TiffCraft::byteswap(magicNumber);
          firstIFDOffset = TiffCraft::byteswap(firstIFDOffset);
        }
      }

      std::ostream& write(std::ostream& os) const {
        auto startPos = os.tellp();
        os.write(reinterpret_cast<const char*>(&byteOrder), sizeof(byteOrder));
        os.write(reinterpret_cast<const char*>(&magicNumber), sizeof(magicNumber));
        os.write(reinterpret_cast<const char*>(&firstIFDOffset), sizeof(firstIFDOffset));
        auto endPos = os.tellp();
        if (endPos - startPos != sizeof(HeaderBytes)) {
          throw std::runtime_error("HeaderBytes size mismatch");
        }
        return os;
      }
  };

  { // Test little-endian header
    HeaderBytes headerBytes{ 0x4949, 42, 8 };
    std::stringstream stream;
    headerBytes.write(stream);

    TiffImage::Header header = TiffImage::Header::read(stream);
    CHECK(header.byteOrder() == std::endian::little);
    CHECK(header.equalsHostByteOrder() == isHostLittleEndian());
  }

  { // Test big-endian header
    HeaderBytes headerBytes{ 0x4D4D, 42, 8 };
    std::stringstream stream;
    headerBytes.write(stream);

    TiffImage::Header header = TiffImage::Header::read(stream);
    CHECK(header.byteOrder() == std::endian::big);
    CHECK(header.equalsHostByteOrder() == isHostBigEndian());
  }

  { // Test wrong byte order
    HeaderBytes headerBytes{ 0x4D49, 42, 8 };
    std::stringstream stream;
    headerBytes.write(stream);
    // This should throw an exception due to invalid byte order
    CHECK_THROWS_AS(TiffImage::Header::read(stream), std::runtime_error);
  }

  { // Test wrong magic number
    HeaderBytes headerBytes{ 0x4949, 43, 8 }; // Magic number should be 42
    std::stringstream stream;
    headerBytes.write(stream);
    // This should throw an exception due to invalid magic number
    CHECK_THROWS_AS(TiffImage::Header::read(stream), std::runtime_error);
  }

  { // Test wrong offset
    HeaderBytes headerBytes{ 0x4949, 43, 7 }; // Offset should be >= 8
    std::stringstream stream;
    headerBytes.write(stream);
    // This should throw an exception due to invalid first IFD offset
    CHECK_THROWS_AS(TiffImage::Header::read(stream), std::runtime_error);
  }

  { // Test invalid stream
    std::stringstream stream;
    // This should throw an exception due to invalid stream
    CHECK_THROWS_AS(TiffImage::Header::read(stream), std::runtime_error);
  }

  { // fax2d.tif: big-endian
    const std::string test_file = "fax2d.tif";
    std::cout << "Test file path: " << getTestFilePath(test_file) << std::endl;
    std::ifstream file(getTestFilePath(test_file), std::ios::binary);
    CHECK(file.is_open());
    CHECK(file.good());
    auto header = TiffImage::Header::read(file);
    std::cout << header << std::endl;
  }
}

TEST_CASE("TiffImage IFD::Entry class") {

  auto testEntry = [](
      uint16_t tagInt, Type type, uint32_t count,
      const std::vector<uint8_t>& values,
      uint32_t valueOffset = 0, bool mustSwap = false) {

    std::stringstream stream;
    write_IFD_entry(
      stream, static_cast<Tag>(tagInt), type, count,
      reinterpret_cast<const std::byte*>(values.data()),
      valueOffset, mustSwap);

    TiffImage::IFD::Entry entry = TiffImage::IFD::Entry::read(stream, mustSwap);

    const Tag tag = static_cast<Tag>(tagInt);

    CHECK(entry.tag() == tag);
    CHECK(entry.type() == type);
    CHECK(entry.count() == count);
    CHECK(entry.bytes() == count * TiffCraft::typeBytes(type));
    CHECK(entry.values() != nullptr);

    const std::byte* valuePtr = entry.values();
    for (uint32_t i = 0; i < entry.bytes(); ++i) {
      CHECK(valuePtr[i] == static_cast<std::byte>(values[i]));
    }
  };

  // Test with BYTE type
  testEntry(0x0101, Type::BYTE, 1, { 0x01 });
  testEntry(0x0101, Type::BYTE, 2, { 0x01, 0x02 });
  testEntry(0x0101, Type::BYTE, 3, { 0x01, 0x02, 0x03 });
  testEntry(0x0101, Type::BYTE, 4, { 0x01, 0x02, 0x03, 0x04 });
  testEntry(0x0101, Type::BYTE, 5, { 0x01, 0x02, 0x03, 0x04, 0x05 }, 12);
  testEntry(0x0101, Type::BYTE, 6, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 }, 20);

  // Test with SHORT type
  testEntry(0x0102, Type::SHORT, 1, { 0x01, 0x02 });
  testEntry(0x0102, Type::SHORT, 1, { 0x01, 0x02 }, 0, true); // Must swap
  testEntry(0x0102, Type::SHORT, 2, { 0x01, 0x02, 0x03, 0x04 });
  testEntry(0x0102, Type::SHORT, 2, { 0x01, 0x02, 0x03, 0x04 }, 0, true); // Must swap
  testEntry(0x0102, Type::SHORT, 3, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 }, 18);
  testEntry(0x0102, Type::SHORT, 4, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 }, 20, true); // Must swap

  // Test with LONG type
  testEntry(0x0103, Type::LONG, 1, { 0x01, 0x02, 0x03, 0x04 });
  testEntry(0x0103, Type::LONG, 1, { 0x01, 0x02, 0x03, 0x04 }, 0, true); // Must swap
  testEntry(0x0103, Type::LONG, 2, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 }, 22);
  testEntry(0x0103, Type::LONG, 3, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C }, 22, true); // Must swap

  // Test with RATIONAL type
  testEntry(0x0104, Type::RATIONAL, 1, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 }, 12);
  testEntry(0x0104, Type::RATIONAL, 1, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 }, 12, true); // Must swap
  testEntry(0x0104, Type::RATIONAL, 2, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                                         0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10 }, 24);

  // Test with ASCII type
  testEntry(0x0105, Type::ASCII, 1, { '\0' });
  testEntry(0x0105, Type::ASCII, 2, { 'A', '\0' });
  testEntry(0x0105, Type::ASCII, 3, { 'A', 'B', '\0' });
  testEntry(0x0105, Type::ASCII, 4, { 'A', 'B', 'C', '\0' });
  testEntry(0x0105, Type::ASCII, 5, { 'A', 'B', 'C', 'D', '\0' }, 12);
  testEntry(0x0105, Type::ASCII, 6, { 'A', 'B', 'C', 'D', 'E', '\0' }, 16);
}

TEST_CASE("TiffImage IFD class") {

  // Create a few entries
  std::vector<TiffImage::IFD::Entry> entries;
  {
    auto addEntry = [&entries](
      uint16_t tag, Type type, uint32_t count,
      const std::vector<uint8_t>& values,
      uint32_t valueOffset = 0, bool mustSwap = false) {
        std::stringstream stream;
        // Write the entry
        write_IFD_entry(
          stream, static_cast<Tag>(tag), type, count,
          reinterpret_cast<const std::byte*>(values.data()),
          valueOffset, mustSwap);
        // Read the entry back
        TiffImage::IFD::Entry entry = TiffImage::IFD::Entry::read(stream, mustSwap);
        // Add the entry to the vector
        entries.push_back(entry);
    };
    addEntry(0x0101, Type::BYTE, 6, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 }, 12);
    addEntry(0x0102, Type::SHORT, 1, { 0x01, 0x02 });
    addEntry(0x0103, Type::LONG, 2, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 }, 12);
    addEntry(0x0104, Type::RATIONAL, 1, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 }, 12);
    addEntry(0x0105, Type::ASCII, 6, { 'A', 'B', 'C', 'D', 'E', '\0' }, 12);
  }
  CHECK(entries.size() == 5);

  { // Test writing and reading IFD
    std::stringstream stream;
    write_IFD(stream, entries, false);

    // Read the IFD back
    TiffImage::IFD ifd = TiffImage::IFD::read(stream, false);

    // Check the number of entries
    CHECK(ifd.entries().size() == entries.size());

    // Check each entry
    auto it = ifd.entries().begin();
    for (size_t i = 0; i < entries.size(); ++i, ++it) {
      CHECK(it->second == entries[i]);
    }
  }
}

TEST_CASE("TiffImage class") {

  { // jim___ah.tif
    // Dimensions: 664x813
    // Resolution: 300 DPI
    // Bit depth: 1
    // Compression: Uncompressed
    // Resolution unit: 2
    const std::string test_file = "jim___ah.tif";
    std::cout << "Test file path: " << getTestFilePath(test_file) << std::endl;
    TiffImage image = TiffImage::read(getTestFilePath(test_file));
    std::cout << image << std::endl;

    const auto& ifds = image.ifds();
    CHECK(ifds.size() == 1);

    const auto& entries = ifds[0].entries();
    CHECK(entries.size() == 14);

    #define value_span(type, tag) entries.at(tag).values<type>()
    #define Eq(a, b) std::equal(a.begin(), a.end(), b.begin())

    CHECK(Eq(value_span(uint16_t, Tag::ImageWidth), make_span<uint16_t>({ 664 })));
    CHECK(Eq(value_span(uint16_t, Tag::ImageLength), make_span<uint16_t>({ 813 })));
    CHECK(Eq(value_span(uint16_t, Tag::Compression), make_span<uint16_t>({ 1 })));
    CHECK(Eq(value_span(uint16_t, Tag::PhotometricInterpretation), make_span<uint16_t>({ 0 })));
    CHECK(Eq(value_span(Rational, Tag::XResolution), make_span({ Rational{300, 1} })));
    CHECK(Eq(value_span(Rational, Tag::YResolution), make_span({ Rational{300, 1} })));

    #undef Eq
    #undef value_span

    auto imageData = image.readImageStrips(image.stream(), ifds[0]);
    constexpr size_t expectedImageDataSize = 664 * 813 / 8; // 1 bit per pixel
    size_t actualImageDataSize = 0;
    for (const auto& data : imageData) {
      actualImageDataSize += data.size();
    }
    CHECK(actualImageDataSize == expectedImageDataSize);
  }

  { // jim___ah.tif: using load function
    const std::string test_file = "jim___ah.tif";
    std::cout << "Test file path: " << getTestFilePath(test_file) << std::endl;
    load(getTestFilePath(test_file),
      []([[maybe_unused]] const TiffImage::Header& header,
         const TiffImage::IFD& ifd, TiffImage::ImageData imageData) {
        std::cout << "Loaded IFD with " << ifd.entries().size() << " entries." << std::endl;
        std::cout << "Image data size: " << imageData.size() << std::endl;

        const auto& entries = ifd.entries();

        #define value_span(type, tag) entries.at(tag).values<type>()
        #define Eq(a, b) std::equal(a.begin(), a.end(), b.begin())

        CHECK(Eq(value_span(uint16_t, Tag::ImageWidth), make_span<uint16_t>({ 664 })));
        CHECK(Eq(value_span(uint16_t, Tag::ImageLength), make_span<uint16_t>({ 813 })));
        CHECK(Eq(value_span(uint16_t, Tag::Compression), make_span<uint16_t>({ 1 })));
        CHECK(Eq(value_span(uint16_t, Tag::PhotometricInterpretation), make_span<uint16_t>({ 0 })));
        CHECK(Eq(value_span(Rational, Tag::XResolution), make_span({ Rational{300, 1} })));
        CHECK(Eq(value_span(Rational, Tag::YResolution), make_span({ Rational{300, 1} })));

        #undef Eq
        #undef value_span

        constexpr size_t expectedImageDataSize = 664 * 813 / 8; // 1 bit per pixel
        size_t actualImageDataSize = 0;
        for (const auto& data : imageData) { actualImageDataSize += data.size(); }
        CHECK(actualImageDataSize == expectedImageDataSize);
      }
    );
  }

  { // cramps-tile.tif: using load function
    const std::string test_file = "cramps-tile.tif";
    std::cout << "Test file path: " << getTestFilePath(test_file) << std::endl;
    load(getTestFilePath(test_file),
      []([[maybe_unused]] const TiffImage::Header& header,
         const TiffImage::IFD& ifd, TiffImage::ImageData imageData) {
        std::cout << "Loaded IFD with " << ifd.entries().size() << " entries." << std::endl;
        std::cout << "Image data size: " << imageData.size() << std::endl;

        const auto& entries = ifd.entries();

        #define value_span(type, tag) entries.at(tag).values<type>()
        #define Eq(a, b) std::equal(a.begin(), a.end(), b.begin())

        CHECK(Eq(value_span(uint16_t, Tag::ImageWidth), make_span<uint16_t>({ 800 })));
        CHECK(Eq(value_span(uint16_t, Tag::ImageLength), make_span<uint16_t>({ 607 })));
        CHECK(Eq(value_span(uint16_t, Tag::Compression), make_span<uint16_t>({ 1 })));
        CHECK(Eq(value_span(uint16_t, Tag::PhotometricInterpretation), make_span<uint16_t>({ 0 })));
        CHECK(Eq(value_span(uint16_t, Tag::TileWidth), make_span<uint16_t>({ 256 })));
        CHECK(Eq(value_span(uint16_t, Tag::TileLength), make_span<uint16_t>({ 256 })));
        CHECK(Eq(value_span(uint16_t, Tag::SamplesPerPixel), make_span<uint16_t>({ 1 })));
        CHECK(Eq(value_span(uint16_t, Tag::BitsPerSample), make_span<uint16_t>({ 8 })));

        #undef Eq
        #undef value_span

        constexpr size_t tilesAcross = (800 + (256 - 1)) / 256;
        constexpr size_t tilesDown = (607 + (256 - 1)) / 256;
        constexpr size_t tilesInImage = tilesAcross * tilesDown;
        CHECK(imageData.size() == tilesInImage);

        constexpr size_t expectedTileSize = size_t{256} * 256;
        for (const auto& tile : imageData) {
          CHECK(tile.size() == expectedTileSize);
        }
      }
    );
  }
}

TEST_CASE("Malformed TIFF input") {

  { // (a) ASCII entry with count == 0
    std::stringstream stream;
    writeValue(stream, static_cast<uint16_t>(0x4949), false); // "II"
    writeValue(stream, static_cast<uint16_t>(42), false);     // Magic number
    writeValue(stream, static_cast<uint32_t>(8), false);      // First IFD offset
    // IFD at offset 8
    writeValue(stream, static_cast<uint16_t>(1), false);                      // 1 entry
    writeValue(stream, static_cast<uint16_t>(Tag::ImageDescription), false);  // Tag
    writeValue(stream, static_cast<uint16_t>(Type::ASCII), false);            // Type
    writeValue(stream, static_cast<uint32_t>(0), false);                      // Count == 0
    writeValue(stream, static_cast<uint32_t>(0), false);                      // Inline value
    writeValue(stream, static_cast<uint32_t>(0), false);                      // Next IFD offset
    CHECK_THROWS_AS(TiffImage::read(stream), std::runtime_error);
  }

  { // (b) Cyclic IFD offset
    std::stringstream stream;
    writeValue(stream, static_cast<uint16_t>(0x4949), false); // "II"
    writeValue(stream, static_cast<uint16_t>(42), false);     // Magic number
    writeValue(stream, static_cast<uint32_t>(8), false);      // First IFD offset
    // IFD at offset 8: 0 entries, next IFD offset points back to itself
    writeValue(stream, static_cast<uint16_t>(0), false);      // 0 entries
    writeValue(stream, static_cast<uint32_t>(8), false);      // Next IFD offset (cyclic)
    CHECK_THROWS_AS(TiffImage::read(stream), std::runtime_error);
  }

  { // (c) Truncated strip: strip data is missing from the stream
    std::vector<TiffImage::IFD::Entry> entries;
    auto addEntry = [&entries](
      uint16_t tag, Type type, uint32_t count,
      const std::vector<uint8_t>& values,
      uint32_t valueOffset = 0, bool mustSwap = false) {
        std::stringstream stream;
        // Write the entry
        write_IFD_entry(
          stream, static_cast<Tag>(tag), type, count,
          reinterpret_cast<const std::byte*>(values.data()),
          valueOffset, mustSwap);
        // Read the entry back
        TiffImage::IFD::Entry entry = TiffImage::IFD::Entry::read(stream, mustSwap);
        // Add the entry to the vector
        entries.push_back(entry);
    };
    // Entries must be sorted in ascending tag order
    //   -----
    //   Note: the last argument of addEntry is a vector of bytes, therefore,
    //         for SHORT and LONG types more than one byte is needed to represent
    //         the value(s).
    //   -----
    addEntry(0x0103, Type::SHORT, 1, { 1, 0 });               // Compression = none
    addEntry(0x0106, Type::SHORT, 1, { 0, 0 });               // PhotometricInterpretation = WhiteIsZero
    addEntry(0x0111, Type::LONG, 1, { 100, 0, 0, 0 });        // StripOffsets = 100 (beyond end of stream)
    addEntry(0x0117, Type::LONG, 1, { 232, 3, 0, 0 });        // StripByteCounts = 1000

    std::stringstream stream;
    writeValue(stream, static_cast<uint16_t>(0x4949), false); // "II"
    writeValue(stream, static_cast<uint16_t>(42), false);     // Magic number
    writeValue(stream, static_cast<uint32_t>(8), false);      // First IFD offset
    // IFD at offset 8 (only the IFD; the strip data is not written)
    write_IFD(stream, entries, false);
    writeValue(stream, static_cast<uint32_t>(0), false);      // Next IFD offset
    CHECK_THROWS_AS(
      load(stream, [](auto&&...) { }, LoadParams{}),
      std::runtime_error);
  }

  { // (d) RATIONAL entry with a zero denominator
    std::stringstream stream;
    writeValue(stream, static_cast<uint16_t>(0x4949), false); // "II"
    writeValue(stream, static_cast<uint16_t>(42), false);     // Magic number
    writeValue(stream, static_cast<uint32_t>(8), false);      // First IFD offset
    // IFD at offset 8
    writeValue(stream, static_cast<uint16_t>(1), false);                 // 1 entry
    writeValue(stream, static_cast<uint16_t>(Tag::XResolution), false);  // Tag
    writeValue(stream, static_cast<uint16_t>(Type::RATIONAL), false);    // Type
    writeValue(stream, static_cast<uint32_t>(1), false);                 // Count
    writeValue(stream, static_cast<uint32_t>(26), false);                // Value offset (after the IFD table)
    writeValue(stream, static_cast<uint32_t>(0), false);                 // Next IFD offset (offset 22)
    // RATIONAL value at offset 26: numerator = 300, denominator = 0
    writeValue(stream, static_cast<uint32_t>(300), false);               // Numerator
    writeValue(stream, static_cast<uint32_t>(0), false);                 // Denominator
    // Entry::read does not divide rationals, so reading the image must not throw
    TiffImage image = TiffImage::read(stream);
    REQUIRE(image.ifds().size() == 1);
    CHECK_THROWS_AS(image.ifds()[0].get(Tag::XResolution)->vector<int>(), std::runtime_error);
  }
}

TEST_CASE("LONG ImageWidth fixtures") {

  auto checkFixture = [](const std::string& filename, uint32_t expectedWidth, uint32_t expectedLength) {
    const std::string test_file = filename;
    std::cout << "Test file path: " << getTestFilePath(test_file) << std::endl;
    TiffImage image = TiffImage::read(getTestFilePath(test_file));

    const auto& entries = image.ifds().at(0).entries();

    const auto widthIt = entries.find(Tag::ImageWidth);
    REQUIRE(widthIt != entries.end());
    CHECK(widthIt->second.type() == Type::LONG);
    CHECK(widthIt->second.values<uint32_t>()[0] == expectedWidth);
    // LONG entries do not fit the 16-bit accessor
    CHECK_THROWS_AS(widthIt->second.values<uint16_t>(), std::runtime_error);

    const auto lengthIt = entries.find(Tag::ImageLength);
    REQUIRE(lengthIt != entries.end());
    CHECK(lengthIt->second.type() == Type::LONG);
    CHECK(lengthIt->second.values<uint32_t>()[0] == expectedLength);
    CHECK_THROWS_AS(lengthIt->second.values<uint16_t>(), std::runtime_error);
  };

  checkFixture("pc260001.tif", 640, 480);
  checkFixture("smallliz.tif", 160, 160);
}

TEST_CASE("Type::BYTE printed as integer") {

  const std::vector<uint8_t> values{ 0x41 }; // 65 ('A')
  std::stringstream stream;
  write_IFD_entry(
    stream, Tag::ImageWidth, Type::BYTE, 1,
    reinterpret_cast<const std::byte*>(values.data()));

  TiffImage::IFD::Entry entry = TiffImage::IFD::Entry::read(stream, false);

  std::ostringstream ss;
  ss << entry;
  CHECK(ss.str().find("65") != std::string::npos);
  CHECK(ss.str().find("'A'") == std::string::npos);
}
