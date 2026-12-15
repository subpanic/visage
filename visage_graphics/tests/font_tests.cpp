/* Copyright Vital Audio, LLC
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

#include "lato_regular.h"
#include "visage_graphics/canvas.h"
#include "visage_graphics/font.h"
#include "visage_utils/file_system.h"

#include <algorithm>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <vector>

using namespace visage;
using namespace Catch;

namespace visage::fonts {
  // The generated fonts header is private to the graphics target.
  extern EmbeddedFile DroidSansMono_ttf;
}

namespace {
  constexpr EmbeddedFile kLato = { ::fonts::Lato_Regular_ttf_name, ::fonts::Lato_Regular_ttf_data,
                                   sizeof(::fonts::Lato_Regular_ttf_data) };
}

TEST_CASE("Font embedded test", "[graphics]") {
  Font font(16, kLato.data, kLato.size);
  Canvas canvas;
  canvas.setWindowless(100, 50);
  canvas.text("Test", font, Font::Justification::kCenter, 0, 0, 100, 50);
  canvas.submit();
  canvas.takeScreenshot();
  canvas.submit();
}

TEST_CASE("Font derivation preserves raw face and rounded size identity", "[graphics]") {
  Font unscaled(16, kLato.data, kLato.size);
  Font base = unscaled.withDpiScale(1.0f);
  REQUIRE(base.packedFont() != nullptr);
  CHECK(base.packedFont() == unscaled.packedFont());
  CHECK(base.withDpiScale(1.0f).packedFont() == base.packedFont());
  CHECK(base.withSize(16).packedFont() == base.packedFont());

  Font fractional_dpi = base.withDpiScale(1.02f);
  CHECK(fractional_dpi.packedFont() == base.packedFont());
  CHECK(fractional_dpi.dpiScale() == Approx(1.02f));
  CHECK(fractional_dpi.lineHeight() == Approx(base.lineHeight() / 1.02f));

  Font fractional_size = base.withSize(16.25f);
  CHECK(fractional_size.packedFont() == base.packedFont());
  Font doubled = fractional_size.withDpiScale(2.0f);
  Font native(33, kLato.data, kLato.size, 1.0f);
  CHECK(doubled.packedFont() == native.packedFont());
  CHECK(doubled.withDpiScale(1.0f).packedFont() == base.packedFont());
}

TEST_CASE("Raw font identity does not follow a reused input buffer", "[graphics]") {
  const EmbeddedFile& mono = visage::fonts::DroidSansMono_ttf;
  int size = std::max(kLato.size, mono.size);
  std::vector<unsigned char> bytes(size);
  std::copy_n(kLato.data, kLato.size, bytes.begin());
  Font lato(16, bytes.data(), size, 1.0f);

  std::fill(bytes.begin(), bytes.end(), 0);
  std::copy_n(mono.data, mono.size, bytes.begin());
  Font replacement(16, bytes.data(), size, 1.0f);
  Font scaled_lato = lato.withDpiScale(1.25f);
  Font scaled_mono = replacement.withDpiScale(1.25f);
  CHECK(scaled_lato.packedFont() != scaled_mono.packedFont());
  CHECK(scaled_lato.stringWidth(U"W") > scaled_lato.stringWidth(U"i"));
  CHECK(scaled_mono.stringWidth(U"W") == Approx(scaled_mono.stringWidth(U"i")));
}

TEST_CASE("Font derivation keeps embedded identities and native glyph geometry", "[graphics]") {
  Font base(16, kLato, 1.0f);
  Font mono(16, visage::fonts::DroidSansMono_ttf, 1.0f);
  constexpr float dpi = 1.375f;

  Font scaled = base.withDpiScale(dpi);
  CHECK(scaled.packedFont() == base.withSize(22).packedFont());
  CHECK(scaled.withDpiScale(1.0f).packedFont() == base.packedFont());
  CHECK(scaled.packedFont() != mono.withDpiScale(dpi).packedFont());
  CHECK(base.withDpiScale(1.0f).packedFont() == base.packedFont());
  CHECK(base.withSize(16).packedFont() == base.packedFont());

  Font derived = scaled.withSize(14);
  Font direct(14, kLato, dpi);
  Font native(19, kLato.data, kLato.size, 1.0f);
  CHECK(derived.size() == 14);
  CHECK(derived.dpiScale() == Approx(dpi));
  REQUIRE(derived.packedFont() == direct.packedFont());
  REQUIRE(derived.packedFont() != native.packedFont());
  CHECK(derived.withSize(16).packedFont() == scaled.packedFont());

  constexpr char32_t text[] = U"Test";
  constexpr int length = 4;
  CHECK(native.stringWidth(text, length) > 0.0f);
  CHECK(derived.stringWidth(text, length) == Approx(native.stringWidth(text, length) / dpi));
  CHECK(derived.lineHeight() == Approx(native.lineHeight() / dpi));
  CHECK(derived.capitalHeight() == Approx(native.capitalHeight() / dpi));
  CHECK(derived.lowerDipHeight() == Approx(native.lowerDipHeight() / dpi));

  FontAtlasQuad derived_quads[length];
  FontAtlasQuad native_quads[length];
  derived.setVertexPositions(derived_quads, text, length, 2, 3, 100, 40);
  native.setVertexPositions(native_quads, text, length, 2, 3, 100, 40);
  for (int i = 0; i < length; ++i) {
    CHECK(derived_quads[i].x == Approx(native_quads[i].x));
    CHECK(derived_quads[i].y == Approx(native_quads[i].y));
    CHECK(derived_quads[i].width == native_quads[i].width);
    CHECK(derived_quads[i].height == native_quads[i].height);
  }
}

TEST_CASE("Derived file fonts outlive their source and stale sizes", "[graphics]") {
  File file = createTemporaryFile("ttf");
  REQUIRE(replaceFileWithData(file, kLato.data, kLato.size));
  Font derived;
  {
    Font source(16, file.string(), 1.0f);
    Font direct(24, file.string(), 1.25f);
    REQUIRE(std::filesystem::remove(file));

    derived = source.withSize(24).withDpiScale(1.25f);
    CHECK(derived.packedFont() == direct.packedFont());
    FontCache::clearStaleFonts();
    CHECK(derived.withDpiScale(1.0f).withSize(16).packedFont() == source.packedFont());
  }

  FontCache::clearStaleFonts();
  Font native(30, kLato.data, kLato.size, 1.0f);
  CHECK(derived.packedFont() != native.packedFont());
  CHECK(derived.stringWidth(U"Test") == Approx(native.stringWidth(U"Test") / 1.25f));
  Font rebuilt_source = derived.withDpiScale(1.0f).withSize(16);
  CHECK(rebuilt_source.stringWidth(U"Test") ==
        Approx(Font(16, kLato.data, kLato.size, 1.0f).stringWidth(U"Test")));
}

TEST_CASE("An empty font stays empty after derivation", "[graphics]") {
  Font defaults;
  CHECK(defaults.withDpiScale(0.0f).packedFont() == nullptr);
  CHECK(defaults.withSize(0.0f).packedFont() == nullptr);

  Font resized = defaults.withSize(13).withDpiScale(1.25f);
  CHECK(resized.packedFont() == nullptr);
  CHECK(resized.size() == 13);
  CHECK(resized.dpiScale() == Approx(1.25f));
  CHECK(resized.stringWidth(U"") == 0.0f);

  Font no_data(16, nullptr, 0, 1.0f);
  CHECK(no_data.withDpiScale(1.25f).packedFont() == nullptr);
  CHECK(no_data.withSize(20).packedFont() == nullptr);

  Font empty_embed(16, EmbeddedFile {}, 1.0f);
  CHECK(empty_embed.withDpiScale(1.25f).packedFont() == nullptr);
}