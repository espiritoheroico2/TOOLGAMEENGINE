// Helpers de renderizacao fora de renderScene(): malhas, bounds, frustum, sombras, sondas IBL e materiais (Processo 058).
#include "editor_state.hpp"

#include <bit>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace editor {

const tool::Mesh& Editor::simplifiedMesh(const tool::Mesh& m) {
  const float keep = 1.f - ::editor::settings_model::ClampSimplifyAmount(simplifyAmount);
  if (keep >= 1.f) return m;
  auto it = simplified_.find(&m);
  if (it != simplified_.end() && it->second.revision == m.revision && it->second.faces == m.idx.size() && it->second.keep == keep)
    return *it->second.mesh;
  SimplifiedEntry& entry = simplified_[&m];
  entry.mesh = std::make_unique<tool::Mesh>(tool::render::SimplifyMesh(m, keep));
  entry.mesh->revision = ++simplifiedSeq_;
  entry.revision = m.revision;
  entry.faces = m.idx.size();
  entry.keep = keep;
  return *entry.mesh;
}

const tool::Mesh& Editor::pickMesh(const tool::Mesh& m, tool::Entity e, const tool::Camera& cam) {
  if (!simplifyFar || emLive_) return m;
  const tool::Mat4 wm = worldMat(e);
  const float dx = wm.m[3][0] - cam.eye.x, dy = wm.m[3][1] - cam.eye.y, dz = wm.m[3][2] - cam.eye.z;
  const float d = ::editor::settings_model::ClampSimplifyDistance(simplifyDistance);
  if (dx * dx + dy * dy + dz * dz <= d * d) return m;
  return simplifiedMesh(m);
}

Editor::Bounds Editor::meshBounds(const tool::Mesh& m) {
  const std::size_t n = m.pos.size();
  const void* dp = m.pos.data();
  auto it = boundsCache_.find(&m);
  if (it != boundsCache_.end() && it->second.n == n && it->second.data == dp && it->second.revision == m.revision)
    return it->second.b;
  if (boundsCache_.size() > 4096) boundsCache_.clear();
  Bounds b;
  if (n) {
    tool::Vec3 lo = m.pos[0], hi = m.pos[0];
    for (const tool::Vec3& p : m.pos) {
      lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
      hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    b.lo = lo; b.hi = hi;
    b.center = (lo + hi) * 0.5f;
    float r2 = 0.f;
    for (const tool::Vec3& p : m.pos) { const tool::Vec3 d = p - b.center; r2 = std::max(r2, d.x * d.x + d.y * d.y + d.z * d.z); }
    b.radius = std::sqrt(r2);
  }
  boundsCache_[&m] = BoundsEntry{n, dp, m.revision, b};
  return b;
}

std::array<tool::Vec4, 6> Editor::framePlanes(const tool::Camera& cam, int w, int h) {
  const tool::Mat4 vp = tool::Mat4::perspective(cam.fovY, static_cast<float>(w) / static_cast<float>(std::max(1, h)), cam.nearZ, cam.farZ)
                      * tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
  auto row = [&](int r) { return tool::Vec4{vp.m[0][r], vp.m[1][r], vp.m[2][r], vp.m[3][r]}; };
  const tool::Vec4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
  auto mk = [](const tool::Vec4& a, const tool::Vec4& b, float s) { return tool::Vec4{a.x + s * b.x, a.y + s * b.y, a.z + s * b.z, a.w + s * b.w}; };
  std::array<tool::Vec4, 6> pl{mk(r3, r0, 1.f), mk(r3, r0, -1.f), mk(r3, r1, 1.f), mk(r3, r1, -1.f), mk(r3, r2, 1.f), mk(r3, r2, -1.f)};
  for (tool::Vec4& p : pl) {
    const float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
    if (l > 1e-8f) { p.x /= l; p.y /= l; p.z /= l; p.w /= l; }
  }
  return pl;
}

const tool::Mesh* Editor::spriteMeshOf(int packedPivot) {
  const int px = (packedPivot >> 8) & 255, py = packedPivot & 255;   // 0..255 (ver syncSpriteMesh)
  auto [it, fresh] = spriteMeshes_.try_emplace(std::pair<int, int>{px, py});
  if (fresh) {
    const float fx = px / 255.f, fy = py / 255.f;
    const float x0 = -fx, x1 = 1.f - fx, y0 = -fy, y1 = 1.f - fy;
    tool::Mesh& q = it->second;
    q.pos = {{x0, y0, 0.f}, {x1, y0, 0.f}, {x1, y1, 0.f}, {x0, y1, 0.f}};
    q.normal = {{0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}};
    q.uv = {0.f, 1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f};   // origem da imagem no canto superior esquerdo
    q.idx = {0, 1, 2, 0, 2, 3};
    q.revision = 1;
  }
  return &it->second;
}

const tool::Mesh* Editor::meshOf(const MeshRenderer& mr, tool::Vec3* tint) {
  if (meshStudioView && meshVis.shownFor == &mr) return &meshVis.shown;   // processo 106: oculta faces so na vista do Mesh Editor
  if (meshPreviewOn && &mr == meshPreviewFor) return &meshDrag.preview;   // P3a: durante o arrasto do gizmo, mostra a previa
  if (polyLiveOn && &mr == polyLiveFor) return &polyLive;                 // Q-223: malha do anel de undo (ainda nao gravada)
  if (!rigInsts_.empty()) if (const tool::Mesh* sk = skinnedMeshOf(mr)) return sk;   // Rig no Play (7b): malha deformada
  if (mr.shape == 3) return mr.node >= 0 ? lib.nodeMesh(mr.modelPath(), mr.node) : lib.mesh(mr.modelPath(), tint);
  switch (mr.shape) {
    case 1: return &sphere;
    case 2: return &plane;
    case 4: return &cylinder;
    case 5: return &cone;
    case 6: return &capsule;
    case 7: return &wheel;
    case 8: return &triPrism;
    case 9: return &hexPrism;
    case kSpriteShape: return spriteMeshOf(mr.node);
    case 11: return (mr.node >= 0 && std::size_t(mr.node) < wbMeshes.size()) ? &wbMeshes[std::size_t(mr.node)] : &cube;
    default: return &cube;
  }
}

const tool::Mesh* Editor::lodMeshOf(tool::Entity e, const MeshRenderer& mr, const tool::Camera& cam) {
  if (mr.shape == 1) {
    const tool::Mat4 wm = worldMat(e);
    const float dx = wm.m[3][0] - cam.eye.x, dy = wm.m[3][1] - cam.eye.y, dz = wm.m[3][2] - cam.eye.z;
    if (dx * dx + dy * dy + dz * dz > kSphereFarDistance * kSphereFarDistance) return &sphereFar;
  }
  return meshOf(mr);
}

std::uint64_t Editor::shadowContentKey(const tool::Camera& cam, const std::vector<tool::Light>& lights) {
  std::uint64_t hs = 1469598103934665603ull;
  auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
  auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
  const tool::LightingSettings& st = sceneInfo.render.lighting;
  mixu(st.csmCascades); mixu(st.shadowMapResolution); mixu(st.pcfTaps); mixu(st.snapToTexels ? 1u : 0u);
  mixf(st.splitLambda); mixf(st.shadowDistance); mixf(st.blendFraction); mixf(st.casterExtension); mixf(st.depthBias); mixf(st.normalBias);
  for (const tool::Light& l : lights) if (l.type == tool::LightType::Directional) {
    mixf(l.direction.x); mixf(l.direction.y); mixf(l.direction.z); mixf(l.intensity); mixu(l.castShadow ? 1u : 0u);
  }
  mixu(casterHash(cam));
  return hs | 1ull;
}

std::uint64_t Editor::shadowSignature(const tool::Camera& cam, int w, int h, const std::vector<tool::Light>& lights) {
  std::uint64_t hs = shadowContentKey(cam, lights);
  auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
  auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
  for (const tool::Vec3* v : {&cam.eye, &cam.target, &cam.up}) { mixf(v->x); mixf(v->y); mixf(v->z); }
  mixf(cam.fovY); mixf(cam.nearZ); mixf(cam.farZ); mixu(cam.ortho ? 1u : 0u); mixf(cam.orthoHeight);
  mixu(static_cast<std::uint64_t>(w)); mixu(static_cast<std::uint64_t>(h));
  return hs;
}

std::uint64_t Editor::casterHash(const tool::Camera& cam) {
  const bool sameCam = casterHashCamEye_.x == cam.eye.x && casterHashCamEye_.y == cam.eye.y && casterHashCamEye_.z == cam.eye.z;
  if (renderWorldMatCacheActive_ && casterHashFrameValid_ && sameCam) return casterHashFrame_;
  std::uint64_t hs = 1469598103934665603ull;
  if (renderWorldMatCacheActive_) {
    hs = casterSignatureEpoch();   // por VERSAO dos componentes: sem varrer a cena
  } else {
    auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
    auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
    hashCasters(cam, mixu, mixf);
  }
  if (renderWorldMatCacheActive_) { casterHashFrame_ = hs; casterHashFrameValid_ = true; casterHashCamEye_ = cam.eye; }
  return hs;
}

namespace {
struct PointCaster { tool::Entity e; tool::Vec3 center; float radius; };

// Esferas de quem faz sombra: a conta por objeto e feita uma vez por quadro, e nao uma vez por luz.
void collectPointCasters(Editor& ed, std::vector<PointCaster>& out) {
  out.clear();
  const auto& cw = std::as_const(ed.scene.world());
  cw.eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
    if (!mr.castShadow || cw.has<Inactive>(e) || (ed.play.detail.off(e) & (kDetailNoShadow | kDetailNoDraw)) != 0) return;
    const tool::Mesh* m = ed.meshOf(mr);
    if (!m || m->pos.empty()) return;
    const Editor::Bounds b = ed.meshBounds(*m);
    const tool::Mat4 wm = ed.worldMat(e);
    float sc2 = 0.f;
    for (int i = 0; i < 3; ++i) sc2 = std::max(sc2, wm.m[i][0] * wm.m[i][0] + wm.m[i][1] * wm.m[i][1] + wm.m[i][2] * wm.m[i][2]);
    out.push_back({e, wm.transformPoint(b.center), b.radius * std::sqrt(sc2)});
  });
}

// Hash espacial de uma luz pontual/spot: inclui apenas casters cuja esfera intersecta o volume da luz (BUG-011).
std::uint64_t mixPointLightCasters(Editor& ed, const std::vector<PointCaster>& casters, const tool::ShadowLight& sl, std::uint64_t hs) {
  auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
  for (const PointCaster& pc : casters) {
    const float dx = pc.center.x - sl.position.x, dy = pc.center.y - sl.position.y, dz = pc.center.z - sl.position.z;
    const float reach = sl.range + pc.radius;
    if (dx * dx + dy * dy + dz * dz > reach * reach) continue;
    mixu(static_cast<std::uint64_t>(pc.e.index));
    mixu(static_cast<std::uint64_t>(pc.e.generation));
    const tool::Mat4 wm = ed.worldMat(pc.e);
    for (int col = 0; col < 4; ++col) for (int row = 0; row < 4; ++row) mixu(std::bit_cast<std::uint32_t>(wm.m[col][row]));
  }
  return hs;
}
}  // namespace

std::uint64_t Editor::pointShadowSignature(const tool::Camera&, const tool::LightFrame& lf) {
  std::uint64_t hs = 1469598103934665603ull;
  auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
  auto mixf = [&](float f) { std::uint32_t b; std::memcpy(&b, &f, 4); mixu(b); };
  mixu(lf.pointShadowResolution); mixu(lf.shadowLights.size());
  static std::vector<PointCaster> casters;   // so a thread principal desenha: guarda a memoria entre quadros
  collectPointCasters(*this, casters);
  for (const tool::ShadowLight& sl : lf.shadowLights) {
    mixu(static_cast<std::uint64_t>(sl.type)); mixu(sl.faces); mixf(sl.range); mixf(sl.nearZ);
    for (tool::u32 f = 0; f < sl.faces; ++f) for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixf(sl.vp[f].m[c][r]);
    hs = mixPointLightCasters(*this, casters, sl, hs);
  }
  return hs;
}

void Editor::setPlanarMirror(tool::Entity e, bool on) {
  if (!scene.world().has<MeshRenderer>(e)) return;
  if (on) { if (!scene.world().has<PlanarMirrorComp>(e)) scene.world().add<PlanarMirrorComp>(e, PlanarMirrorComp{}); }
  else if (scene.world().has<PlanarMirrorComp>(e)) scene.world().remove<PlanarMirrorComp>(e);
  requestFrame();
}

void Editor::setImportFix(tool::Entity e, bool on) {
  if (!scene.world().has<MeshRenderer>(e)) return;
  if (on) { if (!scene.world().has<MeshImportFix>(e)) scene.world().add<MeshImportFix>(e, MeshImportFix{}); }
  else if (scene.world().has<MeshImportFix>(e)) scene.world().remove<MeshImportFix>(e);
  requestFrame();
}

bool Editor::bakeLightProbe(tool::Entity e) {
  namespace probe = tool::render::probe;
  if (!scene.world().has<LightProbeComp>(e)) return false;
  for (ProbeBake& pb : probeBakes_) if (pb.e == e) { pb.nextFace = 0; return true; }
  const std::size_t n = static_cast<std::size_t>(probe::kCols * probe::kFaceSize) * (probe::kRows * probe::kFaceSize) * 4;
  probeBakes_.push_back(ProbeBake{e, 0, false, std::vector<tool::u8>(n, 0)});
  return true;
}

void Editor::selectActiveProbe(tool::Vec3 eye) {
  int best = -1;
  float bestSdf = 0.f;
  for (std::size_t i = 0; i < probeBakes_.size(); ++i) {
    const ProbeBake& pb = probeBakes_[i];
    if (!pb.complete || !scene.world().has<LightProbeComp>(pb.e)) continue;
    const tool::Vec3 c = worldPos(pb.e);
    const float q[3] = {eye.x - c.x, eye.y - c.y, eye.z - c.z};
    const float sdf = probeSignedDistance(*std::as_const(scene.world()).get<LightProbeComp>(pb.e), q);
    if (sdf > 0.f) continue;   // so dentro da area da sonda (esfera ou caixa)
    if (best < 0 || sdf < bestSdf) { best = static_cast<int>(i); bestSdf = sdf; }
  }
  const auto now = std::chrono::steady_clock::now();
  float dt = probeOccInit_ ? std::chrono::duration<float>(now - probeOccLast_).count() : 0.f;
  dt = std::clamp(dt, 0.f, 0.1f);
  probeOccLast_ = now; probeOccInit_ = true;
  probeExposureEv_ = 0.f; probeBloomW_ = 0.f;
  if (best < 0) { probeOccFactor_ = 1.f; gpu.setIndirectProbe(false, LightPrism::Ibl::Sh9{}, 0.f); return; }
  const ProbeBake& pb = probeBakes_[static_cast<std::size_t>(best)];
  const LightProbeComp* lp = std::as_const(scene.world()).get<LightProbeComp>(pb.e);
  const float tr = std::max(lp->transition, 1e-3f);
  const float spatial = std::clamp(-bestSdf / tr, 0.f, 1.f);
  const bool blocked = lp->occlusion && spatial > 0.f && probeLineBlocked(eye, worldPos(pb.e), pb.e);
  const float target = blocked ? 0.f : 1.f;
  const float fade = std::max(lp->occlusionFade, 1e-3f);
  const float step = dt / fade;
  if (probeOccFactor_ < target) probeOccFactor_ = std::min(target, probeOccFactor_ + step);
  else probeOccFactor_ = std::max(target, probeOccFactor_ - step);
  const float weight = spatial * probeOccFactor_;
  if (weight <= 0.f) { gpu.setIndirectProbe(false, LightPrism::Ibl::Sh9{}, 0.f); return; }
  LightPrism::Ibl::Sh9 sh = pb.sh;
  for (auto& c : sh.c) { c.x *= lp->intensity; c.y *= lp->intensity; c.z *= lp->intensity; }
  gpu.setIndirectProbe(true, sh, weight);
  if (lp->bloom) probeBloomW_ = weight;
  probeExposureEv_ = lp->insideExposure * weight;
}

void Editor::bakeAutoProbes() {
  if (scene.world().storageCount<LightProbeComp>() == 0) return;
  std::vector<tool::Entity> todo;
  scene.world().eachRead<LightProbeComp, Transform>([&](tool::Entity e, const LightProbeComp& lp, const Transform&) {
    if (lp.autoBake && !hasProbeBake(e)) todo.push_back(e);
  });
  for (tool::Entity e : todo) bakeLightProbe(e);
}

bool Editor::rtViewShouldTrace(int vi) {
  using clk = std::chrono::steady_clock;
  const auto now = clk::now();
  rtViewSeen_[vi] = now;
  const auto other = rtViewSeen_[vi ^ 1];
  const bool otherVisible = other != clk::time_point{} && now - other < std::chrono::milliseconds(300);
  return !otherVisible || rtFocusView == vi;
}

bool Editor::hiddenInView(tool::Entity e) {
  if (renderIsolated_ && hiddenByIsolation(e)) return true;
  if (renderLayerMask_ != ~0ull) {
    const std::uint32_t lid = entityRenderLayer(e);
    if (lid < kMaxRenderLayers && (renderLayerMask_ & (1ull << lid)) == 0) return true;
  }
  return false;
}

void Editor::applyFog(tool::Material& m, const MeshRenderer& mr) {
  m.fogAmount = mr.fogOn ? mr.fogAmount : 0.f;
  m.fogColor = {mr.fogColor[0], mr.fogColor[1], mr.fogColor[2]};
  m.fogStart = mr.fogStart; m.fogEnd = mr.fogEnd;
}

shader_graph::V4 Editor::sampleProjectTexture(const std::string& rel, float u, float v) {
  const tool::Texture* t = lib.texture(rel);
  if (!t || !t->valid()) return {1.f, 1.f, 1.f, 1.f};
  tool::u8 px[4]{255, 255, 255, 255};
  t->texel(u, v, px);
  return {px[0] / 255.f, px[1] / 255.f, px[2] / 255.f, px[3] / 255.f};
}

tool::Material Editor::materialFor(tool::Entity e, const MeshRenderer& mr, MaterialMemo& memo) {
  tool::Material m{{mr.color[0], mr.color[1], mr.color[2]}, mr.roughness, mr.metallic, mr.castShadow, mr.receiveShadow};
  m.emissive = emissionOf(mr); m.opacity = mr.opacity; applyFog(m, mr);
  const material_asset::MaterialAsset* ma = mr.materialId != 0
      ? static_cast<const material_asset::MaterialAsset*>(memoLookup(memo.mat, mr.materialName(), [&]() -> const void* { return materials.find(matRoot_, mr.materialName()); }))
      : nullptr;
  m.normalStrength = mr.normalStrength; m.doubleSided = mr.doubleSided;
  m.uvTiling[0] = mr.uvTiling[0]; m.uvTiling[1] = mr.uvTiling[1]; m.uvOffset[0] = mr.uvOffset[0]; m.uvOffset[1] = mr.uvOffset[1];
  m.alphaCutoff = mr.alphaCutoff;
  m.shaderMode = mr.shaderMode;
  m.sspEnabled = mr.sspEnabled;
  m.clearcoat = std::clamp(mr.clearcoat, 0.f, 1.f);
  m.transmission = std::clamp(mr.transmission, 0.f, 1.f);
  if (mr.blendMode == 1 && m.alphaCutoff <= 0.f) m.alphaCutoff = 0.5f;
  m.opacity = defaults2d::blendOpacity(mr.blendMode, m.opacity, mr.shape == kSpriteShape);
  if (mr.shape == kSpriteShape) {
    m.alphaBlend = true; m.sortOrder = mr.sortOrder;
    m.clampToRect = std::abs(mr.uvTiling[0]) <= 1.f && std::abs(mr.uvTiling[1]) <= 1.f;
  }
  if (m.transmission > 0.01f && m.opacity >= 0.999f) m.opacity = 0.96f;
  if (ma) { applyMaterialAsset(m, *ma); m.shaderMode = material_asset::shaderModeOf(ma->shader); }
  bool bakedApplied = false;
  if (ma && !ma->shaderGraph.empty()) {
    const fs::path gpath = project.resolve(ma->shaderGraph);
    if (!gpath.empty()) {
      const auto* baked = shaderBakeCache.get(
          gpath.string(), ma->bakeRes, time,
          [this](const std::string& rel) -> const tool::Texture* { return lib.texture(rel); },
          [this](tool::u64 id) { if (apiActive != 0) gpu.forgetTexture(id); });
      if (baked) {
        m.albedoMap = &baked->albedoOpacity;
        m.albedo = {1.f, 1.f, 1.f};
        m.normalMap = baked->hasNormal ? &baked->normal : nullptr;
        m.roughness = baked->avgRoughness;
        m.metallic = baked->avgMetallic;
        m.emissive = emissionOf(mr) + baked->avgEmissive;
        m.opacity = ma->blend == material_asset::Blend::Opaque ? 1.f : baked->avgOpacity;
        bakedApplied = true;
      }
    }
  }
  if (!bakedApplied) {
    if (const char* tex = textureOf(mr, ma); tex[0]) m.albedoMap = static_cast<decltype(m.albedoMap)>(memoLookup(memo.tex, tex, [&]() -> const void* { return lib.textureAsync(tex); }));
    if (const char* nm = ma ? normalMapOf(ma) : mr.normalMapPath(); nm[0]) m.normalMap = static_cast<decltype(m.normalMap)>(memoLookup(memo.nm, nm, [&]() -> const void* { return lib.textureAsync(nm); }));
  }
  return m;
}

} // namespace editor
