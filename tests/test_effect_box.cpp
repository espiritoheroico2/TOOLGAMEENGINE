#include "test.hpp"
#include "tool/render/effect_fog.hpp"
#include "tool/scene/effect_box.hpp"

#include <cmath>
#include <limits>

TEST(effect_box_spatial_weights_and_safety) {
  using tool::scene::EffectBoxComp;
  const float c[3]{0.f, 0.f, 0.f};

  EffectBoxComp box;
  box.shape = EffectBoxComp::Shape::Box;
  box.halfExtents[0] = 2.f; box.halfExtents[1] = 2.f; box.halfExtents[2] = 2.f;
  box.blendDistance = 2.f;

  const float inside[3]{1.f, 0.f, 0.f};
  const float mid[3]{3.f, 0.f, 0.f};
  const float outside[3]{5.f, 0.f, 0.f};
  CHECK(std::fabs(tool::scene::evaluateWeight(box, c, inside) - 1.f) < 1e-5f);
  CHECK(std::fabs(tool::scene::evaluateWeight(box, c, mid) - 0.5f) < 1e-5f);
  CHECK(std::fabs(tool::scene::evaluateWeight(box, c, outside)) < 1e-5f);

  EffectBoxComp sph;
  sph.shape = EffectBoxComp::Shape::Sphere;
  sph.radius = 4.f;
  sph.blendDistance = 0.f;
  const float sIn[3]{0.f, 3.5f, 0.f};
  const float sOut[3]{0.f, 4.1f, 0.f};
  CHECK(std::fabs(tool::scene::evaluateWeight(sph, c, sIn) - 1.f) < 1e-5f);
  CHECK(std::fabs(tool::scene::evaluateWeight(sph, c, sOut)) < 1e-5f);

  EffectBoxComp glob;
  glob.shape = EffectBoxComp::Shape::Global;
  CHECK(std::fabs(tool::scene::evaluateWeight(glob, c, outside) - 1.f) < 1e-5f);

  const float nanPos[3]{std::numeric_limits<float>::quiet_NaN(), 0.f, 0.f};
  const float wNan = tool::scene::evaluateWeight(box, c, nanPos);
  CHECK(std::isfinite(wNan) && wNan == 0.f);
}

TEST(effect_box_fog_blends_over_global_fog) {
  const tool::Vec3 red{1.f, 0.f, 0.f};
  tool::AerialFogSettings off;   // sem nevoa global
  tool::render::blendFogVolume(off, red, 0.5f, 0.f);
  CHECK(!off.enabled);
  tool::render::blendFogVolume(off, red, 0.5f, 1.f);
  CHECK(off.enabled && off.density == 0.5f && off.color.x == 1.f && off.color.y == 0.f);
  CHECK(off.startDist == 0.f && off.heightFalloff == 0.f);

  tool::AerialFogSettings on;
  on.enabled = true; on.color = {0.f, 1.f, 0.f}; on.density = 0.1f; on.startDist = 40.f;
  tool::render::blendFogVolume(on, red, 0.3f, 0.5f);
  CHECK(std::fabs(on.density - 0.2f) < 1e-6f && std::fabs(on.startDist - 20.f) < 1e-4f);
  CHECK(std::fabs(on.color.x - 0.5f) < 1e-6f && std::fabs(on.color.y - 0.5f) < 1e-6f);
}
