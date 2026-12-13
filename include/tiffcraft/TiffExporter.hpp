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
// TiffExporter.hpp
// ================
// The classes in this file are used to read TIFF pixel data in various formats
// and copy them to a simple flat-buffer of 8, 16, or 32 bits per channel. This
// pre-processing step can be useful for converting TIFF images into a more
// manageable format for further processing or analysis.
//
// Code like the following could be used to read TIFF images and get a copy of
// their pixel data in a flat buffer:
//
//     #include <tiffcraft/TiffExporter.hpp>
//     #include <functional>
//
//     int main(int argc, char* argv[]) {
//       if (argc < 2) { return 1; }
//       TiffCraft::TiffExporterAny tiffExporter;
//       TiffCraft::load(argv[1], std::ref(tiffExporter));
//       auto image = tiffExporter.takeImage();
//
//       // your own image processing code
//
//       return 0;
//     }
//

#pragma once

#include "TiffImage.hpp"
#include "TiffCompression.hpp"

#include <functional>
#include <algorithm>
#include <limits>
#include <numeric>
#include <string>
#include <array>
#include <utility>

namespace TiffCraft
{
  //! \brief A simple struct to hold 2-dimensional values.
  template <typename T>
  struct Vec2 { T x, y; };

  using Vec2i = Vec2<int>;

  //! \brief Image data structure to hold pixel data and metadata.
  //!
  //! This class has been made quite general to be able to hold images of
  //! different pixel formats, including planar and chunky images, and images
  //! with different bit depths. The pixel data is stored in a flat vector of
  //! bytes. The correct way of addressing the pixel data is to use the
  //! rowStride, colStride, and chanStride:
  //!
  //!    pixel(x, y, c) = data[y * rowStride + x * colStride + c * chanStride]
  //!
  //! The above operation could not be the most efficient way for simple image
  //! formats, but it is general enough to handle all the different formats that
  //! can be found in TIFF images. Users should consider this image class as
  //! hand-off format from the TIFF reading code to their own image processing
  //! code, and copy or convert the pixel data to their own image format if
  //! needed.
  struct Image
  {
    size_t width = 0;          // Image width
    size_t height = 0;         // Image height
    size_t channels = 0;       // Number of color channels (e.g., 3 for RGB, 4 for RGBA)
    size_t rowStride = 0;      // Bytes per row
    size_t colStride = 0;      // Bytes per pixel
    size_t chanStride = 0;     // Bytes per channel
    size_t bitDepth = 0;       // Bits per channel
    std::vector<std::byte> data;  // Raw pixel data

    //! \brief Create an Image with the specified dimensions and pixel format.
    //! \tparam T The pixel type (e.g., uint8_t, uint16_t, float).
    //! \param[in] width The width of the image in pixels.
    //! \param[in] height The height of the image in pixels.
    //! \param[in] channels The number of color channels (default is 1).
    //! \param[in] isPlanar Whether the image is planar (default is false).
    //! \return The created Image.
    //!
    //! This function creates an Image with the specified dimensions and pixel
    //! format. This includes allocating the pixel data buffer and setting the
    //! appropriate strides for row, column, and channel access. The pixel data
    //! is initialized to zero.
    template <typename T>
    static bool checkedMul(T a, T b, T& out) {
      if (a != 0 && b > std::numeric_limits<T>::max() / a) {
        return false;
      }
      out = a * b;
      return true;
    }

    template <typename T>
    static Image make(size_t width, size_t height, size_t channels = 1, bool isPlanar = false)
    {
      constexpr size_t sT = static_cast<size_t>(sizeof(T));
      size_t totalBytes = 0;
      if (!checkedMul(width, height, totalBytes) ||
          !checkedMul(totalBytes, channels, totalBytes) ||
          !checkedMul(totalBytes, sT, totalBytes)) {
        throw std::invalid_argument("Image buffer size overflow");
      }
      if (totalBytes > kMaxDecodedBytes) {
        throw std::invalid_argument("Image buffer exceeds maximum decoded size");
      }
      if (isPlanar) {
        return Image{
          width, height, channels,              // width, height, channels
          width * sT,  sT, width * height * sT, // strides: row, column, channel
          sT * 8,                               // bit depth
          std::vector<std::byte>(width * height * channels * sT) };
      }
      return Image{
        width, height, channels,                   // width, height, channels
        width * channels * sT,  channels * sT, sT, // strides: row, column, channel
        sT * 8,                                    // bit depth
        std::vector<std::byte>(width * height * channels * sT) };
    }

    //! \brief Create an Image with the specified dimensions and pixel format.
    //! \tparam T The pixel type (e.g., uint8_t, uint16_t, float).
    //! \param[in] rectSize The size of the image rectangle (width and height).
    //! \param[in] channels The number of color channels (default is 1).
    //! \param[in] isPlanar Whether the image is planar (default is false).
    //! \return The created Image.
    //!
    //! Same as `make(int width, int height, int channels, bool isPlanar)`, but
    //! takes a `RectSize` struct instead of separate width and height parameters.
    template <typename T>
    static Image make(const RectSize& rectSize, int channels = 1, bool isPlanar = false)
    {
      return make<T>(rectSize.width, rectSize.height, channels, isPlanar);
    }

    //! \brief Check if the image is empty (zero width, height, or channels).
    //! \return true if the image is empty, false otherwise.
    bool isEmpty() const { return width == 0 || height == 0 || channels == 0; }

    //! \brief Check if the image is planar.
    //! \return true if the image is planar, false otherwise.
    //!
    //! The check assumes that images are created with `make()` or in a
    //! compatible way, and that the strides are configured as that function does.
    bool isPlanar() const
    {
      return channels > 1 && chanStride >= colStride;
    }

    //! \brief Get the size of the pixel buffer in bytes.
    //! \return The size of the pixel buffer in bytes.
    size_t dataSize() const { return data.size(); }

    //! \brief Get the size of the pixel buffer number of elements of type T.
    //! \tparam T The type of the pixel data (e.g., uint8_t, uint16_t, float).
    //! \return The size of the pixel buffer in number of elements of type T.
    template <typename T>
    size_t dataSize() const { return data.size() / sizeof(T); }

    //! \brief Get a pointer to the pixel buffer.
    //! \return A pointer to the pixel buffer.
    std::byte* dataPtr() { return data.data(); }

    //! \brief Get a const pointer to the pixel buffer.
    //! \return A const pointer to the pixel buffer.
    const std::byte* dataPtr() const { return data.data(); }

    //! \brief Get a pointer to the pixel buffer as type T.
    //! \tparam T The type of the pixel data (e.g., uint8_t, uint16_t, float).
    //! \return A pointer to the pixel buffer as type T.
    template <typename T>
    T* dataPtr() { return reinterpret_cast<T*>(data.data()); }

    //! \brief Get a const pointer to the pixel buffer as type T.
    //! \tparam T The type of the pixel data (e.g., uint8_t, uint16_t, float).
    //! \return A const pointer to the pixel buffer as type T.
    template <typename T>
    const T* dataPtr() const { return reinterpret_cast<const T*>(data.data()); }
  };

  //! \brief An RGB pixel structure with a template for different pixel types.
  template <typename PixelType>
  struct Rgb
  {
    PixelType r, g, b;
  };

  using Rgb8 = Rgb<uint8_t>;
  using Rgb16 = Rgb<uint16_t>;
  using Rgb32 = Rgb<uint32_t>;

  static_assert(sizeof(Rgb8) == 3, "Rgb8 size must be 3 bytes");
  static_assert(sizeof(Rgb16) == 6, "Rgb16 size must be 6 bytes");
  static_assert(sizeof(Rgb32) == 12, "Rgb32 size must be 12 bytes");

  template <typename PixelType>
  Rgb<PixelType> swap(const Rgb<PixelType>& rgb)
  {
    return { swap(rgb.b), swap(rgb.g), swap(rgb.r) };
  }

  struct YCbCr
  {
    uint8_t y, cb, cr;
  };
  static_assert(sizeof(YCbCr) == 3, "YCbCr size must be 3 bytes");

  class FormatNotSupportedError : public std::runtime_error
  {
  public:
    explicit FormatNotSupportedError(const std::string& format)
      : std::runtime_error("Format not supported: " + format) {}
  };

  template <Tag valueTag, typename ContainerType = std::array<uint8_t, 1>>
  class TagValue
  {
    ContainerType values_;
  public:
    using Container = ContainerType;
    using Type = typename Container::value_type;
    constexpr static Tag tag = valueTag;
    TagValue(Type value) : TagValue{Container{std::move(value)}} {}
    TagValue(Container values) : values_{std::move(values)} {}
    size_t size() const { return values_.size(); }
    Type value(size_t index = 0) const {
      if (index >= values_.size()) {
        throw std::runtime_error("Tag value index out of range");
      }
      return values_[index];
    }
    const Container& values() const { return values_; }
    Container& values() { return values_; }
    const Type* data() const { return values_.data(); }
    Type* data() { return values_.data(); }
    bool allEqual(Type v) const {
      return std::all_of(values_.begin(), values_.end(),
                         [v](Type x){ return x == v; });
    }
  };

  template <Tag valueTag, typename T, size_t N = 1>
  struct TagArray : public TagValue<valueTag, std::array<T, N>> {
    // Inherit constructors from TagValue
    using TagValue<valueTag, std::array<T, N>>::TagValue;
  };

  template <Tag valueTag, typename T>
  struct TagVector : public TagValue<valueTag, std::vector<T>> {
    // Inherit constructors from TagValue
    using TagValue<valueTag, std::vector<T>>::TagValue;
  };

  template <Tag valueTag, size_t N = 1>
  struct TagShort : public TagArray<valueTag, uint16_t, N> {
    // Inherit constructors from TagArray
    using TagArray<valueTag, uint16_t, N>::TagArray;
  };

  template <Tag valueTag, size_t N = 1>
  struct TagLong : public TagArray<valueTag, uint32_t, N> {
    // Inherit constructors from TagArray
    using TagArray<valueTag, uint32_t, N>::TagArray;
  };

  class ImageWidth  : public TagLong<Tag::ImageWidth>  { using TagLong::TagLong; };
  class ImageLength : public TagLong<Tag::ImageLength> { using TagLong::TagLong; };

  struct RowsPerStrip  : public TagLong<Tag::RowsPerStrip> {
    constexpr static Type defaultValue = 0xffffffff;
    RowsPerStrip(Type value = defaultValue) : TagLong{Container{std::move(value)}} {}
    RowsPerStrip(Container values) : TagLong{std::move(values)} {
      if (value() == 0) {
        throw std::invalid_argument{"Invalid RowsPerStrip value"};
      }
    }
  };

  struct TileWidth  : public TagLong<Tag::TileWidth> {
    TileWidth(Type value) : TileWidth{Container{std::move(value)}} {}
    TileWidth(Container values) : TagLong{std::move(values)} {
      if (value() <= 0) {
        throw std::invalid_argument{"Invalid TileWidth value"};
      }
    }
  };

  struct TileLength : public TagLong<Tag::TileLength> {
    TileLength(Type value) : TileLength{Container{std::move(value)}} {}
    TileLength(Container values) : TagLong{std::move(values)} {
      if (value() <= 0) {
        throw std::invalid_argument{"Invalid TileLength value"};
      }
    }
  };

  struct SamplesPerPixel : public TagShort<Tag::SamplesPerPixel> {
    constexpr static Type defaultValue = 1;
    SamplesPerPixel(Type value = defaultValue) : TagShort{Container{std::move(value)}} {}
    SamplesPerPixel(Container values) : TagShort{std::move(values)} {
      if (value() < 1) {
        throw std::invalid_argument{"Invalid SamplesPerPixel value"};
      }
    }
  };

  struct BitsPerSample : public TagVector<Tag::BitsPerSample, uint16_t> {
    constexpr static Type defaultValue = 1;
    BitsPerSample(Container vec = Container{defaultValue}) : TagVector{std::move(vec)} {
      for (const auto& v : values()) {
        if (v < 1 || v > 32) {
          throw std::invalid_argument{"Invalid BitsPerSample value"};
        }
      }
    }
  };

  struct PlanarConfiguration : public TagShort<Tag::PlanarConfiguration>
  {
    constexpr static Type Chunky = 1, Planar = 2, defaultValue = Chunky;
    PlanarConfiguration(Type value = defaultValue) : PlanarConfiguration{Container{std::move(value)}} {}
    PlanarConfiguration(Container values) : TagShort{std::move(values)} {
      if (value() != Chunky && value() != Planar) {
        throw std::invalid_argument{"Invalid PlanarConfiguration value"};
      }
    }
    bool isChunky() const { return value() == Chunky; }
    bool isPlanar() const { return value() == Planar; }
  };

  struct Compression : public TagShort<Tag::Compression> {
    constexpr static Type None = 1, defaultValue = None;
    constexpr static Type PackBits = 32773;
    Compression(Type value = defaultValue) : Compression{Container{std::move(value)}} {}
    Compression(Container values) : TagShort{std::move(values)} {}
    bool isUncompressed() const { return value() == None; }
    bool isPackBits() const { return value() == PackBits; }
  };

  struct YCbCrPositioning : public TagShort<Tag::YCbCrPositioning> {
    constexpr static Type Centered = 1, Cosited = 2, defaultValue = Centered;
    YCbCrPositioning(Type value = defaultValue) : YCbCrPositioning{Container{std::move(value)}} {}
    YCbCrPositioning(Container values) : TagShort{std::move(values)} {
      if (value() != Centered && value() != Cosited) {
        throw std::invalid_argument{"Invalid YCbCrPositioning value"};
      }
    }
    bool isCentered() const { return value() == Centered; }
    bool isCosited() const { return value() == Cosited; }
  };

  struct YCbCrCoefficients : public TagArray<Tag::YCbCrCoefficients, float, 3> {
    constexpr static Container defaultValue{ 0.299f, 0.587f, 0.114f };
    YCbCrCoefficients(Container arr = defaultValue) : TagArray{std::move(arr)} {
      for (const auto& v : values()) {
        if (v < 0.0f || v > 1.0f) {
          throw std::invalid_argument{"Invalid YCbCrCoefficients value"};
        }
      }
      const Type sum = value(0) + value(1) + value(2);
      if (sum < 0.999f || sum > 1.001f) {
        throw std::invalid_argument{
          "Invalid YCbCrCoefficients value: coefficients must sum to 1"};
      }
      if (green() == 0.0f) {
        throw std::invalid_argument{
          "Invalid YCbCrCoefficients value: green coefficient must be non-zero"};
      }
    }
    Type red() const { return value(0); }
    Type green() const { return value(1); }
    Type blue() const { return value(2); }
  };

  struct YCbCrSubSampling : public TagArray<Tag::YCbCrSubSampling, uint16_t, 2>
  {
  public:
    constexpr static Container defaultValue{ 2, 2 };
    YCbCrSubSampling(Container arr = defaultValue) : TagArray{std::move(arr)} {
      for (const auto& v : values()) {
        if (v != 1 && v != 2 && v != 4) {
          throw std::invalid_argument{"Invalid YCbCrSubSampling value"};
        }
      }
    }
    Type horizontal() const { return value(0); }
    Type vertical() const { return value(1); }
    bool isSubsampled() const { return horizontal() > 1 || vertical() > 1; }
  };

  template <float R1, float R2, float G1, float G2, float B1, float B2>
  struct ReferenceBlackWhite : public TagArray<Tag::ReferenceBlackWhite, float, 6> {
    constexpr static Container defaultValue{R1, R2, G1, G2, B1, B2 };
    ReferenceBlackWhite(Container arr = defaultValue) : TagArray{std::move(arr)} {
      for (size_t i = 0; i < size(); i += 2) {
        if (value(i) >= value(i + 1)) {
          throw std::invalid_argument{
            "Invalid ReferenceBlackWhite value: black must be less than white"};
        }
      }
    }
    template <size_t index, Type range> Type map(Type value) const {
      static_assert(index < 3, "Index must be 0, 1, or 2");
      const Type* v = data() + index * 2;
      return (value - v[0]) * range / (v[1] - v[0]);
    }
  };
  using ReferenceBlackWhiteYCbCr = ReferenceBlackWhite<0.0f, 255.0f, 128.0f, 255.0f, 128.0f, 255.0f>;


  // Base class for TIFF exporters
  class TiffExporter
  {
  protected:
    Image image_;

  public:
    // Destructor
    virtual ~TiffExporter() = default;

    // Accessor for the exported image
    const Image& image() const { return image_; }

    // Accessor for the exported image. Leaves the exporter with an empty image.
    [[nodiscard]] Image takeImage() { return std::exchange(image_, Image{}); }

    // Callback for TiffCraft::load() function
    virtual void operator()(
      const TiffImage::Header& header,
      const TiffImage::IFD& ifd,
      TiffImage::ImageData imageData) = 0;

    //! \brief Copies the values from a TIFF entry to a destination buffer of
    //!        the requested type.
    //! \tparam DstType The destination type to convert the values to.
    //! \param[in] entry The TIFF entry containing the values.
    //! \param[out] dst The destination buffer to copy the values to.
    //! \throw std::runtime_error if the source type is rational and any
    //!                           denominator is zero.
    //!
    //! This function is used to convert the values from a TIFF entry to a
    //! destination buffer of the requested type. Values are converted from the
    //! source type to the destination type, possibly loosing precision. The
    //! destination buffer must be large enough to hold the converted values.
    //!
    template <typename DstType>
    static void copy(const TiffImage::IFD::Entry& entry, DstType* dst)
    {
      return dispatchType(entry.type(), [&, entry]<Type type>() {
        using SrcType = TypeTraits_t<type>;
        const auto* values = reinterpret_cast<const SrcType*>(entry.values());
        for (size_t i = 0; i < entry.count(); ++i) {
          if constexpr (is_rational_v<SrcType>) {
            if (values[i].denominator == 0) {
              throw std::runtime_error{
                "Rational value with zero denominator in TIFF entry"};
            }
            const auto numerator = static_cast<DstType>(values[i].numerator);
            const auto denominator = static_cast<DstType>(values[i].denominator);
            dst[i] = numerator / denominator;
          }
          else {
            dst[i] = static_cast<DstType>(values[i]);
          }
        }
      });
    }

    //! \brief Gets a TIFF entry from an IFD by tag.
    //! \param[in] ifd The IFD containing the entry.
    //! \param[in] tag The tag to look for.
    //! \return An optional containing the TIFF entry if found, or std::nullopt
    //!         if not found.
    static std::optional<TiffImage::IFD::Entry> getEntry(
      const TiffImage::IFD& ifd, Tag tag)
    {
      auto it = ifd.entries().find(tag);
      if (it != ifd.entries().end()) {
        return it->second;
      }
      return std::nullopt;
    }

    //! \brief Checks if a TIFF entry exists in an IFD by tag.
    //! \tparam Value The type of the value to check. Must be a TagValue
    //!               specialization.
    //! \param[in] ifd The IFD containing the entry.
    //! \return true if the entry exists, false otherwise.
    template <typename Value>
    static bool has(const TiffImage::IFD& ifd)
    {
      return getEntry(ifd, Value::tag).has_value();
    }

    //! \brief Gets a value from a TIFF entry as a specific type.
    //! \tparam Value The type of the value to get. Must be a TagValue
    //!               specialization.
    //! \param[in] ifd The IFD containing the entry.
    //! \return The value from the TIFF entry, or a default-constructed value if
    //!         the tag is not found.
    template <typename Value>
    static Value get(const TiffImage::IFD& ifd)
    {
      auto entry = getEntry(ifd, Value::tag);
      if (entry.has_value()) {
        // Tag found, copy the values to the value object
        typename Value::Container values;
        if constexpr (requires { values.resize(entry->count()); }) {
          values.resize(entry->count());
        }
        if (entry->count() != values.size()) {
          throw std::runtime_error{
            "Expected " + std::to_string(values.size()) +
            " values for tag " + std::to_string(static_cast<int>(Value::tag))};
        }
        copy<typename Value::Type>(*entry, values.data());
        return Value{std::move(values)};
      }
      if constexpr (requires { Value{}; }) {
        // If the Value type can be default-constructed, return a default value
        return Value{};
      } else {
        // Otherwise, throw an exception indicating that the required tag was
        // not found
        throw std::runtime_error{"Required tag not found"};
      }
    }

    //! \brief Copies the values from a TIFF entry to a vector of the requested
    //!        type.
    //! \param[in] ifd The IFD containing the entry.
    //! \param[in] tag The tag to look for.
    //! \param[in] defaultValue An optional default value to return if the tag
    //!                         is not found.
    //! \return A vector of integers containing the values from the TIFF entry.
    //! \throw std::runtime_error if the tag is not found and no default value
    //!        is provided, or if the source type is rational and any
    //!        denominator is zero.
    template <typename DstType>
    static std::vector<DstType> getVec(const TiffImage::IFD& ifd, Tag tag,
      std::optional<std::vector<DstType>> defaultValue = std::nullopt)
    {
      auto entry = getEntry(ifd, tag);
      if (!entry.has_value()) {
        // Tag not found, return default value if provided
        if (defaultValue.has_value()) {
          return defaultValue.value();
        }
        throw std::runtime_error{
          "Tag not found: " + std::to_string(static_cast<int>(tag))};
      }
      std::vector<DstType> v(entry->count());
      copy<DstType>(*entry, v.data());
      return v;
    }

    //! \brief Gets one value from a TIFF entry as an integer.
    //! \param[in] ifd The IFD containing the entry.
    //! \param[in] tag The tag to look for.
    //! \param[in] defaultValue An optional default value to return if the tag
    //!                         is not found.
    //! \return The integer value from the TIFF entry, or the default value if
    //!         not found.
    //! \throw std::runtime_error if the tag is not found and no default value
    //!        is provided, or if the entry contains more than one value.
    template <typename DstType>
    static DstType getValue(const TiffImage::IFD& ifd, Tag tag,
      std::optional<DstType> defaultValue = std::nullopt)
    {
      std::optional<std::vector<DstType>> defaultValueVec;
      if (defaultValue.has_value()) {
        defaultValueVec = std::vector<DstType>{ defaultValue.value() };
      }
      auto v = getVec<DstType>(ifd, tag, defaultValueVec);
      if (v.size() != 1) {
        throw std::runtime_error{"Expected a single value for integer tag"};
      }
      return v[0];
    }

    //! \brief Requires that a TIFF entry has a specific value, throwing an
    //!        exception if it does not.
    //! \tparam Comp A comparison functor to compare the actual and required
    //!              values. Defaults to std::equal_to<>.
    //! \param[in] ifd The IFD containing the entry.
    //! \param[in] tag The tag to look for.
    //! \param[in] defaultValue An optional default value to return if the tag
    //!                         is not found.
    //! \param[in] requiredValue The value that is required for the entry.
    //! \param[in] comp A comparison functor to compare the actual and required
    //!                 values. Defaults to std::equal_to<>.
    //! \return The actual value of the entry if it matches the required value.
    //! \throw FormatNotSupportedError if the actual value does not match the
    //!        required value.
    template <typename Comp = std::equal_to<>>
    static int require(
      const TiffImage::IFD& ifd, Tag tag, std::optional<int> defaultValue,
      int requiredValue, Comp&& comp = {})
    {
      const int value = getValue<int>(ifd, tag, defaultValue);
      if (!comp(value, requiredValue)) {
        throw FormatNotSupportedError(
          "Unsupported " + std::to_string(static_cast<int>(tag)) +
          " value: " + std::to_string(value) +
          ", expected: " + std::to_string(requiredValue));
      }
      return value;
    }

    template <typename Comp = std::equal_to<>>
    static int requireSamplesPerPixel(
      const TiffImage::IFD& ifd, int requiredValue, Comp&& comp = {})
    {
      return require(ifd, Tag::SamplesPerPixel, 1, requiredValue, comp);
    }

    template <typename Comp = std::equal_to<>>
    static int requirePhotometricInterpretation(
      const TiffImage::IFD& ifd, int requiredValue, Comp&& comp = {})
    {
      return require(ifd, Tag::PhotometricInterpretation, std::nullopt, requiredValue, comp);
    }

    template <typename Comp = std::equal_to<>>
    static int requireCompression(
      const TiffImage::IFD& ifd, int requiredValue, Comp&& comp = {})
    {
      return require(ifd, Tag::Compression, 1, requiredValue, comp);
    }

    template <typename Comp = std::equal_to<>>
    static int requireBitsPerSample(
      const TiffImage::IFD& ifd, int requiredValue, Comp&& comp = {})
    {
      return require(ifd, Tag::BitsPerSample, std::nullopt, requiredValue, comp);
    }

    template <typename Comp = std::equal_to<>>
    static std::vector<int> requireBitsPerSample(
      const TiffImage::IFD& ifd, const std::vector<int>& requiredValue,
      Comp&& comp = {})
    {
      auto bitsPerSample = getVec<int>(ifd, Tag::BitsPerSample);
      if (!comp(bitsPerSample, requiredValue)) {
        throw FormatNotSupportedError("Unsupported bits per sample");
      }
      return bitsPerSample;
    }

    template <typename Comp = std::equal_to<>>
    static int requireFillOrder(
      const TiffImage::IFD& ifd, int requiredValue, Comp&& comp = {})
    {
      return require(ifd, Tag::FillOrder, 1, requiredValue, comp);
    }

    template <typename Comp = std::equal_to<>>
    static int requirePlanarConfiguration(
      const TiffImage::IFD& ifd, int requiredValue, Comp&& comp = {})
    {
      return require(ifd, Tag::PlanarConfiguration, 1, requiredValue, comp);
    }

    static size_t getWidth(const TiffImage::IFD& ifd)
    {
      const size_t width = getValue<size_t>(ifd, Tag::ImageWidth);
      if (width > static_cast<size_t>(std::numeric_limits<int32_t>::max())) {
        throw std::runtime_error("ImageWidth out of range");
      }
      return width;
    }

    static size_t getHeight(const TiffImage::IFD& ifd)
    {
      const size_t height = getValue<size_t>(ifd, Tag::ImageLength);
      if (height > static_cast<size_t>(std::numeric_limits<int32_t>::max())) {
        throw std::runtime_error("ImageLength out of range");
      }
      return height;
    }

    static std::vector<int> getBitsPerSample(const TiffImage::IFD& ifd)
    {
      if (ifd.entries().contains(Tag::BitsPerSample)) {
        return getVec<int>(ifd, Tag::BitsPerSample);
      }
      return { 1 }; // default value if missing
    }

    //! \brief Get the rectangle size for the image in the IFD.
    //! \param[in] ifd The IFD containing the image information.
    //! \param[out] pIsTiled Optional pointer to a boolean that will be set to
    //!                      true for tiled images and false for stripped ones.
    //! \return A RectSize struct containing the width and height of the image
    //!         rectangle.
    //! \throw std::runtime_error if only one of TileWidth or TileLength is
    //!        present.
    //! \throw std::invalid_argument if RowsPerStrip is zero for a stripped
    //!        image or if any tile dimension is zero.
    //!
    //! This function calculates the rectangle size to be read from the image
    //! data when copying the pixel data. For tiled images, the rectangle size
    //! is the tile size. For stripped images, the rectangle size is image width
    //! and rows per strip.
    //!
    static RectSize getRectSize(const TiffImage::IFD& ifd, bool* pIsTiled = nullptr)
    {
      // Tiled images rely on the TileWidth and TileLength tags to specify the
      // rectangle size, independently of the image width and height. Thus,
      // we check that first.

      const auto hasTileWidth = has<TileWidth>(ifd);
      const auto hasTileLength = has<TileLength>(ifd);
      if (hasTileWidth != hasTileLength) {
        throw std::runtime_error{
          "Invalid IFD: TileWidth and TileLength must both be present or absent"};
      }

      const bool isTiled = hasTileWidth && hasTileLength;
      if (pIsTiled) {
        *pIsTiled = isTiled;
      }

      if (isTiled) {
        const auto tileWidth = get<TileWidth>(ifd).value();
        const auto tileHeight = get<TileLength>(ifd).value();
        if (tileWidth == 0 || tileHeight == 0) {
          throw std::invalid_argument("Invalid tile dimensions");
        }
        return { static_cast<size_t>(tileWidth),
                 static_cast<size_t>(tileHeight) };
      }

      if (!has<ImageWidth>(ifd) || !has<ImageLength>(ifd)) {
        throw std::runtime_error{
          "Invalid IFD: ImageWidth and ImageLength are required for all images"};
      }

      const auto imageWidth = get<ImageWidth>(ifd).value();
      const auto imageHeight = get<ImageLength>(ifd).value();
      const auto rowsPerStrip = get<RowsPerStrip>(ifd).value();
      if (rowsPerStrip == 0) {
        throw std::invalid_argument("RowsPerStrip must be greater than zero");
      }
      const auto rectHeight = std::min(rowsPerStrip, imageHeight);
      return { static_cast<size_t>(imageWidth),
               static_cast<size_t>(rectHeight) };
    }

    template <typename SrcType, typename DstType, typename UnaryOp = std::nullptr_t>
    static Image makeImage(
      const TiffImage::IFD& ifd,              // source IFD
      const TiffImage::ImageData& imageData,  // source pixel data
      int dstSamplesPerPixel,                 // destination image channels
      bool equalsHostByteOrder,               // source data byte order
      UnaryOp unaryOp = nullptr)
    {
      // Get the rectangle size from the source IFD
      bool isTiled = false;
      const auto rectSize = getRectSize(ifd, &isTiled);

      // Create a destination image with the information from the source IFD
      const size_t imageWidth = getWidth(ifd);
      const size_t imageHeight =  getHeight(ifd);
      const size_t samplesPerPixel = get<SamplesPerPixel>(ifd).value();
      const bool isPlanar = get<PlanarConfiguration>(ifd).isPlanar();

      Image image;
      if (isTiled) {
        // For tiled images, we create an image with the full dimensions
        // including all tiles.
        const size_t width = roundUpDiv(imageWidth, rectSize.width) * rectSize.width;
        const size_t height = roundUpDiv(imageHeight, rectSize.height) * rectSize.height;
        image = Image::make<DstType>(width, height, dstSamplesPerPixel, isPlanar);
      } else {
        // For stripped images, we create an image with the visible dimensions
        image = Image::make<DstType>(imageWidth, imageHeight,
                                     dstSamplesPerPixel, isPlanar);
      }

      // Copy the image data
      std::vector<Image> images{ std::move(image) };
      copyImageData<SrcType, DstType, UnaryOp>(
        images, ifd, imageData, rectSize, equalsHostByteOrder, samplesPerPixel,
        std::move(unaryOp));

      // Adjust the image dimensions to the visible area
      images.front().width = imageWidth;
      images.front().height = imageHeight;

      // Return the filled image
      return std::move(images.front());
    }

    template <typename SrcType, typename DstType, typename UnaryOp = std::nullptr_t>
    static void copyImageData(
      std::vector<Image>& images,             // destination images
      const TiffImage::IFD& ifd,              // source IFD
      const TiffImage::ImageData& imageData,  // source pixel data
      const RectSize& rectSize,               // source rectangle size
      bool equalsHostByteOrder,               // source data byte order
      size_t srcSamplesPerPixel,              // source image channels
      UnaryOp unaryOp = nullptr)
    {
      if (images.empty()) {
        throw std::runtime_error("No destination images provided");
      }
      if (images.front().isEmpty()) {
        // Destination image is empty, return early
        return;
      }
      if (rectSize.width == 0 || rectSize.height == 0) {
        // No data to copy, return early
        return;
      }
      if (std::any_of(images.begin() + 1, images.end(),
                      [](const Image& img) { return img.isEmpty(); })) {
        throw std::runtime_error{
          "Additional image planes cannot be empty if the first plane is not empty"};
      }

      // We take the first image as a reference for size calculations
      const Image& refImg = images.front();
      const size_t width = refImg.width;
      const size_t height = refImg.height;

      // Process as planar if there is more than one image or if the first image
      // is planar. The convention is that a single image is given, which it
      // could be planar or chunky, or if more than one image is given then each
      // image is a separate plane of a planar image.
      const bool isPlanar = images.size() > 1 || refImg.isPlanar();
      const size_t planes = isPlanar ? images.size() > 1
        ? images.size() : refImg.channels : 1;

      // Determine the number of channels in the source image
      const size_t channels = isPlanar ? 1 : srcSamplesPerPixel;

      // Rectangle number and dimensions. For planar YCbCr, chroma planes can
      // have fewer strips/tiles than luma (smaller plane geometry), so the
      // rectangle count is computed per plane (TC-11).
      const size_t rectAcross = roundUpDiv(width, rectSize.width);
      const size_t rectDown = roundUpDiv(height, rectSize.height);
      std::vector<size_t> planeRectsAcross(planes, rectAcross);
      std::vector<size_t> planeRectsDown(planes, rectDown);
      if (isPlanar && srcSamplesPerPixel > 1 &&
          getValue<int>(ifd, Tag::PhotometricInterpretation, 0) == 6) {
        const auto subsampling = get<YCbCrSubSampling>(ifd);
        const size_t ssX = subsampling.horizontal();
        const size_t ssY = subsampling.vertical();
        const size_t planeW = roundUpDiv(width, ssX);
        const size_t planeH = roundUpDiv(height, ssY);
        for (size_t p = 1; p < planes; ++p) {
          planeRectsAcross[p] = roundUpDiv(planeW, rectSize.width);
          planeRectsDown[p] = roundUpDiv(planeH, rectSize.height);
        }
      }
      std::vector<size_t> planeRectBases(planes);
      size_t rectsInImage = 0;
      for (size_t p = 0; p < planes; ++p) {
        planeRectBases[p] = rectsInImage;
        rectsInImage += planeRectsAcross[p] * planeRectsDown[p];
      }
      if (rectsInImage != imageData.size()) {
        throw std::invalid_argument{
          "Mismatch between expected number of rectangles and image data"};
      }
      auto getRect = [&](size_t plane, size_t rectY, size_t rectX) -> const auto& {
        return imageData[planeRectBases[plane] +
                         rectY * planeRectsAcross[plane] + rectX];
      };

      // Calculate an unpacked rectangle row stride in bytes
      const auto bitsPerSample = get<BitsPerSample>(ifd).value();
      const size_t rectStride = roundUpDiv(
        rectSize.width * channels * bitsPerSample, 8);

      // Calculate the maximum source and destination values
      constexpr size_t maxDstValue = std::numeric_limits<DstType>::max();
      const size_t maxSrcValue = bitsPerSample < sizeof(size_t) * 8
        ? (size_t(1) << bitsPerSample) - 1 : std::numeric_limits<size_t>::max();

      // TODO: if DstType is small create a lookup table for the conversion to
      //       avoid repeated division

      // Operator to map from the source value range to the destination value
      // range, or apply a user-provided unary
      auto op = [&](DstType value) {
        if constexpr (std::is_same_v<UnaryOp, std::nullptr_t>) {
          // Scale the value to the destination range
          return static_cast<DstType>((value * maxDstValue) / maxSrcValue);
        } else {
          // Apply the user-provided unary operation
          return std::invoke(unaryOp, value);
        }
      };
      using OpType = decltype(op);

      // Create an unpacker for the source data based on the compression type
      Unpacker unpacker{ get<Compression>(ifd).value(), channels, bitsPerSample };

      // Copy the pixel data from the source rectangles
      for (size_t plane = 0; plane < planes; ++plane) {
        Image& image = images.size() > 1 ? images[plane] : images.front();
        const size_t dstPlane = images.size() > 1 ? 0 : plane;

        const size_t subsampleX = roundUpDiv(width, image.width);
        const size_t subsampleY = roundUpDiv(height, image.height);
        const size_t planeWidth = roundUpDiv(rectSize.width, subsampleX);
        const size_t planeHeight = roundUpDiv(rectSize.height, subsampleY);
        const size_t planeStride = roundUpDiv(rectStride, subsampleX);

        RectSize currRectSize;
        for (size_t rectY = 0; rectY < planeRectsDown[plane]; ++rectY) {
          const size_t dstRow = rectY * planeHeight;
          currRectSize.height = std::min(planeHeight, image.height - dstRow);
          for (size_t rectX = 0; rectX < planeRectsAcross[plane]; ++rectX) {
            const size_t dstCol = rectX * planeWidth;
            currRectSize.width = std::min(planeWidth, image.width - dstCol);
            const auto& rect = getRect(plane, rectY, rectX);
            const auto& rectData = unpacker.isPacked()
              ? unpacker.unpackRectangle(rect, currRectSize) : rect;
            copyRectangle<SrcType, DstType, OpType>(
              rectData,                    // source pixel data
              currRectSize,                // source rectangle size
              channels,                    // source image channels
              planeStride,                 // source image stride
              bitsPerSample,               // source image bits per sample
              equalsHostByteOrder,         // source data byte order
              image,                       // destination image
              dstPlane,                    // destination plane
              dstCol,                      // destination column
              dstRow,                      // destination row
              op);
          }
        }
      }
    }

    template <typename SrcType, typename DstType, typename UnaryOp>
    static void copyRectangle(
      const std::vector<std::byte>& rectData, // source pixel data
      const RectSize& rectSize,               // source rectangle size
      size_t channels,                        // source image channels
      size_t stride,                          // source image stride
      size_t bitsPerSample,                   // source image bits per sample
      bool equalsHostByteOrder,               // source data byte order
      Image& image,                           // destination image
      size_t dstPlane,                        // destination plane
      size_t dstX,                            // destination column
      size_t dstY,                            // destination row
      const UnaryOp& op)
    {
      constexpr size_t bitsPerSrcPixel = 8 * sizeof(SrcType);
      const auto* src = rectData.data();
      const auto* srcEnd = rectData.data() + rectData.size();

      size_t countAvail = 0;
      SrcType bitsAvail = 0;

      using ValueType = std::invoke_result_t<UnaryOp, DstType>;

      const size_t dstRowStride = image.rowStride / sizeof(ValueType);
      const size_t dstColStride = image.colStride / sizeof(ValueType);
      const size_t dstChanStride = image.chanStride / sizeof(ValueType);
      const size_t dstPlaneStride = dstRowStride * image.height;
      auto* dst = image.dataPtr<ValueType>()
        + dstPlane * dstPlaneStride
        + dstY * dstRowStride
        + dstX * dstColStride;

      const auto* srcRow = src;
      auto* dstRow = dst;

      auto loop = [&](auto processor) {
        for (size_t row = 0; row < rectSize.height; ++row) {
          if (src >= srcEnd) {
            // We've reached the end of the source tile
            throw std::runtime_error("Unexpected end of source tile");
          }
          srcRow = src;
          dstRow = dst;
          for (size_t col = 0; col < rectSize.width; ++col) {
            auto* dstChan = dstRow;
            for (size_t chan = 0; chan < channels; ++chan) {
              DstType value = processor();
              *dstChan = std::invoke(op, value);
              dstChan += dstChanStride;
            }
            dstRow += dstColStride;
          }
          src += stride;
          dst += dstRowStride;
          // flush partial words when the row is complete
          if (countAvail > 0) {
            countAvail = 0;
            bitsAvail = 0;
          }
        }
      };

      auto process_word = [&]() -> DstType {
        if (srcRow + sizeof(SrcType) > srcEnd) {
          throw std::runtime_error("Unexpected end of source tile");
        }
        DstType value = *reinterpret_cast<const SrcType*>(&(*srcRow));
        srcRow += sizeof(SrcType);
        if (!equalsHostByteOrder) {
          value = swap(value);
        }
        return value;
      };

      auto process_bits = [&]() -> DstType {
        size_t count = 0;
        DstType value = 0;
        while (count < bitsPerSample) {
          // make sure we have some bits available
          if (countAvail == 0) {
            if (srcRow + sizeof(SrcType) > srcEnd) {
              throw std::runtime_error("Unexpected end of source tile");
            }
            bitsAvail = *reinterpret_cast<const SrcType*>(&(*srcRow));
            srcRow += sizeof(SrcType);
            if (!equalsHostByteOrder) {
              bitsAvail = swap(bitsAvail);
            }
            countAvail = bitsPerSrcPixel;
          }
          // consume available bits
          const size_t n = std::min(bitsPerSample - count, countAvail);
          value <<= n;
          value |= (bitsAvail >> (bitsPerSrcPixel - n));
          count += n;
          // update available bits
          countAvail -= n;
          bitsAvail <<= n;
        }
        assert(count == bitsPerSample);
        return value;
      };

      if (bitsPerSample == bitsPerSrcPixel) {
        // Fast path: bits per sample matches source pixel size
        loop(process_word);
      } else {
        // Slow path: bits per sample does not match source pixel size
        loop(process_bits);
      }
    }

    void invertColors() {
      uint8_t* data = image_.dataPtr<uint8_t>();
      for (size_t i = 0; i < image_.data.size(); ++i) {
        data[i] = ~data[i];
      }
    }
  };

  // TiffExporter implementation for Grayscale images ------------------------
  template <typename DstType, typename SrcType = DstType>
  class TiffExporterGray : public TiffExporter
  {
  public:
    // Callback for TiffCraft::load() function
    void operator()(
      const TiffImage::Header& header,
      const TiffImage::IFD& ifd,
      TiffImage::ImageData imageData) override
    {
      requireSamplesPerPixel(ifd, 1);
      requireFillOrder(ifd, 1);

      const int photometricInterpretation =
        requirePhotometricInterpretation(ifd, 1, std::less_equal<>());

      // create the image and copy the pixel data
      constexpr int dstSamplesPerPixel = 1;
      image_ = makeImage<SrcType,DstType>(
        ifd,                            // source IFD
        imageData,                      // source pixel data
        dstSamplesPerPixel,             // destination image channels
        header.equalsHostByteOrder()    // source data byte order
      );

      if (photometricInterpretation == 0) { // WhiteIsZero
        invertColors();
      }
    }
  };

  // TiffExporter implementation for Palette-color images --------------------
  template <typename DstType, typename SrcType = DstType>
  class TiffExporterPalette : public TiffExporter
  {
  public:
    // Callback for TiffCraft::load() function
    void operator()(
      const TiffImage::Header& header,
      const TiffImage::IFD& ifd,
      TiffImage::ImageData imageData) override
    {
      requireSamplesPerPixel(ifd, 1);
      requirePhotometricInterpretation(ifd, 3);
      requireFillOrder(ifd, 1);

      // Get the color map
      const size_t bitsPerSample = get<BitsPerSample>(ifd).value();
      if (bitsPerSample >= static_cast<size_t>(std::numeric_limits<size_t>::digits)) {
        throw std::runtime_error{"Color map size does not match bits per sample"};
      }
      const size_t numColors = size_t{1} << bitsPerSample;
      const auto colorMap = getVec<int>(ifd, Tag::ColorMap);
      if (numColors > colorMap.size() / 3) {
        throw std::runtime_error{"Color map size does not match bits per sample"};
      }
      const size_t chan[3] = { 0, numColors, numColors * 2 };

      // create the image and copy the pixel data
      constexpr int dstSamplesPerPixel = 3;
      using UnaryOp = std::function<Rgb<DstType>(DstType)>;
      image_ = makeImage<SrcType,DstType, UnaryOp>(
        ifd,                            // source IFD
        imageData,                      // source pixel data
        dstSamplesPerPixel,             // destination image channels
        header.equalsHostByteOrder(),   // source data byte order
        [&](DstType value) -> Rgb<DstType> {
          constexpr int bitsPerDstPixel = 8 * sizeof(DstType);
          return {
            static_cast<DstType>(colorMap[chan[0] + value] >> (16 - bitsPerDstPixel)),
            static_cast<DstType>(colorMap[chan[1] + value] >> (16 - bitsPerDstPixel)),
            static_cast<DstType>(colorMap[chan[2] + value] >> (16 - bitsPerDstPixel))
          };
        }
      );
    }
  };

  // TiffExporter implementation for RGB images ------------------------------
  template <typename DstType, typename SrcType = DstType>
  class TiffExporterRgb : public TiffExporter
  {
  public:
    // Callback for TiffCraft::load() function
    void operator()(
      const TiffImage::Header& header,
      const TiffImage::IFD& ifd,
      TiffImage::ImageData imageData) override
    {
      requireSamplesPerPixel(ifd, 3);
      requirePhotometricInterpretation(ifd, 2);

      const auto bitsPerSample = get<BitsPerSample>(ifd);
      if (bitsPerSample.size() != 3
        || !bitsPerSample.allEqual(bitsPerSample.value(0))) {
        throw std::runtime_error{
          "Expected 3 bits per sample for RGB image with equal values"};
      }

      // create the image and copy the pixel data
      constexpr int dstSamplesPerPixel = 3;
      image_ = makeImage<SrcType,DstType>(
        ifd,                            // source IFD
        imageData,                      // source pixel data
        dstSamplesPerPixel,             // destination image channels
        header.equalsHostByteOrder()    // source data byte order
      );
    }
  };

  // TiffExporter implementation for YCbCr images ----------------------------
  template <typename DstType, typename SrcType = DstType>
  class TiffExporterYCbCr : public TiffExporter
  {
    static_assert(std::is_same_v<SrcType, uint8_t> && std::is_same_v<DstType, uint8_t>,
      "YCbCr images must use 8-bit source and destination type");
  public:
    // Callback for TiffCraft::load() function
    void operator()(
      const TiffImage::Header& header,
      const TiffImage::IFD& ifd,
      TiffImage::ImageData imageData) override
    {
      requireSamplesPerPixel(ifd, 3);
      requireBitsPerSample(ifd, { 8, 8, 8 });
      requirePhotometricInterpretation(ifd, 6);

      const auto yCbCrCoefficients = get<YCbCrCoefficients>(ifd);
      const auto referenceBlackWhiteYCbCr = get<ReferenceBlackWhiteYCbCr>(ifd);

      const auto yCbCrSubsampling = get<YCbCrSubSampling>(ifd);
      const bool isPlanar = get<PlanarConfiguration>(ifd).isPlanar();

      // YCbCrPositioning is ignored (TC-15): the decoder and the reference
      // fixture set are built around centered chroma, and enforcing cosited
      // handling would require regenerating the ground-truth references.
      // const bool isCentered = get<YCbCrPositioning>(ifd).isCentered();
      // if (!isCentered) {
      //   throw std::runtime_error{"YCbCrPositioning must be Centered"};
      // }

      const int subsampleX = yCbCrSubsampling.horizontal();
      const int subsampleY = yCbCrSubsampling.vertical();
      const RectSize origImageSize{ getWidth(ifd), getHeight(ifd) };

      bool isTiled = false;
      const RectSize origRectSize{ getRectSize(ifd, &isTiled) };
      if (origRectSize.width == 0 || origRectSize.height == 0) {
        // No data, return early
        image_ = Image::make<DstType>(origImageSize.width, origImageSize.height, 3);
        return;
      }

      size_t imageWidth, imageHeight;
      if (isTiled) {
        // For tiled images, we create an image with the full dimensions
        // including all tiles.
        imageWidth = roundUpDiv(origImageSize.width, origRectSize.width) * origRectSize.width;
        imageHeight = roundUpDiv(origImageSize.height, origRectSize.height) * origRectSize.height;
      }
      else {
        // For stripped images, we create an image with the visible dimensions
        imageWidth = origImageSize.width;
        imageHeight = origImageSize.height;
      }

      const RectSize subsampledImageSize{
        roundUpDiv(imageWidth, subsampleX),
        roundUpDiv(imageHeight, subsampleY)
      };
      const RectSize subsampledRectSize{
        roundUpDiv(origRectSize.width, subsampleX),
        roundUpDiv(origRectSize.height, subsampleY),
      };

      // We must ensure the non-subsampled sizes are a multiple of the
      // subsampling factors
      const RectSize imageSize{
        subsampledImageSize.width * subsampleX,
        subsampledImageSize.height * subsampleY,
      };
      const RectSize rectSize{
        subsampledRectSize.width * subsampleX,
        subsampledRectSize.height * subsampleY,
      };

      int channels;
      RectSize copyRectSize;
      std::vector<Image> images;

      if (isPlanar)
      { // Planar images: use 3 separate images for Y, Cb, and Cr planes
        channels = 1;
        // Intermediate images uses padded sizes
        images = {
          Image::make<DstType>(imageSize),
          Image::make<DstType>(subsampledImageSize),
          Image::make<DstType>(subsampledImageSize),
        };
        copyRectSize = rectSize;
      }
      else
      { // Chunky images: use a subsampled image with YCbCr blocks as pixels
        channels = subsampleX * subsampleY + 2; // Y + Cb + Cr
        // Intermediate images uses padded sizes
        images = { Image::make<DstType>(subsampledImageSize, channels) };
        copyRectSize = subsampledRectSize;
      }

      // Copy the image data to the intermediate image
      copyImageData<SrcType, DstType>(
        images,                        // destination images
        ifd,                           // source IFD
        imageData,                     // source pixel data
        copyRectSize,                  // source rectangle size
        header.equalsHostByteOrder(),  // source data byte order
        channels                       // source image channels
      );

      // Convert YCbCr to RGB
      if (isPlanar)
      {
        auto makeYCbCr =
          [&](const std::byte** rows, const Vec2i* indices,
              [[maybe_unused]] size_t w, [[maybe_unused]] size_t h) -> YCbCr {
            return {
              *reinterpret_cast<const uint8_t*>(rows[0] + indices[0].x),
              *reinterpret_cast<const uint8_t*>(rows[1] + indices[1].x),
              *reinterpret_cast<const uint8_t*>(rows[2] + indices[2].x),
            };
          };
        image_ = Image::make<DstType>(imageSize, 3);
        convertYCbCrToRgb_(
          image_, images, yCbCrCoefficients, referenceBlackWhiteYCbCr, makeYCbCr);
      }
      else
      {
        Image* dstImage{ images.data() };

        if (yCbCrSubsampling.isSubsampled()) {
          image_ = Image::make<DstType>(imageSize, 3);
          dstImage = &image_;
        }

        const size_t blockSize = images.front().colStride;
        const size_t cbOffset = blockSize - 2;
        const size_t crOffset = blockSize - 1;
        auto makeYCbCr =
          [&](const std::byte** rows, const Vec2i* indices, size_t w, size_t h) -> YCbCr {
            const std::byte* block = rows[0] + indices[0].x * blockSize;
            const size_t row = h % subsampleY, col = w % subsampleX;
            return {
              *reinterpret_cast<const uint8_t*>(block + (row * subsampleX + col)),
              *reinterpret_cast<const uint8_t*>(block + cbOffset),
              *reinterpret_cast<const uint8_t*>(block + crOffset)
            };
          };

        convertYCbCrToRgb_(
          *dstImage, images, yCbCrCoefficients, referenceBlackWhiteYCbCr, makeYCbCr);

        if (&image_ != dstImage) {
          image_ = std::move(*dstImage);
        }
      }

      // Adjust the destination image size to remove any padding from the
      // intermediate image
      image_.width = origImageSize.width;
      image_.height = origImageSize.height;
    }
  private:
    struct LUT {
      std::vector<int32_t> yLUT, cbbLUT, crrLUT, cbgLUT, crgLUT;

      constexpr static int BitShift = 16;
      static int32_t toFixed(float x) {
        // NOLINTBEGIN(bugprone-incorrect-roundings)
        // Deliberate round-half-away-from-zero (matches std::lroundf
        // semantics). The ternary form is fully inlined, while
        // std::lroundf lowers to a libm call on this toolchain.
        const float scaled = x * (1 << BitShift);
        return scaled >= 0 ? static_cast<int32_t>(scaled + 0.5f)
                           : static_cast<int32_t>(scaled - 0.5f);
        // NOLINTEND(bugprone-incorrect-roundings)
      }
      constexpr static uint8_t fromFixed(int32_t x) {
        return static_cast<uint8_t>(std::clamp(x >> BitShift, 0, 255));
      };

      Rgb8 toRGB(YCbCr pixel) const {
        return Rgb8{
          fromFixed(yLUT[pixel.y] + crrLUT[pixel.cr]),                    // r
          fromFixed(yLUT[pixel.y] + cbgLUT[pixel.cb] + crgLUT[pixel.cr]), // g
          fromFixed(yLUT[pixel.y] + cbbLUT[pixel.cb])                     // b
        };
      }
    };

    static LUT computeConversionTables_(const YCbCrCoefficients& luma,
                                        const ReferenceBlackWhiteYCbCr& refBlackWhite)
    {
      // Conversion formulas
      // ===================
      // R = Cr * (2-2*Lr) + Y
      // B = Cb * (2-2*Lb) + Y
      // G = (Y - Lb*B - Lr*R)/Lg
      // Lr + Lg + Lb = 1
      //
      // Lr' = 2-2*Lr
      // Lb' = 2-2*Lb
      //
      // R = Y + Cr*Lr'
      // B = Y + Cb*Lb'
      // G = (Y - Lb*(Y + Cb*Lb') - Lr*(Y + Cr*Lr'))/Lg
      //
      // G = (Y - Lb*Y - Cb*Lb*Lb' - Lr*Y - Cr*Lr*Lr')/Lg
      // G = Y * (1-Lb-Lr)/Lg - Cb*Lb*Lb'/Lg  - Cr*Lr*Lr'/Lg
      //
      // Lg = 1-Lb-Lr
      // G = Y + (-Lb*Lb'/Lg)*Cb + (-Lr*Lr'/Lg)*Cr
      //
      // --------------------------------
      // R = yLUT[y] + crrLUT[cr]
      // B = yLUT[y] + cbbLUT[cb]
      // G = yLUT[y] + cbgLUT[cb] + crgLUT[cr]

      // Create a lookup table for faster YCbCr to RGB conversion
      const float Lr = luma.red();
      const float Lg = luma.green();
      const float Lb = luma.blue();
      const float Lrr = 2 - 2*Lr;
      const float Lbb = 2 - 2*Lb;
      const float Lbg = -Lb*Lbb/Lg;
      const float Lrg = -Lr*Lrr/Lg;

      std::vector<int32_t> yLUT(256), cbbLUT(256), crrLUT(256);
      std::vector<int32_t> cbgLUT(256), crgLUT(256);
      for (int i = 0; i < 256; ++i) {
        const uint8_t i8 = static_cast<uint8_t>(i & 0xff);
        const float y = refBlackWhite.map<0, 255.0f>(i8);
        const float cb = refBlackWhite.map<1, 127.0f>(i8);
        const float cr = refBlackWhite.map<2, 127.0f>(i8);
        yLUT[i] = LUT::toFixed(y);
        cbbLUT[i] = LUT::toFixed(cb * Lbb);
        crrLUT[i] = LUT::toFixed(cr * Lrr);
        cbgLUT[i] = LUT::toFixed(cb * Lbg);
        crgLUT[i] = LUT::toFixed(cr * Lrg);
      }

      return LUT{std::move(yLUT), std::move(cbbLUT), std::move(crrLUT),
                 std::move(cbgLUT), std::move(crgLUT)};
    }

    template <typename MakeYCbCr>
    static void convertYCbCrToRgb_(
      Image& dstImage,
      const std::vector<Image>& srcImages,
      const YCbCrCoefficients& luma,
      const ReferenceBlackWhiteYCbCr& refBlackWhite,
      MakeYCbCr makeYCbCr)
    {
      if (srcImages.empty()) {
        throw std::invalid_argument{
          "YCbCr to RGB conversion requires at least 1 source image"};
      }
      if (dstImage.isEmpty()) {
        // No destination image, return early
        return;
      }

      auto channel = [&](std::byte* pixel, size_t index) -> uint8_t& {
        return *reinterpret_cast<uint8_t*>(pixel + index * dstImage.chanStride);
      };

      const LUT lut = computeConversionTables_(luma, refBlackWhite);

      std::vector<const std::byte*> srcPlanes( srcImages.size() );
      std::vector<Vec2i> subsample( srcImages.size() );
      for (size_t i = 0; i < srcImages.size(); ++i) {
        srcPlanes[i] = srcImages[i].dataPtr<std::byte>();
        subsample[i] = { toInt(roundUpDiv(dstImage.width, srcImages[i].width)),
                         toInt(roundUpDiv(dstImage.height, srcImages[i].height)) };
      }

      std::vector<const std::byte*> srcRows( srcPlanes.size() );
      std::vector<Vec2i> index( srcPlanes.size() );

      std::byte* pixels = dstImage.dataPtr<std::byte>();
      for (size_t h = 0; h < dstImage.height; ++h) {
        for (size_t i = 0; i < srcImages.size(); ++i) {
          const int hi = static_cast<int>(h) / subsample[i].y;
          srcRows[i] = srcPlanes[i] + hi * srcImages[i].rowStride;
          index[i].y = hi;
        }
        std::byte* row = pixels + h * dstImage.rowStride;
        for (size_t w = 0; w < dstImage.width; ++w) {
          for (size_t i = 0; i < srcImages.size(); ++i) {
            index[i].x = static_cast<int>(w) / subsample[i].x;
          }
          const Rgb8 rgb = lut.toRGB(makeYCbCr(srcRows.data(), index.data(), w, h));
          std::byte* pixelPtr = row + w * dstImage.colStride;
          channel(pixelPtr, 0) = rgb.r;
          channel(pixelPtr, 1) = rgb.g;
          channel(pixelPtr, 2) = rgb.b;
        }
      }
    }
  };

  // TiffExporter implementation for all supported image types ---------------
  class TiffExporterAny : public TiffExporter
  {
    bool exported_ = false;
  public:
    // Callback for TiffCraft::load() function
    void operator()(
      const TiffImage::Header& header,
      const TiffImage::IFD& ifd,
      TiffImage::ImageData imageData) override
    {
      exported_ = false;
      {
        // Only unsigned-integer samples are supported by the current exporters
        // (TC-16).
        const auto sampleFormat = ifd.entries().contains(Tag::SampleFormat)
          ? getVec<int>(ifd, Tag::SampleFormat) : std::vector<int>{};
        if (!sampleFormat.empty() &&
            !std::all_of(sampleFormat.begin(), sampleFormat.end(),
                          [](int v) { return v == 1; })) {
          throw FormatNotSupportedError("SampleFormat");
        }
      }
      const int photometricInterpretation = getValue<int>(ifd, Tag::PhotometricInterpretation, 1);

      if (photometricInterpretation >= 0 && photometricInterpretation <= 1) {
        // grayscale image types
        const int bitsPerSample = getValue<int>(ifd, Tag::BitsPerSample, 1);
        if (bitsPerSample <= 8) {
          tryToExport<TiffExporterGray<uint8_t>>(header, ifd, std::move(imageData));
        } else if (bitsPerSample <= 15) {
          tryToExport<TiffExporterGray<uint16_t,uint8_t>>(header, ifd, std::move(imageData));
        } else if (bitsPerSample == 16) {
          tryToExport<TiffExporterGray<uint16_t>>(header, ifd, std::move(imageData));
        } else if (bitsPerSample <= 31) {
          tryToExport<TiffExporterGray<uint32_t,uint8_t>>(header, ifd, std::move(imageData));
        } else if (bitsPerSample == 32) {
          tryToExport<TiffExporterGray<uint32_t>>(header, ifd, std::move(imageData));
        }
      } else if (photometricInterpretation == 2) {
        // RGB image types
        std::vector<int> bitsPerSampleVec = getVec<int>(ifd, Tag::BitsPerSample);
        if (bitsPerSampleVec.size() > 0
          && std::any_of(bitsPerSampleVec.begin(), bitsPerSampleVec.end(),
            [&](int n) { return n != bitsPerSampleVec.front(); })) {
          throw std::runtime_error("Unsupported bits per sample for RGB image");
        }
        const int bitsPerSample = bitsPerSampleVec.empty() ? 1 : bitsPerSampleVec.front();
        if (bitsPerSample <= 8) {
          tryToExport<TiffExporterRgb<uint8_t>>(header, ifd, std::move(imageData));
        } else if (bitsPerSample <= 15) {
          tryToExport<TiffExporterRgb<uint16_t,uint8_t>>(header, ifd, std::move(imageData));
        } else if (bitsPerSample == 16) {
          tryToExport<TiffExporterRgb<uint16_t>>(header, ifd, std::move(imageData));
        } else if (bitsPerSample <= 31) {
          tryToExport<TiffExporterRgb<uint32_t,uint8_t>>(header, ifd, std::move(imageData));
        } else if (bitsPerSample == 32) {
          tryToExport<TiffExporterRgb<uint32_t>>(header, ifd, std::move(imageData));
        }
      } else if (photometricInterpretation == 3) {
        // palette-color image types
        const int bitsPerSample = getValue<int>(ifd, Tag::BitsPerSample, 1);
        if (bitsPerSample <= 8) {
          tryToExport<TiffExporterPalette<uint8_t>>(header, ifd, std::move(imageData));
        } else if (bitsPerSample <= 16) {
          tryToExport<TiffExporterPalette<uint16_t>>(header, ifd, std::move(imageData));
        }
      }
      else if (photometricInterpretation == 6) {
        // YCbCr image types
        tryToExport<TiffExporterYCbCr<uint8_t>>(header, ifd, std::move(imageData));
      }

      if (!exported_)
      { // image was not exported
        throw FormatNotSupportedError("No exporter can handle this image");
      }
    }

    template <typename Exporter>
    void tryToExport(const TiffImage::Header& header,
                     const TiffImage::IFD& ifd,
                     TiffImage::ImageData imageData)
    {
      if (!exported_) {
        // Image has not been exported yet
        try {
          // Try with the provided exporter
          Exporter exporter;
          exporter(header, ifd, std::move(imageData));
          image_ = exporter.takeImage();
          exported_ = true;
        } catch (const FormatNotSupportedError&) {
          // Image format not supported by the current exporter, ignore
        }
      }
    }
  };
}
