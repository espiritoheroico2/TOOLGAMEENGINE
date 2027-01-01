// ToolEngine Editor - implementacao fatiada de Editor::renderScene() (Processo 017, Passo 2).
// Todas as funcoes <= 80 linhas (Lei 34); comportamento identico ao corpo original de editor_state.hpp.
#include "editor_state.hpp"
#include "chunk_cull_radius.hpp"
#include "shadow_light_key.hpp"
#include "tool/render/effect_fog.hpp"
#include <bit>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

namespace editor {

struct RenderSceneAccess {
static std::uint64_t& layerMask(Editor& ed) { return ed.renderLayerMask_; }
struct RenderSceneCtx {
  Editor& ed;
  const tool::Camera& cam;
  int w = 0, h = 0, vi = 0;
  std::size_t gameGridSlot = 0;
  float bgAlpha = 1.f;
  std::vector<tool::Light> lights;
  tool::Vec3 ambient{};
  int sunIdx = -1;
  tool::Mat4 view{}, proj{};
  const tool::LightFrame* lf = nullptr;
  editor::game_grid::GameGrid* depthGrid = nullptr;
  bool shadows = false, pointShadows = false;
  std::uint64_t sigNow = 0, psigNow = 0;
  tool::u64 tris = 0;
  unsigned draws = 0, casters = 0;
  Editor::MaterialMemo memo;
  bool doCull = false, objFrustumOnCpu = false;
  std::array<tool::Vec4, 6> planes{};
  bool occGpu = false, occCpu = false;
  tool::render::OcclusionBuffer occ;
  tool::Vec3 sunTravel{0.f, -1.f, 0.f};

  tool::Material material(tool::Entity e, const MeshRenderer& mr) {
    tool::Material m = ed.materialFor(e, mr, memo);
    ed.applyLocalSssToMaterial(e, mr, m);
    editor::mesh_edit::applyUvChecker(ed.meshStudioView && ed.meshUvChecker, m);
    return m;
  }

  template <class Fn>
  void pieces(tool::Entity e, const MeshRenderer& mr, Fn&& fn) {
    const auto& cw = std::as_const(ed.scene.world());
    if (mr.shape == 3 && mr.node >= 0) {
      const auto* lm = ed.lib.modelForNode(mr.modelPath(), mr.node);
      if (!lm || static_cast<size_t>(mr.node) >= lm->data.nodes.size()) return;
      const PartOverrides* po = cw.get<PartOverrides>(e);
      const auto& nodeParts = lm->data.nodes[static_cast<size_t>(mr.node)].parts;
      const bool singlePart = nodeParts.size() == 1;
      for (int pi : nodeParts) {
        if (pi < 0 || static_cast<size_t>(pi) >= lm->data.parts.size()) continue;
        const tool::assets::ModelPart& part = lm->data.parts[static_cast<size_t>(pi)];
        tool::Material m = part.material;
        m.castShadow = mr.castShadow; m.receiveShadow = mr.receiveShadow; m.sspEnabled = mr.sspEnabled;
        m.emissive = ed.emissionOf(mr); m.opacity = mr.opacity; ed.applyFog(m, mr);
        const PartOverride* ovr = nullptr;
        if (po) for (const PartOverride& ov : po->items) if (ov.part == pi) {
          ovr = &ov; m.albedo = {ov.color[0], ov.color[1], ov.color[2]}; m.roughness = ov.roughness; m.metallic = ov.metallic;
        }
        if (ovr && ovr->texture[0]) m.albedoMap = ed.lib.texture(ovr->texture);
        else if (singlePart && mr.textureId != 0) m.albedoMap = ed.lib.texture(mr.texturePath());
        if (singlePart && mr.normalMapId != 0) { m.normalMap = ed.lib.texture(mr.normalMapPath()); m.normalStrength = mr.normalStrength; }
        ed.applyLocalSssToMaterial(e, mr, m);
        editor::mesh_edit::applyUvChecker(ed.meshStudioView && ed.meshUvChecker, m);
        fn(ed.pickMesh(part.meshRef(), e, cam), m);
      }
      return;
    }
    if (const MeshSlotsComp* ms = cw.get<MeshSlotsComp>(e); ms && ms->materials.size() > 1) {
      if (const tool::Mesh* base = ed.lodMeshOf(e, mr, cam)) {
        for (const mesh_slots::SlotPart& sp : ed.slotPartsOf(e, ed.pickMesh(*base, e, cam), *ms)) {
          MeshRenderer slotMr = mr;
          if (sp.slot < ms->materials.size() && !ms->materials[sp.slot].empty()) slotMr.setMaterialName(ms->materials[sp.slot]);
          fn(sp.mesh, material(e, slotMr));
        }
      }
      return;
    }
    if (const tool::Mesh* m = ed.lodMeshOf(e, mr, cam)) fn(ed.pickMesh(*m, e, cam), material(e, mr));
  }

  std::vector<tool::RtEmTri> rt2Emitters() {
    std::vector<tool::RtEmTri> em;
    constexpr std::size_t kMaxEm = 300000u;
    const std::vector<float>& v4 = ed.rt2Arena_.Verts4();
    for (const std::uint32_t ii : ed.rt2Emissive_) {
      const Editor::Rt2Inst& in = ed.rt2Inst_[ii];
      const LightPrism::Rt::BlasArena::Entry& be = ed.rt2Arena_.Get(in.blas->id);
      for (std::uint32_t k = 0; k < be.triCount && em.size() < kMaxEm; ++k) {
        const float* p = &v4[static_cast<std::size_t>(be.triOff + k) * 12];
        float vw[3][3];
        for (int vtx = 0; vtx < 3; ++vtx)
          for (int r = 0; r < 3; ++r)
            vw[vtx][r] = in.o2w[r * 4 + 0] * p[vtx * 4 + 0] + in.o2w[r * 4 + 1] * p[vtx * 4 + 1] +
                         in.o2w[r * 4 + 2] * p[vtx * 4 + 2] + in.o2w[r * 4 + 3];
        tool::RtEmTri t{};
        for (int c = 0; c < 3; ++c) {
          t.v0[c] = vw[0][c]; t.e1[c] = vw[1][c] - vw[0][c]; t.e2[c] = vw[2][c] - vw[0][c]; t.emis[c] = in.rec.emissiveMetal[c];
        }
        em.push_back(t);
      }
    }
    return em;
  }

  bool sunShadowNeeded(const tool::Vec3& c, float r) const {
    if (!shadows) return false;
    const tool::LightingSettings& sc = ed.sceneInfo.render.lighting;
    if (sc.shadowDistance > 0.f) {
      const float dx = c.x - cam.eye.x, dy = c.y - cam.eye.y, dz = c.z - cam.eye.z;
      if (std::sqrt(dx * dx + dy * dy + dz * dz) - r > sc.shadowDistance + sc.casterExtension) return false;
    }
    for (tool::u32 k = 0; k < lf->csm.gpu.cascadeCount; ++k) {
      const auto& sc0 = lf->csm.sphereCenter[k];
      const float dx = c.x - sc0.x, dy = c.y - sc0.y, dz = c.z - sc0.z;
      const float t = dx * sunTravel.x + dy * sunTravel.y + dz * sunTravel.z;
      const float px = dx - t * sunTravel.x, py = dy - t * sunTravel.y, pz = dz - t * sunTravel.z;
      if (std::sqrt(px * px + py * py + pz * pz) <= lf->csm.sphereRadius[k] + r) return true;
    }
    return false;
  }

  // Objeto "na frente do cenario" nunca esta atras de parede.
  bool hiddenByWalls(tool::Entity e, const tool::Vec3& c, float r) {
    if (!occ.active() || ed.onTop_.covers(ed.entityRenderLayer(e))) return false;
    tool::Vec3 box[8];
    int k = 0;
    for (float x : {-r, r}) for (float y : {-r, r}) for (float z : {-r, r}) box[k++] = c + tool::Vec3{x, y, z};
    if (!occ.hidden(box)) return false;
    ++ed.prof.counters.culled; ++ed.prof.counters.culledOcc;
    return true;
  }
  bool skipCulled(tool::Entity e, const tool::Mesh& m, const MeshRenderer& mr) {
    if (!lf->shadowLights.empty() && mr.castShadow) return false;
    const bool sunCaster = shadows && mr.castShadow;
    if (!(objFrustumOnCpu || occ.active()) && !sunCaster) return false;
    const Editor::Bounds b = ed.meshBounds(m);
    const tool::Mat4 wm = ed.viewMat(e, ed.worldMat(e));
    const float sc = std::max({std::hypot(wm.m[0][0], wm.m[0][1], wm.m[0][2]),
                               std::hypot(wm.m[1][0], wm.m[1][1], wm.m[1][2]),
                               std::hypot(wm.m[2][0], wm.m[2][1], wm.m[2][2])});
    const tool::Vec3 c = wm.transformPoint(b.center);
    const float r = b.radius * sc;
    if (sunCaster && sunShadowNeeded(c, r)) return false;
    if (!(objFrustumOnCpu || occ.active())) return false;
    if (objFrustumOnCpu)
      for (const tool::Vec4& p : planes)
        if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) { ++ed.prof.counters.culled; return true; }
    return hiddenByWalls(e, c, r);
  }

  void count(const tool::Mesh& m, const tool::Material& mat) {
    tris += m.idx.size() / 3;
    ++draws;
    if (shadows && mat.castShadow) ++casters;
  }

  template <class Target>
  void drawChunks(Target& target) {
    std::map<std::array<int, 3>, const VoxelChunk*> grid;
    ed.scene.world().eachRead<VoxelChunk>([&](tool::Entity ce, const VoxelChunk& vc) {
      if (ed.scene.world().has<Inactive>(ce) || ed.hiddenInView(ce)) return;
      const tool::Mat4 wm = ed.worldMat(ce);
      const float s = vc.cell * kChunkSize;
      const float px = wm.m[3][0] / s, py = wm.m[3][1] / s, pz = wm.m[3][2] / s;
      const int gx = static_cast<int>(std::lround(px)), gy = static_cast<int>(std::lround(py)), gz = static_cast<int>(std::lround(pz));
      if (std::fabs(px - gx) < 1e-3f && std::fabs(py - gy) < 1e-3f && std::fabs(pz - gz) < 1e-3f) grid[{gx, gy, gz}] = &vc;
    });
    ed.scene.world().eachRead<VoxelChunk>([&](tool::Entity ce, const VoxelChunk& vc) {
      if (ed.scene.world().has<Inactive>(ce) || ed.hiddenInView(ce)) return;
      const tool::Mat4 wm = ed.worldMat(ce);
      const float s = vc.cell * kChunkSize;
      const int gx = static_cast<int>(std::lround(wm.m[3][0] / s)), gy = static_cast<int>(std::lround(wm.m[3][1] / s)), gz = static_cast<int>(std::lround(wm.m[3][2] / s));
      auto neighborAt = [&](int dx, int dy, int dz) -> const VoxelChunk* {
        auto it = grid.find({gx + dx, gy + dy, gz + dz}); return it == grid.end() ? nullptr : it->second;
      };
      const ChunkNeighbors nb = {neighborAt(1, 0, 0), neighborAt(-1, 0, 0), neighborAt(0, 1, 0), neighborAt(0, -1, 0), neighborAt(0, 0, 1), neighborAt(0, 0, -1)};
      if (doCull) {
        const float half = vc.cell * kChunkSize * 0.5f, r = chunkWorldBoundingRadius(vc.cell, kChunkSize, wm);
        const tool::Vec3 c = wm.transformPoint({half, half, half});
        if (!(shadows && sunShadowNeeded(c, r)))
          for (const tool::Vec4& p : planes) if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) { ++ed.prof.counters.culled; return; }
      }
      ChunkMeshes& cm = ed.chunkMeshesOf(ce, vc, nb);
      for (int t = 1; t < kBlockTypes; ++t) {
        const tool::Mesh& m = cm.byType[t]; if (m.idx.empty()) continue;
        const tool::Material mat{{vc.palette[t][0], vc.palette[t][1], vc.palette[t][2]}, 0.8f, 0.f, true, true};
        count(m, mat); target.draw(m, wm, mat);
      }
    });
  }
};

  static void prepareLightsAndShadows(RenderSceneCtx& ctx) {
  Editor& ed = ctx.ed;
  ZoneTimer lightsTimer(ed.prof, Zone::ScenePrepLights);
  ctx.bgAlpha = (ed.skyActive() && !ctx.cam.ortho) ? 0.f : 1.f;
  ed.collectLights(ctx.lights, ctx.ambient, &ctx.sunIdx);
  tool::LightingSettings lightCfg = ed.sceneInfo.render.lighting;
  if (ctx.cam.ortho) { lightCfg.shadows = false; lightCfg.ssao = false; lightCfg.bloom = false; }
  if (ed.meshStudioView) { lightCfg.shadows = false; lightCfg.rayTracing = false; }
  ed.lightRig.configure(lightCfg);
  std::vector<tool::LightWindow> windows;
  ed.scene.world().eachRead<LightWindowComp, Transform>([&](tool::Entity we, const LightWindowComp& wc, const Transform&) {
    if (!ed.meshStudioView && !ed.scene.world().has<Inactive>(we)) windows.push_back(lightWindowOf(wc, ed.worldMat(we)));
  });
  ed.lightRig.setLightWindows(std::move(windows));
  ctx.view = tool::Mat4::lookAt(ctx.cam.eye, ctx.cam.target, ctx.cam.up);
  ctx.proj = ctx.cam.projection(static_cast<tool::f32>(ctx.w), static_cast<tool::f32>(ctx.h));
  ctx.lf = &ed.lightRig.build(ctx.lights, ctx.ambient, ctx.cam.eye, ctx.view, ctx.proj.m[0][0], ctx.proj.m[1][1], ctx.cam.nearZ, ctx.cam.farZ);
  if (ctx.vi == 1 && ed.showGridGame) {
    ctx.depthGrid = &ed.gameGrid[std::min<std::size_t>(ctx.gameGridSlot, 3u)];
    ctx.depthGrid->Sync(ctx.cam, ctx.h);
  }
  ctx.shadows = ctx.lf->shadows();
  ctx.sigNow = ctx.shadows ? ed.shadowSignature(ctx.cam, ctx.w, ctx.h, ctx.lights) : 0;
  if (!ctx.shadows) ed.shadowSigs.invalidateView(ctx.vi);
  ctx.pointShadows = !ctx.lf->shadowLights.empty();
  ctx.psigNow = ctx.pointShadows ? ed.pointShadowSignature(ctx.cam, *ctx.lf) : 0;
  if (!ctx.pointShadows) ed.shadowSigs.invalidatePoint(ctx.vi);
  for (const tool::Light& l : ctx.lights)
    if (l.type == tool::LightType::Directional) { ctx.sunTravel = tool::normalize(l.direction); break; }
}

  static void prepareGpuMotion(RenderSceneCtx& ctx) {
  Editor& ed = ctx.ed;
  tool::CpuPassScope motionCpu(ed.gpuDev.get(), "prep:gpu motion");
  if (!(ed.gpuMotion && !ed.spotlight.inView && ed.apiActive != 0 && ed.gpu.persistentSupported())) {
    ed.gpuMotionLive_ = false;
    return;
  }
  const auto& cw = std::as_const(ed.scene.world());
  const std::array<std::uint64_t, 8> key = {
      cw.structuralEpoch(), cw.epochOf<MeshRenderer>() ^ (cw.epochOf<PlanarMirrorComp>() * 0x9E3779B97F4A7C15ull) ^
          (cw.epochOf<RenderLayerComp>() * 1099511628211ull) ^ ed.projSettings.renderLayers.inFrontMask(),
      ed.playing ? 0ull : cw.epochOf<Transform>(), cw.epochOf<Parent>(), cw.epochOf<MoverComp>(), cw.epochOf<Inactive>(),
      (static_cast<std::uint64_t>(ed.selected.index) << 32) | ed.selected.generation, static_cast<std::uint64_t>(ctx.vi)};
  if (!ed.gpuMotionKeyValid_ || key != ed.gpuMotionKey_ || (ed.gpuMotionLive_ && !ed.gpu.persistentReady())) {
    std::vector<tool::GpuRenderer::PersistentItem> items;
    items.reserve(cw.count<MeshRenderer>());
    ed.gpuCpuList_.clear();
    const std::uint64_t inFront = ed.projSettings.renderLayers.inFrontMask();
    const bool shadowPasses = ctx.shadows || !ctx.lf->shadowLights.empty();
    ed.scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform& tr) {
      if (cw.has<Inactive>(e) || ed.hiddenInView(e)) return;
      const tool::Vec3 em = ed.emissionOf(mr);
      if (mr.opacity < 1.f || mr.shape == kSpriteShape || cw.has<PlanarMirrorComp>(e) || cw.has<MeshImportFix>(e) ||
          ed.drawsAlone(e, inFront) || (mr.castShadow && shadowPasses) || em.x > 0.f || em.y > 0.f || em.z > 0.f) {
        ed.gpuCpuList_.push_back(e); return;
      }
      tool::Mat4 wm = ed.worldMat(e);
      float motion[4] = {0.f, 0.f, 0.f, 0.f};
      if (const MoverComp* mv = cw.get<MoverComp>(e)) {
        for (int k = 0; k < 3; ++k) wm.m[3][k] += mv->base[k] - tr.pos[k];
        motion[0] = mv->amp; motion[1] = mv->freq; motion[2] = mv->phase; motion[3] = mv->t;
      }
      bool any = false;
      ctx.pieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) {
        tool::GpuRenderer::PersistentItem it;
        it.mesh = &m; it.world = wm; it.mat = mat;
        std::memcpy(it.motion, motion, sizeof motion);
        items.push_back(std::move(it));
        any = true;
      });
      if (!any) ed.gpuCpuList_.push_back(e);
    });
    const bool ok = !items.empty() && ed.gpu.setPersistentScene(items);
    if (!ok) { ed.gpuCpuList_.clear(); ed.gpuMotionBuildFailed_ = true; }
    else ed.gpuMotionBuildFailed_ = false;
    ed.gpuMotionKey_ = key; ed.gpuMotionKeyValid_ = true; ++ed.gpuMotionBuilds_;
  }
  ed.gpu.setPersistentTime(static_cast<float>(ed.gpuMotionTime_));
  ed.gpuMotionLive_ = ed.gpu.persistentReady() && !ed.gpuMotionBuildFailed_;
}

  static void prepareEntityManager(RenderSceneCtx& ctx) {
  Editor& ed = ctx.ed;
  ed.emTeleport_ = ed.motionTeleport_; ed.motionTeleport_ = false;
  if (ed.emTeleport_) ed.gpu.resetMotionObjects();
  ed.emLive_ = false;
  { tool::CpuPassScope c(ed.gpuDev.get(), "prep:region streaming"); ed.updateRegionStreaming(ctx.cam.eye); }
  ed.lib.pollTextures();
  tool::CpuPassScope emCpu(ed.gpuDev.get(), "prep:entity manager");
  if (ed.apiActive == 0) return;
  const bool wantEm = !ed.gpuMotion && !ed.spotlight.inView && !ed.emFailed_ && ed.emWantedByUser() &&
                      ed.gpu.entityManagerSupported() && !(ed.renderIsolated_ && ed.scene.world().alive(ed.isolatedRoot));
  if (!wantEm) { ed.gpu.setEntityManager(nullptr); return; }
  if (ed.emStore_) { if (ctx.vi <= ed.emMotionLastVi_) ed.emStore_->advanceMotion(); ed.emMotionLastVi_ = ctx.vi; }
  ed.emSyncScene();
  ed.emLive_ = true;
  tool::render::EmCullSettings ecs;
  if (const auto emd = std::as_const(ed.scene.world()).denseView<EntityManagerTag>(); emd.n > 0) {
    ecs.minPixels = emd.data[0].minPixels; ecs.lodPixels1 = emd.data[0].lodPixels1; ecs.lodPixels2 = emd.data[0].lodPixels2;
  }
  ecs.lodHeightScale = 1.f / std::max(0.25f, ed.renderScaleNow());
  ecs.frustum = ctx.doCull;
  ecs.ignoreCullDist = ed.sceneInfo.render.lighting.ssr ? ed.sceneInfo.render.lighting.ssrIgnoreCullDist : 0.f;
  ecs.layerMask = ed.renderLayerMask_;
  std::array<LayerLodThresholds, kMaxRenderLayers> th{};
  ed.projSettings.renderLayers.fillGpuThresholds(th);
  const float zoom = std::max(1.f, ctx.cam.zoom);   // na luneta o longe parece perto: a troca de detalhe anda junto
  for (std::size_t li = 0; li < kMaxRenderLayers; ++li) {
    ecs.layerLod[li][0] = th[li].lod1Dist * zoom; ecs.layerLod[li][1] = th[li].lod2Dist * zoom;
    ecs.layerLod[li][2] = th[li].cullDist * zoom; ecs.layerLod[li][3] = th[li].dissolveHighDist * zoom;
  }
  if (ed.simplifyFar) {
    const float d1 = std::max(1.f, ed.simplifyDistance) * zoom;
    const float d2 = d1 + (1.f - std::clamp(ed.simplifyAmount, 0.f, 0.9f)) * 40.f;
    const float d3 = d2 + 20.f;
    ecs.lodPixels1 = std::max(ecs.lodPixels1, 24.f + ed.simplifyAmount * 48.f);
    ecs.lodPixels2 = std::max(ecs.lodPixels2, 8.f + ed.simplifyAmount * 24.f);
    for (std::size_t li = 0; li < kMaxRenderLayers; ++li) {
      ecs.layerLod[li][0] = std::min(ecs.layerLod[li][0], d1);
      ecs.layerLod[li][1] = std::min(ecs.layerLod[li][1], d2);
      ecs.layerLod[li][3] = std::min(ecs.layerLod[li][3], d3);
    }
  }
  ed.gpu.setEntityCullSettings(ecs);
  ed.gpu.setEntityManager(ed.emStore_.get());
}

  static void prepareOcclusion(RenderSceneCtx& ctx) {
  Editor& ed = ctx.ed;
  static constexpr std::size_t kOcclusionMinObjects = 64;
  const std::size_t total = std::as_const(ed.scene.world()).storageCount<MeshRenderer>() + (ed.emStore_ ? ed.emStore_->size() : 0u);
  const bool occWorth = total >= kOcclusionMinObjects;
  const bool occWanted = ed.sceneInfo.render.occlusionCull && ed.sceneInfo.render.occlusionMode != "off" && !ctx.cam.ortho && !ed.gpuMotionLive_ && occWorth;
  ctx.occGpu = occWanted && ed.sceneInfo.render.occlusionMode == "gpu" && ed.apiActive != 0 && ed.gpu.gpuOcclusionAvailable() && (ed.gpu.gpuCullActive() || ed.emLive_);
  ctx.occCpu = occWanted && !ctx.occGpu && !ed.emLive_ && (ed.apiActive == 0 || ed.sceneInfo.render.occlusionMode == "cpu");
  ed.occlusionModeUsed = ctx.occGpu ? "gpu" : (ctx.occCpu ? "cpu" : "off");
  if (!ed.sceneInfo.render.occlusionCull || ed.sceneInfo.render.occlusionMode == "off") ed.lastOcclusionOffReason_ = "disabled_setting";
  else if (ctx.cam.ortho) ed.lastOcclusionOffReason_ = "ortho_camera";
  else if (ed.gpuMotionLive_) ed.lastOcclusionOffReason_ = "gpu_motion";
  else if (!occWorth) ed.lastOcclusionOffReason_ = "too_few_objects";
  else if (!ctx.occGpu && !ctx.occCpu) ed.lastOcclusionOffReason_ = "not_supported";
  else ed.lastOcclusionOffReason_ = "ok";
  if (!ctx.occCpu) return;
  ZoneTimer occlusionTimer(ed.prof, Zone::ScenePrepOcclusion);
  constexpr float kOccluderMinPx = 8.f;
  const float tanHalfFov = std::tan(0.5f * ctx.cam.fovY);
  ctx.occ.begin(static_cast<tool::u32>(ctx.w), static_cast<tool::u32>(ctx.h), ctx.proj * ctx.view);
  ed.scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
    if (ed.scene.world().has<Inactive>(e) || ed.hiddenInView(e)) return;
    const tool::Mesh* m = ed.lodMeshOf(e, mr, ctx.cam);
    if (!m || m->idx.size() / 3 > tool::render::kOccluderMaxTris) return;
    const tool::Mat4 wm = ed.worldMat(e);
    const Editor::Bounds b = ed.meshBounds(*m);
    const float sc = std::max({std::hypot(wm.m[0][0], wm.m[0][1], wm.m[0][2]),
                               std::hypot(wm.m[1][0], wm.m[1][1], wm.m[1][2]),
                               std::hypot(wm.m[2][0], wm.m[2][1], wm.m[2][2])});
    const tool::Vec3 c = wm.transformPoint(b.center);
    const float r = b.radius * sc;
    if (ctx.doCull) for (const tool::Vec4& p : ctx.planes) if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) return;
    const float ex = c.x - ctx.cam.eye.x, ey = c.y - ctx.cam.eye.y, ez = c.z - ctx.cam.eye.z;
    const float dist = std::sqrt(ex * ex + ey * ey + ez * ez) - r;
    if (dist <= ctx.cam.nearZ || r * (0.5f * static_cast<float>(ctx.h)) / (tanHalfFov * dist) < kOccluderMinPx) return;
    for (size_t i = 0; i + 2 < m->idx.size(); i += 3) {
      if (i + 5 < m->idx.size() && m->idx[i + 3] == m->idx[i] && m->idx[i + 4] == m->idx[i + 2]) {
        ctx.occ.addQuad(wm.transformPoint(m->pos[m->idx[i]]), wm.transformPoint(m->pos[m->idx[i + 1]]),
                        wm.transformPoint(m->pos[m->idx[i + 2]]), wm.transformPoint(m->pos[m->idx[i + 5]]));
        i += 3;
        continue;
      }
      ctx.occ.addTriangle(wm.transformPoint(m->pos[m->idx[i]]), wm.transformPoint(m->pos[m->idx[i + 1]]), wm.transformPoint(m->pos[m->idx[i + 2]]));
    }
  });
}

  // Material de Shader Graph muda de brilho com o tempo sem mudar nenhuma versao: o objeto fica na lista mesmo apagado.
  static bool usesShaderGraph(Editor& ed, tool::Entity e, const MeshRenderer& mr) {
    const auto graph = [&](const std::string& name) {
      const material_asset::MaterialAsset* ma = name.empty() ? nullptr : ed.materials.find(ed.matRoot_, name);
      return ma && !ma->shaderGraph.empty();
    };
    if (mr.materialId != 0 && graph(mr.materialName())) return true;
    const MeshSlotsComp* ms = std::as_const(ed.scene.world()).get<MeshSlotsComp>(e);
    return ms && std::any_of(ms->materials.begin(), ms->materials.end(), graph);
  }

  // Quem emite luz nesta cena. Transform e Parent (posicoes 1 e 2 da chave) ficam de fora: mover um objeto nao o faz emitir.
  static void refreshRtEmissive(RenderSceneCtx& ctx, std::uint64_t rtMask) {
    Editor& ed = ctx.ed;
    RtEmissiveSet& set = ed.rtEmissive_;
    ed.rtSignature();   // poe a chave da cena em dia sem varrer objetos
    auto key = ed.rtSigCache_.key;
    key[1] = key[2] = 0;
    if (set.valid && set.key == key) return;
    set.key = key; set.valid = true; set.items.clear(); ++set.scans;
    const tool::World& cw = std::as_const(ed.scene.world());
    cw.eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
      if (cw.has<Inactive>(e) || ed.hiddenInView(e)) return;
      const auto* rl = cw.get<RenderLayerComp>(e);
      const std::uint32_t lid = rl ? std::min<std::uint32_t>(rl->layerId, 63u) : 0u;
      if ((rtMask & (1ull << lid)) == 0ull) return;
      bool emits = usesShaderGraph(ed, e, mr);
      if (!emits) ctx.pieces(e, mr, [&](const tool::Mesh&, const tool::Material& mat) { emits |= mat.emissive.x + mat.emissive.y + mat.emissive.z > 0.f; });
      if (emits) set.items.push_back(e);
    });
  }

  static std::uint64_t rtEmissiveSignature(RenderSceneCtx& ctx) {
    Editor& ed = ctx.ed;
    std::uint64_t hs = 1469598103934665603ull;
    auto mixu = [&](std::uint64_t v) { hs ^= v; hs *= 1099511628211ull; };
    for (const std::uint64_t k : ed.rtEmissive_.key) mixu(k);
    const tool::World& cw = std::as_const(ed.scene.world());
    for (const tool::Entity e : ed.rtEmissive_.items) {
      const MeshRenderer* mr = cw.get<MeshRenderer>(e);
      if (!mr) continue;
      ctx.pieces(e, *mr, [&](const tool::Mesh& m, const tool::Material& mat) {   // malha editada no lugar e brilho do Shader Graph
        mixu(m.revision); mixu(m.pos.size()); mixu(m.idx.size());
        for (const float v : {mat.emissive.x, mat.emissive.y, mat.emissive.z}) mixu(std::bit_cast<std::uint32_t>(v));
      });
      const tool::Mat4 wm = ed.drawMat(e);
      for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixu(std::bit_cast<std::uint32_t>(wm.m[c][r]));
    }
    return hs;
  }

  static void appendEmissiveTris(const tool::Mesh& m, const tool::Mat4& wm, const tool::Vec3& emissive, std::vector<tool::RtEmTri>& em) {
    constexpr std::size_t kMaxRtEmitters = 300000u;
    for (std::size_t i = 0; i + 2 < m.idx.size() && em.size() < kMaxRtEmitters; i += 3) {
      const tool::u32 i0 = m.idx[i], i1 = m.idx[i + 1], i2 = m.idx[i + 2];
      if (i0 >= m.pos.size() || i1 >= m.pos.size() || i2 >= m.pos.size()) continue;
      const tool::Vec3 a = wm.transformPoint(m.pos[i0]), b = wm.transformPoint(m.pos[i1]), c = wm.transformPoint(m.pos[i2]);
      tool::RtEmTri t{};
      t.v0[0] = a.x; t.v0[1] = a.y; t.v0[2] = a.z;
      t.e1[0] = b.x - a.x; t.e1[1] = b.y - a.y; t.e1[2] = b.z - a.z;
      t.e2[0] = c.x - a.x; t.e2[1] = c.y - a.y; t.e2[2] = c.z - a.z;
      t.emis[0] = emissive.x; t.emis[1] = emissive.y; t.emis[2] = emissive.z;
      em.push_back(t);
    }
  }

  static void syncDxrEmitters(RenderSceneCtx& ctx, const tool::LightingSettings& lset) {
  Editor& ed = ctx.ed;
  ZoneTimer bvhTimer(ed.prof, Zone::RtBvh);
  tool::CpuPassScope bvhCpu(ed.gpuDev.get(), "cpu:rt emitters");
  refreshRtEmissive(ctx, lset.rtLayerMask);
  const std::uint64_t sig = rtEmissiveSignature(ctx);
  if (ed.lpEmSentValid_ && ed.lpEmSentSig_ == sig) return;
  std::vector<tool::RtEmTri> em;
  const tool::World& cw = std::as_const(ed.scene.world());
  for (const tool::Entity e : ed.rtEmissive_.items) {
    const MeshRenderer* mr = cw.get<MeshRenderer>(e);
    if (!mr) continue;
    const tool::Mat4 wm = ed.drawMat(e);
    ctx.pieces(e, *mr, [&](const tool::Mesh& m, const tool::Material& mat) {
      if (mat.emissive.x + mat.emissive.y + mat.emissive.z > 0.f) appendEmissiveTris(m, wm, mat.emissive, em);
    });
  }
  ed.gpu.setLightPrismEmitters(std::move(em), sig);
  ed.lpEmSentSig_ = sig; ed.lpEmSentValid_ = true;
}

  static void syncLightPrismBvhGpu(RenderSceneCtx& ctx, bool wantLpTwoLevelOnly) {
  Editor& ed = ctx.ed;
  ZoneTimer bvhTimer(ed.prof, Zone::RtBvh);
  tool::CpuPassScope bvhCpu(ed.gpuDev.get(), "cpu:rt bvh");
  auto tp = std::chrono::steady_clock::now();
  const std::uint64_t sig = ed.rtSignature();
  if (ed.rtProfOn_) ed.rtProf_.sig += ed.rtMsSince(tp);
  auto piecesFn = [&](tool::Entity e, const MeshRenderer& mr, auto&& fn) { ctx.pieces(e, mr, fn); };
  if (!ed.rtFlat_ || wantLpTwoLevelOnly) {
    ed.syncRtTwoLevel(sig, piecesFn);
    if (ed.rtProfOn_) tp = std::chrono::steady_clock::now();
    if (ed.rt2SentSig_ != ed.rt2Sig_) {
      tool::GpuRenderer::LpTwoLevelUpload up;
      up.blasNodes = ed.rt2Arena_.Nodes().data(); up.blasNodeCount = ed.rt2Arena_.Nodes().size();
      up.blasVerts4 = ed.rt2Arena_.Verts4().data(); up.blasTriCount = ed.rt2Arena_.TriCount();
      up.blasGen = ed.rt2Arena_.Gen(); up.blasDirtyNode = ed.rt2Arena_.DirtyNodeFrom(); up.blasDirtyTri = ed.rt2Arena_.DirtyTriFrom();
      up.tlasNodes = ed.rt2Tlas_.Nodes().data(); up.tlasNodeCount = ed.rt2Tlas_.Nodes().size();
      up.inst = ed.rt2Gpu_.data(); up.instCount = ed.rt2Gpu_.size();
      if (ed.gpu.setLightPrismTwoLevel(up, ed.rt2Sig_)) {
        ed.rt2Arena_.ClearDirty();
        if (ed.rt2EmDirty_) { ed.gpu.setLightPrismEmitters(ctx.rt2Emitters(), ed.rt2Sig_); ed.rt2EmDirty_ = false; }
        ed.rt2SentSig_ = ed.rt2Sig_; ed.lpGpuSentSig_ = 0; ed.lpEmSentSig_ = ed.rt2Sig_; ed.lpEmSentValid_ = true;
      }
      if (ed.rtProfOn_) ed.rtProf_.upload += ed.rtMsSince(tp);
    }
  } else {
    ed.syncRtBvh(sig, true, piecesFn);
  }
  if (ed.rtProfOn_) tp = std::chrono::steady_clock::now();
  const bool flatReady = !wantLpTwoLevelOnly && ed.rtFlat_ && ed.rtLastFlatValid_ && ed.rtLastFlatSig_ == ed.rtSig_;
  if (!wantLpTwoLevelOnly && ed.rtFlat_ && ed.lpGpuSentSig_ != ed.rtSig_ && (flatReady || (ed.rtHave_ && ed.rtBvh_))) {
    ed.rt2SentSig_ = 0;
    if (flatReady) {
      ed.gpu.setLightPrismBvh(ed.rtLastFlat_, ed.rtLastLeafMats_, ed.rtSig_, &ed.rtLastVerts4_);
      ed.rtLastFlat_ = LightPrism::Rt::FlatBvh{}; ed.rtLastLeafMats_.clear(); ed.rtLastVerts4_.clear(); ed.rtLastFlatValid_ = false;
    } else {
      const LightPrism::Rt::FlatBvh flat = LightPrism::Rt::ExportFlat(*ed.rtBvh_);
      const std::vector<tool::RtInstInfo> leafMats = makeRtLeafMats(flat, ed.rtTriInfo_);
      if (ed.rtProfOn_) { ed.rtProf_.flat += ed.rtMsSince(tp); tp = std::chrono::steady_clock::now(); }
      ed.gpu.setLightPrismBvh(flat, leafMats, ed.rtSig_);
    }
    if (ed.rtProfOn_) ed.rtProf_.upload += ed.rtMsSince(tp);
    ed.lpGpuSentSig_ = ed.rtSig_; ed.lpEmSentSig_ = ed.rtSig_; ed.lpEmSentValid_ = true;
  }
  if (ed.rtProfOn_ && ++ed.rtProf_.n == 120) {
    std::fprintf(stderr, "RTPROF por quadro (ms): hash %.2f, coleta %.2f, refit/build %.2f, ExportFlat+leaf %.2f, upload %.2f\n",
                 ed.rtProf_.sig / 120, ed.rtProf_.gather / 120, ed.rtProf_.refit / 120, ed.rtProf_.flat / 120, ed.rtProf_.upload / 120);
    ed.rtProf_ = {};
  }
}

  static void drawGpuSceneList(RenderSceneCtx& ctx) {
  Editor& ed = ctx.ed;
  ZoneTimer drawListTimer(ed.prof, Zone::DrawList);
  tool::CpuPassScope listCpu(ed.gpuDev.get(), "cpu:draw list");
  auto drawEntity = [&](tool::Entity e, const MeshRenderer& mr) {
    ed.gpu.setMotionKey((static_cast<std::uint64_t>(e.generation) << 32 | e.index) + 1u);
    tool::Material dim;
    ctx.pieces(e, mr, [&](const tool::Mesh& m, const tool::Material& own) {
      if (ctx.skipCulled(e, m, mr)) return;
      const tool::Material& mat = ed.spotlight.apply(e, own, dim);
      ctx.count(m, mat);
      if (const PlanarMirrorComp* pm = ed.scene.world().get<PlanarMirrorComp>(e)) ed.gpu.drawMirror(m, ed.viewMat(e, ed.drawMat(e)), mat, mirrorSettingsOf(*pm));
      else ed.gpu.draw(m, ed.viewMat(e, ed.drawMat(e)), mat);
    });
  };
  const auto& cw2 = std::as_const(ed.scene.world());
  if (ed.gpuMotionLive_) {
    for (const tool::Entity e : ed.gpuCpuList_) {
      if (!cw2.alive(e) || cw2.has<Inactive>(e) || ed.hiddenInView(e)) continue;
      if (const MeshRenderer* mr = cw2.get<MeshRenderer>(e)) drawEntity(e, *mr);
    }
  } else if (ed.emLive_) {
    for (const tool::Entity e : ed.emCpuList_) {
      if (!cw2.alive(e) || cw2.has<Inactive>(e) || ed.hiddenInView(e)) continue;
      if (const MeshRenderer* mr = cw2.get<MeshRenderer>(e)) drawEntity(e, *mr);
    }
    if ((ctx.shadows || !ctx.lf->shadowLights.empty()) && !ed.gpu.entityManagerShadowsSupported()) {
      tool::Material shadowOnlyMat{}; shadowOnlyMat.castShadow = true;
      for (const tool::Entity e : ed.emShadowList_) {
        if (!cw2.alive(e) || cw2.has<Inactive>(e) || ed.hiddenInView(e)) continue;
        if (const MeshRenderer* mr = cw2.get<MeshRenderer>(e)) {
          if (mr->shape != 3 || mr->node < 0) {
            if (const tool::Mesh* m = ed.lodMeshOf(e, *mr, ctx.cam)) {
              const tool::Mesh& pm = ed.pickMesh(*m, e, ctx.cam);
              if (!ctx.skipCulled(e, pm, *mr)) ed.gpu.drawShadowOnly(pm, ed.drawMat(e), shadowOnlyMat);
            }
          } else {
            ctx.pieces(e, *mr, [&](const tool::Mesh& m, const tool::Material& mat) {
              if (!ctx.skipCulled(e, m, *mr)) ed.gpu.drawShadowOnly(m, ed.drawMat(e), mat);
            });
          }
        }
      }
    }
  } else {
    ed.scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
      if (!cw2.has<Inactive>(e) && !ed.hiddenInView(e)) drawEntity(e, mr);
    });
  }
  ed.gpu.setMotionKey(0);
  if (!ed.emLive_) ctx.drawChunks(ed.gpu);
  ed.drawGiDebugProbes(ctx.cam, tool::Frustum::fromViewProj(ctx.proj * ctx.view));
}

  struct EffectHit { int prio; float w; const tool::scene::EffectBoxComp* b; };

  // Efx Areas ativas na posicao da camera, da menor para a maior prioridade.
  static std::vector<EffectHit> effectBoxHits(Editor& ed, const tool::Vec3& camPos) {
    std::vector<EffectHit> hits;
    const float sample[3]{camPos.x, camPos.y, camPos.z};
    ed.scene.world().eachRead<tool::scene::EffectBoxComp>([&](tool::Entity e, const tool::scene::EffectBoxComp& b) {
      if (ed.scene.world().has<Inactive>(e) || (!b.overridePostFx && !b.overrideFog)) return;
      const tool::Vec3 wp = ed.worldPos(e);
      const float center[3]{wp.x, wp.y, wp.z};
      const float w = tool::scene::evaluateWeight(b, center, sample);
      if (w > 1e-4f) hits.push_back({b.priority, w, &b});
    });
    // stable_sort preserva a ordem de mistura entre caixas com mesma prioridade.
    std::stable_sort(hits.begin(), hits.end(), [](const EffectHit& a, const EffectHit& b) { return a.prio < b.prio; });
    return hits;
  }

  static void applyEffectBoxesToFog(Editor& ed, const tool::Vec3& camPos, tool::AerialFogSettings& fog) {
    for (const EffectHit& h : effectBoxHits(ed, camPos))
      if (h.b->overrideFog)
        tool::render::blendFogVolume(fog, {h.b->fogColor[0], h.b->fogColor[1], h.b->fogColor[2]}, h.b->fogDensity, h.w);
  }

  static void applyEffectBoxesToPostFx(Editor& ed, const tool::Vec3& camPos, tool::PostFx& fx) {
    for (const EffectHit& h : effectBoxHits(ed, camPos)) {
      if (h.b->overridePostFx) {
        fx.enabled = true;
        fx.exposure = fx.exposure * (1.f - h.w) + h.b->exposure * h.w;
        fx.saturation = fx.saturation * (1.f - h.w) + h.b->saturation * h.w;
      }
    }
  }

  static void submitGpuPostAndSss(RenderSceneCtx& ctx) {
  Editor& ed = ctx.ed;
  { tool::CpuPassScope cs(ed.gpuDev.get(), "cpu:fx"); ed.submitFx(ctx.cam); submitProjectiles(ed); }
  if (!ed.meshStudioView) ed.skyOnGpu_[ctx.vi] = false;
  if (ed.skyActive() && !ctx.cam.ortho && ed.gpu.skyboxAvailable() && !devFlags().skyCpu) {
    tool::CpuPassScope skyCpu(ed.gpuDev.get(), "cpu:sky");
    tool::SkyboxDraw sd;
    for (int i = 0; i < 4; ++i) sd.solid[i] = ed.sceneInfo.sky.solid[i];
    for (size_t i = 0; i < 6; ++i) if (ed.sceneInfo.sky.face[i][0]) sd.faces[i] = ed.lib.texture(ed.sceneInfo.sky.face[i]);
    ed.skyOnGpu_[ctx.vi] = ed.gpu.drawSkybox(sd);
  }
  const bool probeBloom = ed.probeBloomW_ > 1e-3f && !ctx.cam.ortho;
  const float sceneBloom = ed.sceneInfo.render.lighting.bloom ? ed.sceneInfo.render.lighting.bloomStrength : 0.f;
  const float bloomStr = probeBloom ? std::max(sceneBloom, 0.5f * ed.probeBloomW_) : ed.sceneInfo.render.lighting.bloomStrength;
  ed.gpu.setBloom((ed.sceneInfo.render.lighting.bloom || probeBloom) && !ctx.cam.ortho, bloomStr);
  {
    auto fog = ed.sceneInfo.render.aerialFog;
    applyEffectBoxesToFog(ed, ctx.cam.eye, fog);
    if (ed.meshStudioView) fog.enabled = false;
    ed.gpu.setAerialFog(fog);
  }
  ed.gpu.setSssPrismatic(ed.sssCurve.enabled && !ctx.cam.ortho,
                         {ed.sssCurve.shadow.x, ed.sssCurve.shadow.y, ed.sssCurve.shadow.z},
                         {ed.sssCurve.neutral.x, ed.sssCurve.neutral.y, ed.sssCurve.neutral.z},
                         {ed.sssCurve.highlight.x, ed.sssCurve.highlight.y, ed.sssCurve.highlight.z},
                         ed.sssCurve.wrap, ed.sssCurve.strength);
  bool anyVisiblePhysicalSss = false;
  if (ed.anyPhysicalSss_) {
    const auto& cw2 = std::as_const(ed.scene.world());
    for (const tool::Entity pe : ed.physicalSssEntities_) {
      if (!cw2.alive(pe) || cw2.has<Inactive>(pe) || cw2.dormantAt(pe.index) || ed.hiddenInView(pe)) continue;
      const MeshRenderer* pmr = cw2.get<MeshRenderer>(pe);
      const SssLocalComp* psl = cw2.get<SssLocalComp>(pe);
      if (!pmr || !pmr->sspEnabled || !psl) continue;
      anyVisiblePhysicalSss = true;
      const tool::Vec3 sc{psl->curve.scatterColor[0], psl->curve.scatterColor[1], psl->curve.scatterColor[2]};
      const float rad = psl->curve.radius;
      const tool::Mat4 wm = ed.drawMat(pe);
      const auto* fx = cw2.get<MeshImportFix>(pe);
      const bool dbl = pmr->doubleSided || (fx && (fx->flip[0] * fx->flip[1] * fx->flip[2] < 0.f));
      if (pmr->shape == 3 && pmr->node >= 0) {
        const auto* lm = ed.lib.model(pmr->modelPath());
        if (lm && static_cast<size_t>(pmr->node) < lm->data.nodes.size()) {
          for (int pi : lm->data.nodes[static_cast<size_t>(pmr->node)].parts) {
            if (pi < 0 || static_cast<size_t>(pi) >= lm->data.parts.size()) continue;
            const tool::Mesh& m = ed.pickMesh(lm->data.parts[static_cast<size_t>(pi)].meshRef(), pe, ctx.cam);
            if (!ctx.skipCulled(pe, m, *pmr)) ed.gpu.drawSssMask(m, wm, sc, rad, dbl);
          }
        }
      } else if (const tool::Mesh* base = ed.lodMeshOf(pe, *pmr, ctx.cam)) {
        const tool::Mesh& m = ed.pickMesh(*base, pe, ctx.cam);
        if (!ctx.skipCulled(pe, m, *pmr)) ed.gpu.drawSssMask(m, wm, sc, rad, dbl);
      }
    }
  }
  ed.gpu.setSssProfiles(ed.sssProfileTable_.data(), ed.sssProfileCount_, anyVisiblePhysicalSss);
  ed.gpu.setFxaa(ed.aaMode == 1);
  ed.gpu.setTextureFilter(ed.sceneInfo.render.textureFilter);
  tool::PostFx gpuFx = (ed.pendingFx_ && ed.gpuPostPossible() && (ed.skyOnGpu_[ctx.vi] || !ed.skyActive() || ctx.cam.ortho)) ? *ed.pendingFx_ : tool::PostFx{};
  applyEffectBoxesToPostFx(ed, ctx.cam.eye, gpuFx);
  ed.gpu.setPostFx(gpuFx);
}

  static void updateGpuBadFrames(Editor& ed, std::size_t errBefore) {
  if (tool::debug().count(tool::Severity::Error) > errBefore) {
    if (++ed.gpuBadFrames >= 5) ed.fallbackToCpu("Software (CPU) - the GPU reported errors in several frames in a row (see Console)");
  } else ed.gpuBadFrames = 0;
}

  static bool tryRenderGpuReadback(RenderSceneCtx& ctx, std::size_t errBefore, int ow, int oh, const tool::u8*& outPixels) {
  Editor& ed = ctx.ed;
  ed.lastGpuViewTex = {};
  const bool forceDump384 = ctx.vi == 0 && devFlags().dumpBug384;
  if (!forceDump384 && ed.canZeroCopyView(ctx.vi) && !ed.gpu.outputTexture().isNull()) {
    updateGpuBadFrames(ed, errBefore);
    if (ed.apiActive != 0) {
      ed.prof.counters.tris += ctx.tris; ed.prof.counters.draws += ctx.draws; ed.prof.counters.shadowCasters += ctx.casters;
      ed.viewOutW = ow; ed.viewOutH = oh; ed.lastGpuViewTex = ed.gpu.outputTexture();
      outPixels = nullptr; return true;
    }
  }
  if (!forceDump384 && ed.skipGpuReadback && ed.apiActive != 0 && !ed.renderViewHasCpuPost_ && !ed.softScaling() && (!ed.skyActive() || ed.skyOnGpu_[ctx.vi]) && !ed.gpu.outputTexture().isNull()) {
    updateGpuBadFrames(ed, errBefore);
    if (ed.apiActive != 0) {
      ed.prof.counters.tris += ctx.tris; ed.prof.counters.draws += ctx.draws; ed.prof.counters.shadowCasters += ctx.casters;
      ed.viewOutW = ow; ed.viewOutH = oh; outPixels = nullptr; return true;
    }
  }
  tool::u32 rw = 0, rh = 0;
  if (const char* why = ed.zeroCopyBlocker(ctx.vi); why != ed.zcWhyLogged_[ctx.vi]) {
    ed.zcWhyLogged_[ctx.vi] = why;
    tool::logInfo(std::string(ctx.vi ? "Game" : "Scene") + " view: GPU readback in use, zero-copy off: " + (why ? why : "none (benchmark path)"));
  }
  int rd = 0;
  {
    ZoneTimer readbackTimer(ed.prof, Zone::GpuReadback);
    // Diagnostico BUG-384 exige leitura sincrona do quadro atual, sem atraso da fila assincrona.
    if (forceDump384) rd = ed.gpu.readback(ed.gpuPixels[ctx.vi], rw, rh) ? 1 : -1;
    else rd = ed.gpu.readbackAsync(ctx.vi, ed.gpuPixels[ctx.vi], rw, rh);
  }
  const bool newPixels = rd == 1;
  if (rd == 1) { ed.gpuPixW[ctx.vi] = static_cast<int>(rw); ed.gpuPixH[ctx.vi] = static_cast<int>(rh); }
  updateGpuBadFrames(ed, errBefore);
  if (rd >= 0 && !ed.gpuPixels[ctx.vi].empty() && ed.gpuPixW[ctx.vi] > 0 && ed.gpuPixH[ctx.vi] > 0 &&
      (ed.gpuPixW[ctx.vi] != ow || ed.gpuPixH[ctx.vi] != oh) &&
      ed.gpuPixels[ctx.vi].size() == static_cast<size_t>(ed.gpuPixW[ctx.vi]) * static_cast<size_t>(ed.gpuPixH[ctx.vi]) * 4) {
    const int sw = ed.gpuPixW[ctx.vi], sh = ed.gpuPixH[ctx.vi];
    ed.gpuScaled.resize(static_cast<size_t>(ow) * static_cast<size_t>(oh) * 4);
    const tool::u32* src = reinterpret_cast<const tool::u32*>(ed.gpuPixels[ctx.vi].data());
    tool::u32* dst = reinterpret_cast<tool::u32*>(ed.gpuScaled.data());
    for (int y = 0; y < oh; ++y) {
      const tool::u32* srow = src + static_cast<size_t>(y * sh / oh) * static_cast<size_t>(sw);
      for (int x = 0; x < ow; ++x) *dst++ = srow[x * sw / ow];
    }
    ed.gpuPixels[ctx.vi].swap(ed.gpuScaled); ed.gpuPixW[ctx.vi] = ow; ed.gpuPixH[ctx.vi] = oh;
    if (!newPixels) { ed.gpuPixSerial_[ctx.vi] = ed.viewSerial; ed.viewStale_ = true; if (ed.viewStaleRetries_ < 4) { ++ed.viewStaleRetries_; ed.idleFrames = 0; ed.requestFrame(); } }
  }
  const bool haveFrame = rd >= 0 && ed.gpuPixW[ctx.vi] == ow && ed.gpuPixH[ctx.vi] == oh && !ed.gpuPixels[ctx.vi].empty();
  if (ed.apiActive != 0 && haveFrame) {
    if (devFlags().dump) {
      const auto& gp = ed.gpuPixels[ctx.vi];
      unsigned long long sum = 0; for (size_t i = 0; i < gp.size(); i += 4) sum += gp[i] + gp[i + 1] + gp[i + 2];
      std::fprintf(stderr, "GPU frame mean brightness: %.1f\n", static_cast<double>(sum) / (static_cast<double>(gp.size()) / 4.0 * 3.0));
    }
    ed.prof.counters.tris += ctx.tris; ed.prof.counters.draws += ctx.draws; ed.prof.counters.shadowCasters += ctx.casters;
    ed.viewOutW = ow; ed.viewOutH = oh;
    if (newPixels) { ed.gpuPixSerial_[ctx.vi] = ed.viewSerial; ed.viewStaleRetries_ = 0; }
    else { ed.viewStale_ = true; ed.viewSerial = ed.gpuPixSerial_[ctx.vi]; if (ed.viewStaleRetries_ < 4) { ++ed.viewStaleRetries_; ed.idleFrames = 0; ed.requestFrame(); } }
    outPixels = ed.gpuPixels[ctx.vi].data(); return true;
  }
  if (ed.apiActive != 0 && rd < 0) ed.fallbackToCpu("Software (CPU) - GPU readback failed");
  return false;
}

  // Envia as luzes. As duas chaves separam "a luz mudou" (refaz todas as sombras) de "algum objeto mudou" (o renderizador confere onde).
  static bool sendLighting(Editor& ed, const RenderSceneCtx& ctx) {
    ed.gpu.setShadowFull(devFlags().shadowFull);
    if (!ctx.shadows) return ed.gpu.setLighting(ed.lightRig, ctx.view, ctx.proj, false, 0u, ctx.vi);
    return ed.gpu.setLighting(ed.lightRig, ctx.view, ctx.proj, true, ed.shadowContentKey(ctx.cam, ctx.lights), ctx.vi,
                              shadowLightKey(ed.sceneInfo.render.lighting, ctx.lights));
  }
  static bool renderSceneGpuPath(RenderSceneCtx& ctx, const tool::u8*& outPixels) {
  Editor& ed = ctx.ed;
  ZoneTimer gpuTimer(ed.prof, Zone::GpuRender);
  tool::CpuPassScope preCpu(ed.gpuDev.get(), "cpu:before begin");
  const size_t errBefore = tool::debug().count(tool::Severity::Error);
  if (ed.glCtx) SDL_GL_MakeCurrent(ed.gpuWin, ed.glCtx);
  struct Release { Editor& e; ~Release() { if (e.glCtx && e.gpuWin) SDL_GL_MakeCurrent(e.gpuWin, nullptr); } } release{ed};
  const tool::rhi::DrawStats gpuViewBefore = ed.gpuDev->frameStats();
  { tool::CpuPassScope cs(ed.gpuDev.get(), "cpu:targets"); ed.gpu.resize(static_cast<tool::u32>(ctx.w), static_cast<tool::u32>(ctx.h)); }
  if (ed.sceneInfo.render.fsr1 && !ed.gpu.fsr1Available() && !ed.fsrUnavailableWarned) {
    ed.fsrUnavailableWarned = true;
    tool::debug().report("TOOL-W144", tool::Severity::Warning, "FSR 1 desligado: " + (ed.gpu.fsr1Why().empty() ? std::string("sem suporte neste backend") : ed.gpu.fsr1Why()));
  }
  const bool fsrWant = ed.fsr1Usable() && (ed.fsrOutW > ctx.w || ed.fsrOutH > ctx.h);
  if (ed.sceneInfo.render.fsr4 && !ed.fsr4Native() && !ed.fsr4NoteShown) {
    ed.fsr4NoteShown = true;
    tool::debug().report("TOOL-W145", tool::Severity::Warning, "FSR 4 escolhido, mas esta API nao tem o upscaler FFX (so Vulkan com GPU compativel): usando FSR 1 na escala do modo de qualidade.");
  }
  ed.gpu.setFsr1(fsrWant, ed.sceneInfo.render.fsrSharpness, static_cast<tool::u32>(ed.fsrOutW), static_cast<tool::u32>(ed.fsrOutH));
  ed.gpu.setFsr4Wanted(ed.fsrSupport.want(ed.sceneInfo.render.fsr4 && ed.fsr4Native()));
  ed.gpu.setGpuOcclusion(ctx.occGpu);
  if (ed.meshStudioView) ed.gpu.setIndirectProbe(false, LightPrism::Ibl::Sh9{}, 0.f);
  else if (!ed.probeBaking_) { tool::CpuPassScope cs(ed.gpuDev.get(), "cpu:probe"); ed.selectActiveProbe(ctx.cam.eye); }
  const tool::Vec3 clearGpu = ed.sceneInfo.twoD ? tool::Vec3{ed.sceneInfo.background[0], ed.sceneInfo.background[1], ed.sceneInfo.background[2]} : tool::Vec3{0.02f, 0.025f, 0.035f};
  ed.gpu.setMotionView(ctx.vi); ed.gpu.setMotionVectorsWanted(devFlags().motionVectors);
  preCpu.stop();
  { tool::CpuPassScope cpuBegin(ed.gpuDev.get(), "cpu:begin"); ed.gpu.begin(ctx.cam, clearGpu, ctx.bgAlpha); }
  const tool::LightingSettings& lset = ed.sceneInfo.render.lighting;
  const bool anyRtFx = lset.rayTracing && (lset.rtShadows || lset.rtLocalShadows || lset.rtReflections || lset.rtGi || lset.rtAo);
  const bool hasDxr = ed.gpuDev && ed.gpuDev->supportsRayTracing() && ed.gpu.rtReflectionsReady();
  const bool wantDdgi2Bvh = !ed.sceneInfo.twoD && lset.probeGi && ed.gpu.ddgi2NeedsBvh();
  const bool dxrOnlyGi = !wantDdgi2Bvh && anyRtFx && lset.rtGi && (lset.rtBackend == 2 || (lset.rtBackend == 0 && hasDxr));
  const bool wantLpGpu = anyRtFx && !dxrOnlyGi && (lset.rtBackend == 1 || lset.rtBackend == 3 || (lset.rtBackend == 0 && !hasDxr));
  const bool wantLpTwoLevelOnly = wantDdgi2Bvh && !(wantLpGpu && ed.gpu.rtLightPrismReady());
  if (dxrOnlyGi) syncDxrEmitters(ctx, lset);
  else if ((wantLpGpu && ed.gpu.rtLightPrismReady()) || wantDdgi2Bvh) syncLightPrismBvhGpu(ctx, wantLpTwoLevelOnly);
  if (ed.meshStudioView) ed.gpu.suspendProbeGi();
  else ed.giSync(ctx.cam, ctx.vi, ctx.sunIdx >= 0 ? &ctx.lights[static_cast<std::size_t>(ctx.sunIdx)] : nullptr, ctx.ambient);
  tool::CpuPassScope recCpu(ed.gpuDev.get(), "cpu:lighting to end");
  if (!sendLighting(ed, ctx)) {
    ed.fallbackToCpu("Software (CPU) - " + ed.gpu.lastError());
    return false;
  }
  if (ctx.shadows) { ed.shadowSigs.recordGpu(ctx.vi, ctx.sigNow); if (ed.gpu.shadowPassSkipped()) ++ed.prof.counters.shadowReused; }
  if (ctx.depthGrid) {
    for (std::size_t i = 0; i < editor::game_grid::kBatchCount; ++i) {
      const tool::Mesh& mesh = ctx.depthGrid->MeshAt(i);
      if (!mesh.idx.empty()) ed.gpu.draw(mesh, {}, editor::game_grid::GameGrid::MaterialAt(i));
    }
  }
  drawGpuSceneList(ctx);
  submitGpuPostAndSss(ctx);
  { tool::CpuPassScope cpuEnd(ed.gpuDev.get(), "cpu:end (total)"); ed.gpu.end(); }
  recCpu.stop();
  tool::CpuPassScope postCpu(ed.gpuDev.get(), "cpu:after end");
  ed.gpuPostDone_ = ed.gpu.postFxApplied();
  if (ed.emLive_) {
    if (ed.gpu.entityManagerFailed()) {
      ed.emFailed_ = true;
      tool::debug().report("TOOL-W148", tool::Severity::Warning, "Entity Manager: falha ao sincronizar com a GPU; usando a lista da CPU");
    }
    ctx.draws += ed.gpu.entityDraws();
  }
  const int ow = ed.gpu.fsr1Active() ? ed.fsrOutW : ctx.w, oh = ed.gpu.fsr1Active() ? ed.fsrOutH : ctx.h;
  auto viewStats = ed.gpu.renderStats();
  const tool::rhi::DrawStats deviceStats = tool::rhi::drawStatsDelta(ed.gpuDev->frameStats(), gpuViewBefore);
  viewStats.backendDrawCalls = deviceStats.draws; viewStats.backendTriangles = deviceStats.triangles;
  viewStats.backendBufferUploads = deviceStats.bufferUploads; viewStats.backendPipelineSwitches = deviceStats.pipelineSwitches;
  viewStats.backendSubmitCount = deviceStats.submitCount; viewStats.backendFlushCount = deviceStats.flushCount;
  ed.renderFrameStats.views[static_cast<std::size_t>(ctx.vi)] = viewStats;
  if (tryRenderGpuReadback(ctx, errBefore, ow, oh, outPixels)) return true;
  ctx.tris = 0; ctx.draws = 0; ctx.casters = 0;
  return false;
}

  static const tool::u8* renderSceneCpuPath(RenderSceneCtx& ctx, tool::SoftRenderer& renderer) {
  Editor& ed = ctx.ed;
  ed.viewStale_ = false; ed.viewStaleRetries_ = 0;
  ZoneTimer cpuTimer(ed.prof, Zone::CpuRender);
  if (static_cast<int>(renderer.width()) != ctx.w || static_cast<int>(renderer.height()) != ctx.h)
    renderer.resize(static_cast<tool::u32>(ctx.w), static_cast<tool::u32>(ctx.h));
  const tool::Vec3 clearSw = ed.sceneInfo.twoD ? tool::Vec3{ed.sceneInfo.background[0], ed.sceneInfo.background[1], ed.sceneInfo.background[2]} : tool::Vec3{0.08f, 0.09f, 0.11f};
  renderer.begin(ctx.cam, clearSw, ctx.bgAlpha);
  const bool reCpu = ctx.shadows && ed.shadowSigs.matchesCpu(ctx.vi, ctx.sigNow);
  const bool rePoint = ctx.pointShadows && ed.shadowSigs.matchesPointCpu(ctx.vi, ctx.psigNow);
  renderer.setLighting(*ctx.lf, reCpu, rePoint);
  renderer.setSssPrismatic(ed.sssCurve.enabled && !ctx.cam.ortho,
                           {ed.sssCurve.shadow.x, ed.sssCurve.shadow.y, ed.sssCurve.shadow.z},
                           {ed.sssCurve.neutral.x, ed.sssCurve.neutral.y, ed.sssCurve.neutral.z},
                           {ed.sssCurve.highlight.x, ed.sssCurve.highlight.y, ed.sssCurve.highlight.z},
                           ed.sssCurve.wrap, ed.sssCurve.strength);
  if (ctx.shadows) { ed.shadowSigs.recordCpu(ctx.vi, ctx.sigNow); if (renderer.shadowPassSkipped()) ++ed.prof.counters.shadowReused; }
  if (ctx.pointShadows) ed.shadowSigs.recordPointCpu(ctx.vi, ctx.psigNow); else ed.shadowSigs.invalidatePoint(ctx.vi);
  if (ctx.depthGrid) {
    for (std::size_t i = 0; i < editor::game_grid::kBatchCount; ++i) {
      const tool::Mesh& mesh = ctx.depthGrid->MeshAt(i);
      if (!mesh.idx.empty()) renderer.draw(mesh, {}, editor::game_grid::GameGrid::MaterialAt(i));
    }
  }
  {
    ZoneTimer drawListTimer(ed.prof, Zone::DrawList);
    ed.scene.world().eachRead<MeshRenderer, Transform>([&](tool::Entity e, const MeshRenderer& mr, const Transform&) {
      if (ed.scene.world().has<Inactive>(e) || ed.hiddenInView(e)) return;
      tool::Material dim;
      ctx.pieces(e, mr, [&](const tool::Mesh& m, const tool::Material& mat) {
        if (!ctx.skipCulled(e, m, mr)) { ctx.count(m, mat); renderer.draw(m, ed.viewMat(e, ed.drawMat(e)), ed.spotlight.apply(e, mat, dim)); }
      });
    });
    ctx.drawChunks(renderer);
  }
  const tool::LightingSettings& lset = ed.sceneInfo.render.lighting;
  const bool rtFxOn = lset.rayTracing && (lset.rtShadows || lset.rtLocalShadows || lset.rtReflections || lset.rtGi);
  if (lset.rayTracing && (lset.rtAo || rtFxOn)) {
    ed.syncRtBvh(ed.rtSignature(), false, [&](tool::Entity e, const MeshRenderer& mr, auto&& fn) { ctx.pieces(e, mr, fn); });
  } else {
    if (ed.rtBvhInFlight_ && ed.rtBvhFuture_.valid() && ed.rtBvhFuture_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
      (void)ed.rtBvhFuture_.get(); ed.rtBvhInFlight_ = false; ed.rtBvhInFlightSig_ = 0;
    }
    ed.rtBvh_.reset(); ed.rtHave_ = false; ed.rtSig_ = 0; ed.rtTopoSig_ = 0; ed.rtBuiltTris_ = 0; ed.rtBaseSah_ = 0.f; ed.rtRefitCount_ = 0; ed.rtTriInfo_.clear();
    ed.rtLastFlat_ = LightPrism::Rt::FlatBvh{}; ed.rtLastLeafMats_.clear(); ed.rtLastFlatValid_ = false;
  }
  LightPrism::Rt::RtAoConfig rtCfg; rtCfg.rays = lset.rtAoRays; rtCfg.radius = lset.rtAoRadius;
  renderer.setRayTracedAo(ed.rtHave_ && lset.rtAo ? ed.rtBvh_.get() : nullptr, rtCfg);
  tool::RtEffects fx;
  fx.shadows = lset.rtShadows; fx.localShadows = lset.rtLocalShadows; fx.reflections = lset.rtReflections; fx.gi = lset.rtGi;
  fx.shadow.maxDistance = lset.rtShadowDistance; fx.shadow.coneHalfAngle = lset.rtShadowSoftness; fx.shadow.samples = lset.rtShadowSamples;
  fx.reflDistance = lset.rtReflectionDistance; fx.giRays = lset.rtGiRays; fx.giDistance = lset.rtGiDistance;
  renderer.setRayTracingFx(ed.rtHave_ && rtFxOn ? ed.rtBvh_.get() : nullptr, fx, &ed.rtTriInfo_);
  ed.prof.counters.tris += ctx.tris; ed.prof.counters.draws += ctx.draws;
  ed.prof.counters.shadowCasters += ctx.casters; ed.prof.counters.shadowTris += renderer.shadowTriangles();
  return renderer.pixels();
}

};  // struct RenderSceneAccess

std::uint64_t& viewLayerMask(Editor& ed) { return RenderSceneAccess::layerMask(ed); }

const tool::u8* Editor::renderScene(const tool::Camera& cam, int w, int h, int vi, std::size_t gameGridSlot) {
  renderIsolated_ = vi == 0;
  struct IsoGuard { bool& f; ~IsoGuard() { f = false; } } isoGuard{renderIsolated_};
  casterHashFrameValid_ = false;
  onTop_ = {};
  if (vi == 1 && !probeBaking_ && !cam.ortho) onTop_ = {projSettings.renderLayers.inFrontMask(), cam.eye, OnTopView::scaleFor(cam.nearZ)};
  renderWorldMatCacheActive_ = true;
  beginWorldMatFrame();
#ifndef NDEBUG
  const ValueSums sumsAtBegin = valueSumsNow();
  struct EndCheck { Editor& ed; ValueSums s0; ~EndCheck() { assert(ed.valueSumsNow() == s0 && "Transform/Parent/MeshRenderer escritos durante renderScene: cache de matrizes/sombras velho"); } } endCheck{*this, sumsAtBegin};
#endif
  struct RenderWorldMatCacheGuard { Editor& editor; ~RenderWorldMatCacheGuard() { editor.renderWorldMatCacheActive_ = false; } } renderWorldMatCacheGuard{*this};
  ZoneTimer prepareTimer(prof, Zone::ScenePrepare);
  RenderSceneAccess::RenderSceneCtx ctx{*this, cam, w, h, vi, gameGridSlot};
  tool::SoftRenderer& renderer = vi ? rendererGame : rendererScene;
  RenderSceneAccess::prepareLightsAndShadows(ctx);
  const std::string matRoot = project.root.string();
  { tool::CpuPassScope c(gpuDev.get(), "prep:materials"); materials.poll(matRoot); }
  matRoot_ = matRoot;
  ctx.doCull = sceneInfo.render.frustumCull;
  ctx.planes = ctx.doCull ? framePlanes(cam, w, h) : std::array<tool::Vec4, 6>{};
  if (apiActive != 0) gpu.setGpuCulling(gpuCullEnabled);
  ctx.objFrustumOnCpu = ctx.doCull && (gpuCullKeepCpuFrustum || !(apiActive != 0 && gpuCullEnabled && gpu.gpuCullActive()));
  gpuFrustumActive = ctx.doCull && !ctx.objFrustumOnCpu;
  RenderSceneAccess::prepareGpuMotion(ctx);
  { tool::CpuPassScope c(gpuDev.get(), "prep:sss table"); rebuildSssProfileTable(); }
  RenderSceneAccess::prepareEntityManager(ctx);
  RenderSceneAccess::prepareOcclusion(ctx);
  prepareTimer.stop();
  ++prof.counters.views;
  prof.counters.pixels += static_cast<tool::u64>(w) * static_cast<tool::u64>(h);
  if (apiActive != 0) {
    const tool::u8* outPixels = nullptr;
    if (RenderSceneAccess::renderSceneGpuPath(ctx, outPixels)) return outPixels;
  }
  return RenderSceneAccess::renderSceneCpuPath(ctx, renderer);
}

}  // namespace editor
