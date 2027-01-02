// BSD 2-Clause License
// Copyright (c) 2025-2026 Daniel Moreno
//
// ---------------------------------------------------------------------------
// makeImagecodecsReferenceImg.cpp
// ==============================
// Independent-oracle reference generator for the imagecodecs-samples
// corpus. Pixels and compression decoding come from libtiff only; this
// program must not include any project library header.
// Only the documented exporter-semantics transforms are applied here:
// truncating scaling, WhiteIsZero inversion after scaling, palette
// ColorMap shift, and planar-to-interleaved reassembly (see the matching
// code in TiffExporter.hpp: copyImageData scaling, TiffExporterGray
// inversion, TiffExporterPalette color-map shift).
// Note: the YCbCr (libtiff RGBA), FillOrder=2 packed, and big-endian
// paths are unexercised by the current corpus (no selected YCbCr or
// big-endian rows); they are kept for future pins.
//
// Build/run (manually run tool, under BUILD_MAKE_REFERENCE_IMG):
//   cmake --preset gcc-release -DBUILD_MAKE_REFERENCE_IMG=ON
//   cmake --build build/release --target makeImagecodecsReferenceImg -j
//   ./build/release/bin/makeImagecodecsReferenceImg tests [fileSubstringFilter]
//   cmake --preset gcc-release -DBUILD_MAKE_REFERENCE_IMG=OFF
//
// Reads <testsDir>/imagecodecs-manifest.tsv, processes selected=1 rows,
// writes references into <testsDir>/reference_images/imagecodecs/.

#include <tiffio.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "netpbm.hpp"

namespace {

struct Row {
  std::string file;
  int ifd = 0;
  int ifdsTotal = 1;
  std::string result;
  int selected = 0;
  std::string reference;
  std::string reason;
};

std::vector<std::string> splitTabs(const std::string& line) {
  std::vector<std::string> out;
  size_t start = 0;
  for (;;) {
    const size_t pos = line.find('\t', start);
    if (pos == std::string::npos) {
      out.push_back(line.substr(start));
      break;
    }
    out.push_back(line.substr(start, pos - start));
    start = pos + 1;
  }
  return out;
}

std::string stripCR(std::string s) {
  if (!s.empty() && s.back() == '\r') s.pop_back();
  return s;
}

uint16_t getU16(TIFF* tif, uint32_t tag, uint16_t dflt) {
  uint16_t v = dflt;
  if (TIFFGetField(tif, tag, &v)) return v;
  return dflt;
}

bool getU32(TIFF* tif, uint32_t tag, uint32_t& v) {
  return TIFFGetField(tif, tag, &v) != 0;
}

std::string stemOf(const std::string& file) {
  return std::filesystem::path(file).stem().string();
}

// Bit reader for packed samples. Rows are byte-aligned in a rect
// (scanline size = ceil(rectWidth * sppInRect * bps / 8) bytes), matching
// TIFF strip/tile layout returned by libtiff encoded reads. Within a row,
// sample s starts at bit s*bps.
uint64_t readPackedSample(const uint8_t* buf, uint32_t row, uint32_t rectWidth,
                          uint32_t sppInRect, uint32_t bps, uint32_t sampleInRow,
                          uint16_t fillOrder) {
  const uint64_t rowBits = uint64_t(rectWidth) * sppInRect * bps;
  const uint64_t rowBytes = (rowBits + 7) / 8;
  const uint64_t baseBit = uint64_t(row) * rowBytes * 8 + uint64_t(sampleInRow) * bps;
  uint64_t v = 0;
  for (uint32_t b = 0; b < bps; ++b) {
    const uint64_t p = baseBit + b;
    const uint8_t byte = buf[p / 8];
    uint32_t bit;
    if (fillOrder == 2) {
      bit = (byte >> (p % 8)) & 1u;  // LSB-first within byte
      v |= uint64_t(bit) << b;
    } else {
      bit = (byte >> (7 - (p % 8))) & 1u;  // MSB-first
      v = (v << 1) | bit;
    }
  }
  return v;
}

uint64_t readSample(const uint8_t* buf, uint32_t row, uint32_t rectWidth,
                    uint32_t sppInRect, uint32_t bps, uint32_t sampleInRow,
                    uint16_t fillOrder) {
  if (bps == 8) {
    return buf[size_t(row) * rectWidth * sppInRect + sampleInRow];
  }
  if (bps == 16) {
    uint16_t v = 0;
    std::memcpy(&v, buf + (size_t(row) * rectWidth * sppInRect + sampleInRow) * 2, 2);
    return v;
  }
  if (bps == 32) {
    uint32_t v = 0;
    std::memcpy(&v, buf + (size_t(row) * rectWidth * sppInRect + sampleInRow) * 4, 4);
    return v;
  }
  if (bps == 64) {
    uint64_t v = 0;
    std::memcpy(&v, buf + (size_t(row) * rectWidth * sppInRect + sampleInRow) * 8, 8);
    return v;
  }
  return readPackedSample(buf, row, rectWidth, sppInRect, bps, sampleInRow, fillOrder);
}

// Exact (v * maxDst) / maxSrc for 64-bit operands: 32-bit limb
// multiplication into a manual 128-bit intermediate + long division.
// Precondition: v <= maxSrc.
uint64_t scaleExactWide(uint64_t v, uint64_t maxDst, uint64_t maxSrc) {
  // Product limbs
  const uint64_t aLow = v & 0xffffffffu, aHigh = v >> 32;
  const uint64_t bLow = maxDst & 0xffffffffu, bHigh = maxDst >> 32;
  const uint64_t ll = aLow * bLow;
  const uint64_t lh = aLow * bHigh;
  const uint64_t hl = aHigh * bLow;
  const uint64_t hh = aHigh * bHigh;
  const uint64_t mid = (lh & 0xffffffffu) + (hl & 0xffffffffu) + (ll >> 32);
  const uint64_t lo = (mid << 32) | (ll & 0xffffffffu);
  const uint64_t hi = hh + (lh >> 32) + (hl >> 32) + (mid >> 32);

  // hi < maxSrc and the quotient fits in 64 bits (v <= maxSrc); long-divide
  // bit by bit over the low limb, remainder always < maxSrc.
  uint64_t quotient = 0;
  uint64_t remainder = hi;
  for (int bit = 63; bit >= 0; --bit) {
    const uint64_t carry = remainder >> 63;
    remainder = (remainder << 1) | ((lo >> bit) & 1);
    bool subtract;
    if (carry != 0) {
      // Pre-shift value >= 2^64 > maxSrc; the subtraction wraps onto the
      // true remainder (which is < maxSrc < 2^64).
      remainder -= maxSrc;
      subtract = true;
    } else {
      subtract = remainder >= maxSrc;
      if (subtract) {
        remainder -= maxSrc;
      }
    }
    if (subtract) {
      quotient |= uint64_t{1} << bit;
    }
  }
  return quotient;
}

uint64_t scaleValue(uint64_t v, uint32_t bps, uint64_t maxDst) {
  const uint64_t maxSrc = (bps >= 64) ? ~uint64_t{0} : ((uint64_t{1} << bps) - 1);
  if (maxSrc == maxDst) {
    return v; // identity shortcut (mirrors TiffExporter.hpp)
  }
  if (maxDst <= 0xffffffffull) {
    // Historical path: bps <= 32 here, so the product fits in 64 bits.
    return v * maxDst / maxSrc;
  }
  // 64-bit destination: compute v * maxDst / maxSrc exactly via a manual
  // 128-bit intermediate (32-bit limb multiplication + long division).
  return scaleExactWide(v, maxDst, maxSrc);
}

template <typename T>
void writeGray(const std::string& path, uint32_t w, uint32_t h,
               const std::vector<uint64_t>& vals) {
  netpbm::Image<T> img;
  img.width = static_cast<int>(w);
  img.height = static_cast<int>(h);
  img.maxval = std::numeric_limits<T>::max();
  img.pixels.resize(vals.size());
  for (size_t i = 0; i < vals.size(); ++i) img.pixels[i] = static_cast<T>(vals[i]);
  netpbm::write<T>(path, img);
}

template <typename T>
void writeRgb(const std::string& path, uint32_t w, uint32_t h,
              const std::vector<uint64_t>& vals) {
  netpbm::Image<netpbm::RGB<T>> img;
  img.width = static_cast<int>(w);
  img.height = static_cast<int>(h);
  img.maxval = std::numeric_limits<T>::max();
  img.pixels.resize(vals.size() / 3);
  for (size_t i = 0; i < img.pixels.size(); ++i) {
    img.pixels[i].r = static_cast<T>(vals[3 * i + 0]);
    img.pixels[i].g = static_cast<T>(vals[3 * i + 1]);
    img.pixels[i].b = static_cast<T>(vals[3 * i + 2]);
  }
  netpbm::write<netpbm::RGB<T>>(path, img);
}

bool processRow(const std::filesystem::path& testsDir, const Row& row,
                const std::string& outName, std::string& err) {
  const auto tiffPath = testsDir / "imagecodecs-samples" / "images" / "tiff" / row.file;
  const auto outPath = testsDir / "reference_images" / "imagecodecs" / outName;

  TIFF* tifRaw = TIFFOpen(tiffPath.string().c_str(), "r");
  if (!tifRaw) {
    err = "TIFFOpen failed";
    return false;
  }
  std::unique_ptr<TIFF, decltype(&TIFFClose)> tif(tifRaw, &TIFFClose);
  TIFF* t = tifRaw;

  if (!TIFFSetDirectory(t, row.ifd)) {
    err = "TIFFSetDirectory failed for IFD " + std::to_string(row.ifd);
    return false;
  }

  uint32_t width = 0, height = 0;
  if (!getU32(t, TIFFTAG_IMAGEWIDTH, width) || !getU32(t, TIFFTAG_IMAGELENGTH, height) ||
      width == 0 || height == 0) {
    err = "missing/invalid dimensions";
    return false;
  }

  const uint16_t spp = getU16(t, TIFFTAG_SAMPLESPERPIXEL, 1);
  const uint16_t planar = getU16(t, TIFFTAG_PLANARCONFIG, 1);
  const uint16_t photometric = getU16(t, TIFFTAG_PHOTOMETRIC, 1);
  const uint16_t compression = getU16(t, TIFFTAG_COMPRESSION, 1);
  const uint16_t fillOrder = getU16(t, TIFFTAG_FILLORDER, 1);
  const uint16_t bps = getU16(t, TIFFTAG_BITSPERSAMPLE, 1);
  const uint16_t sampleFormat = getU16(t, TIFFTAG_SAMPLEFORMAT, 1);

  // ColorMap for palette
  uint16_t* cmapR = nullptr;
  uint16_t* cmapG = nullptr;
  uint16_t* cmapB = nullptr;
  const bool hasColorMap =
      photometric == 3 && TIFFGetField(t, TIFFTAG_COLORMAP, &cmapR, &cmapG, &cmapB) && cmapR && cmapG && cmapB;

  // Tag gate (fail row if violated: manifest is stale)
  auto fail = [&err](const std::string& m) { err = m; return false; };
  if (spp == 0) return fail("SamplesPerPixel is 0");
  if (bps < 1 || bps > 64) return fail("BitsPerSample out of range");
  if (compression != 1 && compression != 32773) return fail("unsupported compression");
  if (sampleFormat != 1) return fail("SampleFormat is not unsigned (first value)");
  // Note: only the first BitsPerSample/SampleFormat values are checked
  // here. Selected rows were validated by TiffExporterAny, which requires
  // all BitsPerSample values equal and all SampleFormat values unsigned
  // (checked with counts by TiffCraft's own IFD parser); the array form
  // of TIFFGetField crashes with the pinned libtiff build, so the full
  // arrays are not re-checked here.
  if (bps == 1 && fillOrder != 1) return fail("1-bit FillOrder is not 1");
  if (planar != 1 && planar != 2) return fail("invalid PlanarConfiguration");
  if (photometric == 0 || photometric == 1) {
    if (spp != 1) return fail("gray SamplesPerPixel != 1");
  } else if (photometric == 2) {
    if (spp != 3) return fail("RGB SamplesPerPixel != 3");
  } else if (photometric == 3) {
    if (spp != 1) return fail("palette SamplesPerPixel != 1");
    if (bps > 16) return fail("palette bps > 16");
    if (!hasColorMap) return fail("palette ColorMap missing/inadequate");
  } else if (photometric == 6) {
    if (spp != 3 || bps != 8) return fail("YCbCr requires spp=3, bps=8");
  } else {
    return fail("unsupported photometric interpretation");
  }

  const bool isGray = photometric == 0 || photometric == 1;
  const bool isPalette = photometric == 3;
  const bool isYCbCr = photometric == 6;

  // Destination bits / max
  int dstBits = 8;
  if (isYCbCr) {
    dstBits = 8;
  } else if (isPalette) {
    dstBits = bps <= 8 ? 8 : 16;
  } else {
    dstBits = bps <= 8 ? 8 : bps <= 16 ? 16 : bps <= 32 ? 32 : 64;
  }
  const uint64_t maxDst = dstBits == 8 ? 255ull : dstBits == 16 ? 65535ull
    : dstBits == 32 ? 4294967295ull : ~uint64_t{0};
  const bool isBoolGray = isGray && bps == 1;

  // YCbCr via libtiff RGBA conversion
  if (isYCbCr) {
    std::vector<uint32_t> raster(size_t(width) * height);
    if (!TIFFReadRGBAImageOriented(t, width, height, raster.data(), ORIENTATION_TOPLEFT, 0)) {
      err = "TIFFReadRGBAImageOriented failed";
      return false;
    }
    netpbm::Image<netpbm::RGB8> img;
    img.width = static_cast<int>(width);
    img.height = static_cast<int>(height);
    img.maxval = 255;
    img.pixels.resize(raster.size());
    for (size_t i = 0; i < raster.size(); ++i) {
      const uint32_t p = raster[i];
      img.pixels[i].r = static_cast<uint8_t>(p & 0xff);
      img.pixels[i].g = static_cast<uint8_t>((p >> 8) & 0xff);
      img.pixels[i].b = static_cast<uint8_t>((p >> 16) & 0xff);
    }
    try {
      netpbm::write<netpbm::RGB8>(outPath.string(), img);
    } catch (const std::exception& e) {
      err = e.what();
      return false;
    }
    return true;
  }

  const uint32_t outChannels = isGray ? 1 : 3;
  std::vector<uint64_t> out;
  out.assign(size_t(width) * height * outChannels, 0);

  const uint32_t sppInRect = planar == 2 ? 1 : spp;
  const uint32_t planes = planar == 2 ? spp : 1;
  const bool tiled = TIFFIsTiled(t) != 0;

  auto transformPixel = [&](uint32_t x, uint32_t y, uint32_t planeOrChan,
                            uint64_t v, uint32_t dstChan) {
    // planeOrChan unused except palette/gray handled by caller via dstChan
    (void)planeOrChan;
    const size_t idx = (size_t(y) * width + x) * outChannels + dstChan;
    if (isPalette) {
      const uint64_t numColors = uint64_t{1} << bps;
      if (v >= numColors) {
        err = "palette index out of range";
        return false;
      }
      const uint32_t shift = uint32_t(16 - dstBits);
      const uint16_t* tables[3] = {cmapR, cmapG, cmapB};
      out[idx] = uint64_t(tables[dstChan][v] >> shift);
      return true;
    }
    uint64_t scaled = scaleValue(v, bps, isBoolGray ? 255ull : maxDst);
    if (isGray && photometric == 0) {
      scaled = (~scaled) & (isBoolGray ? 255ull : maxDst);
    }
    out[idx] = scaled;
    return true;
  };

  if (tiled) {
    uint32_t tileW = 0, tileH = 0;
    if (!getU32(t, TIFFTAG_TILEWIDTH, tileW) || !getU32(t, TIFFTAG_TILELENGTH, tileH) ||
        tileW == 0 || tileH == 0) {
      err = "tiled image missing TileWidth/TileLength";
      return false;
    }
    const tmsize_t tileSize = TIFFTileSize(t);
    if (tileSize <= 0) {
      err = "TIFFTileSize <= 0";
      return false;
    }
    std::vector<uint8_t> buf(static_cast<size_t>(tileSize));
    const uint32_t tilesAcross = (width + tileW - 1) / tileW;
    const uint32_t tilesDown = (height + tileH - 1) / tileH;
    for (uint32_t plane = 0; plane < planes; ++plane) {
      for (uint32_t ty = 0; ty < tilesDown; ++ty) {
        for (uint32_t tx = 0; tx < tilesAcross; ++tx) {
          const uint32_t dstX0 = tx * tileW;
          const uint32_t dstY0 = ty * tileH;
          const uint32_t tile = TIFFComputeTile(t, dstX0, dstY0, 0, plane);
          const tmsize_t read = TIFFReadEncodedTile(t, tile, buf.data(), tileSize);
          if (read != tileSize) {
            err = "TIFFReadEncodedTile short read for tile " + std::to_string(tile) +
                  ": got " + std::to_string(read) + " of " + std::to_string(tileSize) + " bytes";
            return false;
          }
          const uint32_t visW = std::min(tileW, width - dstX0);
          const uint32_t visH = std::min(tileH, height - dstY0);
          for (uint32_t ly = 0; ly < visH; ++ly) {
            for (uint32_t lx = 0; lx < visW; ++lx) {
              if (isPalette) {
                const uint64_t v = readSample(buf.data(), ly, tileW, sppInRect, bps,
                                              lx * sppInRect, fillOrder);
                for (uint32_t c = 0; c < 3; ++c) {
                  if (!transformPixel(dstX0 + lx, dstY0 + ly, c, v, c)) return false;
                }
              } else if (planar == 2) {
                const uint64_t v = readSample(buf.data(), ly, tileW, sppInRect, bps, lx, fillOrder);
                if (!transformPixel(dstX0 + lx, dstY0 + ly, plane, v, plane)) return false;
              } else {
                for (uint32_t c = 0; c < sppInRect; ++c) {
                  const uint64_t v = readSample(buf.data(), ly, tileW, sppInRect, bps,
                                                lx * sppInRect + c, fillOrder);
                  if (!transformPixel(dstX0 + lx, dstY0 + ly, c, v, outChannels == 1 ? 0 : c)) return false;
                }
              }
            }
          }
        }
      }
    }
  } else {
    uint32_t rowsPerStrip = 0;
    if (!getU32(t, TIFFTAG_ROWSPERSTRIP, rowsPerStrip) || rowsPerStrip == 0 ||
        rowsPerStrip == 0xffffffffu) {
      rowsPerStrip = height;
    }
    const tmsize_t stripSize = TIFFStripSize(t);
    if (stripSize <= 0) {
      err = "TIFFStripSize <= 0";
      return false;
    }
    std::vector<uint8_t> buf(static_cast<size_t>(stripSize));
    const uint32_t stripsPerPlane = (height + rowsPerStrip - 1) / rowsPerStrip;
    const uint32_t rectW = width;
    for (uint32_t plane = 0; plane < planes; ++plane) {
      for (uint32_t sy = 0; sy < stripsPerPlane; ++sy) {
        const uint32_t dstY0 = sy * rowsPerStrip;
        const uint32_t strip = TIFFComputeStrip(t, dstY0, plane);
        const uint32_t visH = std::min(rowsPerStrip, height - dstY0);
        std::fill(buf.begin(), buf.end(), 0);
        const tmsize_t read = TIFFReadEncodedStrip(t, strip, buf.data(), stripSize);
        const tmsize_t expectedRead =
            tmsize_t(visH) * tmsize_t(TIFFScanlineSize64(t));
        if (read != expectedRead) {
          err = "TIFFReadEncodedStrip short read for strip " + std::to_string(strip) +
                ": got " + std::to_string(read) + " of " + std::to_string(expectedRead) + " bytes";
          return false;
        }
        for (uint32_t ly = 0; ly < visH; ++ly) {
          for (uint32_t lx = 0; lx < width; ++lx) {
            if (isPalette) {
              const uint64_t v = readSample(buf.data(), ly, rectW, sppInRect, bps,
                                            lx * sppInRect, fillOrder);
              for (uint32_t c = 0; c < 3; ++c) {
                if (!transformPixel(lx, dstY0 + ly, c, v, c)) return false;
              }
            } else if (planar == 2) {
              const uint64_t v = readSample(buf.data(), ly, rectW, sppInRect, bps, lx, fillOrder);
              if (!transformPixel(lx, dstY0 + ly, plane, v, plane)) return false;
            } else {
              for (uint32_t c = 0; c < sppInRect; ++c) {
                const uint64_t v = readSample(buf.data(), ly, rectW, sppInRect, bps,
                                              lx * sppInRect + c, fillOrder);
                if (!transformPixel(lx, dstY0 + ly, c, v, outChannels == 1 ? 0 : c)) return false;
              }
            }
          }
        }
      }
    }
  }

  try {
    if (isBoolGray) {
      // Manual P1: no maxval line. 1 = black iff scaled/inverted value == 0.
      std::ofstream file(outPath.string());
      if (!file) {
        err = "cannot open output";
        return false;
      }
      file << "P1\n" << width << " " << height << "\n";
      for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
          if (x) file << ' ';
          file << (out[size_t(y) * width + x] == 0 ? 1 : 0);
        }
        file << "\n";
      }
      if (!file) {
        err = "write failed";
        return false;
      }
    } else if (isGray) {
      if (dstBits == 8) writeGray<uint8_t>(outPath.string(), width, height, out);
      else if (dstBits == 16) writeGray<uint16_t>(outPath.string(), width, height, out);
      else if (dstBits == 32) writeGray<uint32_t>(outPath.string(), width, height, out);
      else writeGray<uint64_t>(outPath.string(), width, height, out);
    } else {
      if (dstBits == 8) writeRgb<uint8_t>(outPath.string(), width, height, out);
      else if (dstBits == 16) writeRgb<uint16_t>(outPath.string(), width, height, out);
      else if (dstBits == 32) writeRgb<uint32_t>(outPath.string(), width, height, out);
      else writeRgb<uint64_t>(outPath.string(), width, height, out);
    }
  } catch (const std::exception& e) {
    err = e.what();
    return false;
  }
  return true;
}

std::string expectedReferenceName(const Row& row, const std::string& ext) {
  std::string name = stemOf(row.file);
  if (row.ifd != 0) name += "-ifd" + std::to_string(row.ifd);
  name += ext;
  return name;
}

// Extension is determined by photometric/bps; derive it without opening the
// file again in main by peeking tags is complex, so processRow's caller
// computes it via a lightweight TIFFOpen here.
std::string extensionForRow(const std::filesystem::path& testsDir, const Row& row) {
  const auto path = testsDir / "imagecodecs-samples" / "images" / "tiff" / row.file;
  TIFF* tifRaw = TIFFOpen(path.string().c_str(), "r");
  if (!tifRaw) return "";
  std::unique_ptr<TIFF, decltype(&TIFFClose)> tif(tifRaw, &TIFFClose);
  if (!TIFFSetDirectory(tifRaw, row.ifd)) return "";
  const uint16_t photometric = getU16(tifRaw, TIFFTAG_PHOTOMETRIC, 1);
  const uint16_t bps = getU16(tifRaw, TIFFTAG_BITSPERSAMPLE, 1);
  if ((photometric == 0 || photometric == 1) && bps == 1) return ".pbm";
  if (photometric == 0 || photometric == 1) return ".pgm";
  return ".ppm";
}

}  // namespace

int main(int argc, char* argv[]) {
  std::filesystem::path testsDir;
  std::string filter;
  if (argc > 1) testsDir = argv[1];
  else {
    testsDir = std::filesystem::path(__FILE__).parent_path();
    if (testsDir.empty()) testsDir = ".";
  }
  if (argc > 2) filter = argv[2];

  const auto manifestPath = testsDir / "imagecodecs-manifest.tsv";
  std::ifstream in(manifestPath.string());
  if (!in) {
    std::cerr << "error: cannot open manifest " << manifestPath << "\n";
    return 1;
  }
  std::vector<Row> rows;
  std::string line;
  bool first = true;
  while (std::getline(in, line)) {
    line = stripCR(line);
    if (first) {
      first = false;
      if (line.rfind("file\t", 0) == 0) continue;
    }
    if (line.empty()) continue;
    const auto cols = splitTabs(line);
    if (cols.size() != 7) {
      std::cerr << "error: malformed manifest line: " << line << "\n";
      return 1;
    }
    Row r;
    r.file = cols[0];
    try {
      r.ifd = std::stoi(cols[1]);
      r.ifdsTotal = std::stoi(cols[2]);
      r.selected = std::stoi(cols[4]);
    } catch (const std::exception&) {
      std::cerr << "error: malformed numeric field in manifest line: " << line << "\n";
      return 1;
    }
    r.result = cols[3];
    r.reference = cols[5];
    r.reason = cols[6];
    rows.push_back(std::move(r));
  }

  const auto outDir = testsDir / "reference_images" / "imagecodecs";
  std::error_code ec;
  std::filesystem::create_directories(outDir, ec);
  if (ec) {
    std::cerr << "error: cannot create " << outDir << ": " << ec.message() << "\n";
    return 1;
  }

  int errors = 0;
  int written = 0;
  int matched = 0;
  std::set<std::string> seenRefs;

  for (const auto& row : rows) {
    if (row.selected != 1) continue;
    if (!filter.empty() && row.file.find(filter) == std::string::npos) continue;
    ++matched;
    if (row.result != "supported") {
      std::cerr << "error: " << row.file << " IFD " << row.ifd
                << ": selected row is not supported (result=" << row.result << ")\n";
      ++errors;
      continue;
    }
    const std::string ext = extensionForRow(testsDir, row);
    if (ext.empty()) {
      std::cerr << "error: " << row.file << " IFD " << row.ifd
                << ": cannot open TIFF to determine reference extension\n";
      ++errors;
      continue;
    }
    const std::string expected = expectedReferenceName(row, ext);
    std::string outName = expected;
    if (row.reference != "-" && !row.reference.empty()) {
      if (row.reference != expected) {
        std::cerr << "error: " << row.file << " IFD " << row.ifd
                  << ": manifest reference '" << row.reference
                  << "' does not match derived name '" << expected << "'\n";
        ++errors;
        continue;
      }
      outName = row.reference;
    }
    if (!seenRefs.insert(outName).second) {
      std::cerr << "error: " << row.file << " IFD " << row.ifd
                << ": duplicate reference name '" << outName << "'\n";
      ++errors;
      continue;
    }
    std::string err;
    if (!processRow(testsDir, row, outName, err)) {
      std::cerr << "error: " << row.file << " IFD " << row.ifd << ": " << err << "\n";
      ++errors;
      continue;
    }
    ++written;
    std::cout << "Wrote reference image: " << (outDir / outName).string() << "\n";
  }

  std::cout << "Wrote " << written << " reference images, " << errors << " errors\n";
  if (errors != 0) return 1;
  if (!filter.empty() && matched == 0) {
    std::cerr << "error: filter matched no selected rows: " << filter << "\n";
    return 1;
  }
  return 0;
}
