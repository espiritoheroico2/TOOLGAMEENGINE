#include "SpriteUi/Animation/AnimRegistry.hpp"

#include <cassert>
#include <cmath>
#include <limits>

int main() {
  using namespace ToolEngine::SpriteUi::Animation;
  AnimRegistry reg;

  for (const char* name : {"Fade", "ScalePulse", "Shake", "Rotate", "Slide"}) {
    assert(reg.has(name));
    for (float t : {0.0f, 0.5f, 1.0f}) {
      AnimState st;
      assert(reg.evaluate(name, t, 1.0f, Easing::Linear, st));
      assert(std::isfinite(st.offsetX) && std::isfinite(st.offsetY));
      assert(std::isfinite(st.scaleX) && std::isfinite(st.scaleY));
      assert(std::isfinite(st.rotationRad) && std::isfinite(st.opacity));
    }
  }

  AnimState fade0, fade1;
  assert(reg.evaluate("Fade", 0.0f, 1.0f, Easing::Linear, fade0));
  assert(reg.evaluate("Fade", 1.0f, 1.0f, Easing::Linear, fade1));
  assert(fade0.opacity == 0.0f && fade1.opacity == 1.0f);

  // Clamp seguro fora da faixa e NaN
  AnimState clampedLow, clampedHigh, clampedNan;
  assert(reg.evaluate("Fade", -1.0f, 1.0f, Easing::Linear, clampedLow));
  assert(reg.evaluate("Fade", 2.0f, 1.0f, Easing::Linear, clampedHigh));
  assert(reg.evaluate("Fade", std::numeric_limits<float>::quiet_NaN(), 1.0f, Easing::Linear, clampedNan));
  assert(clampedLow.opacity == 0.0f && clampedHigh.opacity == 1.0f && clampedNan.opacity == 0.0f);

  // Nome inexistente nao crasheia
  AnimState missing;
  assert(!reg.evaluate("DoesNotExist", 0.5f, 1.0f, Easing::EaseInOutCubic, missing));

  // Animador customizado
  reg.registerCustom("BounceY", [](AnimState& out, float t, float s) { out.offsetY = -20.f * s * t; });
  AnimState custom;
  assert(reg.evaluate("BounceY", 0.5f, 2.0f, Easing::Linear, custom));
  assert(std::fabs(custom.offsetY + 20.0f) < 1e-4f);

  return 0;
}
