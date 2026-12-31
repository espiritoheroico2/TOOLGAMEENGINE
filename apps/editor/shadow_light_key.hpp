// Assinatura so da luz do sol e das opcoes de sombra: o que obriga a refazer todos os mapas, sem falar dos objetos.
#pragma once
#include "tool/render/lighting.hpp"

#include <vector>

namespace editor {

inline tool::u64 shadowLightKey(const tool::LightingSettings& st, const std::vector<tool::Light>& lights) {
  tool::u64 h = 1469598103934665603ull;
  const auto mixF = [&](float v) { tool::render::shadowMixBytes(h, &v, sizeof v); };
  const auto mixU = [&](tool::u64 v) { tool::render::shadowMix(h, v); };
  mixU(st.csmCascades); mixU(st.shadowMapResolution); mixU(st.pcfTaps); mixU(st.snapToTexels ? 1u : 0u);
  for (const float v : {st.splitLambda, st.shadowDistance, st.blendFraction, st.casterExtension, st.depthBias, st.normalBias}) mixF(v);
  for (const tool::Light& l : lights) {
    if (l.type != tool::LightType::Directional) continue;
    mixF(l.direction.x); mixF(l.direction.y); mixF(l.direction.z); mixF(l.intensity); mixU(l.castShadow ? 1u : 0u);
  }
  return h | 1ull;
}

} // namespace editor
