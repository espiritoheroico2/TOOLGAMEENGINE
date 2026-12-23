// ToolEngine Editor - iluminacao global por sondas (docs/planos/68_GI_SONDAS_E_GTAO.md): entrega a cena a thread das sondas e a grade a GPU.
//
// Custo na thread principal: uma passada pelos MeshRenderer a cada 0,25 s ou mais (o intervalo cresce com o tempo da propria passada) e a
// copia das matrizes so quando o conjunto muda. Malhas sao copiadas uma vez.
//
// Objeto em movimento fica FORA da grade enquanto se move e volta quando para: a luz rebatida dele e pequena perto do custo de refazer a
// BVH e reabrir a media de todas as sondas sem parar. Quem se move muito espera cada vez mais para voltar (RestTracker).
#include "editor_state.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace editor {

void Editor::giReset() {
  gi_.probes.stop();   // nao espera a thread: ela termina sozinha e o resultado velho e descartado
  gi_.tracks.clear(); gi_.meshes.clear(); gi_.lightSent = false; gi_.sig = 0; gi_.geoSent = false; gi_.pending = false;
  gi_.nextCheck = {};
}

// Media da textura: a sonda ve a cor do material, nao o texel. Amostra 16 x 16 pontos, uma vez por textura.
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

std::shared_ptr<const tool::GiMesh> Editor::giMeshOf(const tool::Mesh& m) {
  auto& c = gi_.meshes[&m];
  c.used = gi_.gather;
  if (!c.mesh || c.revision != m.revision || c.verts != m.pos.size() || c.indices != m.idx.size()) {
    auto g = std::make_shared<tool::GiMesh>();
    g->pos.reserve(m.pos.size());
    for (const tool::Vec3& p : m.pos) g->pos.push_back({p.x, p.y, p.z});
    g->idx = m.idx;
    g->computeBox();
    c.mesh = std::move(g); c.revision = m.revision; c.verts = m.pos.size(); c.indices = m.idx.size();
  }
  return c.mesh;
}

// Objetos que entram na grade: passa (entidade, matriz, hash de forma e lugar, hash de material). Sem LOD: a camera nao pode mudar a cena das sondas.
template <class F> void Editor::giEachObject(F&& fn) {
  auto mix = [](std::uint64_t h, const void* p, std::size_t n) {
    const auto* b = static_cast<const unsigned char*>(p);
    for (std::size_t i = 0; i + 4 <= n; i += 4) { std::uint32_t w; std::memcpy(&w, b + i, 4); h = (h ^ w) * 1099511628211ull; }
    return h;
  };
  scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
    if (scene.world().has<Inactive>(e) || mr.opacity < 0.99f || mr.shape == 10) return;
    const tool::Mesh* m = meshOf(mr);
    if (!m && !(mr.shape == 3 && mr.node >= 0)) return;
    const tool::Mat4 wm = drawMat(e);
    std::uint64_t h = mix(1469598103934665603ull, &wm, sizeof wm);
    if (m) { const std::uint64_t k[3] = {reinterpret_cast<std::uintptr_t>(m), m->revision, m->idx.size()}; h = mix(h, k, sizeof k); }
    const float c[8] = {mr.color[0], mr.color[1], mr.color[2], mr.emissionOn ? mr.emissiveIntensity : 0.f, mr.emissive[0], mr.emissive[1], mr.emissive[2], mr.metallic};
    std::uint64_t mh = mix(99ull, c, sizeof c);
    const std::uint64_t ids[2] = {static_cast<std::uint64_t>(mr.materialId), static_cast<std::uint64_t>(mr.textureId)};
    fn(e, wm, h, mix(mh, ids, sizeof ids), &mr, static_cast<const ChunkMeshes*>(nullptr), static_cast<const VoxelChunk*>(nullptr));
  });
  scene.world().eachRead<VoxelChunk, Transform>([&](tool::Entity e, const VoxelChunk& vc, const Transform&) {
    if (scene.world().has<Inactive>(e)) return;
    const auto it = chunkCache_.find((static_cast<std::uint64_t>(e.generation) << 32) | e.index);   // so o que ja foi desenhado
    if (it == chunkCache_.end() || !it->second.mesh || !it->second.mesh->built) return;
    const tool::Mat4 wm = worldMat(e);
    const std::uint64_t k[1] = {it->second.mesh->stamp};
    fn(e, wm, mix(mix(1469598103934665603ull, &wm, sizeof wm), k, sizeof k), mix(99ull, vc.palette, sizeof vc.palette), static_cast<const MeshRenderer*>(nullptr), static_cast<const ChunkMeshes*>(it->second.mesh.get()), &vc);
  });
}

// Chamado por vista, antes de gpu.setLighting. `sun` = luz direcional do quadro (nullptr = sem sol).
void Editor::giSync(const tool::Camera& cam, int vi, const tool::Light* sun, const tool::Vec3& ambient) {
  using Clock = std::chrono::steady_clock;
  const tool::LightingSettings& L = sceneInfo.render.lighting;
  if (!L.probeGi || sceneInfo.twoD || !gpu.probeGiAvailable()) {
    if (gi_.probes.running()) giReset();
    gpu.setProbeGi(false, 1.f, nullptr);
    gpu.setDdgi2Params({});
    return;
  }
  if (gpu.ddgi2Available()) {
    if (gi_.probes.running()) giReset();
    gpu.setProbeGi(false, 1.f, nullptr);
    if (cam.ortho || probeBaking_) {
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
    return;
  }
  gpu.setDdgi2Params({});
  const tool::ProbeGiQualityParams qp{
    std::clamp(L.probeGiWallMaskStrict, 0.f, 1.f),
    std::clamp(L.probeGiVisSharpness, 1.f, 6.f),
    std::clamp(L.probeGiNormalBiasScale, 0.25f, 2.5f),
    std::clamp(L.probeGiViewBiasScale, 0.25f, 2.5f),
  };
  if (cam.ortho || probeBaking_) { gpu.setProbeGi(true, L.probeGiIntensity, nullptr, L.probeGiMinAmbient, qp); return; }   // esta vista nao usa; a grade continua

  tool::GiProbesDesc d;
  d.spacing = std::clamp(L.probeGiSpacing, 1.f, 4.f);
  // Cap temporario no caminho legado em CPU (max 16x8x16 = 2.048 sondas, 128 raios);
  // Wave 3C remove esse limite quando o DDGI 2.0 rodar 100% em compute na GPU.
  const int gridPreset = std::clamp(L.probeGiGridPreset, 0, 2);
  static constexpr std::uint32_t kGridNx[3] = {16u, 24u, 32u};
  static constexpr std::uint32_t kGridNy[3] = {8u,  12u, 12u};
  static constexpr std::uint32_t kGridNz[3] = {16u, 24u, 32u};
  d.nx = std::min<std::uint32_t>(kGridNx[gridPreset], 16u);
  d.ny = std::min<std::uint32_t>(kGridNy[gridPreset], 8u);
  d.nz = std::min<std::uint32_t>(kGridNz[gridPreset], 16u);
  d.raysPerProbe = std::clamp<std::uint32_t>(L.probeGiRaysPerProbe, 32u, 128u);
  d.budgetPerStep = std::clamp<std::uint32_t>(L.probeGiBudget, 16u, 512u);
  const float hyst = std::clamp(L.probeGiHysteresis, 0.80f, 0.98f);
  d.smoothTau = 0.08f + (0.35f - 0.08f) * ((hyst - 0.80f) / 0.18f);
  if (!gi_.probes.running() || !(gi_.probes.desc() == d)) { giReset(); gi_.probes.start(d); gpu.setProbeGi(false, 1.f, nullptr); }

  // Uma grade so: segue o Game durante o Play e a Scene fora dele; se essa vista nao esta sendo desenhada, segue a outra.
  const auto now = Clock::now();
  gi_.seen[vi] = now;
  const int pref = playing ? 1 : 0;
  if (vi == pref || now - gi_.seen[pref] > std::chrono::milliseconds(500)) gi_.probes.setView({cam.eye.x, cam.eye.y, cam.eye.z});

  const bool check = now >= gi_.nextCheck;
  if (check) {
    tool::CpuPassScope cs(gpuDev.get(), "cpu:probe gi");
    // Luzes: sem a oscilacao das luzes de particula (mudaria a grade sem parar) e so reenvia o que mudou de forma visivel.
    tool::GiLightState ls;
    ls.sky = LightPrism::Vec3{ambient.x, ambient.y, ambient.z} * L.ambientIntensity;
    if (sun) {
      const tool::Vec3 to = tool::normalize(sun->direction) * -1.f;
      ls.sunToLight = {to.x, to.y, to.z};
      ls.sunIrradiance = LightPrism::Vec3{sun->color.x, sun->color.y, sun->color.z} * (sun->intensity * L.preExposure);
    }
    auto addLight = [&](const tool::Light& l) {
      if (l.intensity <= 0.f || l.range <= 0.f || l.type == tool::LightType::Directional) return;
      LightPrism::Rt::ProbeLight p;
      p.position = {l.position.x, l.position.y, l.position.z}; p.radius = l.range;
      p.colorIntensity = LightPrism::Vec3{l.color.x, l.color.y, l.color.z} * (l.intensity * L.preExposure);
      if (l.type == tool::LightType::Spot) {
        const tool::Vec3 dir = tool::normalize(l.direction);
        const float outer = std::clamp(l.outerAngle, 0.01f, 1.55f), inner = std::clamp(l.innerAngle, 0.f, outer - 0.005f);
        p.direction = {dir.x, dir.y, dir.z};
        p.spotScale = 1.f / std::max(1e-4f, std::cos(inner) - std::cos(outer));
        p.spotOffset = -std::cos(outer) * p.spotScale;
      }
      ls.lights.push_back(p);
    };
    scene.world().eachRead<LightComp, Transform>([&](tool::Entity e, const LightComp& lc, const Transform&) {
      if (scene.world().has<Inactive>(e)) return;
      tool::Light l = lc.light; l.position = worldPos(e); if (lc.syncRot) l.direction = lightDir(e, lc);
      addLight(l);
    });
    scene.world().eachRead<ParticleFxComp, Transform>([&](tool::Entity e, const ParticleFxComp& pf, const Transform&) {
      if (!pf.emitLight || !pf.playing || scene.world().has<Inactive>(e)) return;
      tool::Light l; l.type = tool::LightType::Point; l.position = worldPos(e);
      l.color = {pf.lightColor[0], pf.lightColor[1], pf.lightColor[2]}; l.intensity = pf.lightIntensity; l.range = std::max(0.1f, pf.lightRange);
      addLight(l);
    });
    if (ls.lights.size() > 64) {   // cada acerto de raio testa todas: ficam as mais fortes vistas da camera
      auto score = [&](const LightPrism::Rt::ProbeLight& p) {
        const LightPrism::Vec3 v = p.position - LightPrism::Vec3{cam.eye.x, cam.eye.y, cam.eye.z};
        return (p.colorIntensity.x + p.colorIntensity.y + p.colorIntensity.z) / std::max(1.f, LightPrism::Dot(v, v));
      };
      std::stable_sort(ls.lights.begin(), ls.lights.end(), [&](const auto& a, const auto& b) { return score(a) > score(b); });
      ls.lights.resize(64);
    }
    if (!gi_.lightSent || tool::giLightChanged(gi_.light, ls)) { gi_.light = ls; gi_.lightSent = true; gi_.probes.submitLight(std::move(ls)); }

    // Geometria: conjunto dos objetos parados.
    std::uint64_t sig = 0; bool pending = false;
    ++gi_.stamp;
    giEachObject([&](tool::Entity e, const tool::Mat4&, std::uint64_t h, std::uint64_t mh, const MeshRenderer*, const ChunkMeshes*, const VoxelChunk*) {
      auto& t = gi_.tracks[(static_cast<std::uint64_t>(e.generation) << 32) | e.index];
      const bool in = t.rest.step(h, playing ? 64 : 2);
      t.stamp = gi_.stamp;
      pending = pending || !in;
      if (in) sig += (h ^ (mh * 0x9E3779B97F4A7C15ull) ^ (e.index * 0xD6E8FEB86659FD93ull)) | 1ull;   // soma: nao depende da ordem de visita
    });
    sig += (lib.textureArrivals() + lib.serial()) * 0xA24BAED4963EE407ull;   // textura que chegou ou foi recarregada muda o albedo da GI
    for (auto it = gi_.tracks.begin(); it != gi_.tracks.end();) it = it->second.stamp == gi_.stamp ? std::next(it) : gi_.tracks.erase(it);
    gi_.pending = pending;
    if (!gi_.geoSent || sig != gi_.sig) {
      gi_.sig = sig; gi_.geoSent = true; ++gi_.gather;
      std::vector<tool::GiInstance> out;
      out.reserve(gi_.tracks.size());
      MaterialMemo memo;
      giEachObject([&](tool::Entity e, const tool::Mat4& wm, std::uint64_t, std::uint64_t, const MeshRenderer* mr, const ChunkMeshes* cm, const VoxelChunk* vc) {
        const auto it = gi_.tracks.find((static_cast<std::uint64_t>(e.generation) << 32) | e.index);
        if (it == gi_.tracks.end() || !it->second.rest.resting()) return;
        auto push = [&](const tool::Mesh& m, const tool::Vec3& albedo, const tool::Texture* tex, const tool::Vec3& emissive) {
          if (m.idx.size() < 3 || m.idx.size() / 3 > d.maxTriangles) return;
          tool::GiInstance g; g.mesh = giMeshOf(m);
          for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) g.mat[static_cast<std::size_t>(r * 4 + c)] = wm.m[c][r];
          const tool::Vec3 tm = giTextureMean(tex);
          g.albedo = {std::clamp(albedo.x * tm.x, 0.f, 0.95f), std::clamp(albedo.y * tm.y, 0.f, 0.95f), std::clamp(albedo.z * tm.z, 0.f, 0.95f)};
          g.emissive = {emissive.x, emissive.y, emissive.z};
          out.push_back(std::move(g));
        };
        if (cm) {
          for (int t = 1; t < kBlockTypes; ++t) push(cm->byType[t], {vc->palette[t][0], vc->palette[t][1], vc->palette[t][2]}, nullptr, {});
        } else if (mr->shape == 3 && mr->node >= 0) {   // no de modelo: uma malha e um material por parte
          const auto* lm = lib.modelForNode(mr->modelPath(), mr->node);
          if (!lm || static_cast<std::size_t>(mr->node) >= lm->data.nodes.size()) return;
          const PartOverrides* po = scene.world().get<PartOverrides>(e);
          for (int pi : lm->data.nodes[static_cast<std::size_t>(mr->node)].parts) {
            const tool::assets::ModelPart& part = lm->data.parts[static_cast<std::size_t>(pi)];
            tool::Vec3 alb = part.material.albedo; const tool::Texture* tex = part.material.albedoMap;
            if (mr->textureId != 0) tex = lib.texture(mr->texturePath());
            if (po) for (const PartOverride& ov : po->items) if (ov.part == pi) {
              alb = {ov.color[0], ov.color[1], ov.color[2]};
              if (ov.texture[0]) tex = lib.texture(ov.texture);
            }
            push(part.meshRef(), alb, tex, emissionOf(*mr));
          }
        } else if (const tool::Mesh* m = meshOf(*mr)) {
          const tool::Material mat = materialFor(e, *mr, memo, false);
          if (mat.opacity >= 0.99f) push(*m, mat.albedo, mat.albedoMap, mat.emissive);
        }
      });
      for (auto it = gi_.meshes.begin(); it != gi_.meshes.end();) it = it->second.used == gi_.gather ? std::next(it) : gi_.meshes.erase(it);
      gi_.probes.submitGeometry(std::move(out));
    }
    const auto spent = Clock::now() - now;
    gi_.nextCheck = now + std::clamp<Clock::duration>(spent * 400, std::chrono::milliseconds(250), std::chrono::seconds(10));
  }

  const bool fresh = gi_.probes.tryTake(gi_.pub);
  if (fresh && gi_.pub.truncated && !gi_.warned) {
    gi_.warned = true;
    tool::debug().report("TOOL-W157", tool::Severity::Warning, "GI por sondas: a cena passa de 400 mil triangulos; os objetos mais distantes da camera ficaram fora");
  }
  gpu.setProbeGi(true, L.probeGiIntensity, fresh ? &gi_.pub : nullptr, L.probeGiMinAmbient, qp);
  // Editor parado: continua desenhando ate uma checagem ver a ultima mudanca e a luz assentar.
  if (!check || !gi_.probes.settled() || gi_.pending) requestViews();
}

namespace {
float giHalfToFloat(std::uint16_t h) {
  const std::uint32_t sign = static_cast<std::uint32_t>(h & 0x8000u) << 16;
  const std::uint32_t exp = (h >> 10) & 0x1Fu;
  const std::uint32_t mant = h & 0x03FFu;
  std::uint32_t bits = 0;
  if (exp == 0u) {
    if (mant == 0u) {
      bits = sign;
    } else {
      std::uint32_t e = 127u - 15u + 1u;
      std::uint32_t m = mant;
      while ((m & 0x0400u) == 0u) { m <<= 1; --e; }
      bits = sign | (e << 23) | ((m & 0x03FFu) << 13);
    }
  } else if (exp == 0x1Fu) {
    bits = sign | 0x7F800000u | (mant << 13);
  } else {
    bits = sign | ((exp + (127u - 15u)) << 23) | (mant << 13);
  }
  float out = 0.f;
  std::memcpy(&out, &bits, sizeof(out));
  return out;
}
}  // namespace

// Desenha esferas coloridas nas sondas de GI visiveis para debug (sem sombra, sem bloom e sem entrar na BVH).
// Modos: 0=Off, 1=Irradiance, 2=Probe State (Valid/Relocated/Dead/Unborn), 3=WallMask & BorderFade.
void Editor::drawGiDebugProbes(const tool::Camera& cam, const tool::Frustum& frustum) {
  const tool::LightingSettings& L = sceneInfo.render.lighting;
  const int mode = L.probeGiDebugMode != 0 ? std::clamp(L.probeGiDebugMode, 0, 3) : (L.probeGiDebug ? 1 : 0);
  if (cam.ortho || !L.probeGi || mode == 0 || probeBaking_) return;

  if (gpu.ddgi2Active()) {
    const auto [nx, ny, nz] = gpu.ddgi().nearDim();
    const float spacing = gpu.ddgi().nearSpacing();
    if (nx == 0u || ny == 0u || nz == 0u || !(spacing > 0.f) || !std::isfinite(spacing)) return;
    const tool::Vec3 origin = gpu.ddgi().nearOrigin();
    const float r = 0.09f * spacing;
    const tool::Vec3 col = (mode == 2) ? tool::Vec3{0.10f, 0.85f, 0.25f}
                         : (mode == 3) ? tool::Vec3{0.10f, 0.75f, 0.65f}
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
    return;
  }

  if (gi_.pub.packed.empty()) return;

  const std::uint32_t nx = gi_.pub.nx, ny = gi_.pub.ny, nz = gi_.pub.nz;
  const float spacing = gi_.pub.spacing;
  if (nx == 0u || ny == 0u || nz == 0u || !(spacing > 0.f) || !std::isfinite(spacing)) return;

  const std::size_t maxProbes = gi_.pub.packed.size() / LightPrism::Rt::kProbeGpuUints;
  const std::size_t nxy = static_cast<std::size_t>(nx) * ny;
  if (nxy == 0u || nxy > maxProbes || static_cast<std::size_t>(nz) > maxProbes / nxy) return;

  const LightPrism::Vec3 origin = gi_.pub.origin;
  constexpr float kSh0Scale = 0.28209479f * 3.14159265f;
  auto finiteOrZero = [](float v) { return std::isfinite(v) ? v : 0.f; };
  auto smooth01 = [](float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
  };
  auto drawSegment = [&](const tool::Vec3& a, const tool::Vec3& b, const tool::Vec3& color, float thick) {
    const tool::Vec3 delta = b - a;
    const float len = tool::length(delta);
    if (len <= 1e-4f) return;
    const tool::Vec3 dir = delta * (1.f / len);
    const tool::Vec3 upRef = std::abs(dir.y) > 0.99f ? tool::Vec3{1.f, 0.f, 0.f} : tool::Vec3{0.f, 1.f, 0.f};
    const tool::Vec3 right = tool::normalize(tool::cross(upRef, dir));
    const tool::Vec3 orthoUp = tool::cross(dir, right);
    const tool::Vec3 mid = (a + b) * 0.5f;
    tool::Mat4 world;
    world.m[0][0] = right.x * thick;   world.m[0][1] = right.y * thick;   world.m[0][2] = right.z * thick;   world.m[0][3] = 0.f;
    world.m[1][0] = orthoUp.x * thick; world.m[1][1] = orthoUp.y * thick; world.m[1][2] = orthoUp.z * thick; world.m[1][3] = 0.f;
    world.m[2][0] = dir.x * len;       world.m[2][1] = dir.y * len;       world.m[2][2] = dir.z * len;       world.m[2][3] = 0.f;
    world.m[3][0] = mid.x;             world.m[3][1] = mid.y;             world.m[3][2] = mid.z;             world.m[3][3] = 1.f;
    tool::Material mat{};
    mat.albedo = color;
    mat.shaderMode = 1;
    mat.castShadow = false;
    mat.receiveShadow = false;
    gpu.draw(cube, world, mat);
  };

  const tool::Vec3 halfReach{
    (static_cast<float>(nx) * 0.5f - 1.5f) * spacing,
    (static_cast<float>(ny) * 0.5f - 1.5f) * spacing,
    (static_cast<float>(nz) * 0.5f - 1.5f) * spacing,
  };
  const float fadeW = std::max(2.0f * spacing, 1e-3f);
  static constexpr int kAxisDirs[6][3] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}};

  for (std::uint32_t z = 0; z < nz; ++z) {
    for (std::uint32_t y = 0; y < ny; ++y) {
      for (std::uint32_t x = 0; x < nx; ++x) {
        const std::uint32_t i = x + nx * (y + ny * z);
        const std::uint32_t* p = &gi_.pub.packed[static_cast<std::size_t>(i) * LightPrism::Rt::kProbeGpuUints];
        const std::uint16_t flags = static_cast<std::uint16_t>(p[0] & 0xFFFFu);
        const bool valid = (flags & LightPrism::Rt::kProbeFlagValid) != 0u;
        const bool dead = (flags & LightPrism::Rt::kProbeFlagDead) != 0u;
        const std::uint8_t wallMask = static_cast<std::uint8_t>((flags >> 2) & 0x3Fu);

        const float offX = finiteOrZero(giHalfToFloat(static_cast<std::uint16_t>(p[0] >> 16)));
        const float offY = finiteOrZero(giHalfToFloat(static_cast<std::uint16_t>(p[1] & 0xFFFFu)));
        const float offZ = finiteOrZero(giHalfToFloat(static_cast<std::uint16_t>(p[1] >> 16)));
        const tool::Vec3 gridPos{
          origin.x + static_cast<float>(x) * spacing,
          origin.y + static_cast<float>(y) * spacing,
          origin.z + static_cast<float>(z) * spacing,
        };
        const tool::Vec3 pos{gridPos.x + offX, gridPos.y + offY, gridPos.z + offZ};
        const bool relocated = (offX * offX + offY * offY + offZ * offZ) > (1e-4f * spacing * spacing);
        const float r = (dead || !valid) ? 0.04f * spacing : 0.10f * spacing;
        if (!frustum.intersectsSphere(pos, std::max(r, 0.5f * spacing))) continue;

        tool::Vec3 col{};
        if (mode == 2) {
          const float birthWeight = std::clamp(finiteOrZero(giHalfToFloat(static_cast<std::uint16_t>(p[15] >> 16))), 0.f, 1.f);
          if (dead) {
            col = {0.45f, 0.04f, 0.04f};
          } else if (!valid || birthWeight < 0.99f) {
            col = {0.95f, 0.50f, 0.08f};
          } else if (relocated) {
            col = {0.95f, 0.85f, 0.12f};
            drawSegment(gridPos, pos, {0.10f, 0.85f, 0.95f}, 0.025f * spacing);
          } else {
            col = {0.10f, 0.85f, 0.25f};
          }
        } else if (mode == 3) {
          const float fx = smooth01((halfReach.x - std::fabs(pos.x - cam.eye.x)) / fadeW);
          const float fy = smooth01((halfReach.y - std::fabs(pos.y - cam.eye.y)) / fadeW);
          const float fz = smooth01((halfReach.z - std::fabs(pos.z - cam.eye.z)) / fadeW);
          const float borderFade = std::min({fx, fy, fz});
          if (dead) {
            col = {0.45f, 0.04f, 0.04f};
          } else if (!valid) {
            col = {0.40f, 0.35f, 0.05f};
          } else {
            // Magenta no limite externo de BorderFade (0) ate verde-agua no miolo (1).
            col = {
              0.75f * (1.f - borderFade) + 0.10f * borderFade,
              0.15f * (1.f - borderFade) + 0.75f * borderFade,
              0.85f * (1.f - borderFade) + 0.65f * borderFade,
            };
          }
          const float edgeThick = 0.025f * spacing;
          for (int b = 0; b < 6; ++b) {
            if ((wallMask & static_cast<std::uint8_t>(1u << b)) == 0u) continue;
            const int nxIdx = static_cast<int>(x) + kAxisDirs[b][0];
            const int nyIdx = static_cast<int>(y) + kAxisDirs[b][1];
            const int nzIdx = static_cast<int>(z) + kAxisDirs[b][2];
            if (nxIdx < 0 || nxIdx >= static_cast<int>(nx) ||
                nyIdx < 0 || nyIdx >= static_cast<int>(ny) ||
                nzIdx < 0 || nzIdx >= static_cast<int>(nz)) continue;
            const tool::Vec3 end{
              pos.x + static_cast<float>(kAxisDirs[b][0]) * (0.5f * spacing),
              pos.y + static_cast<float>(kAxisDirs[b][1]) * (0.5f * spacing),
              pos.z + static_cast<float>(kAxisDirs[b][2]) * (0.5f * spacing),
            };
            drawSegment(pos, end, {0.95f, 0.08f, 0.08f}, edgeThick);
          }
        } else {
          if (dead) {
            col = {0.45f, 0.04f, 0.04f};
          } else if (!valid) {
            col = {0.40f, 0.35f, 0.05f};
          } else {
            const float c0r = std::max(0.f, finiteOrZero(giHalfToFloat(static_cast<std::uint16_t>(p[2] & 0xFFFFu))));
            const float c0g = std::max(0.f, finiteOrZero(giHalfToFloat(static_cast<std::uint16_t>(p[2] >> 16))));
            const float c0b = std::max(0.f, finiteOrZero(giHalfToFloat(static_cast<std::uint16_t>(p[3] & 0xFFFFu))));
            const float gain = kSh0Scale * L.probeGiIntensity;
            col = {
              std::max(0.02f, c0r * gain),
              std::max(0.02f, c0g * gain),
              std::max(0.02f, c0b * gain),
            };
          }
        }

        tool::Material mat{};
        mat.albedo = col;
        mat.shaderMode = 1;
        mat.emissive = {0.f, 0.f, 0.f};
        mat.castShadow = false;
        mat.receiveShadow = false;
        const tool::Mat4 world = tool::Mat4::translation(pos) * tool::Mat4::scale({2.f * r, 2.f * r, 2.f * r});
        gpu.draw(sphereFar, world, mat);
      }
    }
  }
}

}  // namespace editor
