// ToolEngine Editor - iluminacao global por sondas: passa os ajustes da cena para o DDGI (ddgi_pass.hpp) e desenha as sondas na depuracao.
#include "editor_state.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace editor {

// Media da textura: o raio ve a cor do material, nao o texel. Amostra 16 x 16 pontos, uma vez por textura.
tool::Vec3 Editor::giTextureMean(const tool::Texture* t) {
  if (!t || !t->valid() || t->id == 0) return {1.f, 1.f, 1.f};
  if (auto it = gi_.texMean.find(t->id); it != gi_.texMean.end()) return it->second;
  tool::Vec3 sum{};
  for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
    const float u = (static_cast<float>(x) + 0.5f) / 16.f, v = (static_cast<float>(y) + 0.5f) / 16.f;
    tool::u8 px[4]; t->texel(u, v, px);
    sum = sum + tool::Vec3{static_cast<float>(px[0]), static_cast<float>(px[1]), static_cast<float>(px[2])} * (1.f / 255.f);
  }
  return gi_.texMean[t->id] = sum * (1.f / 256.f);
}

// Chamado por vista, antes de gpu.setLighting. `sun` = luz direcional do quadro (nullptr = sem sol).
void Editor::giSync(const tool::Camera& cam, int vi, const tool::Light* sun, const tool::Vec3& ambient) {
  using Clock = std::chrono::steady_clock;
  const tool::LightingSettings& L = sceneInfo.render.lighting;
  if (!L.probeGi || sceneInfo.twoD || !gpu.probeGiAvailable() || cam.ortho || probeBaking_) {
    gpu.setDdgi2Params({});
    return;
  }
  const auto now = Clock::now();
  gi_.seen[vi] = now;
  const int pref = playing ? 1 : 0;
  if (!gi_.ddgiFocusSet || vi == pref || now - gi_.seen[pref] > std::chrono::milliseconds(500)) {
    gi_.ddgiFocus = cam.eye;
    gi_.ddgiFocusSet = true;
  }
  tool::GpuRenderer::Ddgi2Settings s;
  s.enabled = true;
  s.dualCascade = L.probeGiDualCascade;
  s.multiBounce = L.probeGiMultiBounce;
  s.gridPreset = std::clamp(L.probeGiGridPreset, 0, 2);
  s.intensity = std::clamp(L.probeGiIntensity, 0.f, 8.f);
  s.minAmbient = std::clamp(L.probeGiMinAmbient, 0.f, 1.f);
  s.spacingNear = std::clamp(L.probeGiSpacing, 0.5f, 4.f);
  s.spacingFar = (L.probeGiFarSpacing > 0.01f)
      ? std::clamp(L.probeGiFarSpacing, s.spacingNear, 24.0f)
      : std::max(s.spacingNear * 3.f, 4.5f);
  s.raysPerProbe = std::clamp<tool::u32>(L.probeGiRaysPerProbe, 32u, 256u);
  s.budget = std::clamp<tool::u32>(L.probeGiBudget, 16u, 512u);
  s.frameRays = std::clamp(L.probeGiFrameRays, tool::render::kDdgiMinFrameRays, tool::render::kDdgiMaxFrameRays);
  s.hysteresis = std::clamp(L.probeGiHysteresis, 0.80f, 0.98f);
  s.normalBiasScale = std::clamp(L.probeGiNormalBiasScale, 0.25f, 2.5f);
  s.viewBiasScale = std::clamp(L.probeGiViewBiasScale, 0.25f, 2.5f);
  s.visSharpness = std::clamp(L.probeGiVisSharpness, 1.f, 64.f);
  s.contactGi = std::clamp(L.probeGiContactGi, 0.f, 1.f);
  const tool::Vec3 skyBase = ambient * L.ambientIntensity;
  s.skyZenith = skyBase * 1.15f;
  s.skyHorizon = skyBase * 0.95f;
  s.skyGround = skyBase * 0.35f;
  if (sun && sun->intensity > 0.f) {
    const tool::Vec3 to = tool::normalize(sun->direction) * -1.f;
    s.sunToLight = to;
    s.sunIrradiance = sun->color * (sun->intensity * L.preExposure);
    s.hasSun = true;
  }
  s.focusPos = gi_.ddgiFocus;
  s.hasFocusPos = true;
  gpu.setDdgi2Params(s);
  if (gpu.ddgi2WarmingUp()) requestViews();
}

// Desenha esferas coloridas nas sondas de GI visiveis para debug (sem sombra, sem bloom e sem entrar na BVH).
// Modos: 0=Off, 1=Irradiance, 2=Probe State. Os dois mostram so a posicao da grade proxima, com cor fixa: o dado de cada sonda vive na GPU.
void Editor::drawGiDebugProbes(const tool::Camera& cam, const tool::Frustum& frustum) {
  const tool::LightingSettings& L = sceneInfo.render.lighting;
  const int mode = L.probeGiDebugMode != 0 ? std::clamp(L.probeGiDebugMode, 0, 2) : (L.probeGiDebug ? 1 : 0);
  if (cam.ortho || !L.probeGi || mode == 0 || probeBaking_ || !gpu.ddgi2Active()) return;

  const auto [nx, ny, nz] = gpu.ddgi().nearDim();
  const float spacing = gpu.ddgi().nearSpacing();
  if (nx == 0u || ny == 0u || nz == 0u || !(spacing > 0.f) || !std::isfinite(spacing)) return;
  const tool::Vec3 origin = gpu.ddgi().nearOrigin();
  const float r = 0.09f * spacing;
  const tool::Vec3 col = (mode == 2) ? tool::Vec3{0.10f, 0.85f, 0.25f}
                       : tool::Vec3{0.35f, 0.75f, 0.95f};
  tool::Material mat{};
  mat.albedo = col;
  mat.shaderMode = 1;
  mat.emissive = {0.f, 0.f, 0.f};
  mat.castShadow = false;
  mat.receiveShadow = false;
  for (tool::u32 z = 0; z < nz; ++z) {
    for (tool::u32 y = 0; y < ny; ++y) {
      for (tool::u32 x = 0; x < nx; ++x) {
        const tool::Vec3 pos{
          origin.x + static_cast<float>(x) * spacing,
          origin.y + static_cast<float>(y) * spacing,
          origin.z + static_cast<float>(z) * spacing,
        };
        if (!frustum.intersectsSphere(pos, std::max(r, 0.5f * spacing))) continue;
        const tool::Mat4 world = tool::Mat4::translation(pos) * tool::Mat4::scale({2.f * r, 2.f * r, 2.f * r});
        gpu.draw(sphereFar, world, mat);
      }
    }
  }
}

}  // namespace editor
