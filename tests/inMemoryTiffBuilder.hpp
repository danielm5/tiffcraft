// BSD 2-Clause License
// Copyright (c) 2026 Daniel Moreno
//
// Helpers for building synthetic TIFF files in memory for the tests.
//
// The TIFF files used by these tests are built in memory at runtime so that
// the tests do not need any external tool or library.  Everything is written
// as little-endian ("II") regardless of the host byte order; TiffImage.hpp
// performs the byte swap when the host is big-endian.
//
// This header is test-only and intentionally self-contained.

#pragma once

#include <tiffcraft/TiffImage.hpp>

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

namespace inMemoryTiffBuilder {

  inline void put16(std::string& out, std::uint16_t value) {
    out.push_back(static_cast<char>(value & 0xff));
    out.push_back(static_cast<char>((value >> 8) & 0xff));
  }

  inline void put32(std::string& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
      out.push_back(static_cast<char>((value >> (8 * i)) & 0xff));
    }
  }

  inline void put16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xff));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
  }

  inline void put32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
      out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xff));
    }
  }

  inline std::uint32_t typeSize(std::uint16_t type) {
    switch (type) {
      case 1: return 1;  // BYTE
      case 2: return 1;  // ASCII
      case 3: return 2;  // SHORT
      case 4: return 4;  // LONG
      case 5: return 8;  // RATIONAL
      case 6: return 1;  // SBYTE
      case 7: return 1;  // UNDEFINED
      case 8: return 2;  // SSHORT
      case 9: return 4;  // SLONG
      case 10: return 8; // SRATIONAL
      case 11: return 4; // FLOAT
      case 12: return 8; // DOUBLE
      default: return 0;
    }
  }

  struct Field {
    std::uint16_t tag = 0;
    std::uint16_t type = 0;
    std::uint32_t count = 0;
    std::vector<std::uint8_t> raw; // little-endian bytes
  };

  inline Field byteField(std::uint16_t tag, std::initializer_list<std::uint8_t> values) {
    Field field{tag, 1, static_cast<std::uint32_t>(values.size()), {}};
    field.raw.assign(values.begin(), values.end());
    return field;
  }

  inline Field shortField(std::uint16_t tag, std::initializer_list<std::uint16_t> values) {
    Field field;
    field.tag = tag;
    field.type = 3;
    field.count = static_cast<std::uint32_t>(values.size());
    for (auto value : values) {
      put16(field.raw, value);
    }
    return field;
  }

  inline Field longField(std::uint16_t tag, std::initializer_list<std::uint32_t> values) {
    Field field;
    field.tag = tag;
    field.type = 4;
    field.count = static_cast<std::uint32_t>(values.size());
    for (auto value : values) {
      put32(field.raw, value);
    }
    return field;
  }

  // Builds a classic little-endian TIFF in memory.
  //
  // When `blobs` is not empty, the fields with tag 273 (StripOffsets) and 279
  // (StripByteCounts) may be left with empty `raw`; their values are generated
  // from `blobs`.  All other fields must have `raw.size() == count * typeSize`.
  inline std::string buildTiff(
    std::vector<Field> fields,
    const std::vector<std::vector<std::uint8_t>>& blobs = {})
  {
    std::sort(fields.begin(), fields.end(),
      [](const Field& a, const Field& b) { return a.tag < b.tag; });

    const bool generateStrips = !blobs.empty();
    if (generateStrips) {
      for (auto& field : fields) {
        if (field.tag == 273) { // StripOffsets
          field.count = static_cast<std::uint32_t>(blobs.size());
          field.raw.assign(static_cast<std::size_t>(field.count) * 4, 0);
        }
        else if (field.tag == 279) { // StripByteCounts
          field.count = static_cast<std::uint32_t>(blobs.size());
          field.raw.clear();
          for (const auto& blob : blobs) {
            put32(field.raw, static_cast<std::uint32_t>(blob.size()));
          }
        }
      }
    }

    for (const auto& field : fields) {
      const std::uint32_t unit = typeSize(field.type);
      if (unit == 0) {
        throw std::runtime_error("inMemoryTiffBuilder::buildTiff: unsupported field type");
      }
      const std::size_t expected = static_cast<std::size_t>(field.count) * unit;
      if (field.raw.size() != expected) {
        throw std::runtime_error("inMemoryTiffBuilder::buildTiff: field raw size mismatch");
      }
    }

    const std::uint32_t ifdOffset = 8;
    const std::uint32_t ifdSize =
      2 + 12 * static_cast<std::uint32_t>(fields.size()) + 4;

    std::uint32_t cursor = ifdOffset + ifdSize;
    std::vector<std::uint32_t> valueOffset(fields.size(), 0);
    for (std::size_t i = 0; i < fields.size(); ++i) {
      if (fields[i].raw.size() > 4) {
        if (cursor % 2 != 0) {
          ++cursor;
        }
        valueOffset[i] = cursor;
        cursor += static_cast<std::uint32_t>(fields[i].raw.size());
      }
    }
    if (cursor % 2 != 0) {
      ++cursor;
    }

    const std::uint32_t blobStart = cursor;
    std::vector<std::uint32_t> blobOffset;
    blobOffset.reserve(blobs.size());
    std::uint32_t blobCursor = blobStart;
    for (const auto& blob : blobs) {
      blobOffset.push_back(blobCursor);
      blobCursor += static_cast<std::uint32_t>(blob.size());
    }

    if (generateStrips) {
      for (auto& field : fields) {
        if (field.tag == 273) {
          field.raw.clear();
          for (auto offset : blobOffset) {
            put32(field.raw, offset);
          }
        }
      }
    }

    std::string out;
    put16(out, 0x4949); // "II"
    put16(out, 42);
    put32(out, ifdOffset);

    put16(out, static_cast<std::uint16_t>(fields.size()));
    for (std::size_t i = 0; i < fields.size(); ++i) {
      put16(out, fields[i].tag);
      put16(out, fields[i].type);
      put32(out, fields[i].count);
      if (fields[i].raw.size() <= 4) {
        std::string value(4, '\0');
        std::copy(fields[i].raw.begin(), fields[i].raw.end(), value.begin());
        out += value;
      }
      else {
        put32(out, valueOffset[i]);
      }
    }
    put32(out, 0); // next IFD offset

    for (std::size_t i = 0; i < fields.size(); ++i) {
      if (fields[i].raw.size() > 4) {
        if (out.size() < valueOffset[i]) {
          out.append(valueOffset[i] - out.size(), '\0');
        }
        out.append(reinterpret_cast<const char*>(fields[i].raw.data()),
                   fields[i].raw.size());
      }
    }

    if (out.size() < blobStart) {
      out.append(blobStart - out.size(), '\0');
    }
    for (const auto& blob : blobs) {
      out.append(reinterpret_cast<const char*>(blob.data()), blob.size());
    }

    return out;
  }

  inline std::vector<std::uint8_t> bytes(std::initializer_list<std::uint8_t> values) {
    return std::vector<std::uint8_t>(values.begin(), values.end());
  }

} // namespace inMemoryTiffBuilder
