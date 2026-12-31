// Corpos de em_sync.hpp (sincronizacao do Entity Manager).
#include "em_sync.hpp"
#include "dev_flags.hpp"
#include "tool/assets/model.hpp"
#include "tool/core/parallel.hpp"

#include <chrono>
#include <mutex>
#include <unordered_map>

namespace editor {

namespace em_detail {
// Hash de bytes em palavras de 32 bits (mesma ideia das somas por valor do cache de matrizes): estavel para os mesmos bytes.
inline std::uint64_t hashBytes(const void* p, std::size_t bytes) {
  const auto* w = static_cast<const std::uint32_t*>(p);
  std::uint64_t h = 0xCBF29CE484222325ull;
  for (std::size_t i = 0, n = bytes / 4; i < n; ++i) { h ^= w[i]; h *= 0x9E3779B97F4A7C15ull; h ^= h >> 29; }
  return h;
}
struct StaticBatchKey {
  tool::render::EmMaterialId matId = 0;
  tool::render::ProxyParams params{};
  std::uint32_t flags = 0;
  int cx = 0, cy = 0, cz = 0;
  bool operator==(const StaticBatchKey& o) const noexcept {
    return matId == o.matId && flags == o.flags && cx == o.cx && cy == o.cy && cz == o.cz && params == o.params;
  }
};
struct StaticBatchKeyHash {
  std::size_t operator()(const StaticBatchKey& k) const noexcept {
    std::uint64_t h = hashBytes(&k.params, sizeof(k.params));
    h ^= static_cast<std::uint64_t>(k.matId) * 0x9E3779B97F4A7C15ull;
    h ^= static_cast<std::uint64_t>(k.flags) * 0xBF58476D1CE4E5B9ull;
    h ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.cx)) * 0x94D049BB133111EBull;
    h ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.cy)) * 0xD6E8FEB86659FD93ull;
    h ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.cz)) * 0x517CC1B727220A95ull;
    return static_cast<std::size_t>(h ^ (h >> 29));
  }
};
}  // namespace em_detail

// Autoridade de Streaming por Regiao do EntityManager (estilo Minecraft 16x16 m):
// Carrega (dormant=false) regioes dentro de loadRadius e descarrega (dormant=true) regioes alem de unloadRadius.
// Objetos descarregados saem da GPU, da simulacao ECS e das sombras, liberando desempenho sem perder dados.
void Editor::updateRegionStreaming(const tool::Vec3& focusPos) {
  auto& w = scene.world();
  const auto dv = std::as_const(w).denseView<EntityManagerTag>();
  const bool on = dv.n > 0 && dv.data[0].streamingEnabled;
  if (!on) {
    if (emStreamWasOn_) {
      // Desligou o streaming: recarrega todos os MeshRenderer e VoxelChunk que estavam dormentes.
      const auto mv = std::as_const(w).denseView<MeshRenderer>();
      for (std::size_t p = 0; p < mv.n; ++p) {
        const std::uint32_t i = mv.idx[p];
        if (w.aliveIndex(i) && w.dormantAt(i)) w.setDormant(tool::Entity{i, w.generationAt(i)}, false);
      }
      const auto cv = std::as_const(w).denseView<VoxelChunk>();
      for (std::size_t p = 0; p < cv.n; ++p) {
        const std::uint32_t i = cv.idx[p];
        if (w.aliveIndex(i) && w.dormantAt(i)) w.setDormant(tool::Entity{i, w.generationAt(i)}, false);
      }
      const auto sv = std::as_const(w).denseView<SolidBodyComp>();
      for (std::size_t p = 0; p < sv.n; ++p) {
        const std::uint32_t i = sv.idx[p];
        if (w.aliveIndex(i) && w.dormantAt(i)) w.setDormant(tool::Entity{i, w.generationAt(i)}, false);
      }
      emStreamWasOn_ = false;
      emStreamLoaded_ = mv.n + cv.n + sv.n; emStreamUnloaded_ = 0;
      emStreamFocusRx_ = emStreamFocusRz_ = 0x7fffffff;
    }
    return;
  }
  const EntityManagerTag& cfg = dv.data[0];
  const float rSize = std::clamp(cfg.regionSize, 4.f, 256.f);
  const float loadR = std::clamp(cfg.loadRadius, 8.f, 10000.f);
  const float unloadR = std::max(loadR + 4.f, std::clamp(cfg.unloadRadius, 12.f, 12000.f));
  const int frx = static_cast<int>(std::floor(focusPos.x / rSize));
  const int frz = static_cast<int>(std::floor(focusPos.z / rSize));
  const auto mv = std::as_const(w).denseView<MeshRenderer>();
  const auto cv = std::as_const(w).denseView<VoxelChunk>();
  const auto sv = std::as_const(w).denseView<SolidBodyComp>();
  const std::uint64_t sig = (static_cast<std::uint64_t>(mv.n + cv.n * 31u + sv.n * 131u) << 32) ^ static_cast<std::uint64_t>(std::lround(rSize * 10.f)) ^
                            (static_cast<std::uint64_t>(std::lround(loadR)) << 12) ^ (static_cast<std::uint64_t>(std::lround(unloadR)) << 22) ^
                            (w.epochOf<Transform>() * 0x9E3779B97F4A7C15ull);
  if (emStreamWasOn_ && frx == emStreamFocusRx_ && frz == emStreamFocusRz_ && sig == emStreamSig_) return;
  emStreamWasOn_ = true;
  emStreamFocusRx_ = frx; emStreamFocusRz_ = frz; emStreamSig_ = sig;

  const float loadR2 = loadR * loadR, unloadR2 = unloadR * unloadR;
  std::size_t loaded = 0, unloaded = 0;
  auto evalEntity = [&](std::uint32_t i, float halfOffset) {
    if (!w.aliveIndex(i)) return;
    const tool::Entity e{i, w.generationAt(i)};
    // Protege objetos de controle/camera/luz/selecionado: nunca sao descarregados pelo streaming de regioes.
    if (e == selected || w.hasByIndex<CameraComp>(i) || w.hasByIndex<GlobalLight>(i) || w.hasByIndex<LightComp>(i) || w.hasByIndex<EntityManagerTag>(i)) {
      if (w.dormantAt(i)) w.setDormant(e, false);
      ++loaded; return;
    }
    const tool::Vec3 wp = worldPos(e);
    const float rcx = (std::floor((wp.x + halfOffset) / rSize) + 0.5f) * rSize;
    const float rcz = (std::floor((wp.z + halfOffset) / rSize) + 0.5f) * rSize;
    const float dx = rcx - focusPos.x, dz = rcz - focusPos.z;
    const float d2 = dx * dx + dz * dz;
    const bool isDormant = w.dormantAt(i);
    if (!isDormant && d2 > unloadR2) { w.setDormant(e, true); ++unloaded; }
    else if (isDormant && d2 <= loadR2) { w.setDormant(e, false); ++loaded; }
    else if (isDormant) ++unloaded;
    else ++loaded;
  };
  for (std::size_t p = 0; p < mv.n; ++p) evalEntity(mv.idx[p], 0.f);
  for (std::size_t p = 0; p < cv.n; ++p) evalEntity(cv.idx[p], cv.data[p].cell * kChunkSize * 0.5f);
  for (std::size_t p = 0; p < sv.n; ++p) if (!w.hasByIndex<MeshRenderer>(sv.idx[p]) && !w.hasByIndex<VoxelChunk>(sv.idx[p])) evalEntity(sv.idx[p], 0.f);
  emStreamLoaded_ = loaded; emStreamUnloaded_ = unloaded;
}

// TOOL_EM=0 desliga o caminho do Entity Manager (comparacao A/B); a opcao "gpu" do objeto Entity Manager tambem.
bool Editor::emWantedByUser() {
  if (devFlags().emOff) return false;
  const auto dv = std::as_const(scene.world()).denseView<EntityManagerTag>();
  return dv.n == 0 || dv.data[0].gpuDriven;
}

// Descarta o Entity Manager e todo o estado de sincronizacao (nova cena, nova GPU): a proxima sincronizacao recria tudo.
namespace {
// A7: centraliza criterio de entrada no batch Deferred do EM; SSP atras de flag (default 0).
inline bool emCanBatchDeferred(const tool::Material& mat) {
  const bool emissive = mat.emissive.x > 0.f || mat.emissive.y > 0.f || mat.emissive.z > 0.f;
#if defined(TOOL_EM_DEFERRED_SSP) && TOOL_EM_DEFERRED_SSP
  const bool sspOk = true;
#else
  const bool sspOk = !mat.sspEnabled;
#endif
  return mat.opacity >= 1.f && !emissive && mat.shaderMode == 0 && mat.transmission <= 0.004f && mat.fogAmount <= 0.f && sspOk;
}
}  // namespace

void Editor::emReset() {
  gpu.setEntityManager(nullptr);
  if (emStore_) {
    for (auto& b : emStaticBatches_) {
      if (!b.h.isNull()) emStore_->remove(b.h);
      if (b.meshId != tool::render::kEmNone) emStore_->releaseMesh(b.meshId);
      else if (b.mesh) emStore_->forgetMeshSource(*b.mesh);
    }
  }
  emStaticBatches_.clear(); emStaticMembers_.clear(); emStaticDirty_ = true;
  emStore_.reset(); emEntry_.clear(); emMultiParts_.clear(); emChunks_.clear(); emCrowd_.clear(); emGrass_.clear(); emGrassStoreUid_ = 0; emCpuList_.clear(); emShadowList_.clear();
  emScratch_.work.clear(); emScratch_.grid.clear();
  emKeyValid_ = false; emFailed_ = false; emPrevSelected_ = {};
}

struct Editor::EmSyncDetail {

using EmClock = std::chrono::steady_clock;

static void emMarkTime(const char* name, EmClock::time_point a) {
  tool::passCpuLog().add(name, std::chrono::duration<double, std::milli>(EmClock::now() - a).count());
}

static void emAccTime(double& m, EmClock::time_point a) {
  m += std::chrono::duration<double, std::milli>(EmClock::now() - a).count();
}

static std::uint64_t emMeshSignature(const Editor& ed) {
  std::uint64_t h = 1469598103934665603ull;
  for (const tool::Mesh* m : {&ed.cube, &ed.sphere, &ed.plane, &ed.cylinder, &ed.cone, &ed.capsule, &ed.wheel, &ed.triPrism, &ed.hexPrism}) {
    h = (h ^ m->revision) * 1099511628211ull;
    h = (h ^ m->pos.size()) * 1099511628211ull;
    h = (h ^ m->idx.size()) * 1099511628211ull;
  }
  return h;
}

static std::array<std::uint64_t, 13> emBuildSyncKey(const Editor& ed, const tool::World& cw, std::uint64_t meshSig) {
  const std::uint64_t mrEpoch = cw.epochOf<MeshRenderer>() ^
                                (cw.epochOf<RenderLayerComp>() * 1099511628211ull) ^
                                (cw.epochOf<PlanarMirrorComp>() * 0x9E3779B97F4A7C15ull) ^
                                (cw.epochOf<MeshImportFix>() * 0xBF58476D1CE4E5B9ull) ^
                                (cw.epochOf<SssLocalComp>() * 0xD6E8FEB86659FD93ull);
  return {cw.structuralEpoch(), mrEpoch, cw.epochOf<Transform>(), cw.epochOf<Parent>(), cw.epochOf<Inactive>(),
          (static_cast<std::uint64_t>(ed.selected.index) << 32) | ed.selected.generation,
          ed.lib.serial(), ed.materials.serial() ^ (ed.shaderBakeCache.serial() * 0x9E3779B97F4A7C15ull),
          meshSig ^ (static_cast<std::uint64_t>(ed.lib.meshCount()) << 48),
          ed.projSettings.renderLayers.reflectionSignature() ^ ed.sssTableSig_,
          cw.storageCount<Transform>(), cw.epochOf<VoxelChunk>(), ed.lib.textureArrivals()};
}

static void emInitOrResetStore(Editor& ed, bool clearGpuPtr) {
  if (clearGpuPtr) {
    ed.gpu.setEntityManager(nullptr);   // BUG-373: limpa ponteiro cru antes de destruir emStore_
    ed.emPrevSelected_ = {};
  }
  if (ed.emStore_) {
    for (auto& b : ed.emStaticBatches_) {
      if (!b.h.isNull()) ed.emStore_->remove(b.h);
      if (b.meshId != tool::render::kEmNone) ed.emStore_->releaseMesh(b.meshId);
      else if (b.mesh) ed.emStore_->forgetMeshSource(*b.mesh);
    }
  }
  ed.emStaticBatches_.clear();
  ed.emStaticMembers_.clear();
  ed.emStaticDirty_ = true;
  ed.emStore_ = std::make_unique<tool::render::EntityManager>();
  ed.emStore_->setAsyncLods(true);   // LODs simplificados em segundo plano: abrir a cena nao trava o 1o quadro
  ed.emEntry_.clear();
  if (clearGpuPtr) ed.emMultiParts_.clear();
  ed.emChunks_.clear();
  if (clearGpuPtr) { ed.emGrass_.clear(); ed.emGrassStoreUid_ = 0; }
  ed.emCpuList_.clear();
  ed.emShadowList_.clear();
  if (!clearGpuPtr) ed.emPrevSelected_ = {};
}

static bool emCollectCandidates(Editor& ed, const tool::World& cw) {
  if (++ed.emCandStamp_ == 0) {
    for (EmEntry& en : ed.emEntry_) en.cand = 0;
    ed.emCandStamp_ = 1;
  }
  const auto addCand = [&](std::uint32_t i, std::uint8_t mrFlag) {
    if (i >= ed.emEntry_.size()) ed.emEntry_.resize(static_cast<std::size_t>(i) + 1 + (i >> 2));
    EmEntry& en = ed.emEntry_[i];
    if (en.cand != ed.emCandStamp_) { en.cand = ed.emCandStamp_; en.candMr = mrFlag; ed.emCandScratch_.push_back(i); }
    else en.candMr |= mrFlag;
  };
  const bool ok = cw.changedSince<MeshRenderer>(ed.emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                  cw.changedSince<RenderLayerComp>(ed.emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                  cw.changedSince<PlanarMirrorComp>(ed.emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                  cw.changedSince<MeshImportFix>(ed.emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                  cw.changedSince<SssLocalComp>(ed.emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                  cw.changedSince<Inactive>(ed.emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                  cw.entitiesChangedSince(ed.emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); });
  if (ok) for (const std::uint32_t d : ed.wmDirty_) addCand(d, 0);
  return ok;
}

static std::uint64_t emMrSigOf(const Editor& ed, const tool::World& cw, std::uint32_t i, std::uint32_t gen, const MeshRenderer& mr) {
  const tool::Entity e{i, gen};
  const std::uint64_t detailSig = ed.play.detail.off(e) * 0xD6E8FEB86659FD93ull;   // ao parar o Play o nivel some e a instancia volta
  const std::uint32_t lid = ed.entityRenderLayer(e);
  const std::uint64_t layerSig =
      (static_cast<std::uint64_t>(lid) | (static_cast<std::uint64_t>(ed.projSettings.renderLayers.reflectionBitsOf(lid)) << 8) |
       (((ed.projSettings.renderLayers.inFrontMask() >> (lid & 63u)) & 1ull) << 16)) * 1099511628211ull;
  std::uint64_t h = em_detail::hashBytes(&mr, sizeof(MeshRenderer)) ^ layerSig ^ detailSig;
  if (cw.hasByIndex<PlanarMirrorComp>(i)) h ^= 0x517CC1B727220A95ull;
  if (const auto* fx = cw.getByIndex<MeshImportFix>(i)) h ^= em_detail::hashBytes(fx, sizeof(MeshImportFix)) * 0x9E3779B97F4A7C15ull;
  tool::Material::LocalSss ls{};
  if (ed.fillLocalSss(e, mr, ls)) {
    const tool::SssProfileGPU gp = ls.toGpu();
    h ^= em_detail::hashBytes(&gp, sizeof(gp)) * 0x3C6EF372FE94F82Bull;
    const tool::u8 slot = (i < ed.sssSlotByEntity_.size()) ? ed.sssSlotByEntity_[i] : 0u;
    h ^= static_cast<std::uint64_t>(slot) * 0x94D049BB133111EBull;
  }
  return h;
}

struct EmClassifyCfg {
  bool incremental = false;
  bool forceMat = false;
  bool batchXformDirty = false;
  std::uint32_t selIdx = 0;
  std::uint32_t selGen = 0;
};

static void emClassifyEntity(
    Editor& ed,
    const tool::World& cw,
    const tool::render::EntityManager& emr,
    const EmEntry& en,
    std::uint32_t i,
    const MeshRenderer& mr,
    bool mrCheck,
    const EmClassifyCfg& cfg,
    std::vector<EmSyncWork>& out)
{
  const std::uint32_t gen = cw.generationAt(i);
  const bool fresh = en.state == 0 || en.gen != gen;
  const bool selNow = i == cfg.selIdx && gen == cfg.selGen;
  const bool inactNow = cw.hasByIndex<Inactive>(i);
  const bool mirrorNow = cw.hasByIndex<PlanarMirrorComp>(i);
  const bool mrChanged = mrCheck && (emMrSigOf(ed, cw, i, gen, mr) != en.sigMr);
  if (fresh || cfg.forceMat || mrChanged || (inactNow != (en.state == 3)) || (mirrorNow && (en.state == 1 || en.state == 4))) {
    out.push_back({i, 1, {}});
    return;
  }
  if (en.state == 4) {
    if (cfg.batchXformDirty) out.push_back({i, 1, {}});
    return;
  }
  if (selNow != (en.sel != 0)) { out.push_back({i, 3, {}}); return; }
  if (en.state != 1) return;
  const std::uint32_t d = emr.denseIndex(en.h);
  if (d == tool::render::kEmNone) { out.push_back({i, 1, {}}); return; }
  const WorldMatSlot* sl = i < ed.renderWorldMatCache_.size() ? &ed.renderWorldMatCache_[i] : nullptr;
  tool::Mat4 wtmp;
  const tool::Mat4* wp;
  if (sl && sl->stamp == ed.renderWorldMatStamp_ && sl->gen == gen) wp = &sl->m;
  else { wtmp = ed.worldMat(tool::Entity{i, gen}); wp = &wtmp; }
  if (const auto* fx = cw.getByIndex<MeshImportFix>(i)) { wtmp = (*wp) * importFixMatrix(*fx); wp = &wtmp; }
  const tool::render::Mat34& cur = emr.worldAt(d);
  bool same = true;
  for (int c = 0; c < 4; ++c) same = same && wp->m[c][0] == cur.c[c][0] && wp->m[c][1] == cur.c[c][1] && wp->m[c][2] == cur.c[c][2];
  if (!same) {
    if (!tool::render::isAffineFinite(*wp)) out.push_back({i, 1, {}});
    else out.push_back({i, 2, tool::render::toMat34(*wp)});
  }
}

static void emScanEntities(
    Editor& ed,
    const tool::World& cw,
    const tool::render::EntityManager& emr,
    const EmClassifyCfg& cfg,
    bool mrDirty,
    std::uint32_t stamp,
    std::vector<std::uint32_t>& gone,
    bool& listsDirty)
{
  auto& work = ed.emScratch_.work;
  work.clear();
  if (cfg.incremental) {
    for (const std::uint32_t i : ed.emCandScratch_) {
      const EmEntry& en = ed.emEntry_[i];
      const MeshRenderer* mrp = cw.getByIndex<MeshRenderer>(i);
      if (!mrp || !cw.aliveIndex(i) || cw.dormantAt(i) || !cw.hasByIndex<Transform>(i)) {
        if (en.state != 0) gone.push_back(i);
        continue;
      }
      emClassifyEntity(ed, cw, emr, en, i, *mrp, en.candMr != 0, cfg, work);
    }
  } else {
    const auto mv = cw.denseView<MeshRenderer>();
    std::mutex mu;
    const std::size_t scanGrain = mv.n < 4096 ? std::max<std::size_t>(mv.n, 1) : 1024;
    tool::parallelFor(mv.n, scanGrain, [&](std::size_t b, std::size_t e) {
      static thread_local std::vector<EmSyncWork> local;
      local.clear();
      for (std::size_t p = b; p < e; ++p) {
        const std::uint32_t i = mv.idx[p];
        if (!cw.aliveIndex(i) || cw.dormantAt(i) || !cw.hasByIndex<Transform>(i)) continue;
        ed.emEntry_[i].seen = stamp;
        emClassifyEntity(ed, cw, emr, ed.emEntry_[i], i, mv.data[p], mrDirty, cfg, local);
      }
      if (!local.empty()) { std::lock_guard<std::mutex> lk(mu); work.insert(work.end(), local.begin(), local.end()); }
    });
    for (std::size_t i = 0; i < ed.emEntry_.size(); ++i) {
      if (ed.emEntry_[i].state != 0 && ed.emEntry_[i].seen != stamp) gone.push_back(static_cast<std::uint32_t>(i));
    }
  }
  if (ed.selected == ed.emPrevSelected_) return;
  for (const tool::Entity s : {ed.selected, ed.emPrevSelected_}) {
    if (cw.alive(s) && cw.hasByIndex<MeshRenderer>(s.index) && s.index < ed.emEntry_.size()) {
      EmEntry& en = ed.emEntry_[s.index];
      if (en.state == 4) {
        const std::uint8_t wantSel = (s == ed.selected) ? 1 : 0;
        if (en.sel != wantSel) { en.sel = wantSel; listsDirty = true; }
      } else {
        work.push_back({s.index, 3, {}});
      }
    }
  }
}

static void emRemoveGoneEntities(
    Editor& ed,
    const tool::World& cw,
    tool::render::EntityManager& emr,
    const std::vector<std::uint32_t>& gone,
    bool& staticBatchDirty,
    bool& listsDirty)
{
  for (const std::uint32_t i : gone) {
    EmEntry& en = ed.emEntry_[i];
    if (en.state == 4) staticBatchDirty = true;
    else if (en.state == 1) {
      if (const auto* mrp = cw.getByIndex<MeshRenderer>(i); mrp && mrp->shape == 3 && mrp->node >= 0) staticBatchDirty = true;
    }
    if (!en.h.isNull()) { emr.remove(en.h); ++ed.emSync_.removed; }
    if (auto mp = ed.emMultiParts_.find(i); mp != ed.emMultiParts_.end()) {
      for (const auto eh : mp->second) { emr.remove(eh); ++ed.emSync_.removed; }
      ed.emMultiParts_.erase(mp);
    }
    if (en.state == 2 || en.casts) listsDirty = true;
    en = EmEntry{};
  }
}

struct EmSubPartSpec {
  tool::render::EmMeshId mesh = tool::render::kEmNone;
  tool::Material mat;
};

struct EmApplyTimers {
  double msModel = 0, msTex = 0, msReg = 0, msMat = 0;
};

static std::uint8_t emResolveRenderableSpec(
    Editor& ed,
    const tool::World& cw,
    tool::render::EntityManager& emr,
    tool::Entity e,
    const MeshRenderer& mr,
    const tool::Mat4& emW,
    bool oddFlip,
    std::size_t mvCount,
    Editor::MaterialMemo& memo,
    EmApplyTimers& timers,
    tool::Material& outMat,
    tool::render::EmMeshId& outMeshId,
    std::vector<EmSubPartSpec>& extraSpecs)
{
  const std::uint32_t i = e.index;
  if (cw.has<Inactive>(e)) return 3;
  if (ed.drawsAlone(e, ed.projSettings.renderLayers.inFrontMask()) || cw.hasByIndex<PlanarMirrorComp>(i) || ed.isSkinned(e)) return 2;
  if (mr.shape == 3 && mr.node >= 0) {
    auto tm = EmClock::now();
    const auto* lm = ed.lib.modelForNode(mr.modelPath(), mr.node);
    emAccTime(timers.msModel, tm);
    if (!lm || static_cast<std::size_t>(mr.node) >= lm->data.nodes.size() ||
        cw.hasByIndex<PartOverrides>(i) || !tool::render::isAffineFinite(emW)) return 2;
    const auto& np = lm->data.nodes[static_cast<std::size_t>(mr.node)].parts;
    if (np.empty()) return 2;
    for (std::size_t pi = 0; pi < np.size(); ++pi) {
      const tool::assets::ModelPart& part = lm->data.parts[static_cast<std::size_t>(np[pi])];
      tool::Material pm = part.material;
      pm.castShadow = mr.castShadow; pm.receiveShadow = mr.receiveShadow;
      const tool::Vec3 emAdd = ed.emissionOf(mr);
      pm.emissive = {pm.emissive.x + emAdd.x, pm.emissive.y + emAdd.y, pm.emissive.z + emAdd.z};
      pm.opacity = std::min(pm.opacity, mr.opacity);
      ed.applyFog(pm, mr);
      pm.sspEnabled = mr.sspEnabled;
      ed.applyLocalSssToMaterial(e, mr, pm);
      if (oddFlip) pm.doubleSided = true;
      tm = EmClock::now();
      if (np.size() == 1) {
        if (mr.textureId != 0) pm.albedoMap = ed.lib.texture(mr.texturePath());
        if (mr.normalMapId != 0) { pm.normalMap = ed.lib.texture(mr.normalMapPath()); pm.normalStrength = mr.normalStrength; }
      }
      emAccTime(timers.msTex, tm);
      tm = EmClock::now();
      const tool::render::EmMeshId pmid = emr.registerMesh(part.meshRef(), mvCount < 16);
      emAccTime(timers.msReg, tm);
      if (pmid == tool::render::kEmNone || !emCanBatchDeferred(pm)) return 2;
      if (pi == 0) { outMeshId = pmid; outMat = pm; }
      else extraSpecs.push_back({pmid, pm});
    }
    return outMeshId != tool::render::kEmNone ? 1 : 2;
  }
  auto tm = EmClock::now();
  const tool::Mesh* mesh = ed.meshOf(mr);
  emAccTime(timers.msModel, tm);
  if (!mesh) return 2;
  tm = EmClock::now();
  outMat = ed.materialFor(e, mr, memo);
  ed.applyLocalSssToMaterial(e, mr, outMat);
  if (oddFlip) outMat.doubleSided = true;
  emAccTime(timers.msMat, tm);
  tm = EmClock::now();
  outMeshId = emr.registerMesh(*mesh);
  emAccTime(timers.msReg, tm);
  return (outMeshId != tool::render::kEmNone && emCanBatchDeferred(outMat) && !outMat.alphaBlend &&
          tool::render::isAffineFinite(emW)) ? 1 : 2;
}

// Nivel de detalhe longe: a instancia sai da sombra e do ray tracing, sem tocar no componente.
static std::uint32_t emDetailFlags(const Editor& ed, tool::Entity e, tool::Material& mat, std::vector<EmSubPartSpec>& extra) {
  const std::uint8_t off = ed.play.detail.off(e);
  if ((off & kDetailNoShadow) != 0) {
    mat.castShadow = false;
    for (EmSubPartSpec& p : extra) p.mat.castShadow = false;
  }
  return (off & kDetailNoRayTracing) != 0 ? static_cast<std::uint32_t>(tool::render::kProxyNoRayTracing) : 0u;
}

// Escondido pelo nivel de detalhe: a malha simples do pai esta no lugar desta. Estado proprio, para nao virar "novo".
static std::uint8_t emDetailState(const Editor& ed, tool::Entity e, std::uint8_t state) {
  constexpr std::uint8_t kHiddenByDetail = 5;
  return (state == 1 || state == 2) && (ed.play.detail.off(e) & kDetailNoDraw) != 0 ? kHiddenByDetail : state;
}

static void emSyncEntityMultiParts(
    Editor& ed,
    tool::render::EntityManager& emr,
    tool::Entity e,
    std::uint32_t lid, std::uint32_t detailFlags,
    const tool::Mat4& emW,
    const std::vector<EmSubPartSpec>& extraSpecs)
{
  const std::uint32_t i = e.index;
  if (extraSpecs.empty()) {
    if (auto mp = ed.emMultiParts_.find(i); mp != ed.emMultiParts_.end()) {
      for (const auto eh : mp->second) { emr.remove(eh); ++ed.emSync_.removed; }
      ed.emMultiParts_.erase(mp);
    }
    return;
  }
  auto& vec = ed.emMultiParts_[i];
  while (vec.size() > extraSpecs.size()) { emr.remove(vec.back()); vec.pop_back(); ++ed.emSync_.removed; }
  vec.resize(extraSpecs.size(), tool::kNullHandle);
  for (std::size_t ei = 0; ei < extraSpecs.size(); ++ei) {
    const tool::render::EmMaterialId ematId = emr.registerMaterial(tool::render::makeMaterialKey(extraSpecs[ei].mat));
    tool::render::ProxyParams eparams = tool::render::makeProxyParams(extraSpecs[ei].mat);
    tool::render::setProxyReflectionBits(eparams, ed.projSettings.renderLayers.reflectionBitsOf(lid));
    const std::uint32_t eflags = tool::render::kProxyVisible | (extraSpecs[ei].mat.castShadow ? tool::render::kProxyCastShadow : 0u) | detailFlags | (lid << 8);
    if (emr.alive(vec[ei])) {
      emr.setMeshMaterial(vec[ei], extraSpecs[ei].mesh, ematId); emr.setParams(vec[ei], eparams, eflags); emr.setWorld(vec[ei], emW);
    } else {
      tool::render::EntityManager::ProxyDesc d;
      d.mesh = extraSpecs[ei].mesh; d.material = ematId; d.world = emW; d.params = eparams; d.flags = eflags;
      d.owner = (static_cast<std::uint64_t>(e.generation) << 32) | i;
      vec[ei] = emr.add(d); ++ed.emSync_.added;
    }
  }
}

static void emApplyWorkEntity(
    Editor& ed,
    const tool::World& cw,
    tool::render::EntityManager& emr,
    std::uint32_t i,
    bool selOnly,
    std::size_t mvCount,
    Editor::MaterialMemo& memo,
    EmApplyTimers& timers,
    std::vector<EmSubPartSpec>& extraSpecs,
    bool& staticBatchDirty,
    bool& listsDirty)
{
  if (!cw.aliveIndex(i)) return;
  const tool::Entity e{i, cw.generationAt(i)};
  const MeshRenderer* mrp = cw.getByIndex<MeshRenderer>(i);
  if (!mrp || !cw.hasByIndex<Transform>(i)) return;
  const MeshRenderer& mr = *mrp;
  EmEntry& en = ed.emEntry_[i];
  const tool::Mat4 w = ed.worldMat(e);
  const auto* fx = cw.getByIndex<MeshImportFix>(i);
  const tool::Mat4 emW = fx ? ed.drawMat(e) : w;
  const bool oddFlip = fx && (fx->flip[0] * fx->flip[1] * fx->flip[2] < 0.f);
  if (en.gen != e.generation) {
    if (!en.h.isNull()) { emr.remove(en.h); en.h = tool::kNullHandle; }
    if (auto mp = ed.emMultiParts_.find(i); mp != ed.emMultiParts_.end()) {
      for (const auto eh : mp->second) emr.remove(eh);
      ed.emMultiParts_.erase(mp);
    }
  }
  const std::uint8_t oldState = en.state, oldCasts = en.casts;
  tool::Material mat;
  tool::render::EmMeshId meshId = tool::render::kEmNone;
  extraSpecs.clear();
  std::uint8_t state = emResolveRenderableSpec(ed, cw, emr, e, mr, emW, oddFlip, mvCount, memo, timers, mat, meshId, extraSpecs);
  state = emDetailState(ed, e, state);
  en.casts = 0;
  if (state == 1) {
    const std::uint32_t detailFlags = emDetailFlags(ed, e, mat, extraSpecs);
    const tool::render::EmMaterialId matId = emr.registerMaterial(tool::render::makeMaterialKey(mat));
    const std::uint32_t lid = ed.entityRenderLayer(e) & 63u;
    tool::render::ProxyParams params = tool::render::makeProxyParams(mat);
    tool::render::setProxyReflectionBits(params, ed.projSettings.renderLayers.reflectionBitsOf(lid));
    const std::uint32_t flags = tool::render::kProxyVisible | (mat.castShadow ? tool::render::kProxyCastShadow : 0u) | detailFlags | (lid << 8);
    if (emr.alive(en.h)) {
      emr.setMeshMaterial(en.h, meshId, matId); emr.setParams(en.h, params, flags); emr.setWorld(en.h, emW); ++ed.emSync_.refreshed;
    } else {
      tool::render::EntityManager::ProxyDesc d;
      d.mesh = meshId; d.material = matId; d.world = emW; d.params = params; d.flags = flags;
      d.owner = (static_cast<std::uint64_t>(e.generation) << 32) | i;
      en.h = emr.add(d); ++ed.emSync_.added;
      if (en.h.isNull()) state = 2;
    }
    en.casts = mat.castShadow ? 1 : 0;
    if (state == 1) emSyncEntityMultiParts(ed, emr, e, lid, detailFlags, emW, extraSpecs);
  }
  if (state != 1) {
    if (!en.h.isNull()) { emr.remove(en.h); en.h = tool::kNullHandle; ++ed.emSync_.removed; }
    if (auto mp = ed.emMultiParts_.find(i); mp != ed.emMultiParts_.end()) {
      for (const auto eh : mp->second) { emr.remove(eh); ++ed.emSync_.removed; }
      ed.emMultiParts_.erase(mp);
    }
  }
  en.state = state; en.gen = e.generation; en.sel = (e == ed.selected) ? 1 : 0;
  en.sigMr = emMrSigOf(ed, cw, i, e.generation, mr);
  if (!selOnly && (oldState == 4 || (state == 1 && mr.shape == 3 && mr.node >= 0))) staticBatchDirty = true;
  if (state == 2 || oldState == 2 || en.casts != oldCasts || (state == 1) != (oldState == 1)) listsDirty = true;
}

struct EmBatchCand {
  std::uint32_t entityIdx = 0;
  int partSlot = -1;
  tool::render::ProxyHandle ph = tool::kNullHandle;
  em_detail::StaticBatchKey key;
  const tool::Mesh* src = nullptr;
  tool::render::Mat34 world{};
  std::uint32_t tris = 0;
};

static void emCollectBatchCands(
    const Editor& ed,
    const tool::World& cw,
    const tool::render::EntityManager& emr,
    std::vector<EmBatchCand>& cands)
{
  auto pushProxyCand = [&](std::uint32_t entityIdx, int partSlot, tool::render::ProxyHandle ph) {
    const std::uint32_t d = emr.denseIndex(ph);
    if (d == tool::render::kEmNone) return;
    const auto g = emr.groupAt(d);
    if (g >= emr.groups().size() || emr.groups()[g].count != 1u) return;
    const tool::Mesh* src = emr.mesh(emr.meshAt(d)).source;
    if (!src || src->pos.empty() || src->idx.size() < 3 || src->normal.size() != src->pos.size()) return;
    const std::uint32_t tris = static_cast<std::uint32_t>(src->idx.size() / 3);
    if (tris == 0 || tris > 48000u) return;
    const tool::render::Mat34 mw = emr.worldAt(d);
    const tool::render::SphereBounds sb = emr.sphereAt(d);
    const float px = sb.valid ? sb.center[0] : mw.c[3][0];
    const float py = sb.valid ? sb.center[1] : mw.c[3][1];
    const float pz = sb.valid ? sb.center[2] : mw.c[3][2];
    auto cellOf = [](float v) -> int {
      return std::isfinite(v) ? static_cast<int>(std::clamp(std::floor(v / 16.f), -1000000.f, 1000000.f)) : 0;
    };
    em_detail::StaticBatchKey k;
    k.matId = emr.materialAt(d); k.params = emr.paramsAt(d); k.flags = emr.flagsAt(d);
    k.cx = cellOf(px); k.cy = cellOf(py); k.cz = cellOf(pz);
    cands.push_back({entityIdx, partSlot, ph, k, src, mw, tris});
  };
  const auto mv = cw.denseView<MeshRenderer>();
  for (std::size_t p = 0; p < mv.n; ++p) {
    const std::uint32_t i = mv.idx[p];
    if (!cw.aliveIndex(i) || cw.dormantAt(i) || !cw.hasByIndex<Transform>(i)) continue;
    if (i >= ed.emEntry_.size() || ed.emEntry_[i].state != 1) continue;
    const MeshRenderer& mr = mv.data[p];
    if (mr.shape != 3 || mr.node < 0 || cw.hasByIndex<MoverComp>(i)) continue;
    if (const auto* pc = cw.getByIndex<PhysicsComp>(i); pc && pc->body == 1) continue;
    if (!ed.emEntry_[i].h.isNull()) pushProxyCand(i, -1, ed.emEntry_[i].h);
    if (auto mp = ed.emMultiParts_.find(i); mp != ed.emMultiParts_.end()) {
      for (std::size_t si = 0; si < mp->second.size(); ++si) {
        if (!mp->second[si].isNull()) pushProxyCand(i, static_cast<int>(si), mp->second[si]);
      }
    }
  }
}

static void emCommitStaticBatchChunk(
    Editor& ed,
    tool::render::EntityManager& emr,
    const em_detail::StaticBatchKey& bkey,
    const std::vector<EmBatchCand>& cands,
    const std::vector<std::size_t>& chunk,
    std::uint32_t chunkTris,
    std::size_t chunkVerts)
{
  bool anyUv = false;
  for (const std::size_t ci : chunk) {
    if (cands[ci].src->uv.size() == cands[ci].src->pos.size() * 2) { anyUv = true; break; }
  }
  auto merged = std::make_unique<tool::Mesh>();
  merged->pos.reserve(chunkVerts); merged->normal.reserve(chunkVerts);
  if (anyUv) merged->uv.reserve(chunkVerts * 2);
  merged->idx.reserve(static_cast<std::size_t>(chunkTris) * 3);
  for (const std::size_t ci : chunk) {
    const EmBatchCand& c = cands[ci];
    tool::Mesh tmp = *c.src;
    tool::assets::bakeTransform(tmp, tool::render::toMat4(c.world));
    const tool::u32 base = static_cast<tool::u32>(merged->pos.size());
    merged->pos.insert(merged->pos.end(), tmp.pos.begin(), tmp.pos.end());
    merged->normal.insert(merged->normal.end(), tmp.normal.begin(), tmp.normal.end());
    if (anyUv) {
      if (tmp.uv.size() == tmp.pos.size() * 2) merged->uv.insert(merged->uv.end(), tmp.uv.begin(), tmp.uv.end());
      else merged->uv.resize(merged->uv.size() + tmp.pos.size() * 2, 0.f);
    }
    for (const tool::u32 iv : tmp.idx) if (iv < tmp.pos.size()) merged->idx.push_back(base + iv);
  }
  if (merged->pos.empty() || merged->idx.size() < 3) return;
  const tool::render::EmMeshId bMeshId = emr.registerMesh(*merged, false);
  if (bMeshId == tool::render::kEmNone) return;
  tool::render::EntityManager::ProxyDesc bd;
  bd.mesh = bMeshId; bd.material = bkey.matId; bd.world = tool::Mat4::identity();
  bd.params = bkey.params; bd.flags = bkey.flags; bd.owner = 0;
  const tool::render::ProxyHandle bh = emr.add(bd);
  if (bh.isNull()) { emr.releaseMesh(bMeshId); return; }
  ++ed.emSync_.added;
  emr.forgetMeshSource(*merged);
  ed.emStaticBatches_.push_back({nullptr, bMeshId, bh});
  for (const std::size_t ci : chunk) {
    const EmBatchCand& c = cands[ci];
    const tool::render::EmMeshId oldMesh = emr.meshOf(c.ph);
    if (emr.remove(c.ph)) {
      ++ed.emSync_.removed;
      if (oldMesh != tool::render::kEmNone && emr.mesh(oldMesh).refs == 0) emr.releaseMesh(oldMesh);
    }
    if (c.partSlot < 0) ed.emEntry_[c.entityIdx].h = tool::kNullHandle;
    else ed.emMultiParts_[c.entityIdx][static_cast<std::size_t>(c.partSlot)] = tool::kNullHandle;
    if (ed.emEntry_[c.entityIdx].state != 4) {
      ed.emEntry_[c.entityIdx].state = 4;
      ed.emStaticMembers_.push_back(c.entityIdx);
    }
  }
}

static void emRebuildStaticBatches(
    Editor& ed,
    const tool::World& cw,
    tool::render::EntityManager& emr,
    std::size_t mvCount,
    Editor::MaterialMemo& memo,
    EmApplyTimers& timers,
    std::vector<EmSubPartSpec>& extraSpecs,
    bool& staticBatchDirty,
    bool& listsDirty)
{
  for (auto& b : ed.emStaticBatches_) {
    if (!b.h.isNull() && emr.remove(b.h)) ++ed.emSync_.removed;
    if (b.meshId != tool::render::kEmNone) emr.releaseMesh(b.meshId);
    else if (b.mesh) emr.forgetMeshSource(*b.mesh);
  }
  ed.emStaticBatches_.clear();
  for (const std::uint32_t mi : ed.emStaticMembers_) {
    if (mi < ed.emEntry_.size() && ed.emEntry_[mi].state == 4 && cw.aliveIndex(mi) && !cw.dormantAt(mi) &&
        cw.hasByIndex<Transform>(mi) && cw.hasByIndex<MeshRenderer>(mi)) {
      ed.emEntry_[mi].state = 0;
      emApplyWorkEntity(ed, cw, emr, mi, false, mvCount, memo, timers, extraSpecs, staticBatchDirty, listsDirty);
    }
  }
  ed.emStaticMembers_.clear();
  std::vector<EmBatchCand> cands;
  emCollectBatchCands(ed, cw, emr, cands);
  if (cands.size() >= 16) {
    std::unordered_map<em_detail::StaticBatchKey, std::vector<std::size_t>, em_detail::StaticBatchKeyHash> buckets;
    buckets.reserve(cands.size() / 4 + 8);
    for (std::size_t ci = 0; ci < cands.size(); ++ci) buckets[cands[ci].key].push_back(ci);
    std::vector<std::size_t> chunk;
    for (const auto& [bkey, list] : buckets) {
      if (list.size() < 2) continue;
      std::size_t pos = 0;
      while (pos < list.size()) {
        chunk.clear();
        std::uint32_t chunkTris = 0;
        std::size_t chunkVerts = 0;
        while (pos < list.size()) {
          const EmBatchCand& c = cands[list[pos]];
          if (!chunk.empty() && (chunkTris + c.tris > 48000u || chunkVerts + c.src->pos.size() > 0x7FFFFFFFu)) break;
          chunkTris += c.tris; chunkVerts += c.src->pos.size();
          chunk.push_back(list[pos]); ++pos;
        }
        if (chunk.size() >= 2) emCommitStaticBatchChunk(ed, emr, bkey, cands, chunk, chunkTris, chunkVerts);
      }
    }
    for (const std::uint32_t mi : ed.emStaticMembers_) {
      if (auto mp = ed.emMultiParts_.find(mi); mp != ed.emMultiParts_.end()) {
        auto& vec = mp->second;
        vec.erase(std::remove_if(vec.begin(), vec.end(), [](const tool::render::ProxyHandle h) { return h.isNull(); }), vec.end());
        if (vec.empty()) ed.emMultiParts_.erase(mp);
      }
    }
  }
  emr.compactGroups();
  ed.emStaticDirty_ = false;
}

static void emSyncSingleVoxelChunk(
    Editor& ed,
    const tool::World& cw,
    tool::render::EntityManager& emr,
    std::uint32_t i,
    const VoxelChunk& vc)
{
  const tool::Entity ce{i, cw.generationAt(i)};
  const tool::Mat4 wm = ed.worldMat(ce);
  const float s = vc.cell * kChunkSize;
  ChunkNeighbors nb{};
  if (s > 0.f) {
    const int gx = static_cast<int>(std::lround(wm.m[3][0] / s)), gy = static_cast<int>(std::lround(wm.m[3][1] / s)), gz = static_cast<int>(std::lround(wm.m[3][2] / s));
    auto neighborAt = [&](int dx, int dy, int dz) -> const VoxelChunk* {
      auto it = ed.emScratch_.grid.find({gx + dx, gy + dy, gz + dz});
      return it == ed.emScratch_.grid.end() ? nullptr : it->second;
    };
    nb = {neighborAt(1, 0, 0), neighborAt(-1, 0, 0), neighborAt(0, 1, 0), neighborAt(0, -1, 0), neighborAt(0, 0, 1), neighborAt(0, 0, -1)};
  }
  ChunkMeshes& cm = ed.chunkMeshesOf(ce, vc, nb);
  const std::uint64_t chunkSig = cm.stamp ^ em_detail::hashBytes(vc.palette, sizeof vc.palette);
  const std::uint32_t lid = ed.entityRenderLayer(ce) & 63u;
  const std::uint32_t reflBits = ed.projSettings.renderLayers.reflectionBitsOf(lid);
  const std::uint32_t lkey = lid | (reflBits << 8);
  const bool affine = tool::render::isAffineFinite(wm);
  const tool::render::Mat34 m34 = affine ? tool::render::toMat34(wm) : tool::render::Mat34{};
  EmChunkEntry& en = ed.emChunks_[i];
  if (en.gen != ce.generation) {
    for (auto& h : en.h) if (!h.isNull()) { emr.remove(h); h = tool::kNullHandle; ++ed.emSync_.removed; }
    en = EmChunkEntry{}; en.gen = ce.generation;
  }
  en.seen = ed.emChunkSeenStamp_;
  if (en.hasWorld && en.sig == chunkSig && en.layer == lkey && affine) {
    if (!(en.world == m34)) {
      for (int t = 1; t < kBlockTypes; ++t) if (emr.alive(en.h[t]) && emr.setWorld34(en.h[t], m34, ed.emTeleport_)) ++ed.emSync_.moved;
      en.world = m34;
    }
    return;
  }
  for (int t = 1; t < kBlockTypes; ++t) {
    const tool::Mesh& m = cm.byType[t];
    const tool::render::EmMeshId meshId = (m.idx.empty() || !affine) ? tool::render::kEmNone : emr.registerMesh(m);
    if (meshId == tool::render::kEmNone) {
      if (!en.h[t].isNull()) { emr.remove(en.h[t]); en.h[t] = tool::kNullHandle; ++ed.emSync_.removed; }
      continue;
    }
    const tool::Material mat{{vc.palette[t][0], vc.palette[t][1], vc.palette[t][2]}, 0.8f, 0.f, true, true};
    const tool::render::EmMaterialId matId = emr.registerMaterial(tool::render::makeMaterialKey(mat));
    tool::render::ProxyParams params = tool::render::makeProxyParams(mat);
    tool::render::setProxyReflectionBits(params, reflBits);
    const std::uint32_t flags = tool::render::kProxyVisible | tool::render::kProxyCastShadow | tool::render::kProxyStatic | (lid << 8);
    if (emr.alive(en.h[t])) {
      emr.setMeshMaterial(en.h[t], meshId, matId); emr.setParams(en.h[t], params, flags); emr.setWorld34(en.h[t], m34, ed.emTeleport_); ++ed.emSync_.refreshed;
    } else {
      tool::render::EntityManager::ProxyDesc d;
      d.mesh = meshId; d.material = matId; d.world = wm; d.params = params; d.flags = flags;
      d.owner = (static_cast<std::uint64_t>(ce.generation) << 32) | i;
      en.h[t] = emr.add(d); ++ed.emSync_.added;
    }
  }
  en.sig = chunkSig; en.layer = lkey; en.world = m34; en.hasWorld = affine;
}

static void emSyncVoxelChunks(Editor& ed, const tool::World& cw, tool::render::EntityManager& emr) {
  const auto cv = cw.denseView<VoxelChunk>();
  if (cv.n == 0 && ed.emChunks_.empty()) return;
  auto& grid = ed.emScratch_.grid;
  grid.clear();
  grid.reserve(cv.n);
  for (std::size_t p = 0; p < cv.n; ++p) {
    const std::uint32_t i = cv.idx[p];
    if (!cw.aliveIndex(i) || cw.dormantAt(i) || cw.hasByIndex<Inactive>(i) || !cw.hasByIndex<Transform>(i)) continue;
    const VoxelChunk& vc = cv.data[p];
    const tool::Mat4 wm = ed.worldMat(tool::Entity{i, cw.generationAt(i)});
    const float s = vc.cell * kChunkSize;
    if (s <= 0.f) continue;
    const float px = wm.m[3][0] / s, py = wm.m[3][1] / s, pz = wm.m[3][2] / s;
    const int gx = static_cast<int>(std::lround(px)), gy = static_cast<int>(std::lround(py)), gz = static_cast<int>(std::lround(pz));
    if (std::fabs(px - gx) < 1e-3f && std::fabs(py - gy) < 1e-3f && std::fabs(pz - gz) < 1e-3f) grid[{gx, gy, gz}] = &vc;
  }
  if (++ed.emChunkSeenStamp_ == 0) { for (auto& kv : ed.emChunks_) kv.second.seen = 0; ed.emChunkSeenStamp_ = 1; }
  for (std::size_t p = 0; p < cv.n; ++p) {
    const std::uint32_t i = cv.idx[p];
    if (!cw.aliveIndex(i) || cw.dormantAt(i) || cw.hasByIndex<Inactive>(i) || !cw.hasByIndex<Transform>(i)) continue;
    emSyncSingleVoxelChunk(ed, cw, emr, i, cv.data[p]);
  }
  for (auto it = ed.emChunks_.begin(); it != ed.emChunks_.end(); ) {
    if (it->second.seen != ed.emChunkSeenStamp_) {
      for (auto& h : it->second.h) if (!h.isNull()) { emr.remove(h); ++ed.emSync_.removed; }
      it = ed.emChunks_.erase(it);
    } else {
      ++it;
    }
  }
  grid.clear();
}

static void emRebuildCpuLists(Editor& ed) {
  const bool buildCpuShadows = !ed.gpu.entityManagerShadowsSupported();
  ed.emCpuList_.clear();
  ed.emShadowList_.clear();
  const std::uint32_t selIdx = ed.selected.index, selGen = ed.selected.generation;
  for (std::size_t i = 0; i < ed.emEntry_.size(); ++i) {
    const EmEntry& en = ed.emEntry_[i];
    if (en.state == 2 || (en.state == 4 && i == selIdx && en.gen == selGen)) ed.emCpuList_.push_back(tool::Entity{static_cast<std::uint32_t>(i), en.gen});
    else if (buildCpuShadows && (en.state == 1 || en.state == 4) && en.casts) ed.emShadowList_.push_back(tool::Entity{static_cast<std::uint32_t>(i), en.gen});
  }
}

static void emRunApplyPass(
    Editor& ed,
    const tool::World& cw,
    tool::render::EntityManager& emr,
    std::size_t mvCount,
    const std::vector<std::uint32_t>& gone,
    bool& staticBatchDirty,
    bool& listsDirty,
    EmApplyTimers& timers)
{
  emRemoveGoneEntities(ed, cw, emr, gone, staticBatchDirty, listsDirty);
  Editor::MaterialMemo memo;
  std::vector<EmSubPartSpec> extraSpecs;
  if (ed.emEntry_.empty() && mvCount > 0) emr.reserve(emr.size() + mvCount);
  for (const EmSyncWork& wk : ed.emScratch_.work) {
    const std::uint32_t i = wk.idx;
    if (wk.kind == 2) {
      EmEntry& en2 = ed.emEntry_[i];
      if (en2.state == 1) {
        if (emr.setWorld34(en2.h, wk.m, ed.emTeleport_)) ++ed.emSync_.moved;
        if (auto mp = ed.emMultiParts_.find(i); mp != ed.emMultiParts_.end()) {
          for (const auto eh : mp->second) emr.setWorld34(eh, wk.m, ed.emTeleport_);
        }
        if (const auto* mrp = cw.getByIndex<MeshRenderer>(i); mrp && mrp->shape == 3 && mrp->node >= 0) staticBatchDirty = true;
      }
      continue;
    }
    emApplyWorkEntity(ed, cw, emr, i, wk.kind == 3, mvCount, memo, timers, extraSpecs, staticBatchDirty, listsDirty);
  }
  ed.emPrevSelected_ = ed.selected;
}

struct EmScanMode {
  bool incremental = false;
  bool mrDirty = false;
  bool texArrived = false;
  bool matChanged = false;
  bool reflChanged = false;
};

static EmScanMode emPrepareScanMode(
    Editor& ed,
    const tool::World& cw,
    tool::render::EntityManager& emr,
    const std::array<std::uint64_t, 13>& key,
    bool first,
    bool assetsChanged,
    std::size_t mvCount,
    const std::uint32_t* mvIdx)
{
  EmScanMode mode;
  mode.reflChanged = ed.emKeyValid_ && key[9] != ed.emKey_[9];
  mode.texArrived = ed.emKeyValid_ && key[12] != ed.emKey_[12];
  mode.matChanged = ed.emKeyValid_ && key[7] != ed.emKey_[7];
  mode.incremental = !first && ed.emKeyValid_ && !assetsChanged && !ed.wmDirtyAll_ &&
                     !mode.reflChanged && !mode.texArrived && !mode.matChanged;
  bool bulkFallback = false;
  ed.emCandScratch_.clear();
  if (mode.incremental) {
    const bool ok = emCollectCandidates(ed, cw);
    const std::size_t maxCand = std::max<std::size_t>(65536, cw.storageCount<MeshRenderer>() / 4);
    if (!ok || ed.emCandScratch_.size() > maxCand) { mode.incremental = false; bulkFallback = !ok; }
  }
  mode.mrDirty = !mode.incremental && (bulkFallback || first || !ed.emKeyValid_ || mode.reflChanged || mode.texArrived ||
      key[0] != ed.emKey_[0] || key[1] != ed.emKey_[1] || key[4] != ed.emKey_[4] ||
      key[6] != ed.emKey_[6] || key[7] != ed.emKey_[7] || key[8] != ed.emKey_[8]);
  if (!mode.incremental) {
    std::uint32_t maxIdx = 0;
    for (std::size_t p = 0; p < mvCount; ++p) maxIdx = std::max(maxIdx, mvIdx[p]);
    if (mvCount > 0 && ed.emEntry_.size() <= maxIdx) ed.emEntry_.resize(static_cast<std::size_t>(maxIdx) + 1);
    if (first || assetsChanged) emr.reserve(mvCount);
    if (++ed.emSeenStamp_ == 0) { for (EmEntry& en : ed.emEntry_) en.seen = 0; ed.emSeenStamp_ = 1; }
  }
  return mode;
}

};  // struct Editor::EmSyncDetail

void Editor::emSyncScene() {
  const auto t0 = EmSyncDetail::EmClock::now();
  const tool::World& cw = std::as_const(scene.world());
  rebuildSssProfileTable();
  const bool cacheWasActive = renderWorldMatCacheActive_;
  renderWorldMatCacheActive_ = true;
  beginWorldMatFrame();
  struct Restore { bool& flag; bool was; ~Restore() { flag = was; } } restore{renderWorldMatCacheActive_, cacheWasActive};

  const bool first = !emStore_;
  if (first) EmSyncDetail::emInitOrResetStore(*this, false);
  const auto key = EmSyncDetail::emBuildSyncKey(*this, cw, EmSyncDetail::emMeshSignature(*this));
  if (emKeyValid_ && key == emKey_ && !(emStaticDirty_ && !emDeferStaticBatch)) { syncGrassToEm(); return; }
  const bool assetsChanged = emKeyValid_ && (key[6] != emKey_[6] || key[8] != emKey_[8]);
  if (assetsChanged) EmSyncDetail::emInitOrResetStore(*this, true);
  tool::render::EntityManager& emr = *emStore_;
  matRoot_ = project.root.string();

  const std::uint64_t mark = scene.world().changeMark();
  const auto mv = cw.denseView<MeshRenderer>();
  const EmSyncDetail::EmScanMode mode = EmSyncDetail::emPrepareScanMode(*this, cw, emr, key, first, assetsChanged, mv.n, mv.idx);

  const auto tScan0 = EmSyncDetail::EmClock::now();
  EmSyncDetail::emMarkTime("em:pre", t0);
  if (mode.mrDirty) ++emSync_.mrDirtySyncs;
  if (mode.incremental) { ++emSync_.incSyncs; emSync_.candidates += emCandScratch_.size(); } else ++emSync_.fullSyncs;

  const EmSyncDetail::EmClassifyCfg cfg{mode.incremental, mode.texArrived || mode.matChanged,
      mode.incremental || wmDirtyAll_ || !emKeyValid_ || key[2] != emKey_[2] || key[3] != emKey_[3], selected.index, selected.generation};
  std::vector<std::uint32_t> gone;
  bool listsDirty = first || assetsChanged;
  EmSyncDetail::emScanEntities(*this, cw, emr, cfg, mode.mrDirty, emSeenStamp_, gone, listsDirty);

  const auto tApply0 = EmSyncDetail::EmClock::now();
  EmSyncDetail::emMarkTime("em:scan", tScan0);
  { const double ms = std::chrono::duration<double, std::milli>(tApply0 - tScan0).count(); emSync_.scanMs += ms; if (!mode.mrDirty) { emSync_.cleanScanMs += ms; ++emSync_.cleanSyncs; } }

  bool staticBatchDirty = emStaticDirty_ || first || assetsChanged || mode.reflChanged || mode.mrDirty;
  EmSyncDetail::EmApplyTimers timers{};
  EmSyncDetail::emRunApplyPass(*this, cw, emr, mv.n, gone, staticBatchDirty, listsDirty, timers);
  EmSyncDetail::emMarkTime("em:apply", tApply0);
  for (auto [n, v] : {std::pair{"em:model", timers.msModel}, {"em:tex", timers.msTex}, {"em:register", timers.msReg}, {"em:material", timers.msMat}}) {
    if (v > 0.5) tool::passCpuLog().add(n, v);
  }

  const auto tBatch0 = EmSyncDetail::EmClock::now();
  if (staticBatchDirty) {
    if (emDeferStaticBatch && !first && !assetsChanged) emStaticDirty_ = true;
    else {
      Editor::MaterialMemo batchMemo;
      std::vector<EmSyncDetail::EmSubPartSpec> batchExtra;
      EmSyncDetail::emRebuildStaticBatches(*this, cw, emr, mv.n, batchMemo, timers, batchExtra, staticBatchDirty, listsDirty);
    }
  }
  EmSyncDetail::emMarkTime("em:static batch", tBatch0);
  const auto tPost0 = EmSyncDetail::EmClock::now();
  { const double ms = std::chrono::duration<double, std::milli>(EmSyncDetail::EmClock::now() - tApply0).count(); emSync_.applyMs += ms; if (!mode.mrDirty) emSync_.cleanApplyMs += ms; }

  const bool chunksDirty = first || assetsChanged || mode.reflChanged || !emKeyValid_ ||
      key[11] != emKey_[11] || key[0] != emKey_[0] || key[2] != emKey_[2] || key[3] != emKey_[3] || key[4] != emKey_[4];
  if (chunksDirty) EmSyncDetail::emSyncVoxelChunks(*this, cw, emr);
  if (listsDirty) EmSyncDetail::emRebuildCpuLists(*this);

  for (const std::uint32_t d : wmDirty_) if (d < wmDirtyFlag_.size()) wmDirtyFlag_[d] = 0;
  wmDirty_.clear(); wmDirtyAll_ = false;
  emChangeMark_ = mark; emKey_ = key; emKeyValid_ = true;
  syncGrassToEm();
  ++emSync_.syncs;
  EmSyncDetail::emMarkTime("em:post", tPost0);
  emSync_.lastMs = std::chrono::duration<double, std::milli>(EmSyncDetail::EmClock::now() - t0).count();
  emSync_.totalMs += emSync_.lastMs;
}

} // namespace editor
