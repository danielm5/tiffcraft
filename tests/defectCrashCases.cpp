// BSD 2-Clause License
// Copyright (c) 2026 Daniel Moreno
//
// Crash-only defect regression cases.
//
// Each case is compiled into its own executable (see tests/CMakeLists.txt) so
// that an out-of-bounds access, a SIGFPE, or a huge allocation fails only that
// case and leaves the rest of the suite running.
//
// Contract used by every case: after the defect is fixed the operation must
// reject the input with `std::runtime_error` (or, where noted, with
// `std::invalid_argument`).  The process then exits 0.  If the operation
// completes without rejecting the input the process exits 1.  If it crashes,
// the test runner records the crash as a failure.
//
// Which case is built is selected with one of the DEFECT_CRASH_CASE_* macros.

#include <tiffcraft/TiffCraft.hpp>

#include "defectTestUtils.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <sstream>
#include <string>
#include <vector>

using namespace TiffCraft;

#if defined(DEFECT_CRASH_CASE_unbounded_allocation)

// Global allocation interceptor for the TC-06 case.
//
// TC-06 is "a tiny file can request a multi-gigabyte allocation".  Actually
// asking for that much memory would be hostile to the test machine, so this
// executable caps every single allocation at 1 MiB.  Any larger request is
// remembered and answered with `std::bad_alloc`.  The test therefore observes
// that the allocation was attempted without ever committing real memory.
namespace {
  constexpr std::size_t kAllocationLimit = std::size_t{1} << 20;
}

bool gLargeAllocationAttempted = false;

void* operator new(std::size_t size) {
  if (size > kAllocationLimit) {
    gLargeAllocationAttempted = true;
    throw std::bad_alloc{};
  }
  if (size == 0) {
    size = 1;
  }
  if (void* ptr = std::malloc(size)) {
    return ptr;
  }
  throw std::bad_alloc{};
}

void* operator new[](std::size_t size) {
  return ::operator new(size);
}

void operator delete(void* ptr) noexcept {
  std::free(ptr);
}

void operator delete(void* ptr, std::size_t) noexcept {
  std::free(ptr);
}

void operator delete[](void* ptr) noexcept {
  std::free(ptr);
}

void operator delete[](void* ptr, std::size_t) noexcept {
  std::free(ptr);
}

#endif

namespace {

#if defined(DEFECT_CRASH_CASE_entry_overflow)

  // TC-01: Entry::bytes() is computed in uint32_t and overflows.
  //
  // The single RATIONAL entry declares count = 0x20000001.  Multiplying by
  // the 8-byte RATIONAL size wraps to 8, so Entry::read allocates an 8-byte
  // value buffer but swapArray still iterates over 0x20000001 elements.
  //
  // Expected after fix: Entry::read detects the overflow and throws
  // std::runtime_error.  Current behaviour: out-of-bounds read/write in
  // swapArray.
  void run() {
    std::string tiff;
    defect::put16(tiff, 0x4949); // "II"
    defect::put16(tiff, 42);
    defect::put32(tiff, 8);      // first IFD offset

    defect::put16(tiff, 1);      // one entry
    defect::put16(tiff, 0x011A); // XResolution
    defect::put16(tiff, 5);      // RATIONAL
    defect::put32(tiff, 0x20000001u); // count
    defect::put32(tiff, 26);     // value offset, just after the IFD
    defect::put32(tiff, 0);      // next IFD offset

    for (int i = 0; i < 8; ++i) {
      tiff.push_back(static_cast<char>(i));
    }

    std::stringstream stream(tiff);
    const TiffImage image = TiffImage::read(stream);
    (void)image;
  }

#elif defined(DEFECT_CRASH_CASE_copy_rectangle)

  // TC-03: copyRectangle only checks `src >= srcEnd` once per row.
  //
  // A 16-sample row is requested from an 8-byte buffer with stride 8.  The
  // inner sample loop reads past the end of the vector.
  //
  // Expected after fix: copyRectangle rejects the undersized rectangle data
  // with std::runtime_error.  Current behaviour: heap over-read (and the call
  // returns successfully when memory happens to be readable).
  void run() {
    std::vector<std::byte> rectData(8, std::byte{0});
    Image image = Image::make<std::uint8_t>(16, 1, 1);
    auto identity = [](std::uint8_t value) { return value; };

    TiffExporter::copyRectangle<std::uint8_t, std::uint8_t>(
      rectData,       // source pixel data
      RectSize{ 16, 1 },
      1,              // channels
      8,              // stride (too small for 16 samples)
      8,              // bits per sample
      true,           // host byte order
      image,
      0, 0, 0,        // dst plane, x, y
      identity);
  }

#elif defined(DEFECT_CRASH_CASE_image_make_overflow)

  // TC-04: Image::make computes the allocation size with int arithmetic.
  //
  // 65536 * 65536 * 3 overflows int.  On the current code the resulting vector
  // is empty or tiny while the image is later written using the unreduced
  // dimensions, which is a heap overflow.
  //
  // Expected after fix: Image::make detects the overflow and throws
  // std::runtime_error before allocating.  Current behaviour: overflow
  // (undefined behaviour), a wrong-sized or empty buffer, or bad_alloc.
  void run() {
    const Image image = Image::make<std::uint8_t>(65536, 65536, 3);
    const std::uint64_t expected = 65536ull * 65536ull * 3ull;
    if (image.dataSize() != expected) {
      // No exception, but the result is wrong: report the defect.
      std::cerr << "Image::make returned " << image.dataSize()
                << " bytes, expected " << expected << "\n";
      std::exit(1);
    }
  }

#elif defined(DEFECT_CRASH_CASE_zero_width)

  // TC-05: zero image/tile dimensions caused a division by zero.
  //
  // getRectSize returns a zero tile width when ImageWidth is zero (the tile
  // width defaults to the image width).  copyImageData then evaluated
  // roundUpDiv(0, 0).
  //
  // Expected after fix: the operation completes without crashing.  The
  // intentional current behaviour is to accept zero-sized images and produce
  // an empty result (see CHANGELOG: "Zero-sized images ... export as empty
  // images instead"), so an empty image is the accepted outcome here.
  void run() {
    const std::string tiff = defect::buildTiff({
      defect::shortField(0x0100, { 0 }), // ImageWidth = 0
      defect::shortField(0x0101, { 1 }), // ImageLength
      defect::shortField(0x0102, { 8 }), // BitsPerSample
      defect::shortField(0x0103, { 1 }), // Compression = none
      defect::shortField(0x0106, { 1 }), // Photometric = BlackIsZero
      defect::longField (0x0111, { }),   // StripOffsets (generated)
      defect::shortField(0x0115, { 1 }), // SamplesPerPixel
      defect::shortField(0x0116, { 1 }), // RowsPerStrip
      defect::longField (0x0117, { }),   // StripByteCounts (generated)
    }, {
      defect::bytes({ 0 }),
    });

    std::stringstream stream(tiff);
    TiffExporterAny exporter;
    load(stream, std::ref(exporter), LoadParams{ .ifdIndex = uint16_t{0} });
    if (exporter.image().isEmpty()) {
      std::exit(0); // accepted as an empty image, no crash
    }
    std::cerr << "defect present: zero-width image produced non-empty output\n";
    std::exit(1);
  }

#elif defined(DEFECT_CRASH_CASE_tagvalue_empty)

  // TC-07: TagValue::value() indexes without a bounds check.
  //
  // BitsPerSample accepts an empty container (its constructor loops over the
  // values and so performs no validation), after which value() reads index 0
  // of an empty vector.
  //
  // Expected after fix: value() throws std::runtime_error for an out-of-range
  // index.  Current behaviour: out-of-bounds read of the vector storage.
  void run() {
    BitsPerSample bitsPerSample(std::vector<std::uint16_t>{});
    const int value = bitsPerSample.value();
    std::cerr << "BitsPerSample::value() returned " << value
              << " for an empty container\n";
    std::exit(1);
  }

#elif defined(DEFECT_CRASH_CASE_unbounded_allocation)

  // TC-06: per-strip allocation trusts StripByteCounts.
  //
  // The file is 123 bytes long but declares a single strip with
  // StripByteCounts = 16 MiB.  `readImageStrips` calls
  // `imageData.emplace_back(byteCount)` before checking the offset/count
  // against the stream, so a tiny file can request an arbitrarily large
  // allocation (up to 4 GiB per strip).
  //
  // This executable replaces global `operator new` with a 1 MiB cap, so the
  // real allocation is never performed; a request above the cap is recorded
  // and throws `std::bad_alloc`.
  //
  // Expected after fix: the strip is rejected with `std::runtime_error`
  // before the allocation is attempted.  Current behaviour: a large
  // allocation is attempted, which main() reports as the defect.
  void run() {
    constexpr std::uint32_t stripOffset = 8 + 2 + 9 * 12 + 4; // 122
    constexpr std::uint32_t stripByteCount = 0x01000000u;     // 16 MiB

    std::string tiff;
    defect::put16(tiff, 0x4949); // "II"
    defect::put16(tiff, 42);
    defect::put32(tiff, 8);      // first IFD offset

    defect::put16(tiff, 9);      // nine entries
    auto entry = [&](std::uint16_t tag, std::uint16_t type,
                     std::uint32_t count, std::uint32_t value) {
      defect::put16(tiff, tag);
      defect::put16(tiff, type);
      defect::put32(tiff, count);
      defect::put32(tiff, value);
    };
    entry(0x0100, 3, 1, 1);                // ImageWidth = 1
    entry(0x0101, 3, 1, 1);                // ImageLength = 1
    entry(0x0102, 3, 1, 8);                // BitsPerSample = 8
    entry(0x0103, 3, 1, 1);                // Compression = none
    entry(0x0106, 3, 1, 1);                // Photometric = BlackIsZero
    entry(0x0111, 4, 1, stripOffset);      // StripOffsets
    entry(0x0115, 3, 1, 1);                // SamplesPerPixel = 1
    entry(0x0116, 3, 1, 1);                // RowsPerStrip = 1
    entry(0x0117, 4, 1, stripByteCount);   // StripByteCounts (bogus)
    defect::put32(tiff, 0);                // next IFD offset

    tiff.push_back('\0'); // the single real data byte at stripOffset

    std::stringstream stream(tiff);
    load(stream, [](const TiffImage::Header&, const TiffImage::IFD&,
                    TiffImage::ImageData) {});
  }

#else
#  error "No DEFECT_CRASH_CASE_* macro was defined"
#endif

} // namespace

int main() {
  try {
    run();
  }
  catch (const std::invalid_argument& ex) {
#if defined(DEFECT_CRASH_CASE_unbounded_allocation)
    if (gLargeAllocationAttempted) {
      std::cerr << "defect present: oversized allocation was attempted before "
                   "rejecting the input\n";
      return 1;
    }
#endif
    std::cout << "rejected with invalid_argument: " << ex.what() << "\n";
    return 0;
  }
  catch (const std::runtime_error& ex) {
#if defined(DEFECT_CRASH_CASE_unbounded_allocation)
    if (gLargeAllocationAttempted) {
      std::cerr << "defect present: oversized allocation was attempted before "
                   "rejecting the input\n";
      return 1;
    }
#endif
    std::cout << "rejected with runtime_error: " << ex.what() << "\n";
    return 0;
  }
  catch (const std::bad_alloc&) {
#if defined(DEFECT_CRASH_CASE_unbounded_allocation)
    if (gLargeAllocationAttempted) {
      std::cerr << "defect present: oversized allocation was attempted before "
                   "rejecting the input\n";
      return 1;
    }
#endif
    std::cerr << "wrong exception type (expected runtime_error): bad_alloc\n";
    return 1;
  }
  catch (const std::exception& ex) {
    std::cerr << "wrong exception type (expected runtime_error): "
              << ex.what() << "\n";
    return 1;
  }

  std::cerr << "defect present: operation completed without rejecting input\n";
  return 1;
}
