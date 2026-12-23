// Linhas "em uso agora" da janela Settings: o que o ultimo quadro usou de verdade, e nao so o que esta marcado.
// As funcoes devolvem a chave de traducao; sem janela e sem GPU, para o teste cobrir cada caso.
#pragma once
#include "tool/render/ddgi_budget.hpp"
#include "tool/render/lighting.hpp"
#include "tool/render/sun_shadow_plan.hpp"

namespace editor::settings_status {

struct AoInUse { bool gtao = false, ssao = false, rays = false, probes = false; };

inline const char* aoKey(const AoInUse& s) {
  if (s.gtao) return "In use now: GTAO";
  if (s.ssao) return "In use now: SSAO";
  if (s.rays) return "In use now: ray-traced ambient occlusion";
  if (s.probes) return "In use now: only the GI probes darken corners";
  return "In use now: no ambient occlusion";
}

// `cascadesOn` = as sombras em cascata estao ligadas na cena.
inline const char* sunKey(const tool::render::SunShadowPlan& plan, bool cascadesOn) {
  if (plan.source == tool::render::SunShadowSource::Cascades) return cascadesOn ? "In use now: shadow cascades" : "In use now: no sun shadow";
  if (plan.cascades && cascadesOn) return "In use now: ray-traced sun shadow. Cascades stay on for light beams or mirrors";
  return "In use now: ray-traced sun shadow. Cascades are off to save time";
}

struct GiCost { tool::u32 probes = 0, rays = 0; bool limited = false; };

// Custo por quadro com a grade ja preenchida; a conta e a mesma da GPU (ddgi_budget.hpp).
inline GiCost giCost(const tool::LightingSettings& L) {
  const tool::u32 probes = tool::render::ddgiProbesPerFrame(L.probeGiBudget, L.probeGiRaysPerProbe, L.probeGiFrameRays, 16u, false);
  return {probes, probes * L.probeGiRaysPerProbe, probes < L.probeGiBudget};
}

}  // namespace editor::settings_status
