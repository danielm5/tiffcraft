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
// and copy them to a simple flat-buffer of 8, 16, 32, or 64 bits per channel. This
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

#include <initializer_list>
#include <functional>
#include <algorithm>
#include <cmath>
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

  //! \brief A 2-dimensional size with size_t components.
  using Size2 = Vec2<size_t>;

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
    //! \throw std::overflow_error if the buffer size computation overflows.
    //!
    //! This function creates an Image with the specified dimensions and pixel
    //! format. This includes allocating the pixel data buffer and setting the
    //! appropriate strides for row, column, and channel access. The pixel data
    //! is initialized to zero.
    template <typename T>
    static Image make(size_t width, size_t height, size_t channels = 1, bool isPlanar = false)
    {
      constexpr size_t sT = static_cast<size_t>(sizeof(T));
      size_t rowStride, colStride, chanStride;
      if (isPlanar) {
        rowStride = checkedMul(width, sT);
        colStride = sT;
        chanStride = checkedMul(width, height, sT);
      } else {
        rowStride = checkedMul(width, channels, sT);
        colStride = checkedMul(channels, sT);
        chanStride = sT;
      }
      const size_t bitDepth = sT * 8;
      const size_t dataSize = checkedMul(width, height, channels, sT);
      return Image{
        width, height, channels,            // width, height, channels
        rowStride, colStride, chanStride,   // strides: row, column, channel
        bitDepth,                           // bit depth
        std::vector<std::byte>(dataSize) };
    }

    //! \brief Create an Image with the specified dimensions and pixel format.
    //! \tparam T The pixel type (e.g., uint8_t, uint16_t, float).
    //! \param[in] rectSize The size of the image rectangle (width and height).
    //! \param[in] channels The number of color channels (default is 1).
    //! \param[in] isPlanar Whether the image is planar (default is false).
    //! \return The created Image.
    //!
    //! Same as `make<T>(size_t width, size_t height, size_t channels, bool
    //! isPlanar)`, but takes a `RectSize` struct instead of separate width and
    //! height parameters.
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

  //! \brief Exception class for cases where a tag value cannot be determined.
  //!
  //! Tag values are determined either from IFD entries or from default values.
  //! If neither is available, this exception is thrown to indicate that the tag
  //! value cannot be determined.
  class CannotDetermineTagValue : public std::runtime_error
  {
  public:
    explicit CannotDetermineTagValue(const std::string& tag)
      : std::runtime_error{"Cannot determine tag value for: " + tag} {}
  };

  //! \brief Exception class for cases where a format is not supported.
  //!
  //! This exception is thrown by the exporters when they encounter a TIFF
  //! format that they do not support.
  class FormatNotSupportedError : public std::runtime_error
  {
  public:
    explicit FormatNotSupportedError(const std::string& format)
      : std::runtime_error{"Format not supported: " + format} {}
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

  struct PhotometricInterpretation : public TagShort<Tag::PhotometricInterpretation> {
    constexpr static Type defaultValue = 1;
    PhotometricInterpretation(Type value = defaultValue) : TagShort{Container{std::move(value)}} {}
    PhotometricInterpretation(Container values) : TagShort{std::move(values)} {}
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

  //! \brief Tag value class for SampleFormat (one value per channel).
  //!
  //! Valid values are 1 (unsigned integer), 2 (signed integer), 3 (IEEE FP),
  //! and 4 (undefined). When the tag is absent, one default value (1) is used
  //! per SamplesPerPixel, or a single 1 if SamplesPerPixel is also absent.
  struct SampleFormat : public TagVector<Tag::SampleFormat, uint16_t> {
    constexpr static Type defaultValue = 1;
    SampleFormat(Container vec = Container{defaultValue}) : TagVector{std::move(vec)} {
      for (const auto& v : values()) {
        if (v < 1 || v > 4) {
          throw std::invalid_argument{"Invalid SampleFormat value"};
        }
      }
    }
    static SampleFormat makeFromIFD(const TiffImage::IFD& ifd)
    {
      Container vec{defaultValue};
      if (auto entry = ifd.get(tag)) {
        // Tag found, copy the values to the value object
        vec.resize(entry->count());
        entry->template copyAs<Type>(vec.data());
      } else if ((entry = ifd.get(Tag::SamplesPerPixel))) { // intentional assignment within conditional
        // SamplesPerPixel tag found, use its value to create a default SampleFormat
        const auto samplesPerPixel = entry->vector<typename SamplesPerPixel::Type>();
        if (samplesPerPixel.size() != 1) {
          throw std::runtime_error{"Invalid SamplesPerPixel value"};
        }
        vec.resize(samplesPerPixel.front());
        std::fill(vec.begin(), vec.end(), defaultValue);
      } else {
        /* use default value */
      }
      return SampleFormat{std::move(vec)};
    }
  };

  struct BitsPerSample : public TagVector<Tag::BitsPerSample, uint16_t> {
    constexpr static Type defaultValue = 1;
    BitsPerSample(Container vec = Container{defaultValue}) : TagVector{std::move(vec)} {
      for (const auto& v : values()) {
        if (v < 1 || v > 64) {
          throw std::invalid_argument{"Invalid BitsPerSample value"};
        }
      }
    }
    static BitsPerSample makeFromIFD(const TiffImage::IFD& ifd)
    {
      Container vec{defaultValue};
      if (auto entry = ifd.get(tag)) {
        // Tag found, copy the values to the value object
        vec.resize(entry->count());
        entry->template copyAs<Type>(vec.data());
      } else if ((entry = ifd.get(Tag::SamplesPerPixel))) { // intentional assignment within conditional
        // SamplesPerPixel tag found, use its value to create a default BitsPerSample
        const auto samplesPerPixel = entry->vector<typename SamplesPerPixel::Type>();
        if (samplesPerPixel.size() != 1) {
          throw std::runtime_error{"Invalid SamplesPerPixel value"};
        }
        vec.resize(samplesPerPixel.front());
        std::fill(vec.begin(), vec.end(), defaultValue);
      } else {
        /* use default value */
      }
      return BitsPerSample{std::move(vec)};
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

  struct FillOrder : public TagShort<Tag::FillOrder> {
    constexpr static Type defaultValue = 1;
    FillOrder(Type value = defaultValue) : FillOrder{Container{std::move(value)}} {}
    FillOrder(Container values) : TagShort{std::move(values)} {
      if (value() < 1 || value() > 2) {
        throw std::invalid_argument{"Invalid FillOrder value"};
      }
    }
  };

  struct Compression : public TagShort<Tag::Compression> {
    constexpr static Type None = 1, defaultValue = None;
    constexpr static Type PackBits = 32773;
    Compression(Type value = defaultValue) : Compression{Container{std::move(value)}} {}
    Compression(Container values) : TagShort{std::move(values)} {}
    bool isUncompressed() const { return value() == None; }
    bool isPackBits() const { return value() == PackBits; }
  };

  //! \brief Tag value class for ColorMap (three 16-bit tables: red, green, blue).
  struct ColorMap : public TagVector<Tag::ColorMap, uint16_t> {
    using TagVector::TagVector;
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
      if (!std::isfinite(sum) || sum < 0.999f || sum > 1.001f) {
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

#if defined(__cpp_nontype_template_args) && \
    __cpp_nontype_template_args >= 201911L
    // Floating-point NTTP supported
#define TIFFCRAFT_HAS_FLOAT_NTTP 1
#else
#define TIFFCRAFT_HAS_FLOAT_NTTP 0
#endif

  struct ReferenceBlackWhiteYCbCr_Defaults{
    constexpr static float R1 =   0.0f, R2 = 255.0f,
                           G1 = 128.0f, G2 = 255.0f,
                           B1 = 128.0f, B2 = 255.0f;
  };

  template <typename ReferenceDefaults>
  struct ReferenceBlackWhite : public TagArray<Tag::ReferenceBlackWhite, float, 6> {
    constexpr static Container defaultValue{
      ReferenceDefaults::R1, ReferenceDefaults::R2,
      ReferenceDefaults::G1, ReferenceDefaults::G2,
      ReferenceDefaults::B1, ReferenceDefaults::B2 };
    ReferenceBlackWhite(Container arr = defaultValue) : TagArray{std::move(arr)} {
      for (size_t i = 0; i < size(); i += 2) {
        if (value(i) >= value(i + 1)) {
          throw std::invalid_argument{
            "Invalid ReferenceBlackWhite value: black must be less than white"};
        }
      }
    }
    template <size_t index> Type map(Type value, Type range) const {
      static_assert(index < 3, "Index must be 0, 1, or 2");
      const Type* v = data() + index * 2;
      return (value - v[0]) * range / (v[1] - v[0]);
    }
  };

  using ReferenceBlackWhiteYCbCr = ReferenceBlackWhite<ReferenceBlackWhiteYCbCr_Defaults>;

  //! \brief Validates that all elements in an entry are equal to a specified
  //!        value, or to each other if no value is specified.
  //! \tparam T The type of the elements in the entry.
  //! \tparam N The expected number of elements in the entry (default is 0,
  //!         meaning any size).
  template <typename T, size_t N = 0>
  class AllEqual
  {
    std::optional<T> value_ = std::nullopt;
  public:
    //! \brief Default constructor for AllEqual.
    //!
    //! This constructor creates an AllEqual object that checks if all elements
    //! in an entry are equal to each other.
    AllEqual() = default;

    //! \brief Constructor for AllEqual with a specified value.
    //! \param[in] value The value to compare against.
    //!
    //! This constructor creates an AllEqual object that checks if all elements
    //! in an entry are equal to the specified value.
    AllEqual(T value) : value_{std::move(value)} {}

    //! \brief Checks that an entry has the expected number of elements and that
    //!        all elements are equal to the specified value or to each other.
    //! \tparam Value The type of the entry to check.
    //! \param[in] v The entry to check.
    //! \return true if validation passes, false otherwise.
    template <typename Value>
    bool operator()(const Value& v) const {
      if (N > 0 && v.size() != N) {
        return false;
      }
      if (v.size() == 0) {
        return true;
      }
      if (value_.has_value()) {
        return v.allEqual(value_.value());
      }
      return v.allEqual(v.value());
    }
  };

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
      const TiffImage::ImageData& imageData) = 0;

    //! \brief Checks if a TIFF entry exists in an IFD by tag.
    //! \tparam Value The type of the value to check. Must be a TagValue
    //!               specialization.
    //! \param[in] ifd The IFD containing the entry.
    //! \return true if the entry exists, false otherwise.
    template <typename Value>
    static bool has(const TiffImage::IFD& ifd)
    {
      return ifd.get(Value::tag).has_value();
    }

    //! \brief Gets a value from a TIFF entry as a specific type.
    //! \tparam Value The type of the value to get. Must be a TagValue
    //!               specialization.
    //! \param[in] ifd The IFD containing the entry.
    //! \return The value from the TIFF entry, or a default value (from
    //!         `Value::makeFromIFD` or the default constructor) if the tag is
    //!         not found.
    //! \throw CannotDetermineTagValue if the tag is not found and no default
    //!        value is available.
    //! \throw std::runtime_error if the entry does not hold the expected
    //!        number of values or a value cannot be converted.
    template <typename Value>
    static Value get(const TiffImage::IFD& ifd)
    {
      if (auto entry = ifd.get(Value::tag)) {
        // Tag found, copy the values to the value object
        typename Value::Container values;
        if constexpr (requires { values.resize(entry->count()); }) {
          values.resize(entry->count());
        }
        if (entry->count() != values.size()) {
          throw std::runtime_error{
            "Expected " + std::to_string(entry->count()) +
            " values for tag " + std::to_string(static_cast<int>(Value::tag))};
        }
        entry->template copyAs<typename Value::Type>(values.data());
        return Value{std::move(values)};
      }
      if constexpr (requires { Value::makeFromIFD(ifd); }) {
        // If the Value type can be constructed from an IFD, return it
        return Value::makeFromIFD(ifd);
      } else if constexpr (requires { Value{}; }) {
        // If the Value type can be default-constructed, return a default value
        return Value{};
      } else {
        // Otherwise, throw an exception indicating that the required tag was
        // not found
        throw CannotDetermineTagValue{"Required tag not found"};
      }
    }

    //! \brief Requires that a TIFF entry satisfies a given validator function.
    //! \tparam Value The type of the value to check. Must be a TagValue
    //!               specialization.
    //! \tparam Validator A callable type that takes a Value and returns a bool.
    //! \param[in] ifd The IFD where to look for the entry.
    //! \param[in] validator A callable that checks if the value satisfies a
    //!                      certain condition. It should return true if the
    //!                      value is valid, and false otherwise.
    //! \throw FormatNotSupportedError
    //!        if the entry does not exist and it does not have a default value,
    //!        or if the validator returns false for the value.
    //! \note If the entry does not exist in the given IFD, its default value
    //!       will be used if it has one.
    template <typename Value, typename Validator>
    static void require(const TiffImage::IFD& ifd, Validator&& validator)
    {
      try {
        const auto value = get<Value>(ifd);
        if (!validator(value)) {
          throw FormatNotSupportedError{
            "Required " + std::to_string(static_cast<int>(Value::tag)) +
            " value not satisfied"};
        }
      } catch (const CannotDetermineTagValue&) {
        throw FormatNotSupportedError{
          "Required " + std::to_string(static_cast<int>(Value::tag)) +
          " value not found and no default value available"};
      }
    }

    //! \brief Requires that all values in a TIFF entry are equal to each other.
    //! \tparam Value The type of the value to check. Must be a TagValue
    //!               specialization.
    //! \tparam N The expected number of values in the entry (default is 0, which
    //!           means any number of values is allowed).
    //! \param[in] ifd The IFD where to look for the entry.
    //! \throw FormatNotSupportedError
    //!        if the entry does not exist and it does not have a default value,
    //!        or if the number of values is not equal to N (if N > 0), or if
    //!        not all values are equal to each other.
    template <typename Value, size_t N = 0>
    static void requireAllEqual(const TiffImage::IFD& ifd)
    {
      require<Value>(ifd, AllEqual<typename Value::Type, N>{});
    }

    //! \brief Requires that all values in a TIFF entry are equal to a specified
    //!        value.
    //! \tparam Value The type of the value to check. Must be a TagValue
    //!               specialization.
    //! \tparam N The expected number of values in the entry (default is 0, which
    //!           means any number of values is allowed).
    //! \param[in] ifd The IFD where to look for the entry.
    //! \param[in] requiredValue The value that all values in the entry must be
    //!                          equal to.
    //! \throw FormatNotSupportedError
    //!        if the entry does not exist and it does not have a default value,
    //!        or if the number of values is not equal to N (if N > 0), or if not
    //!        all values are equal to the specified requiredValue.
    template <typename Value, size_t N = 0>
    static void requireAllEqual(const TiffImage::IFD& ifd,
                                typename Value::Type requiredValue)
    {
      require<Value>(ifd, AllEqual<typename Value::Type, N>{requiredValue});
    }

    //! \brief Requires that a TIFF entry has a specific value.
    //! \tparam Value The type of the value to check. Must be a TagValue
    //!               specialization.
    //! \param[in] ifd The IFD where to look for the entry.
    //! \param[in] requiredValue The value that the entry must be equal to.
    //! \throw FormatNotSupportedError
    //!        if the entry does not exist and it does not have a default value,
    //!        or if the entry has more than one value, or if the entry's value
    //!        is not equal to the specified requiredValue.
    template <typename Value>
    static void requireEqual(const TiffImage::IFD& ifd,
                             typename Value::Type requiredValue)
    {
      require<Value>(ifd, AllEqual<typename Value::Type, 1>{requiredValue});
    }

    //! \brief Requires that a TIFF entry has one of the specified values.
    //! \tparam Value The type of the value to check. Must be a TagValue
    //!               specialization.
    //! \param[in] ifd The IFD where to look for the entry.
    //! \param[in] requiredValues An initializer list of values, one of which
    //!                           the entry must match.
    //! \throw FormatNotSupportedError
    //!        if the entry does not exist and it does not have a default value,
    //!        or if the entry has more than one value, or if the entry's value
    //!        does not match any of the specified requiredValues.
    template <typename Value>
    static void requireAnyOf(const TiffImage::IFD& ifd,
                             std::initializer_list<typename Value::Type> requiredValues)
    {
      try {
        const auto value = get<Value>(ifd);
        for (const auto& requiredValue : requiredValues) {
          if (value.allEqual(requiredValue)) {
            return; // Found a matching value, return successfully
          }
        }
      }
      catch (const CannotDetermineTagValue&) {
        throw FormatNotSupportedError{
          "Required " + std::to_string(static_cast<int>(Value::tag)) +
          " value not found and no default value available"};
      }
      throw FormatNotSupportedError{
        "Required " + std::to_string(static_cast<int>(Value::tag)) +
        " value not satisfied: none of the required values matched"};
    }

    //! \brief Get the rectangle size for the image in the IFD.
    //! \param[in] ifd The IFD containing the image information.
    //! \param[out] pIsTiled Optional pointer to a boolean that will be set to
    //!                      true for tiled images and false for stripped ones.
    //! \return A RectSize struct containing the width and height of the image
    //!         rectangle.
    //! \throw std::runtime_error if only one of TileWidth or TileLength is
    //!        present, or if ImageWidth or ImageLength is missing for a
    //!        stripped image.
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
        return { get<TileWidth>(ifd).value(), get<TileLength>(ifd).value() };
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
      const size_t imageWidth = get<ImageWidth>(ifd).value();
      const size_t imageHeight = get<ImageLength>(ifd).value();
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

      // Rectangle number and dimensions
      const size_t rectAcross = roundUpDiv(width, rectSize.width);
      const size_t rectDown = roundUpDiv(height, rectSize.height);
      const size_t rectsInPlane = checkedMul(rectAcross, rectDown);
      const size_t rectsInImage = checkedMul(rectAcross, rectDown, planes);
      if (rectsInImage != imageData.size()) {
        throw std::invalid_argument{
          "Mismatch between expected number of rectangles and image data"};
      }
      auto getRect = [&](size_t plane, size_t rectY, size_t rectX) -> const auto& {
        const auto rectIndex =
          checkedSum(checkedMul(plane, rectsInPlane), checkedMul(rectY, rectAcross), rectX);
        if (rectIndex >= imageData.size()) {
          throw std::out_of_range{
            "Rectangle index out of range: " + std::to_string(rectIndex) +
            " >= " + std::to_string(imageData.size())};
        }
        return imageData[rectIndex];
      };

      // Calculate an unpacked rectangle row stride in bytes
      const auto bitsPerSampleField = get<BitsPerSample>(ifd);
      const auto bitsPerSample = bitsPerSampleField.value();
      if (!bitsPerSampleField.allEqual(bitsPerSample)) {
        throw std::runtime_error{
          "BitsPerSample values are not equal for all channels"};
      }
      const size_t rectStride = roundUpDiv(
        checkedMul(rectSize.width, channels, bitsPerSample), 8);

      // Calculate the maximum source and destination values. Both are kept as
      // 64-bit quantities so that depths above 32 bits and destination types
      // wider than size_t are handled correctly on every platform.
      constexpr uint64_t kMaxDstValue64 = std::numeric_limits<DstType>::max();
      const uint64_t maxSrcValue64 = bitsPerSample < 64
        ? (uint64_t{1} << bitsPerSample) - 1
        : std::numeric_limits<uint64_t>::max();

      // TODO: if DstType is small create a lookup table for the conversion to
      //       avoid repeated division

      // Create an unpacker for the source data based on the compression type
      // (declared before copyRects, which captures it by reference)
      Unpacker unpacker{ get<Compression>(ifd).value(), channels, bitsPerSample };

      // Copy the pixel data from the source rectangles using the given
      // per-sample operator.
      auto copyRects = [&](auto&& sampleOp) {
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
          for (size_t rectY = 0; rectY < rectDown; ++rectY) {
            const size_t dstRow = rectY * planeHeight;
            currRectSize.height = std::min(planeHeight, image.height - dstRow);
            for (size_t rectX = 0; rectX < rectAcross; ++rectX) {
              const size_t dstCol = rectX * planeWidth;
              currRectSize.width = std::min(planeWidth, image.width - dstCol);
              const auto& rect = getRect(plane, rectY, rectX);
              const auto& rectData = unpacker.isPacked()
                ? unpacker.unpackRectangle(rect, currRectSize) : rect;
              copyRectangle<SrcType, DstType>(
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
                sampleOp);
            }
          }
        }
      };

      if constexpr (std::is_same_v<UnaryOp, std::nullptr_t>) {
        if (maxSrcValue64 == kMaxDstValue64) {
          // Identity scaling: the source and destination ranges coincide, so
          // the sample value is returned unchanged. The selection is made
          // once per call here, keeping the per-sample path branch-free.
          copyRects([](DstType value) { return value; });
        } else if constexpr (sizeof(DstType) > sizeof(uint32_t)) {
          // Destinations wider than 32 bits: scale with an exact,
          // overflow-safe multiply-then-divide.
          copyRects([maxSrcValue64](DstType value) {
            return static_cast<DstType>(
              (static_cast<uint128_t>(value) * kMaxDstValue64) / maxSrcValue64);
          });
        } else {
          // Destinations of 32 bits or less: scale with a truncating
          // multiply-then-divide, evaluated in 64-bit arithmetic.
          constexpr uint32_t kMaxDstValue32{ static_cast<uint32_t>(kMaxDstValue64) };
          const uint32_t maxSrcValue32{ static_cast<uint32_t>(maxSrcValue64) };
          copyRects([maxSrcValue32](DstType value) {
            return static_cast<DstType>(
              (static_cast<uint64_t>(value) * kMaxDstValue32) / maxSrcValue32);
          });
        }
      } else {
        // Apply the user-provided unary operation
        copyRects([&unaryOp](DstType value) { return std::invoke(unaryOp, value); });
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
      if (rectSize.width == 0 || rectSize.height == 0 || channels == 0) {
        // No data to copy, return early
        return;
      }
      constexpr size_t bitsPerSrcPixel = 8 * sizeof(SrcType);
      const size_t rowBits = checkedMul(rectSize.width, channels, bitsPerSample);
      const size_t bytesPerRow = checkedMul(sizeof(SrcType), roundUpDiv(rowBits, bitsPerSrcPixel));
      if (stride < bytesPerRow) {
        throw std::runtime_error{
          "Source rectangle stride is smaller than expected: " +
          std::to_string(stride) + " < " + std::to_string(bytesPerRow)};
      }

      const size_t requiredSrcBytes =
        checkedSum(checkedMul(rectSize.height - 1, stride), bytesPerRow);
      if (rectData.size() < requiredSrcBytes) {
        throw std::runtime_error{
          "Source rectangle data is smaller than expected: " +
          std::to_string(rectData.size()) + " < " + std::to_string(requiredSrcBytes)};
      }

      size_t countAvail = 0;
      SrcType bitsAvail = 0;

      using ValueType = std::invoke_result_t<UnaryOp, DstType>;
      constexpr size_t valueSize = sizeof(ValueType);

      // Convert a byte stride to an element stride, but only require divisibility
      // when that stride is actually used for addressing.
      auto toElementStride = [&](size_t byteStride, bool used) -> size_t {
        if (!used) {
          return 0;
        }
        if (byteStride % valueSize != 0) {
          throw std::runtime_error{
            "Destination image strides must be multiples of the destination value size"};
        }
        return byteStride / valueSize;
      };

      const bool usesRowStride = rectSize.height > 1 || dstY != 0 || dstPlane != 0;
      const bool usesColStride = rectSize.width > 1 || dstX != 0;
      const bool usesChanStride = channels > 1;

      const size_t dstRowStride  = toElementStride(image.rowStride,  usesRowStride);
      const size_t dstColStride  = toElementStride(image.colStride,  usesColStride);
      const size_t dstChanStride = toElementStride(image.chanStride, usesChanStride);

      const size_t dstPlaneStride = checkedMul(dstRowStride, image.height);
      const size_t dstOffset = checkedSum(
        checkedMul(dstPlane, dstPlaneStride),
        checkedMul(dstY, dstRowStride),
        checkedMul(dstX, dstColStride));

      const size_t dstRowBytes = checkedSum(
        checkedMul(rectSize.width - 1, dstColStride),
        checkedMul(channels - 1, dstChanStride));

      // Only meaningful when rows are actually addressed; an unused rowStride
      // was normalized to 0 above.
      if (usesRowStride && dstRowBytes >= dstRowStride) {
        throw std::runtime_error{"Invalid destination strides"};
      }

      const size_t dstLastElement = checkedSum(
        dstOffset,
        checkedMul(rectSize.height - 1, dstRowStride),
        dstRowBytes);
      if (dstLastElement >= image.dataSize<ValueType>()) {
        throw std::runtime_error{"Destination rectangle data is smaller than expected"};
      }

      const auto* src = rectData.data();
      auto* dst = image.dataPtr<ValueType>() + dstOffset;

      auto loop = [&](auto processor) {
        for (size_t row = 0; row < rectSize.height; ++row) {
          const auto* srcRow = src + row * stride;
          auto* dstRow = dst + row * dstRowStride;
          for (size_t col = 0; col < rectSize.width; ++col) {
            auto* dstCol = dstRow + col * dstColStride;
            for (size_t chan = 0; chan < channels; ++chan) {
              auto* dstChan = dstCol + chan * dstChanStride;
              *dstChan = std::invoke(op, DstType{processor(srcRow)});
            }
          }
          // flush partial words when the row is complete
          if (countAvail > 0) {
            countAvail = 0;
            bitsAvail = 0;
          }
        }
      };

      using SrcRowType = const std::byte*;

      // The process lambdas consume one source sample from the row pointed to
      // by srcRow and return it as a DstType.  Each takes a `transform` callable
      // that is applied to the raw source value; when the source byte order
      // differs from the host's, that transform is the byte swapper, otherwise
      // it is std::identity.  Passing the transform in as a template parameter
      // (rather than branching on equalsHostByteOrder inside the loop) lets the
      // compiler inline the identity/swap and keep the hot sample loop free of
      // a per-sample branch.
      auto process_word =
        [&]<typename Transform>(SrcRowType& srcRow, Transform transform) -> DstType {
          SrcType value;
          std::memcpy(&value, srcRow, sizeof(value));
          srcRow += sizeof(value);
          return transform(value);
        };

      auto process_bits =
        [&]<typename Transform>(SrcRowType& srcRow, Transform transform) -> DstType {
          size_t count = 0;
          DstType value = 0;
          while (count < bitsPerSample) {
            // make sure we have some bits available
            if (countAvail == 0) {
              std::memcpy(&bitsAvail, srcRow, sizeof(bitsAvail));
              srcRow += sizeof(bitsAvail);
              bitsAvail = transform(bitsAvail);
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

      // Select and run the sample loop with the appropriate byte-order
      // transform.  The swap is decoupled from the loop: when the source byte
      // order equals the host's, std::identity is passed and no swapping work
      // is emitted at all; otherwise a swapper is passed and inlined into the
      // loop.  This keeps the conditional out of the inner sample loop and
      // lets the compiler generate the best code for each case.
      auto run_loop = [&]<typename Process>(Process process) {
        if (equalsHostByteOrder) {
          loop([&](SrcRowType& srcRow) {
            return process(srcRow, std::identity{});
          });
        } else {
          auto swapper = [&](SrcType value) -> SrcType { return swap(value); };
          loop([&](SrcRowType& srcRow) {
            return process(srcRow, swapper);
          });
        }
      };

      if (bitsPerSample == bitsPerSrcPixel) {
        // Fast path: bits per sample matches source pixel size
        run_loop(process_word);
      } else {
        // Slow path: bits per sample does not match source pixel size
        run_loop(process_bits);
      }
    }

    void invertColors() {
      uint8_t* data = image_.dataPtr<uint8_t>();
      for (size_t i = 0; i < image_.dataSize<uint8_t>(); ++i) {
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
      const TiffImage::ImageData& imageData) override
    {
      requireEqual<SamplesPerPixel>(ifd, 1);
      requireAllEqual<SampleFormat, 1>(ifd, 1);
      requireAnyOf<PhotometricInterpretation>(ifd, { 0, 1 });
      if (get<BitsPerSample>(ifd).value() == 1) {
        requireEqual<FillOrder>(ifd, 1);
      }

      // create the image and copy the pixel data
      constexpr int dstSamplesPerPixel = 1;
      image_ = makeImage<SrcType,DstType>(
        ifd,                            // source IFD
        imageData,                      // source pixel data
        dstSamplesPerPixel,             // destination image channels
        header.equalsHostByteOrder()    // source data byte order
      );

      const auto photometricInterpretation = get<PhotometricInterpretation>(ifd).value();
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
      const TiffImage::ImageData& imageData) override
    {
      requireEqual<SamplesPerPixel>(ifd, 1);
      requireAllEqual<SampleFormat, 1>(ifd, 1);
      requireEqual<PhotometricInterpretation>(ifd, 3);
      if (get<BitsPerSample>(ifd).value() == 1) {
        requireEqual<FillOrder>(ifd, 1);
      }

      // Get the color map
      const size_t bitsPerSample = get<BitsPerSample>(ifd).value();
      if (bitsPerSample >= static_cast<size_t>(std::numeric_limits<size_t>::digits)) {
        throw std::runtime_error{"Color map size does not match bits per sample"};
      }
      const size_t numColors = size_t{1} << bitsPerSample;
      const auto colorMap = get<ColorMap>(ifd).values();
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
      const TiffImage::ImageData& imageData) override
    {
      requireEqual<SamplesPerPixel>(ifd, 3);
      requireAllEqual<SampleFormat, 3>(ifd, 1);
      requireAllEqual<BitsPerSample, 3>(ifd);
      if (get<BitsPerSample>(ifd).value() == 1) {
        requireEqual<FillOrder>(ifd, 1);
      }
      requireEqual<PhotometricInterpretation>(ifd, 2);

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
      const TiffImage::ImageData& imageData) override
    {
      requireEqual<SamplesPerPixel>(ifd, 3);
      requireAllEqual<SampleFormat, 3>(ifd, 1);
      requireAllEqual<BitsPerSample, 3>(ifd, 8);
      requireEqual<PhotometricInterpretation>(ifd, 6);

      const auto yCbCrCoefficients = get<YCbCrCoefficients>(ifd);
      const auto referenceBlackWhiteYCbCr = get<ReferenceBlackWhiteYCbCr>(ifd);

      const auto yCbCrSubsampling = get<YCbCrSubSampling>(ifd);
      const bool isPlanar = get<PlanarConfiguration>(ifd).isPlanar();

      // const bool isCentered = get<YCbCrPositioning>(ifd).isCentered();
      // if (!isCentered) {
      //   throw std::runtime_error{"YCbCrPositioning must be Centered"};
      // }

      const int subsampleX = yCbCrSubsampling.horizontal();
      const int subsampleY = yCbCrSubsampling.vertical();
      const RectSize origImageSize{
        get<ImageWidth>(ifd).value(), get<ImageLength>(ifd).value() };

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
          [&](const std::byte** rows, const Size2* indices,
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
          [&](const std::byte** rows, const Size2* indices, size_t w, size_t h) -> YCbCr {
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
        const float y = refBlackWhite.map<0>(i8, 255.0f);
        const float cb = refBlackWhite.map<1>(i8, 127.0f);
        const float cr = refBlackWhite.map<2>(i8, 127.0f);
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
      std::vector<Size2> subsample( srcImages.size() );
      for (size_t i = 0; i < srcImages.size(); ++i) {
        srcPlanes[i] = srcImages[i].dataPtr<std::byte>();
        subsample[i] = { roundUpDiv(dstImage.width, srcImages[i].width),
                         roundUpDiv(dstImage.height, srcImages[i].height) };
      }

      std::vector<const std::byte*> srcRows( srcPlanes.size() );
      std::vector<Size2> index( srcPlanes.size() );

      std::byte* pixels = dstImage.dataPtr<std::byte>();
      for (size_t h = 0; h < dstImage.height; ++h) {
        for (size_t i = 0; i < srcImages.size(); ++i) {
          const size_t hi = h / subsample[i].y;
          srcRows[i] = srcPlanes[i] + hi * srcImages[i].rowStride;
          index[i].y = hi;
        }
        std::byte* row = pixels + h * dstImage.rowStride;
        for (size_t w = 0; w < dstImage.width; ++w) {
          for (size_t i = 0; i < srcImages.size(); ++i) {
            index[i].x = w / subsample[i].x;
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
      const TiffImage::ImageData& imageData) override
    {
      exported_ = false;
      const auto photometricInterpretation = get<PhotometricInterpretation>(ifd).value();
      const auto bitsPerSample = get<BitsPerSample>(ifd).value();

      if (photometricInterpretation >= 0 && photometricInterpretation <= 1) {
        // grayscale image types
        if (bitsPerSample <= 8) {
          tryToExport<TiffExporterGray<uint8_t>>(header, ifd, imageData);
        } else if (bitsPerSample <= 15) {
          tryToExport<TiffExporterGray<uint16_t,uint8_t>>(header, ifd, imageData);
        } else if (bitsPerSample == 16) {
          tryToExport<TiffExporterGray<uint16_t>>(header, ifd, imageData);
        } else if (bitsPerSample <= 31) {
          tryToExport<TiffExporterGray<uint32_t,uint8_t>>(header, ifd, imageData);
        } else if (bitsPerSample == 32) {
          tryToExport<TiffExporterGray<uint32_t>>(header, ifd, imageData);
        } else if (bitsPerSample <= 63) {
          tryToExport<TiffExporterGray<uint64_t,uint8_t>>(header, ifd, imageData);
        } else if (bitsPerSample == 64) {
          tryToExport<TiffExporterGray<uint64_t>>(header, ifd, imageData);
        }
      } else if (photometricInterpretation == 2) {
        // RGB image types
        if (bitsPerSample <= 8) {
          tryToExport<TiffExporterRgb<uint8_t>>(header, ifd, imageData);
        } else if (bitsPerSample <= 15) {
          tryToExport<TiffExporterRgb<uint16_t,uint8_t>>(header, ifd, imageData);
        } else if (bitsPerSample == 16) {
          tryToExport<TiffExporterRgb<uint16_t>>(header, ifd, imageData);
        } else if (bitsPerSample <= 31) {
          tryToExport<TiffExporterRgb<uint32_t,uint8_t>>(header, ifd, imageData);
        } else if (bitsPerSample == 32) {
          tryToExport<TiffExporterRgb<uint32_t>>(header, ifd, imageData);
        } else if (bitsPerSample <= 63) {
          tryToExport<TiffExporterRgb<uint64_t,uint8_t>>(header, ifd, imageData);
        } else if (bitsPerSample == 64) {
          tryToExport<TiffExporterRgb<uint64_t>>(header, ifd, imageData);
        }
      } else if (photometricInterpretation == 3) {
        // palette-color image types
        if (bitsPerSample <= 8) {
          tryToExport<TiffExporterPalette<uint8_t>>(header, ifd, imageData);
        } else if (bitsPerSample <= 16) {
          tryToExport<TiffExporterPalette<uint16_t>>(header, ifd, imageData);
        }
      }
      else if (photometricInterpretation == 6) {
        // YCbCr image types
        tryToExport<TiffExporterYCbCr<uint8_t>>(header, ifd, imageData);
      }

      if (!exported_)
      { // image was not exported
        throw FormatNotSupportedError{"No exporter can handle this image"};
      }
    }

    template <typename Exporter>
    void tryToExport(const TiffImage::Header& header,
                     const TiffImage::IFD& ifd,
                     const TiffImage::ImageData& imageData)
    {
      if (!exported_) {
        // Image has not been exported yet
        try {
          // Try with the provided exporter
          Exporter exporter;
          exporter(header, ifd, imageData);
          image_ = exporter.takeImage();
          exported_ = true;
        } catch (const FormatNotSupportedError&) {
          // Image format not supported by the current exporter, ignore
        }
      }
    }
  };
}
