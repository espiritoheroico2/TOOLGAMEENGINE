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
  s.hysteresis = tool::giHysteresisWith(std::clamp(L.probeGiHysteresis, 0.80f, 0.98f), L.giDenoise);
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

namespace {

struct ProbeBox { tool::Vec3 lo, hi; };

inline std::vector<ProbeBox> collectProbeSceneBoxes(Editor& ed) {
  std::vector<ProbeBox> boxes;
  ed.scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
    if (ed.scene.world().has<Inactive>(e)) return;
    const tool::Mesh* m = ed.meshOf(mr);
    if (!m) return;
    const Editor::Bounds b = ed.meshBounds(*m);
    const tool::Mat4 wm = ed.worldMat(e);
    const tool::Vec3 lc = (b.lo + b.hi) * 0.5f, le = (b.hi - b.lo) * 0.5f;
    const tool::Vec3 wc = wm.transformPoint(lc);
    const tool::Vec3 we{
      std::fabs(wm.m[0][0]) * le.x + std::fabs(wm.m[1][0]) * le.y + std::fabs(wm.m[2][0]) * le.z,
      std::fabs(wm.m[0][1]) * le.x + std::fabs(wm.m[1][1]) * le.y + std::fabs(wm.m[2][1]) * le.z,
      std::fabs(wm.m[0][2]) * le.x + std::fabs(wm.m[1][2]) * le.y + std::fabs(wm.m[2][2]) * le.z
    };
    boxes.push_back({wc - we, wc + we});
  });
  return boxes;
}

inline tool::Vec3 evalProbeDebugColor(Editor& ed, int mode, const tool::Vec3& pos, float spacing,
                                      const std::vector<ProbeBox>& boxes) {
  if (mode == 2) {
    bool nearSurf = false;
    const float pad = 1.5f * spacing;
    for (const ProbeBox& bx : boxes) {
      if (pos.x >= bx.lo.x && pos.x <= bx.hi.x && pos.y >= bx.lo.y && pos.y <= bx.hi.y && pos.z >= bx.lo.z && pos.z <= bx.hi.z)
        return {0.95f, 0.25f, 0.12f};   // enterrada dentro de geometria
      if (pos.x >= bx.lo.x - pad && pos.x <= bx.hi.x + pad && pos.y >= bx.lo.y - pad && pos.y <= bx.hi.y + pad &&
          pos.z >= bx.lo.z - pad && pos.z <= bx.hi.z + pad) nearSurf = true;
    }
    return nearSurf ? tool::Vec3{0.12f, 0.88f, 0.30f} : tool::Vec3{0.15f, 0.65f, 0.95f};
  }
  tool::Vec3 rad{0.12f, 0.16f, 0.22f};
  ed.scene.world().eachRead<GlobalLight>([&](tool::Entity e, const GlobalLight& g) {
    if (!ed.scene.world().has<Inactive>(e) && g.intensity > 0.f)
      rad = rad + tool::Vec3{g.color[0], g.color[1], g.color[2]} * (g.intensity * 0.25f);
  });
  ed.scene.world().eachRead<LightComp>([&](tool::Entity e, const LightComp& l) {
    if (ed.scene.world().has<Inactive>(e) || l.light.intensity <= 0.f) return;
    const tool::Vec3 d = pos - ed.worldPos(e);
    const float att = 1.f / (1.f + tool::dot(d, d));
    rad = rad + l.light.color * (l.light.intensity * att);
  });
  auto tm = [](float v) { return std::clamp(v / (1.f + std::max(0.f, v)), 0.08f, 1.f); };
  return {tm(rad.x), tm(rad.y), tm(rad.z)};
}

}  // namespace

// Desenha esferas coloridas nas sondas de GI visiveis para debug (sem sombra, sem bloom e sem entrar na BVH).
// Modos: 0=Off, 1=Irradiance, 2=Probe State.
void Editor::drawGiDebugProbes(const tool::Camera& cam, const tool::Frustum& frustum) {
  const tool::LightingSettings& L = sceneInfo.render.lighting;
  const int mode = L.probeGiDebugMode != 0 ? std::clamp(L.probeGiDebugMode, 0, 2) : (L.probeGiDebug ? 1 : 0);
  if (cam.ortho || !L.probeGi || mode == 0 || probeBaking_ || !gpu.ddgi2Active()) return;

  const auto [nx, ny, nz] = gpu.ddgi().nearDim();
  const float spacing = gpu.ddgi().nearSpacing();
  if (nx == 0u || ny == 0u || nz == 0u || !(spacing > 0.f) || !std::isfinite(spacing)) return;
  const tool::Vec3 origin = gpu.ddgi().nearOrigin();
  const float r = 0.09f * spacing;
  const std::vector<ProbeBox> boxes = (mode == 2) ? collectProbeSceneBoxes(*this) : std::vector<ProbeBox>{};
  tool::Material mat{};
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
        mat.albedo = evalProbeDebugColor(*this, mode, pos, spacing, boxes);
        const tool::Mat4 world = tool::Mat4::translation(pos) * tool::Mat4::scale({2.f * r, 2.f * r, 2.f * r});
        gpu.draw(sphereFar, world, mat);
      }
    }
  }
}

}  // namespace editor
