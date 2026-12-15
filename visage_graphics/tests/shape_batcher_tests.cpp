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

#include "visage_graphics/shape_batcher.h"

#include <catch2/catch_test_macros.hpp>

using namespace visage;

TEST_CASE("ShapeBatcher respects overlap with a different shape kind",
          "[graphics][shape_batcher]") {
  ShapeBatcher batcher;
  batcher.addShape(Rectangle({}, nullptr, 0.0f, 0.0f, 10.0f, 10.0f));
  batcher.addShape(Circle({}, nullptr, 5.0f, 0.0f, 10.0f));
  REQUIRE(batcher.numBatches() == 2);
  const SubmitBatch* first = batcher.batchAtIndex(0);
  const SubmitBatch* barrier = batcher.batchAtIndex(1);
  REQUIRE(first->id() == Rectangle::batchId());
  REQUIRE(barrier->id() == Circle::batchId());

  SECTION("An overlapping rectangle stays above the circle") {
    batcher.addShape(Rectangle({}, nullptr, 5.0f, 0.0f, 10.0f, 10.0f));
    REQUIRE(batcher.numBatches() == 3);
    CHECK(batcher.batchAtIndex(0) == first);
    CHECK(batcher.batchAtIndex(1) == barrier);
    CHECK(batcher.batchAtIndex(2)->id() == Rectangle::batchId());
  }

  SECTION("A disjoint rectangle reuses the earlier batch") {
    Rectangle probe({}, nullptr, 20.0f, 0.0f, 10.0f, 10.0f);
    batcher.addShape(probe);
    REQUIRE(batcher.numBatches() == 2);
    CHECK(batcher.batchAtIndex(0) == first);
    CHECK(batcher.batchAtIndex(1) == barrier);
    CHECK(first->overlapsShape(probe));
  }
}

TEST_CASE("ShapeBatcher appends to the compatible tail across blend modes",
          "[graphics][shape_batcher]") {
  ShapeBatcher batcher;
  Rectangle first({}, nullptr, 0.0f, 0.0f, 10.0f, 10.0f);
  Rectangle overlapping({}, nullptr, 5.0f, 0.0f, 10.0f, 10.0f);
  batcher.addShape(first, BlendMode::Alpha);
  batcher.addShape(overlapping, BlendMode::Add);
  batcher.addShape(overlapping, BlendMode::Alpha);
  REQUIRE(batcher.numBatches() == 3);
  CHECK(batcher.batchAtIndex(0)->blendMode() == BlendMode::Alpha);
  CHECK(batcher.batchAtIndex(1)->blendMode() == BlendMode::Add);
  CHECK(batcher.batchAtIndex(2)->blendMode() == BlendMode::Alpha);

  Rectangle probe({}, nullptr, 20.0f, 0.0f, 10.0f, 10.0f);
  batcher.addShape(probe, BlendMode::Alpha);
  REQUIRE(batcher.numBatches() == 3);
  CHECK_FALSE(batcher.batchAtIndex(0)->overlapsShape(probe));
  CHECK_FALSE(batcher.batchAtIndex(1)->overlapsShape(probe));
  CHECK(batcher.batchAtIndex(2)->overlapsShape(probe));
}

TEST_CASE("ShapeBatcher separates radial and solid brushes", "[graphics][shape_batcher]") {
  GradientAtlas atlas;
  PackedBrush solid(&atlas, Brush::solid(Color(0xff204080)));
  PackedBrush radial(&atlas, Brush::radial(Color(0xff204080), Color(0xffffffff), Point(0.0f, 0.0f), 10.0f));
  ShapeBatcher batcher;
  batcher.addShape(Rectangle({}, &radial, 0.0f, 0.0f, 10.0f, 10.0f));
  batcher.addShape(Rectangle({}, &solid, 5.0f, 0.0f, 10.0f, 10.0f));
  batcher.addShape(Rectangle({}, &radial, 5.0f, 0.0f, 10.0f, 10.0f));
  REQUIRE(batcher.numBatches() == 3);
  CHECK(batcher.batchAtIndex(0)->radialGradient());
  CHECK_FALSE(batcher.batchAtIndex(1)->radialGradient());
  CHECK(batcher.batchAtIndex(2)->radialGradient());

  Rectangle probe({}, &solid, 20.0f, 0.0f, 10.0f, 10.0f);
  batcher.addShape(probe);
  REQUIRE(batcher.numBatches() == 3);
  CHECK_FALSE(batcher.batchAtIndex(0)->overlapsShape(probe));
  CHECK(batcher.batchAtIndex(1)->overlapsShape(probe));
  CHECK_FALSE(batcher.batchAtIndex(2)->overlapsShape(probe));
}

TEST_CASE("ShapeBatcher retains batch placement for custom shaders", "[graphics][shape_batcher]") {
  auto check_placement = [](auto shape_at) {
    ShapeBatcher batcher;
    batcher.addShape(shape_at(0.0f));
    batcher.addShape(Circle({}, nullptr, 5.0f, 0.0f, 10.0f));
    batcher.addShape(shape_at(5.0f));
    REQUIRE(batcher.numBatches() == 3);

    const auto probe = shape_at(20.0f);
    batcher.addShape(probe);
    REQUIRE(batcher.numBatches() == 3);
    CHECK(batcher.batchAtIndex(0)->overlapsShape(probe));
    CHECK_FALSE(batcher.batchAtIndex(2)->overlapsShape(probe));
  };

  SECTION("Single-pass shader") {
    Shader shader({}, {}, BlendMode::Alpha);
    check_placement([&shader](float x) {
      return ShaderWrapper({}, nullptr, x, 0.0f, 10.0f, 10.0f, &shader);
    });
  }

  SECTION("Multi-pass shader") {
    MultiPassShader shader;
    check_placement([&shader](float x) {
      return MultiPassShaderWrapper({}, nullptr, x, 0.0f, 10.0f, 10.0f, &shader);
    });
  }
}
