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
// tiffCompressionTest.cpp
// =======================
// Unit tests for <TiffCompression.hpp> functions.
//

#include <tiffcraft/TiffCompression.hpp>

#include <doctest/doctest.h>

using namespace TiffCraft;

TEST_CASE("UnpackerTest") {
  { // Uncompressed data throws an exception when unpackRectangle is called.
    const std::vector<std::byte> input{std::byte{0x12}, std::byte{0x34}};
    Unpacker uncompressed{1, 1, 8};
    CHECK(uncompressed.isPacked() == false);
    CHECK_THROWS_AS(uncompressed.unpackRectangle(input, RectSize{2, 1}),
                    std::logic_error);
  }
  { // Invalid compression is rejected, independently of codec support.
    const std::vector<std::byte> input{std::byte{0x12}, std::byte{0x34}};
    Unpacker unsupported{0, 1, 8};
    CHECK(unsupported.isPacked() == true);
    CHECK_THROWS_AS(unsupported.unpackRectangle(input, RectSize{2, 1}),
                    CompressionNotSupportedError);
  }
}

TEST_CASE("PackBitsTest") {
  { // 0x80 is a no-op; 0x7f copies the following 128 literal bytes.
    std::vector<std::byte> output;
    std::vector<std::byte> literals{std::byte{0x80}, std::byte{0x7f}};
    std::vector<std::byte> expected;
    for (int i = 0; i < 128; ++i) {
      literals.push_back(static_cast<std::byte>(i));
      expected.push_back(static_cast<std::byte>(i));
    }
    PackBits::unpackRectangle(literals, RectSize{128, 1}, 1, 8, output);
    CHECK(output == expected);
  }
  { // 0x81 repeats the following byte 128 times.
    std::vector<std::byte> output;
    const std::vector<std::byte> repeated{std::byte{0x81}, std::byte{0x5a}};
    PackBits::unpackRectangle(repeated, RectSize{128, 1}, 1, 8, output);
    CHECK(output == std::vector<std::byte>(128, std::byte{0x5a}));
  }
  { // Reject a literal packet missing two bytes and a repeat packet missing its byte.
    std::vector<std::byte> output;
    const std::vector<std::byte> shortLiteral{std::byte{0x02}, std::byte{0x12}};
    const std::vector<std::byte> shortRepeat{std::byte{0xff}};
    CHECK_THROWS_AS(PackBits::unpackRectangle(
      shortLiteral, RectSize{3, 1}, 1, 8, output), std::runtime_error);
    CHECK_THROWS_AS(PackBits::unpackRectangle(
      shortRepeat, RectSize{2, 1}, 1, 8, output), std::runtime_error);
    CHECK_THROWS_AS(PackBits::unpackRectangle(
      shortLiteral, RectSize{1, 1}, 1, 8, output), std::runtime_error);
    CHECK_THROWS_AS(PackBits::unpackRectangle(
      shortRepeat, RectSize{1, 1}, 1, 8, output), std::runtime_error);
  }
  { // Decode whole packets even when they cross a row or exceed the rectangle.
    std::vector<std::byte> output;
    const std::vector<std::byte> literal{
      std::byte{0x03}, std::byte{0x11}, std::byte{0x22},
      std::byte{0x33}, std::byte{0x44}};
    const std::vector<std::byte> repeat{std::byte{0xfd}, std::byte{0x55}};

    const std::vector<std::byte> expectedLiteral{
      std::byte{0x11}, std::byte{0x22}, std::byte{0x33}, std::byte{0x44}};
    const std::vector<std::byte> expectedRepeat(4, std::byte{0x55});
    for (const RectSize size : {RectSize{2, 1}, RectSize{2, 2}}) {
      PackBits::unpackRectangle(literal, size, 1, 8, output);
      CHECK(output == expectedLiteral);
      PackBits::unpackRectangle(repeat, size, 1, 8, output);
      CHECK(output == expectedRepeat);
    }
  }
  { // An empty rectangle clears the output, whether or not input was supplied.
    const std::vector<std::byte> empty;
    const std::vector<std::byte> packet{std::byte{0x00}, std::byte{0x5a}};
    std::vector<std::byte> output;
    for (const RectSize size : {RectSize{0, 3}, RectSize{3, 0}, RectSize{0, 0}}) {
      output = {std::byte{0xff}};
      PackBits::unpackRectangle(empty, size, 1, 8, output);
      CHECK(output.empty());

      output = {std::byte{0xff}};
      PackBits::unpackRectangle(packet, size, 1, 8, output);
      CHECK(output.empty());
    }
  }
}
