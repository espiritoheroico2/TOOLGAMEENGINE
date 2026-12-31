// Selftest da camada "na frente do cenario" (arma e maos): vai para o arquivo, e a matriz encolhe sem mudar a imagem.
#pragma once
#include "render_layers.hpp"
#include "selftest_context.hpp"
#include "view_on_top.hpp"

#include <cmath>

namespace editor {

inline void checkInFrontLayer(RenderLayerRegistry& reg, std::uint32_t idProps, const SelfTestCheck& check) {
  const std::uint64_t before = reg.reflectionSignature();
  reg.layers[2].inFront = true;
  RenderLayerRegistry back; back.fromJson(reg.toJson());
  check(reg.inFrontMask() == 1ull << idProps && back.inFrontMask() == reg.inFrontMask(), "render layers: In front survives the JSON");
  check(reg.reflectionSignature() != before, "render layers: In front rebuilds the GPU proxies");
  reg.layers[2].inFront = false;
  const OnTopView top{1ull << idProps, {1.f, 2.f, 3.f}, OnTopView::scaleFor(0.03f)};
  tool::Mat4 w = tool::Mat4::identity();
  w.m[3][0] = 1.2f; w.m[3][1] = 1.9f; w.m[3][2] = 2.f;
  const tool::Vec3 a = w.transformPoint({0.1f, 0.2f, 0.3f}), b = top.apply(w).transformPoint({0.1f, 0.2f, 0.3f});
  const float k = (b.z - 3.f) / (a.z - 3.f);
  check(top.covers(idProps) && !top.covers(0) && std::fabs(k - 0.25f) < 1e-4f && std::fabs((b.x - 1.f) - k * (a.x - 1.f)) < 1e-5f &&
            std::fabs((b.y - 2.f) - k * (a.y - 2.f)) < 1e-5f, "render layers: In front keeps the picture and comes closer to the eye");
}

}  // namespace editor
