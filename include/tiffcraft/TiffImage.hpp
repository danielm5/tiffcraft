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
// TiffImage.hpp
// =============
// This file contains the TiffImage class and related functionality. This class
// holds TIFF image metadata and provides access to the image structure and
// pixel data. No functionality for manipulating or interpreting the image data
// is provided here.
//
// A program like the following could be used for loading a TIFF image with your
// custom processing:
//
//     #include <tiffcraft/TiffImage.hpp>
//     #include <iostream>
//
//     int main() {
//       TiffCraft::load("image.tiff",
//         [](const TiffCraft::TiffImage::Header& header,
//            const TiffCraft::TiffImage::IFD& ifd,
//            TiffCraft::TiffImage::ImageData imageData) {
//           std::cout << "Loaded IFD with " << ifd.entries().size()
//                     << " entries." << std::endl;
//           std::cout << "Image data size: " << imageData.size() << std::endl;
//
//           // Add your own image processing code here
//
//         });
//
//       return 0;
//     }
//

#pragma once

#include <type_traits>
#include <functional>
#include <stdexcept>
#include <algorithm>
#include <optional>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <cassert>
#include <utility>
#include <memory>
#include <ranges>
#include <string>
#include <vector>
#include <span>
#include <map>
#include <set>
#include <bit>

#if defined(__has_include)
#  if __has_include(<stdckdint.h>)
#    include <stdckdint.h>
#  endif
#endif

// Whether the C23 checked integer operations are available.
#if (defined(__cpp_lib_stdckdint_h) && __cpp_lib_stdckdint_h >= 202311L) \
    || (defined(__STDC_VERSION_STDCKDINT_H__) && __STDC_VERSION_STDCKDINT_H__ >= 202311L)
#  define TIFFCRAFT_HAS_STDCKDINT 1
#else
#  define TIFFCRAFT_HAS_STDCKDINT 0
#endif

#if defined(_MSC_VER) && defined(_M_X64) && !defined(__SIZEOF_INT128__)
# include <intrin.h>
# pragma intrinsic(_umul128)
# pragma intrinsic(_udiv128)
#endif

namespace TiffCraft {

  // TiffCraft version
  constexpr int MAJOR_VERSION = 0;
  constexpr int MINOR_VERSION = 2;
  constexpr int PATCH_VERSION = 0;

  inline std::string version() {
    return std::to_string(MAJOR_VERSION)
      + "." + std::to_string(MINOR_VERSION)
      + "." + std::to_string(PATCH_VERSION);
  }

  // TIFF known tags
  // ===============
  // The enum provides a list of known TIFF tags for easy access and display.
  // Those tags not included in this list can still be accessed by their
  // numerical value.
  enum class Tag : uint16_t {
    // Image File Directory (IFD) tags
    Null = 0x0000, // Not a real tag, used for padding or as a placeholder
    NewSubfileType = 0x00FE,
    SubfileType = 0x00FF,
    ImageWidth = 0x0100,
    ImageLength = 0x0101,
    BitsPerSample = 0x0102,
    Compression = 0x0103,
    PhotometricInterpretation = 0x0106,
    Thresholding = 0x0107,
    FillOrder = 0x010A,
    DocumentName = 0x010D,
    ImageDescription = 0x010E,
    Make = 0x010F,
    Model = 0x0110,
    StripOffsets = 0x0111,
    Orientation = 0x0112,
    SamplesPerPixel = 0x0115,
    RowsPerStrip = 0x0116,
    StripByteCounts = 0x0117,
    MinSampleValue = 0x0118,
    MaxSampleValue = 0x0119,
    XResolution = 0x011A,
    YResolution = 0x011B,
    PlanarConfiguration = 0x011C,
    PageName = 0x011D,
    ResolutionUnit = 0x0128,
    PageNumber = 0x0129,
    Software = 0x0131,
    DateTime = 0x0132,
    Artist = 0x013B,
    ColorMap = 0x0140,
    HalftoneHints = 0x0141,
    TileWidth = 0x0142,
    TileLength = 0x0143,
    TileOffsets = 0x0144,
    TileByteCounts = 0x0145,
    SampleFormat = 0x0153,
    YCbCrCoefficients = 0x211,
    YCbCrSubSampling = 0x212,
    YCbCrPositioning = 0x213,
    ReferenceBlackWhite = 0x0214,
  };

  template <typename T>
  struct RationalT {
    T numerator;
    T denominator;
  };

  template <typename>
  struct is_rational : std::false_type {};

  template <typename U>
  struct is_rational<RationalT<U>> : std::true_type {};

  template <typename T>
  constexpr bool is_rational_v = is_rational<T>::value;

  using Rational = RationalT<uint32_t>;
  static_assert(sizeof(Rational) == 8, "Rational must be 8 bytes");

  using SRational = RationalT<int32_t>;
  static_assert(sizeof(SRational) == 8, "SRational must be 8 bytes");

  // TIFF data types
  // ===============
  // 1 = BYTE 8-bit unsigned integer.
  // 2 = ASCII 8-bit byte that contains a 7-bit ASCII code; the last byte
  //     must be NUL (binary zero).
  // 3 = SHORT 16-bit (2-byte) unsigned integer.
  // 4 = LONG 32-bit (4-byte) unsigned integer.
  // 5 = RATIONAL Two LONGs: the first represents the numerator of a
  //     fraction; the second, the denominator.
  // 6 = SBYTE An 8-bit signed (twos-complement) integer.
  // 7 = UNDEFINED An 8-bit byte that may contain anything, depending on
  //     the definition of the field.
  // 8 = SSHORT A 16-bit (2-byte) signed (twos-complement) integer.
  // 9 = SLONG A 32-bit (4-byte) signed (twos-complement) integer.
  // 10 = SRATIONAL Two SLONG’s: the first represents the numerator of a
  //      fraction, the second the denominator.
  // 11 = FLOAT Single precision (4-byte) IEEE format.
  // 12 = DOUBLE Double precision (8-byte) IEEE format
  enum class Type : uint16_t {
    BYTE = 1,
    ASCII = 2,
    SHORT = 3,
    LONG = 4,
    RATIONAL = 5,
    SBYTE = 6,
    UNDEFINED = 7,
    SSHORT = 8,
    SLONG = 9,
    SRATIONAL = 10,
    FLOAT = 11,
    DOUBLE = 12
  };

  template <Type type> struct TypeTraits;
  template <> struct TypeTraits<Type::BYTE> { using type = uint8_t; };
  template <> struct TypeTraits<Type::ASCII> { using type = char; };
  template <> struct TypeTraits<Type::SHORT> { using type = uint16_t; };
  template <> struct TypeTraits<Type::LONG> { using type = uint32_t; };
  template <> struct TypeTraits<Type::RATIONAL> { using type = Rational; };
  template <> struct TypeTraits<Type::SBYTE> { using type = int8_t; };
  template <> struct TypeTraits<Type::UNDEFINED> { using type = std::byte; };
  template <> struct TypeTraits<Type::SSHORT> { using type = int16_t; };
  template <> struct TypeTraits<Type::SLONG> { using type = int32_t; };
  template <> struct TypeTraits<Type::SRATIONAL> { using type = SRational; };
  template <> struct TypeTraits<Type::FLOAT> { using type = float; };
  template <> struct TypeTraits<Type::DOUBLE> { using type = double; };

  template <Type type> using TypeTraits_t = typename TypeTraits<type>::type;

  template <typename F>
  decltype(auto) dispatchType(Type type, F&& f) {
    switch (type) {
      case Type::BYTE:      return f.template operator()<Type::BYTE>();
      case Type::ASCII:     return f.template operator()<Type::ASCII>();
      case Type::SHORT:     return f.template operator()<Type::SHORT>();
      case Type::LONG:      return f.template operator()<Type::LONG>();
      case Type::RATIONAL:  return f.template operator()<Type::RATIONAL>();
      case Type::SBYTE:     return f.template operator()<Type::SBYTE>();
      case Type::UNDEFINED: return f.template operator()<Type::UNDEFINED>();
      case Type::SSHORT:    return f.template operator()<Type::SSHORT>();
      case Type::SLONG:     return f.template operator()<Type::SLONG>();
      case Type::SRATIONAL: return f.template operator()<Type::SRATIONAL>();
      case Type::FLOAT:     return f.template operator()<Type::FLOAT>();
      case Type::DOUBLE:    return f.template operator()<Type::DOUBLE>();
      default:
        throw std::runtime_error("Unknown TIFF entry type");
    }
  }

  //! \brief Return the number of bytes for a single value of the given TIFF type.
  //! \param[in] type The TIFF entry type.
  //! \return The number of bytes for a single value of the given type.
  inline uint32_t typeBytes(Type type) {
    return dispatchType(type, []<Type type>() -> uint32_t {
      return sizeof(TypeTraits_t<type>);
    });
  }

  //! \brief Check if the given C++ type corresponds to the given TIFF type.
  //! \tparam T The C++ type to check.
  //! \param[in] type The TIFF entry type.
  //! \return true if the C++ type corresponds to the TIFF type, false otherwise.
  template <typename T>
  bool match(Type type) {
    return dispatchType(type, []<Type type>() -> bool {
      return std::is_same_v<T, TypeTraits_t<type>>;
    });
  }

#if defined(__SIZEOF_INT128__)
  //! \brief A 128-bit unsigned integer type (compiler-provided where available).
  using uint128_t = unsigned __int128;
#else
  //! \brief A portable implementation of a 128-bit unsigned integer type.
  struct uint128_t {
    uint64_t low;
    uint64_t high;

    //! \brief Default constructor for uint128_t.
    constexpr uint128_t() noexcept : low{}, high{} {}

    //! \brief Construct a uint128_t from a 64-bit unsigned integer.
    constexpr uint128_t(uint64_t u64) noexcept : low{u64}, high{0} {}

    //! \brief Convert a uint128_t to a 64-bit unsigned integer, truncating
    //!        any bits above the low 64.
    explicit constexpr operator uint64_t() const noexcept {
      return low;
    }

    uint128_t operator*(uint64_t other) const noexcept {
#if defined(_MSC_VER) && defined(_M_X64)
      uint128_t result;
      result.low = _umul128(low, other, &result.high);
      result.high += high * other;
      return result;
#else
      return multiplyBy64_portable(other);
#endif
    }

    //! \brief Divide by a 64-bit value. \p other must be nonzero.
     uint128_t operator/(uint64_t other) const noexcept {
#if defined(_MSC_VER) && defined(_M_X64)
      uint128_t result;
      uint64_t remainder;
      if (high < other) {
        result.low = _udiv128(high, low, other, &remainder);
        result.high = 0;
      } else {
        result.high = high / other;
        remainder = high % other;
        result.low = _udiv128(remainder, low, other, &remainder);
      }
      return result;
#else
      return divideBy64_portable(other);
#endif
    }

    uint128_t multiplyBy64_portable(uint64_t other) const noexcept {
      const uint64_t a0 = static_cast<uint32_t>(low);
      const uint64_t a1 = low >> 32;
      const uint64_t b0 = static_cast<uint32_t>(other);
      const uint64_t b1 = other >> 32;

      const uint64_t p00 = a0 * b0;
      const uint64_t p01 = a0 * b1;
      const uint64_t p10 = a1 * b0;
      const uint64_t p11 = a1 * b1;

      const uint64_t middle =
          (p00 >> 32) +
          static_cast<uint32_t>(p01) +
          static_cast<uint32_t>(p10);

      uint128_t result;
      result.low = (middle << 32) | static_cast<uint32_t>(p00);
      result.high = p11 + (p01 >> 32) + (p10 >> 32) + (middle >> 32)
                  + high * other;

      return result;
    }

    //! \brief Portable division by a 64-bit value. \p other must be nonzero.
    uint128_t divideBy64_portable(uint64_t other) const noexcept {
      uint128_t result{};

      if ((other >> 32) == 0) {
        const uint32_t divisor = static_cast<uint32_t>(other);
        uint64_t remainder = high;
        result.high = remainder / divisor;
        remainder = ((remainder % divisor) << 32) | (low >> 32);
        result.low = remainder / divisor;
        remainder = ((remainder % divisor) << 32) | static_cast<uint32_t>(low);
        result.low = (result.low << 32) | (remainder / divisor);
        return result;
      }

      // Divide the high limb with a single 64-bit division, leaving a
      // remainder smaller than the divisor; the remaining quotient fits
      // in 64 bits, so the bit loop runs over the low limb alone.
      uint64_t remainder;
      if (high < other) {
        remainder = high;
      } else {
        result.high = high / other;
        remainder = high % other;
      }

      uint64_t quotientLow = 0;
      for (int bit = 63; bit >= 0; --bit) {
        const uint64_t nextBit = (low >> bit) & 1;
        const uint64_t carry = remainder >> 63;
        remainder = (remainder << 1) | nextBit;
        bool subtract;
        if (carry != 0) {
          remainder -= other;
          subtract = true;
        } else {
          subtract = remainder >= other;
          if (subtract) {
            remainder -= other;
          }
        }
        if (subtract) {
          quotientLow |= uint64_t{1} << bit;
        }
      }
      result.low = quotientLow;

      return result;
    }
  };
#endif

  //! \brief Safely cast a value from one type to another, throwing an exception
  //!        if the value cannot be represented in the destination type.
  //! \tparam To The destination type.
  //! \tparam From The source type.
  //! \param[in] value The value to cast.
  //! \return The value cast to the destination type.
  //! \throw std::overflow_error if the value cannot be represented in the
  //!        destination type.
  template <typename To, typename From>
    requires std::is_integral_v<From>
          && (std::is_integral_v<To> || std::is_floating_point_v<To>)
  To checkedCast(From value) {
    if constexpr (std::is_floating_point_v<To>) {
      static_assert(std::numeric_limits<To>::radix == 2);

      if constexpr (std::is_same_v<From, bool>) {
        return static_cast<To>(value);
      } else {
        using U = std::make_unsigned_t<From>;

        U magnitude = static_cast<U>(value);
        if constexpr (std::is_signed_v<From>) {
          if (value < 0) {
            magnitude = U{0} - magnitude;
          }
        }

        if (magnitude != 0 &&
            std::bit_width(magnitude) - std::countr_zero(magnitude) >
              std::numeric_limits<To>::digits) {
          throw std::overflow_error{"precision loss"};
        }

        return static_cast<To>(value);
      }
    } else {
      if constexpr (std::is_same_v<To, bool>) {
        // std::in_range does not accept bool, so check the only two
        // representable values explicitly.
        if (value != 0 && value != 1) {
          throw std::overflow_error{"integer overflow"};
        }
        return value != 0;
      } else {
        if (!std::in_range<To>(value)) {
          throw std::overflow_error{"integer overflow"};
        }

        return static_cast<To>(value);
      }
    }
  }

  //! \brief Integer types supported by the checked arithmetic helpers.
  //!
  //! Excludes `bool` and the character types other than signed/unsigned char,
  //! matching the types accepted by C23 `<stdckdint.h>`.
  template <typename T>
  concept checked_integer = std::is_integral_v<T>
    && !std::is_same_v<std::remove_cv_t<T>, bool>
    && !std::is_same_v<std::remove_cv_t<T>, char>
    && !std::is_same_v<std::remove_cv_t<T>, wchar_t>
    && !std::is_same_v<std::remove_cv_t<T>, char8_t>
    && !std::is_same_v<std::remove_cv_t<T>, char16_t>
    && !std::is_same_v<std::remove_cv_t<T>, char32_t>;

#if !TIFFCRAFT_HAS_STDCKDINT

  //! \brief Add two integers, checking for overflow without throwing.
  //! \tparam T The integer type of the result.
  //! \tparam A The integer type of the first operand.
  //! \tparam B The integer type of the second operand.
  //! \param[out] result Receives the sum when it fits in T; the stored value
  //!             is unspecified if the addition overflows.
  //! \param[in] a The first integer.
  //! \param[in] b The second integer.
  //! \return true if the sum cannot be represented in T, false otherwise.
  template <typename T, typename A, typename B>
    requires checked_integer<T> && checked_integer<A> && checked_integer<B>
  bool ckd_add_portable(T& result, A a, B b) noexcept {
    using U = std::uintmax_t;

    // Convert to signed magnitude without overflowing.
    const auto magnitude = []<typename I>(I value) -> U {
      using V = std::make_unsigned_t<I>;
      const V v = static_cast<V>(value);
      if constexpr (std::is_signed_v<I>) {
        return value < 0 ? static_cast<U>(static_cast<V>(V{0} - v))
                         : static_cast<U>(v);
      } else {
        return static_cast<U>(v);
      }
    };

    const bool aNegative = std::is_signed_v<A> && a < 0;
    const bool bNegative = std::is_signed_v<B> && b < 0;

    const U ma = magnitude(a);
    const U mb = magnitude(b);

    U sum;
    bool negative;

    if (aNegative == bNegative) {
      // Same signs: add magnitudes.
      if (ma > std::numeric_limits<U>::max() - mb) { return true; }
      sum = ma + mb;
      negative = aNegative;
    } else {
      // Opposite signs: subtract magnitudes.
      if (ma >= mb) {
        sum = ma - mb;
        negative = aNegative;
      } else {
        sum = mb - ma;
        negative = bNegative;
      }
    }

    if constexpr (std::is_unsigned_v<T>) {
      if (negative && sum != 0) { return true; }
      if (sum > static_cast<U>(std::numeric_limits<T>::max())) { return true; }

      result = static_cast<T>(sum);
    } else {
      const U positiveLimit = static_cast<U>(std::numeric_limits<T>::max());
      const U negativeLimit = magnitude(std::numeric_limits<T>::lowest());

      if (negative) {
        if (sum > negativeLimit) { return true; }
        if (sum == negativeLimit) {
          result = std::numeric_limits<T>::lowest();
        } else {
          result = static_cast<T>(-static_cast<T>(sum));
        }
      } else {
        if (sum > positiveLimit) { return true; }
        result = static_cast<T>(sum);
      }
    }

    return false;
  }

  //! \brief Multiply two integers, checking for overflow without throwing.
  //! \tparam T The integer type of the result.
  //! \tparam A The integer type of the first operand.
  //! \tparam B The integer type of the second operand.
  //! \param[out] result Receives the product when it fits in T; the stored
  //!             value is unspecified if the multiplication overflows.
  //! \param[in] a The first integer.
  //! \param[in] b The second integer.
  //! \return true if the product cannot be represented in T, false otherwise.
  template <typename T, typename A, typename B>
    requires checked_integer<T> && checked_integer<A> && checked_integer<B>
  bool ckd_mul_portable(T& result, A a, B b) noexcept {
    auto magnitude = []<typename I>(I value) -> std::uintmax_t {
      using U = std::make_unsigned_t<I>;
      const U u = static_cast<U>(value);
      if constexpr (std::is_signed_v<I>) {
        return value < 0 ? static_cast<std::uintmax_t>(static_cast<U>(U{0} - u))
                         : static_cast<std::uintmax_t>(u);
      } else {
        return static_cast<std::uintmax_t>(u);
      }
    };
    const auto ma = magnitude(a);
    const auto mb = magnitude(b);

    const bool negative =
        ma != 0 && mb != 0 &&
        ((std::is_signed_v<A> && a < 0) !=
         (std::is_signed_v<B> && b < 0));

    if constexpr (std::is_unsigned_v<T>) {
      if (negative) {return true; }
    }

    const std::uintmax_t limit = [&] {
      if constexpr (std::is_signed_v<T>) {
        return negative
          ? magnitude(std::numeric_limits<T>::lowest())
          : static_cast<std::uintmax_t>(std::numeric_limits<T>::max());
      } else {
        return static_cast<std::uintmax_t>(std::numeric_limits<T>::max());
      }
    }();

    if (ma != 0 && mb > limit / ma) { return true; }

    const auto product = ma * mb;

    if (negative) {
      if (product == magnitude(std::numeric_limits<T>::lowest())) {
        result = std::numeric_limits<T>::lowest();
      } else {
        result = static_cast<T>(-static_cast<std::intmax_t>(product));
      }
    } else {
      result = static_cast<T>(product);
    }

    return false;
  }

  //! \brief Add two integers, checking for overflow without throwing.
  //! \tparam T The integer type of the result.
  //! \tparam A The integer type of the first operand.
  //! \tparam B The integer type of the second operand.
  //! \param[out] result Receives the sum when it fits in T; the stored value
  //!             is unspecified if the addition overflows.
  //! \param[in] a The first integer.
  //! \param[in] b The second integer.
  //! \return true if the sum cannot be represented in T, false otherwise.
  template <typename T, typename A, typename B>
    requires checked_integer<T> && checked_integer<A> && checked_integer<B>
  bool ckd_add(T* result, A a, B b) noexcept {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_add_overflow(a, b, result);
#else
    return ckd_add_portable(*result, a, b);
#endif
  }

  //! \brief Multiply two integers, checking for overflow without throwing.
  //! \tparam T The integer type of the result.
  //! \tparam A The integer type of the first operand.
  //! \tparam B The integer type of the second operand.
  //! \param[out] result Receives the product when it fits in T; the stored
  //!             value is unspecified if the multiplication overflows.
  //! \param[in] a The first integer.
  //! \param[in] b The second integer.
  //! \return true if the product cannot be represented in T, false otherwise.
  template <typename T, typename A, typename B>
    requires checked_integer<T> && checked_integer<A> && checked_integer<B>
  bool ckd_mul(T* result, A a, B b) noexcept {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_mul_overflow(a, b, result);
#else
    return ckd_mul_portable(*result, a, b);
#endif
  }
#else
# undef TIFFCRAFT_HAS_STDCKDINT
#endif // !TIFFCRAFT_HAS_STDCKDINT

  //! \brief Safely add two integers, throwing an exception on overflow.
  //! \tparam A The type of the first operand and of the result.
  //! \tparam B The type of the second operand.
  //! \param[in] a The first integer.
  //! \param[in] b The second integer.
  //! \return The sum of a and b, with type A.
  //! \throw std::overflow_error if the sum does not fit in A.
  //!
  //! The operands may have different integer types. The result has the type of
  //! \p a, and the exact sum is checked against that type; \p b is not converted
  //! to A before the check.
  template <typename A, typename B>
    requires checked_integer<A> && checked_integer<B>
  A checkedSum(A a, B b) {
    A result;
    if (ckd_add(&result, a, b)) {
      throw std::overflow_error{"integer overflow"};
    }
    return result;
  }

  //! \brief Safely multiply two integers, throwing an exception on overflow.
  //! \tparam A The type of the first operand and of the result.
  //! \tparam B The type of the second operand.
  //! \param[in] a The first integer.
  //! \param[in] b The second integer.
  //! \return The product of a and b, with type A.
  //! \throw std::overflow_error if the product does not fit in A.
  //!
  //! The operands may have different integer types. The result has the type of
  //! \p a, and the exact product is checked against that type; \p b is not
  //! converted to A before the check.
  template <typename A, typename B>
    requires checked_integer<A> && checked_integer<B>
  A checkedMul(A a, B b) {
    A result;
    if (ckd_mul(&result, a, b)) {
      throw std::overflow_error{"integer overflow"};
    }
    return result;
  }

  //! \brief Safely add multiple integers, throwing an exception on overflow.
  //! \tparam A The type of the first operand and of the result.
  //! \tparam B The type of the second operand.
  //! \tparam Args The types of the remaining integers.
  //! \param[in] a The first integer.
  //! \param[in] b The second integer.
  //! \param[in] args The remaining integers to add.
  //! \return The sum of all the integers, with type A.
  //! \throw std::overflow_error if any intermediate or final sum does not fit
  //!        in A.
  //!
  //! The operands may have different integer types. The result has the type of
  //! \p a; each addition is checked against that type without narrowing the
  //! other operands first.
  template <typename A, typename B, typename... Args>
    requires checked_integer<A> && checked_integer<B>
      && (checked_integer<Args> && ...)
  A checkedSum(A a, B b, Args... args) {
    return checkedSum(checkedSum(a, b), args...);
  }

  //! \brief Safely multiply multiple integers, throwing an exception on overflow.
  //! \tparam A The type of the first operand and of the result.
  //! \tparam B The type of the second operand.
  //! \tparam Args The types of the remaining integers.
  //! \param[in] a The first integer.
  //! \param[in] b The second integer.
  //! \param[in] args The remaining integers to multiply.
  //! \return The product of all the integers, with type A.
  //! \throw std::overflow_error if any intermediate or final product does not
  //!        fit in A.
  //!
  //! The operands may have different integer types. The result has the type of
  //! \p a; each multiplication is checked against that type without narrowing
  //! the other operands first.
  template <typename A, typename B, typename... Args>
    requires checked_integer<A> && checked_integer<B>
      && (checked_integer<Args> && ...)
  A checkedMul(A a, B b, Args... args) {
    return checkedMul(checkedMul(a, b), args...);
  }

  //! \brief Apply a unary operation to each value in the source buffer.
  //! \tparam DstType The type of the values written to the destination buffer.
  //! \tparam UnaryOp A callable type that takes a single argument of the
  //!         appropriate type for the TIFF entry type and returns DstType.
  //! \param[in] type The TIFF entry type.
  //! \param[in] src A pointer to the source buffer containing the values.
  //! \param[in] count The number of values in the source buffer.
  //! \param[out] dst The destination buffer for the transformed values.
  //! \param[in] op The unary operation to apply to each value.
  //! \throw std::invalid_argument
  //!        if the source buffer or the destination buffer is nullptr.
  template <typename DstType, typename UnaryOp>
  void transform(Type type, const std::byte* src, size_t count, DstType* dst, UnaryOp op) {
    if (count == 0) {
      return; // Nothing to copy
    }
    if (src == nullptr) {
      throw std::invalid_argument{"Source buffer cannot be nullptr"};
    }
    if (dst == nullptr) {
      throw std::invalid_argument{"Destination buffer cannot be nullptr"};
    }
    return dispatchType(type, [&]<Type type>() {
      using SrcType = TypeTraits_t<type>;
      if constexpr (std::is_same_v<SrcType, void>) {
        throw std::logic_error{"Cannot transform values of type void"};
      }
      else {
        static_assert(std::is_invocable_r_v<DstType, UnaryOp, SrcType>,
          "UnaryOp must be callable with SrcType and return DstType");
        for (size_t i = 0; i < count; ++i) {
          SrcType value;
          std::memcpy(&value, src + i * sizeof(SrcType), sizeof(SrcType));
          dst[i] = std::invoke(op, value);
        }
      }
    });
  }

  //! \brief Copy values from a buffer of a given TIFF type to one of possibly
  //!        a different type.
  //! \tparam DstType The destination type to convert the values to.
  //! \param[in] type The TIFF entry type of the source values.
  //! \param[in] src A pointer to the source buffer containing the values.
  //! \param[in] count The number of values in the source buffer.
  //! \param[out] dst The destination buffer for the copied values.
  //!                 Must be large enough to hold all values.
  //! \throw std::invalid_argument
  //!        if any of the source buffer or the destination buffer is nullptr.
  //! \throw std::runtime_error
  //!        if the source type is rational and any denominator is zero.
  //! \throw std::logic_error
  //!        if the source type is not convertible to the destination type.
  //!
  //! The function copies values from a source buffer to a destination buffer,
  //! converting them to the specified destination type if necessary.
  template <typename DstType>
  void copyAs(Type type, const std::byte* src, size_t count, DstType* dst)
  {
    transform(type, src, count, dst, [](const auto& value) -> DstType {
      using SrcType = std::decay_t<decltype(value)>;
      if constexpr (std::is_convertible_v<SrcType, DstType>) {
        return static_cast<DstType>(value); // Not checked!
      }
      else if constexpr (std::is_same_v<SrcType, Rational>
                      || std::is_same_v<SrcType, SRational>) {
        if (value.denominator == 0) {
          throw std::runtime_error{"Rational value with zero denominator"};
        }
        const auto numerator = checkedCast<DstType>(value.numerator);
        const auto denominator = checkedCast<DstType>(value.denominator);
        return numerator / denominator;
      }
      else {
        throw std::logic_error{"Source type is not convertible to destination type"};
      }
    });
  }

  //! \brief Copy values from a buffer of a given TIFF type to a vector of possibly
  //!        a different type.
  //! \tparam DstType The destination type to convert the values to.
  //! \param[in] type The TIFF entry type of the source values.
  //! \param[in] src A pointer to the source buffer containing the values.
  //! \param[in] count The number of values in the source buffer.
  //! \param[out] dst The destination vector for the copied values. It is
  //!                 resized to the number of values.
  //! \throw std::invalid_argument
  //!        if the source buffer is nullptr.
  //! \throw std::runtime_error
  //!        if the source type is rational and any denominator is zero.
  //! \throw std::logic_error
  //!        if the source type is not convertible to the destination type.
  //!
  //! The function copies values from a source buffer to a destination vector,
  //! converting them to the specified destination type if necessary.
  template <typename DstType>
  void copyAs(Type type, const std::byte* src, size_t count, std::vector<DstType>& dst)
  {
    dst.resize(count);
    copyAs(type, src, count, dst.data());
  }

  //! \brief Convert a buffer of a given TIFF type to a vector of possibly
  //!        a different type.
  //! \tparam DstType The destination type to convert the values to.
  //! \param[in] type The TIFF entry type of the source values.
  //! \param[in] src A pointer to the source buffer containing the values.
  //! \param[in] count The number of values in the source buffer.
  //! \return A vector of the converted values.
  //! \throw std::invalid_argument
  //!        if the source buffer is nullptr.
  //! \throw std::runtime_error
  //!        if the source type is rational and any denominator is zero.
  //! \throw std::logic_error
  //!        if the source type is not convertible to the destination type.
  template <typename DstType>
  std::vector<DstType> toVector(Type type, const std::byte* src, size_t count)
  {
    std::vector<DstType> dst;
    copyAs(type, src, count, dst);
    return dst;
  }

  //! \brief Create a std::span from a buffer of a given TIFF type.
  //! \tparam DstType The destination type for the span.
  //! \param[in] type The TIFF entry type of the source values.
  //! \param[in] src A pointer to the source buffer containing the values.
  //! \param[in] count The number of values in the source buffer.
  //! \return A std::span of the source values.
  //! \throw std::runtime_error if DstType does not match the TIFF entry type.
  //! \throw std::invalid_argument
  //!        if the source buffer is nullptr and count is greater than zero.
  template <typename DstType>
  std::span<const DstType> makeSpan(Type type, const std::byte* src, size_t count)
  {
    if (!match<DstType>(type)) {
      throw std::runtime_error{"Type mismatch for values span"};
    }
    if (count == 0) {
      return std::span<const DstType>{}; // Return an empty span
    }
    if (src == nullptr) {
      throw std::invalid_argument{
        "Source buffer cannot be nullptr when count is greater than zero"};
    }
    return std::span<const DstType>{reinterpret_cast<const DstType*>(src), count};
  }

  // Utility functions for byte order conversion

  //! \brief Swap the byte order of an integral value.
  //! \tparam T The integral type of the value to swap.
  //! \param[in] value The value to swap.
  //! \return The value with its byte order swapped.
  template <typename T>
  requires std::is_integral_v<T>
  constexpr T byteswap(T value) noexcept {
#if __cpp_lib_byteswap >= 201806L
    return std::byteswap(value);
#else
    T result{};
    std::reverse_copy(reinterpret_cast<const char*>(&value),
                      reinterpret_cast<const char*>(&value) + sizeof(T),
                      reinterpret_cast<char*>(&result));
    return result;
#endif
  }

  template <typename T>
  inline T swap(T val) {
    if constexpr (std::is_same_v<T, Rational> || std::is_same_v<T, SRational>) {
      return { byteswap(val.numerator), byteswap(val.denominator) };
    } else if constexpr (std::is_same_v<T, float>) {
      uint32_t u32;
      std::memcpy(&u32, &val, sizeof(u32));
      u32 = byteswap(u32);
      std::memcpy(&val, &u32, sizeof(val));
      return val;
    } else if constexpr (std::is_same_v<T, double>) {
      uint64_t u64;
      std::memcpy(&u64, &val, sizeof(u64));
      u64 = byteswap(u64);
      std::memcpy(&val, &u64, sizeof(val));
      return val;
    } else if constexpr (std::is_same_v<T, Tag>) {
      const auto value = static_cast<std::underlying_type_t<Tag>>(val);
      return static_cast<Tag>(byteswap(value));
    } else if constexpr (std::is_same_v<T, Type>) {
      const auto value = static_cast<std::underlying_type_t<Type>>(val);
      return static_cast<Type>(byteswap(value));
    } else if constexpr (sizeof(T) > 1) {
      return byteswap(val);
    }
    else {
      return val; // No swap needed single byte
    }
  }

  template <typename T>
  inline void swapArray(T* arr, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        arr[i] = swap(arr[i]);
    }
  }

  inline void swapArray(std::byte* arr, Type type, size_t count) {
    if (!arr || count == 0) { return; } // No work to do
    dispatchType(type, [&]<Type type>() {
      swapArray(reinterpret_cast<TypeTraits_t<type>*>(arr), count);
    });
  }

  // Helper functions for working with streams
  template <typename T>
  std::istream& readValue(std::istream& stream, T& value, bool mustSwap = false) {
    if (!stream) {
      throw std::runtime_error("Stream is not valid for reading");
    }
    stream.read(reinterpret_cast<char*>(&value), sizeof(value));
    if (!stream || stream.gcount() != static_cast<std::streamsize>(sizeof(value))) {
      throw std::runtime_error("Failed to read the requested number of bytes from the stream");
    }
    if (mustSwap) {
      value = swap(value);
    }
    return stream;
  }

  template <typename T>
  T readValue(std::istream& stream, bool mustSwap = false) {
    T value;
    readValue(stream, value, mustSwap);
    return value;
  }

  //! \brief Read a block of data from a stream at a specific position.
  //! \param[in] stream The input stream to read from.
  //! \param[in] pos The position in the stream to read from.
  //! \param[out] buffer A pointer to the buffer to read into. If nullptr,
  //!             the function will only verify that the requested number of
  //!             bytes can be read without storing them.
  //! \param[in] size The number of bytes to read.
  //! \return The input stream after reading.
  //! \throw std::runtime_error if the stream is not valid, seeking fails,
  //!        or reading fails.
  inline std::istream& readAt(
    std::istream& stream, std::streampos pos,
    std::byte* buffer, std::size_t size) {
    if (!stream) {
      throw std::runtime_error{"Stream is not valid for reading"};
    }
    struct SeekGuard {
      std::istream& stream;
      std::streampos oldPos;
      SeekGuard(std::istream& s, std::streampos p) : stream(s), oldPos(s.tellg()) {
        stream.seekg(p);
      }
      ~SeekGuard() {
        try {
          stream.seekg(oldPos);
        } catch (...) {
          // If seeking back fails, we can't do much about it, but we don't want
          // to throw an exception from the destructor. Log the error if needed.
          return;
        }
      }
    } seekGuard(stream, pos);
    if (!stream) {
      throw std::runtime_error{"Failed to seek to position in stream"};
    }
    if (buffer == nullptr) {
      // Verification mode: just check if we can read the requested number of bytes
      stream.ignore(static_cast<std::streamsize>(size));
      // ignore() only sets eofbit when it hits the end of the stream, and
      // eofbit alone does not make the stream evaluate to false, so compare
      // the number of extracted characters as well.
      if (!stream || static_cast<std::size_t>(stream.gcount()) != size) {
        throw std::runtime_error{
          "Failed to ignore the requested number of bytes from the stream"};
      }
    }
    else {
      // Read mode
      stream.read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(size));
      if (!stream || static_cast<std::size_t>(stream.gcount()) != size) {
        throw std::runtime_error{
          "Failed to read the requested number of bytes from the stream"};
      }
    }
    return stream;
  }

  //! \brief Check if a block of data can be read from a stream at a specific
  //!        position.
  //! \param[in] stream The input stream to check.
  //! \param[in] pos The position in the stream to check.
  //! \param[in] size The number of bytes to check.
  //! \throw std::runtime_error if the stream is not valid, seeking fails,
  //!        or reading fails.
  inline void checkCanReadAt(
    std::istream& stream, std::streampos pos, std::size_t size) {
    readAt(stream, pos, nullptr, size);
  }

  template <typename T>
  std::ostream& writeValue(std::ostream& stream, T value, bool mustSwap = false) {
    if (!stream) {
      throw std::runtime_error{"Stream is not valid for writing"};
    }
    if (mustSwap) {
      value = swap(value);
    }
    stream.write(reinterpret_cast<const char*>(&value), sizeof(value));
    return stream;
  }

  inline std::ostream& writeAt(
    std::ostream& stream, std::streampos pos,
    const std::byte* buffer, std::size_t size) {
    if (!stream) {
      throw std::runtime_error("Stream is not valid for writing");
    }
    struct SeekGuard {
      std::ostream& stream;
      std::streampos oldPos;
      SeekGuard(std::ostream& s, std::streampos p) : stream(s), oldPos(s.tellp()) {
        // try to seek to the specified position
        stream.seekp(p);
        if (stream.fail()) {
          // if seeking fails, we check if we tried to seek beyond the end of
          // the stream and if so, we pad the stream with zeros until we reach
          // the desired position
          stream.clear(); // Clear any error flags
          stream.seekp(0, std::ios_base::end);
          while (stream && stream.tellp() < p) {
            stream.put(0); // Pad with zeros if necessary
          }
          assert(stream.tellp() == p && "SeekGuard did not reach the desired position");
        }
      }
      ~SeekGuard() {
        try {
          stream.seekp(oldPos);
        } catch (...) {
          // If seeking back fails, we can't do much about it, but we don't want
          // to throw an exception from the destructor. Log the error if needed.
          return;
        }
      }
    } seekGuard(stream, pos);
    if (!stream || stream.tellp() != pos) {
      throw std::runtime_error("Failed to seek to position in stream");
    }
    stream.write(reinterpret_cast<const char*>(buffer), static_cast<std::streamsize>(size));
    return stream;
  }

  //! \brief A simple struct to hold the width and height of a rectangle.
  struct RectSize
  {
    size_t width = 0;
    size_t height = 0;
  };

  //! \brief Round up the division of two integers.
  //! \tparam T An integer type.
  //! \param[in] value The numerator.
  //! \param[in] divisor The divisor.
  //! \return The result of the division rounded up to the nearest integer.
  //! \throw std::invalid_argument if divisor is not positive.
  //! \throw std::overflow_error if divisor cannot be represented as T.
  template <typename T, typename U>
  requires std::is_integral_v<T> && std::is_integral_v<U>
  T roundUpDiv(T value, U divisor) {
    const T d = checkedCast<T>(divisor);
    if (d <= 0) {
      throw std::invalid_argument{"roundUpDiv: divisor must be positive"};
    }
    return value / d + (value % d != 0 ? 1 : 0);
  }

  class TiffImage {
  public:

    // Header class
    // ============
    // A TIFF file begins with an 8-byte image file header:
    // - Bytes 0-1: The byte order used within the file. Legal values are:
    //   - “II” (4949.H)
    //   - “MM” (4D4D.H)
    //   In the “II” format, byte order is always from the least significant
    //   byte to the most significant byte, for both 16-bit and 32-bit integers
    //   This is called little-endian byte order. In the “MM” format, byte order
    //   is always from most significant to least significant, for both 16-bit
    //   and 32-bit integers. This is called big-endian byte order.
    // - Bytes 2-3 An arbitrary but carefully chosen number (42) that further
    //   identifies the file as a TIFF file. The byte order depends on the value
    //   of Bytes 0-1.
    // - Bytes 4-7 The offset (in bytes) of the first IFD. The directory may be
    //   at any location in the file after the header but must begin on a word
    //   boundary.
    class Header {
      std::endian byteOrder_;
      uint32_t firstIFDOffset_;
    public:
      std::endian byteOrder() const { return byteOrder_; }

      bool equalsHostByteOrder() const {
        return std::endian::native == byteOrder_;
      }

      uint32_t firstIFDOffset() const { return firstIFDOffset_; }

      static Header read(std::istream& stream) {
        Header header;

        // Byte order
        uint16_t byteOrder = readValue<uint16_t>(stream); // 0x4949 for "II", 0x4D4D for "MM"
        if (byteOrder != 0x4949 && byteOrder != 0x4D4D) {
          throw std::runtime_error("Invalid byte order in TIFF header");
        }
        header.byteOrder_ =
          (byteOrder == 0x4949) ? std::endian::little : std::endian::big;

        // Swap byte order if necessary
        const bool mustSwap = !header.equalsHostByteOrder();

        // Magic number
        uint16_t magicNumber = readValue<uint16_t>(stream, mustSwap);
        if (magicNumber != 42) {
          throw std::runtime_error("Invalid magic number in TIFF header");
        }

        // First IFD offset
        uint32_t firstIFDOffset = readValue<uint32_t>(stream, mustSwap);
        if (firstIFDOffset < 8) { // Minimum size of TIFF header
          throw std::runtime_error("Invalid first IFD offset in TIFF header");
        }
        header.firstIFDOffset_ = firstIFDOffset;

        return header;
      }
    };

    // IFD class
    // =========
    // An Image File Directory (IFD) consists of a 2-byte count of the
    // number of directory entries (i.e., the number of fields), followed
    // by a sequence of 12-byte field entries, followed by a 4-byte offset
    // of the next IFD (or 0 if none).
    class IFD {
    public:

      // Entry class
      // ===========
      // Each IFD entry is a 12-byte structure that describes a field in the
      // image. The structure is as follows:
      // - Bytes 0-1: The Tag that identifies the field.
      // - Bytes 2-3: The field Type.
      // - Bytes 4-7: The number of values (Count) of the indicated Type.
      // - Bytes 8-11: The Value is expected to begin on a word boundary; the
      //   corresponding Value Offset will thus be an even number. This file
      //   offset may point anywhere in the file, even after the image data.
      //   The value of the field, or an offset to the value if it is too large
      //   to fit in 4 bytes.
      //
      // Sort Order
      // ----------
      // The entries in an IFD must be sorted in ascending order by Tag.
      // The Values to which directory entries point need not be in any
      // particular order in the file.
      //
      // Value/Offset
      // ------------
      // To save time and space the Value Offset contains the Value instead of
      // pointing to the Value if and only if the Value fits into 4 bytes. If
      // the Value is shorter than 4 bytes, it is left-justified within the
      // 4-byte Value Offset, i.e., stored in the lower-numbered bytes. Whether
      // the Value fits within 4 bytes is determined by the Type and Count of
      // the field.
      //
      // Count
      // -----
      // Count (called Length in previous versions of the specification) is the
      // number of values. Note that Count is not the total number of bytes.
      // For example, a single 16-bit word (SHORT) has a Count of 1; not 2.
      // The value of the Count part of an ASCII field entry includes the NUL.
      // If padding is necessary, the Count does not include the pad byte.
      //
      // Types
      // -----
      // The field types and their sizes are defined in the `Type` enum.
      class Entry {
      public:
        Tag tag() const { return tag_; }
        Type type() const { return type_; }
        uint32_t count() const { return count_; }
        const std::byte* values() const { return values_.data(); }

        template <typename T>
        std::span<const T> values() const {
          if (values_.size() % sizeof(T) != 0) {
            throw std::runtime_error{"Invalid value buffer size for entry type"};
          }
          return makeSpan<T>(type_, values_.data(), count_);
        }

        //! \brief Convert the values of this entry to a vector of a given type.
        //! \tparam DstType The destination type to convert the values to.
        //! \return A vector containing the converted values.
        //! \throw std::runtime_error
        //!        if the source type is rational and any denominator is zero.
        //! \throw std::logic_error
        //!        if the source type is not convertible to the destination type.
        template <typename DstType>
        std::vector<DstType> vector() const {
          return TiffCraft::toVector<DstType>(type_, values_.data(), count_);
        }

        //! \brief Copy the values of this entry to a destination buffer of a
        //!        given type.
        //! \tparam DstType The destination type to convert the values to.
        //! \param[out] dst The destination buffer for the copied values.
        //!                 Must be large enough to hold all values.
        //! \throw std::invalid_argument
        //!        if the destination buffer is nullptr.
        //! \throw std::runtime_error
        //!        if the source type is rational and any denominator is zero.
        //! \throw std::logic_error
        //!        if the source type is not convertible to the destination type.
        template <typename DstType>
        void copyAs(DstType* dst) const {
          TiffCraft::copyAs<DstType>(type_, values_.data(), count_, dst);
        }

        //! \brief Return the total number of bytes occupied by the values of
        //!        this entry.
        //! \return Number of bytes occupied by the values of this entry.
        //! \throw std::overflow_error
        //!        if the multiplication of count and type size overflows.
        size_t bytes() const {
          return checkedMul<size_t>(count(), TiffCraft::typeBytes(type_));
        }

        //! \brief Read an IFD entry from a stream.
        //! \param[in] stream The input stream to read from.
        //! \param[in] mustSwap Whether to swap the byte order of the read values.
        //! \return The read IFD entry.
        static Entry read(std::istream& stream, bool mustSwap = false) {
          Entry entry;
          entry.tag_ = static_cast<Tag>(readValue<uint16_t>(stream, mustSwap));
          entry.type_ = static_cast<Type>(readValue<uint16_t>(stream, mustSwap));
          entry.count_ = readValue<uint32_t>(stream, mustSwap);

          const size_t valueSize = entry.bytes();
          entry.values_.resize(valueSize);
          if (valueSize <= sizeof(uint32_t)) {
            // Value fits in 4 bytes, read directly
            const uint32_t value = readValue<uint32_t>(stream);
            if (valueSize > 0) {
              std::memcpy(entry.values_.data(), &value, valueSize);
            }
          }
          else {
            // Value is too large, read as an offset
            uint32_t valueOffset = readValue<uint32_t>(stream, mustSwap);
            if (valueOffset < 8 || valueOffset % 2 != 0) {
              throw std::runtime_error("Invalid value offset in TIFF entry");
            }
            readAt(stream, valueOffset, entry.values_.data(), valueSize);
          }

          // Swap values after reading them to treat them as an array, instead
          // of a single `uint32_t`. This is because the values may not be a
          // single `uint32_t` but rather a sequence of smaller types (e.g.,
          // uint16_t, uint8_t).
          // This is necessary to ensure that the values are correctly
          // interpreted according to their type.
          if (mustSwap) {
            swapArray(entry.values_.data(), entry.type_, entry.count_);
          }

          if (entry.type_ == Type::ASCII) {
            // Ensure the last byte is NUL for ASCII type
            if (valueSize == 0) {
              throw std::runtime_error("ASCII entry must contain at least one byte");
            }
            if (entry.values_[valueSize - 1] != std::byte{0}) {
              throw std::runtime_error("ASCII value must end with NUL byte");
            }
          }

          return entry;
        }

        //! \brief Equality operator for IFD entries.
        //! \param[in] other The other IFD entry to compare with.
        //! \return true if the entries are equal, false otherwise.
        bool operator==(const Entry& other) const {
          return tag_ == other.tag_ &&
                 type_ == other.type_ &&
                 count_ == other.count_ &&
                 values_ == other.values_;
        }

      private:
        Tag tag_;                       // Tag identifying the field
        Type type_;                     // Type of the field
        uint32_t count_;                // Number of values
        std::vector<std::byte> values_; // Pointer to the value data
      };

      const std::map<Tag, Entry>& entries() const { return entries_; }

      //! \brief Get an entry by its tag.
      //! \param[in] tag The tag of the entry to retrieve.
      //! \return An optional containing the entry if found, or std::nullopt if
      //!         not found.
      std::optional<Entry> get(Tag tag) const {
        if (auto it = entries_.find(tag); it != entries_.end()) {
          return it->second;
        }
        return std::nullopt;
      }

      static IFD read(std::istream& stream, bool mustSwap = false) {
        IFD ifd;

        // Read the number of entries
        uint16_t entryCount = readValue<uint16_t>(stream, mustSwap);

        // Read each entry
        Tag lastTag = Tag::Null;
        for (uint16_t i = 0; i < entryCount; ++i) {
          Entry entry = Entry::read(stream, mustSwap);
          const Tag tag = entry.tag();
          ifd.entries_[tag] = std::move(entry);
          if (tag <= lastTag) {
            throw std::runtime_error("Entries must be sorted by tag in ascending order");
          }
          lastTag = tag;
        }

        return ifd;
      }

      private:
        std::map<Tag, Entry> entries_; // Map of directory entries
    };

    using ImageData = std::vector<std::vector<std::byte>>;

    const Header& header() const { return header_; }
    const std::vector<IFD>& ifds() const { return ifds_; }

    std::istream& stream() const {
      if (!stream_) {
        throw std::runtime_error("Stream is not set for this TIFF image");
      }
      return *stream_;
    }

    static TiffImage read(const std::string& filename) {
      std::ifstream file(filename, std::ios::binary);
      if (!file) {
        throw std::runtime_error("Failed to open TIFF file: " + filename);
      }
      auto image = read(file);
      image.stream_ = std::make_unique<std::ifstream>(std::move(file));
      return image;
    }

    static TiffImage read(std::istream& stream) {
      TiffImage image;

      // Read and parse the header
      image.header_ = Header::read(stream);

      // Read the IFDs
      const bool mustSwap = !image.header_.equalsHostByteOrder();
      std::set<uint32_t> visited;
      uint32_t offset = image.header_.firstIFDOffset();
      while (offset > 0) {
        if (!visited.insert(offset).second) {
          throw std::runtime_error("Cyclic IFD offset detected in TIFF file");
        }
        // Seek to the IFD offset
        stream.seekg(offset);
        if (stream.fail()) {
          throw std::runtime_error("Failed to seek to IFD offset");
        }

        // Read the IFD
        TiffImage::IFD ifd = TiffImage::IFD::read(stream, mustSwap);
        image.ifds_.push_back(std::move(ifd));

        // Read the next IFD offset
        offset = readValue<uint32_t>(stream, mustSwap);
      }

      return image;
    }

    static ImageData readImageStrips(std::istream& stream, const IFD& ifd) {
      std::vector<uint32_t> stripOffsets, stripByteCounts;
      if (auto entry = ifd.get(Tag::StripOffsets); entry.has_value()) {
        // Copy offsets
        stripOffsets = entry->vector<uint32_t>();
      } else {
        throw std::runtime_error{"StripOffsets entry not found in IFD"};
      }
      if (auto entry = ifd.get(Tag::StripByteCounts); entry.has_value()) {
        // Copy byte counts
        stripByteCounts = entry->vector<uint32_t>();
      } else {
        throw std::runtime_error{"StripByteCounts entry not found in IFD"};
      }
      if (stripOffsets.size() != stripByteCounts.size()) {
        throw std::runtime_error{"Mismatch between number of StripOffsets and StripByteCounts"};
      }
      ImageData imageData;
      for (size_t i = 0; i < stripOffsets.size(); ++i) {
        const uint32_t offset = stripOffsets[i];
        const uint32_t byteCount = stripByteCounts[i];
        if (offset < 8 || byteCount == 0) {
          throw std::runtime_error{"Invalid strip offset or byte count"};
        }
        // Validate that we can read the specified number of bytes at the given
        // offset prior to allocating memory to guard against "short files".
        checkCanReadAt(stream, offset, byteCount);
        // Allocate memory for the strip and read the data into it.
        imageData.emplace_back(byteCount);
        readAt(stream, offset, imageData.back().data(), byteCount);
      }
      return imageData;
    }

    static ImageData readImageTiles(std::istream& stream, const IFD& ifd) {
      std::vector<uint32_t> tileOffsets, tileByteCounts;
      if (auto entry = ifd.get(Tag::TileOffsets); entry.has_value()) {
        // Copy offsets
        tileOffsets = entry->vector<uint32_t>();
      } else {
        throw std::runtime_error{"TileOffsets entry not found in IFD"};
      }
      if (auto entry = ifd.get(Tag::TileByteCounts); entry.has_value()) {
        // Copy byte counts
        tileByteCounts = entry->vector<uint32_t>();
      } else {
        throw std::runtime_error{"TileByteCounts entry not found in IFD"};
      }
      if (tileOffsets.size() != tileByteCounts.size()) {
        throw std::runtime_error{"Mismatch between number of TileOffsets and TileByteCounts"};
      }
      ImageData imageData;
      for (size_t i = 0; i < tileOffsets.size(); ++i) {
        const uint32_t offset = tileOffsets[i];
        const uint32_t byteCount = tileByteCounts[i];
        if (offset < 8 || byteCount == 0) {
          throw std::runtime_error{"Invalid tile offset or byte count"};
        }
        // Validate that we can read the specified number of bytes at the given
        // offset prior to allocating memory to guard against "short files".
        checkCanReadAt(stream, offset, byteCount);
        // Allocate memory for the tile and read the data into it.
        imageData.emplace_back(byteCount);
        readAt(stream, offset, imageData.back().data(), byteCount);
      }
      return imageData;
    }

    private:
      Header header_;
      std::vector<IFD> ifds_; // List of IFDs in the TIFF image
      std::unique_ptr<std::istream> stream_;
  };

  struct LoadParams {
    std::optional<uint16_t> ifdIndex; // Optional IFD index to load
  };

  using LoadCallback = std::function<void(
    const TiffImage::Header&, const TiffImage::IFD&, TiffImage::ImageData)>;

  inline void load(std::istream& stream, LoadCallback&& callback, const LoadParams& params = {}) {
    // Read the TIFF image from the stream
    TiffImage image = TiffImage::read(stream);
    const auto& header = image.header();

    if (params.ifdIndex && params.ifdIndex.value() >= image.ifds().size()) {
      throw std::runtime_error("Requested IFD index is out of bounds");
    }

    for (size_t i = 0; i < image.ifds().size(); ++i) {
      if (!params.ifdIndex || params.ifdIndex.value() == i) {
        // If a specific IFD index is requested, only process that IFD
        // Otherwise, process all IFDs
        const auto& ifd = image.ifds()[i];
        if (ifd.entries().contains(Tag::StripOffsets)) {
          // image contains strip offsets
          callback(header, ifd, TiffImage::readImageStrips(stream, ifd));
        } else if (ifd.entries().contains(Tag::TileByteCounts)) {
          // image contains tile byte counts
          callback(header, ifd, TiffImage::readImageTiles(stream, ifd));
        } else {
          throw std::runtime_error("Unsupported IFD format");
        }
      }
    }
  }

  inline void load(const std::string& filename, LoadCallback&& callback, const LoadParams& params = {}) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
      throw std::runtime_error("Failed to open TIFF file: " + std::string(filename));
    }
    load(file, std::move(callback), params);
  }

} // namespace TiffCraft
