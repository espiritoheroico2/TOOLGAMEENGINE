// ToolEngine Editor - sincronizacao do Entity Manager (docs/planos/40_ENTITY_MANAGER.md, EM2).
//
// O Entity Manager (tool::render::EntityManager, engine/render) e o dono das instancias de malha opacas da cena. Este arquivo e a ponte
// do editor: registra, atualiza e remove proxies a partir dos componentes MeshRenderer/Transform/Parent, SO do que mudou.
//
// Como detecta mudanca (sem varrer a cena a cada quadro):
//   1. Chave de VERSOES (World::epochOf de Transform/Parent/MeshRenderer/Inactive + estrutural + selecao + assets): igual a da ultima
//      sincronizacao = nada a fazer (O(1)). E o caso da cena parada.
//   2. Mudou algo: uma passada PARALELA sobre o vetor denso de MeshRenderer compara, por entidade, (a) a matriz de mundo do cache do editor
//      com a do proxy (cobre Transform e hierarquia) e, so se o MeshRenderer pode ter mudado, (b) um hash dos bytes dele. Quem diferiu
//      vira trabalho para a passada serial, que registra malha/material e chama add/setWorld/setParams/remove no Entity Manager.
//   3. Quem o EM nao cobre fica numa lista da CPU (emCpuList_): translucidos, emissivos, o objeto selecionado (destaque), nos de modelo com
//      varias partes e malhas que nao carregaram. Quem projeta sombra tambem entra em emShadowList_ (a sombra segue pela CPU ate o EM3).
//   Custo: parado = 0; mover K objetos = uma passada paralela de N comparacoes de matriz + K atualizacoes; editar o MeshRenderer de qualquer
//   objeto = uma passada paralela de N hashes (so no quadro da edicao).
#pragma once
#include "dev_flags.hpp"
#include "editor_state.hpp"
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
inline void Editor::updateRegionStreaming(const tool::Vec3& focusPos) {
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
                            (static_cast<std::uint64_t>(std::lround(loadR)) << 12) ^ (static_cast<std::uint64_t>(std::lround(unloadR)) << 22);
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
inline bool Editor::emWantedByUser() {
  if (devFlags().emOff) return false;
  const auto dv = std::as_const(scene.world()).denseView<EntityManagerTag>();
  return dv.n == 0 || dv.data[0].gpuDriven;
}

// Descarta o Entity Manager e todo o estado de sincronizacao (nova cena, nova GPU): a proxima sincronizacao recria tudo.
inline void Editor::emReset() {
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

inline void Editor::emSyncScene() {
  using Clock = std::chrono::steady_clock;
  const auto t0 = Clock::now();
  const tool::World& cw = std::as_const(scene.world());
  rebuildSssProfileTable();
  // O cache de matrizes mundiais precisa estar valido e ativo (renderScene ja o prepara; o autoteste chama direto).
  const bool cacheWasActive = renderWorldMatCacheActive_;
  renderWorldMatCacheActive_ = true;
  beginWorldMatFrame();   // idempotente: so reconstroi se Transform/Parent/estrutura mudaram
  struct Restore { bool& flag; bool was; ~Restore() { flag = was; } } restore{renderWorldMatCacheActive_, cacheWasActive};

  // Assinatura das malhas internas (a revisao de uma delas mudou: os proxies que a usam precisam registrar de novo).
  std::uint64_t meshSig = 1469598103934665603ull;
  for (const tool::Mesh* m : {&cube, &sphere, &plane, &cylinder, &cone, &capsule, &wheel, &triPrism, &hexPrism}) {
    meshSig = (meshSig ^ m->revision) * 1099511628211ull; meshSig = (meshSig ^ m->pos.size()) * 1099511628211ull; meshSig = (meshSig ^ m->idx.size()) * 1099511628211ull;
  }
  const bool first = !emStore_;
  if (first) {
    emStore_ = std::make_unique<tool::render::EntityManager>();
    emStore_->setAsyncLods(true);   // LODs simplificados em segundo plano: abrir a cena nao trava o 1o quadro
    emEntry_.clear(); emChunks_.clear(); emCpuList_.clear(); emShadowList_.clear(); emPrevSelected_ = {};
    emStaticBatches_.clear(); emStaticMembers_.clear(); emStaticDirty_ = true;
  }
  const std::array<std::uint64_t, 13> key = {cw.structuralEpoch(), cw.epochOf<MeshRenderer>() ^ (cw.epochOf<RenderLayerComp>() * 1099511628211ull) ^ (cw.epochOf<PlanarMirrorComp>() * 0x9E3779B97F4A7C15ull) ^ (cw.epochOf<MeshImportFix>() * 0xBF58476D1CE4E5B9ull) ^ (cw.epochOf<SssLocalComp>() * 0xD6E8FEB86659FD93ull), cw.epochOf<Transform>(), cw.epochOf<Parent>(), cw.epochOf<Inactive>(),
                                             (static_cast<std::uint64_t>(selected.index) << 32) | selected.generation, lib.serial(), materials.serial() ^ (shaderBakeCache.serial() * 0x9E3779B97F4A7C15ull),
                                             meshSig ^ (static_cast<std::uint64_t>(lib.meshCount()) << 48), projSettings.renderLayers.reflectionSignature() ^ sssTableSig_, cw.storageCount<Transform>(), cw.epochOf<VoxelChunk>(), lib.textureArrivals()};
  if (emKeyValid_ && key == emKey_ && !(emStaticDirty_ && !emDeferStaticBatch)) { syncGrassToEm(); return; }   // cena parada: custo O(1)
  // Os ponteiros de malha/textura guardados nos proxies ficam velhos se um asset saiu do cache ou uma malha interna mudou: recomeca limpo.
  const bool assetsChanged = emKeyValid_ && (key[6] != emKey_[6] || key[8] != emKey_[8]);
  if (assetsChanged) {
    if (emStore_) {
      for (auto& b : emStaticBatches_) {
        if (!b.h.isNull()) emStore_->remove(b.h);
        if (b.meshId != tool::render::kEmNone) emStore_->releaseMesh(b.meshId);
        else if (b.mesh) emStore_->forgetMeshSource(*b.mesh);
      }
    }
    emStaticBatches_.clear(); emStaticMembers_.clear(); emStaticDirty_ = true;
    emStore_ = std::make_unique<tool::render::EntityManager>();
    emStore_->setAsyncLods(true);   // LODs simplificados em segundo plano: abrir a cena nao trava o 1o quadro
    emEntry_.clear(); emMultiParts_.clear(); emChunks_.clear(); emGrass_.clear(); emGrassStoreUid_ = 0; emCpuList_.clear(); emShadowList_.clear();
  }
  tool::render::EntityManager& emr = *emStore_;
  matRoot_ = project.root.string();

  // ---- Modo da sincronizacao: INCREMENTAL (so candidatos) ou COMPLETA (varredura de tudo, como antes) ----
  // Incremental = o caso normal com a cena grande e quase parada: os candidatos vem do rastreio por entidade do World (MeshRenderer,
  // Inactive, criar/destruir/dormencia) e da lista de matrizes que mudaram no cache de matrizes (Transform e hierarquia, ja com os
  // descendentes). Completa = primeira vez, assets mudaram, matrizes reconstruidas por inteiro, ou escrita em massa/cursor velho.
  tool::World& wmut = scene.world();
  const std::uint64_t mark = wmut.changeMark();   // carimbo ANTES de olhar: o que mudar depois entra na proxima sincronizacao
  // Trocar os bits de reflexo de uma camada (key[9]) vale para todos os objetos dela: sincronizacao completa.
  const bool reflChanged = emKeyValid_ && key[9] != emKey_[9];
  const bool texArrived = emKeyValid_ && key[12] != emKey_[12];   // textura chegou do segundo plano: refaz os materiais (completa)
  const bool matChanged = emKeyValid_ && key[7] != emKey_[7];     // material ou shader bake mudou: reler materiais sem recriar EntityManager
  bool incremental = !first && emKeyValid_ && !assetsChanged && !wmDirtyAll_ && !reflChanged && !texArrived && !matChanged;
  bool bulkFallback = false;                      // consulta de mudanca nao enumeravel (escrita em massa / cursor velho): hash completo do MeshRenderer
  emCandScratch_.clear();
  if (incremental) {
    if (++emCandStamp_ == 0) { for (EmEntry& en : emEntry_) en.cand = 0; emCandStamp_ = 1; }
    const auto addCand = [&](std::uint32_t i, std::uint8_t mrFlag) {
      if (i >= emEntry_.size()) emEntry_.resize(static_cast<std::size_t>(i) + 1 + (i >> 2));
      EmEntry& en = emEntry_[i];
      if (en.cand != emCandStamp_) { en.cand = emCandStamp_; en.candMr = mrFlag; emCandScratch_.push_back(i); }
      else en.candMr |= mrFlag;
    };
    const bool ok = cw.changedSince<MeshRenderer>(emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                    cw.changedSince<RenderLayerComp>(emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                    cw.changedSince<PlanarMirrorComp>(emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                    cw.changedSince<MeshImportFix>(emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                    cw.changedSince<SssLocalComp>(emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                    cw.changedSince<Inactive>(emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); }) &&
                    cw.entitiesChangedSince(emChangeMark_, [&](std::uint32_t i) { addCand(i, 1); });
    if (ok) for (const std::uint32_t d : wmDirty_) addCand(d, 0);
    const std::size_t maxCand = std::max<std::size_t>(65536, cw.storageCount<MeshRenderer>() / 4);
    if (!ok || emCandScratch_.size() > maxCand) { incremental = false; bulkFallback = !ok; }
  }
  // O que invalida o MeshRenderer de TODOS (so no modo completo): versao dele, estrutura, Inactive, assets.
  const bool mrDirty = !incremental && (bulkFallback || first || !emKeyValid_ || reflChanged || texArrived || key[0] != emKey_[0] || key[1] != emKey_[1] || key[4] != emKey_[4] ||
                                        key[6] != emKey_[6] || key[7] != emKey_[7] || key[8] != emKey_[8]);

  const auto mv = cw.denseView<MeshRenderer>();
  std::uint32_t maxIdx = 0;
  if (!incremental) {
    for (std::size_t p = 0; p < mv.n; ++p) maxIdx = std::max(maxIdx, mv.idx[p]);
    if (mv.n > 0 && emEntry_.size() <= maxIdx) emEntry_.resize(static_cast<std::size_t>(maxIdx) + 1);
    if (first || assetsChanged) emr.reserve(mv.n);
    if (++emSeenStamp_ == 0) { for (EmEntry& en : emEntry_) en.seen = 0; emSeenStamp_ = 1; }
  }
  const std::uint32_t stamp = emSeenStamp_;

  const auto tScan0 = Clock::now();
  auto emMark = [](const char* n, Clock::time_point a) { tool::passCpuLog().add(n, std::chrono::duration<double, std::milli>(Clock::now() - a).count()); };   // spikes.log
  emMark("em:pre", t0);
  if (mrDirty) ++emSync_.mrDirtySyncs;
  if (incremental) { ++emSync_.incSyncs; emSync_.candidates += emCandScratch_.size(); } else ++emSync_.fullSyncs;
  // ---- Passo 1: quem precisa de trabalho? kind 1 = reclassificar/registrar, 2 = so a matriz ----
  using Work = EmSyncWork;   // m: matriz nova (kind 2), ja calculada na passada
  // Vetores REUSADOS entre quadros (a capacidade fica): alocar e liberar ~1 MB por sincronizacao custava mais do que a propria passada
  // (faltas de pagina). `local` e um por thread; `emScratch_.work` junta tudo em ordem de termino.
  auto& work = emScratch_.work;
  work.clear();
  std::mutex mu;
  const std::uint32_t selIdx = selected.index, selGen = selected.generation;
  // Classifica UMA entidade (usada pelas duas formas de passada): precisa de reclassificacao (kind 1) ou so da matriz (kind 2)?
  // mrCheck = o MeshRenderer pode ter mudado (compara o hash dos bytes com o do proxy).
  // Assinatura da camada de um objeto: id + bits de reflexo. Trocar os bits de reflexo da camada re-classifica os proxies dela.
  const auto layerSig = [&](tool::Entity e) -> std::uint64_t {
    const std::uint32_t lid = entityRenderLayer(e);
    return (static_cast<std::uint64_t>(lid) | (static_cast<std::uint64_t>(projSettings.renderLayers.reflectionBitsOf(lid)) << 8)) * 1099511628211ull;
  };
  const auto mrSigOf = [&](std::uint32_t i, std::uint32_t gen, const MeshRenderer& mr) -> std::uint64_t {
    std::uint64_t h = em_detail::hashBytes(&mr, sizeof(MeshRenderer)) ^ layerSig(tool::Entity{i, gen});
    if (cw.hasByIndex<PlanarMirrorComp>(i)) h ^= 0x517CC1B727220A95ull;
    if (const auto* fx = cw.getByIndex<MeshImportFix>(i)) h ^= em_detail::hashBytes(fx, sizeof(MeshImportFix)) * 0x9E3779B97F4A7C15ull;
    tool::Material::LocalSss ls{};
    if (fillLocalSss(tool::Entity{i, gen}, mr, ls)) {
      const tool::SssProfileGPU gp = ls.toGpu();
      h ^= em_detail::hashBytes(&gp, sizeof(gp)) * 0x3C6EF372FE94F82Bull;
      const tool::u8 slot = (i < sssSlotByEntity_.size()) ? sssSlotByEntity_[i] : 0u;
      h ^= static_cast<std::uint64_t>(slot) * 0x94D049BB133111EBull;
    }
    return h;
  };
  const bool forceMat = texArrived || matChanged;   // Asset/bake mudou fora do MeshRenderer: forca releitura dos materiais
  const auto classify = [&](std::uint32_t i, const MeshRenderer& mr, bool mrCheck, std::vector<Work>& out) {
    EmEntry& en = emEntry_[i];
    const std::uint32_t gen = cw.generationAt(i);
    const bool fresh = en.state == 0 || en.gen != gen;
    const bool selNow = i == selIdx && gen == selGen;
    const bool inactNow = cw.hasByIndex<Inactive>(i);                      // virou/deixou de ser inativo: muda de destino (estado 3)
    const bool mirrorNow = cw.hasByIndex<PlanarMirrorComp>(i);             // espelho planar fica na emCpuList_ (drawMirror) sem desligar o EM
    const bool mrChanged = mrCheck && (mrSigOf(i, gen, mr) != en.sigMr);
    if (fresh || forceMat || mrChanged || (inactNow != (en.state == 3)) || (mirrorNow && (en.state == 1 || en.state == 4))) { out.push_back({i, 1, {}}); return; }
    if (en.state == 4) {
      // No batcheado: selecao isolada nao desmonta o lote; so mudanca de Transform/Parent exige refazer.
      if (incremental || wmDirtyAll_ || !emKeyValid_ || key[2] != emKey_[2] || key[3] != emKey_[3]) out.push_back({i, 1, {}});
      return;
    }
    if (selNow != (en.sel != 0)) { out.push_back({i, 3, {}}); return; }
    if (en.state == 1) {   // proxy parado no MeshRenderer: a matriz de mundo mudou? (caminho quente: so 12 comparacoes de float, sem copiar)
      const std::uint32_t d = emr.denseIndex(en.h);
      if (d == tool::render::kEmNone) { out.push_back({i, 1, {}}); return; }
      const WorldMatSlot* sl = i < renderWorldMatCache_.size() ? &renderWorldMatCache_[i] : nullptr;
      tool::Mat4 wtmp;
      const tool::Mat4* wp;
      if (sl && sl->stamp == renderWorldMatStamp_ && sl->gen == gen) wp = &sl->m;
      else { wtmp = worldMat(tool::Entity{i, gen}); wp = &wtmp; }
      if (const auto* fx = cw.getByIndex<MeshImportFix>(i)) { wtmp = (*wp) * importFixMatrix(*fx); wp = &wtmp; }
      const tool::render::Mat34& cur = emr.worldAt(d);
      bool same = true;
      for (int c = 0; c < 4; ++c) same = same && wp->m[c][0] == cur.c[c][0] && wp->m[c][1] == cur.c[c][1] && wp->m[c][2] == cur.c[c][2];
      if (!same) {   // mudou (ou tem NaN): so agora paga a checagem de afinidade e a copia
        if (!tool::render::isAffineFinite(*wp)) out.push_back({i, 1, {}});
        else out.push_back({i, 2, tool::render::toMat34(*wp)});
      }
    }
  };
  std::vector<std::uint32_t> gone;   // entradas com destino que sumiram (destruidas, perderam MeshRenderer/Transform, dormentes)
  if (incremental) {
    // Serial: so os candidatos (O(mudaram)). Quem nao existe mais (ou nao desenha) e removido.
    for (const std::uint32_t i : emCandScratch_) {
      EmEntry& en = emEntry_[i];
      const MeshRenderer* mrp = cw.getByIndex<MeshRenderer>(i);
      if (!mrp || !cw.aliveIndex(i) || cw.dormantAt(i) || !cw.hasByIndex<Transform>(i)) { if (en.state != 0) gone.push_back(i); continue; }
      classify(i, *mrp, en.candMr != 0, work);
    }
  } else {
    // Completa: passada PARALELA sobre o vetor denso de MeshRenderer. Abaixo de 4096 objetos roda na chamadora.
    const std::size_t scanGrain = mv.n < 4096 ? std::max<std::size_t>(mv.n, 1) : 1024;
    tool::parallelFor(mv.n, scanGrain, [&](std::size_t b, std::size_t e) {
      static thread_local std::vector<Work> local;
      local.clear();
      for (std::size_t p = b; p < e; ++p) {
        const std::uint32_t i = mv.idx[p];
        if (!cw.aliveIndex(i) || cw.dormantAt(i) || !cw.hasByIndex<Transform>(i)) continue;   // a lista de desenho da CPU tambem pula
        emEntry_[i].seen = stamp;                                                              // indices distintos: sem corrida
        classify(i, mv.data[p], mrDirty, local);
      }
      if (!local.empty()) { std::lock_guard<std::mutex> lk(mu); work.insert(work.end(), local.begin(), local.end()); }
    });
    // Quem sumiu: entradas com destino mas nao vistas nesta passada.
    for (std::size_t i = 0; i < emEntry_.size(); ++i) if (emEntry_[i].state != 0 && emEntry_[i].seen != stamp) gone.push_back(static_cast<std::uint32_t>(i));
  }
  bool listsDirty = first || assetsChanged;
  // O selecionado e o anterior atualizam sem desmontar emStaticBatches_: batcheados (state == 4) entram/saem so de emCpuList_.
  if (selected != emPrevSelected_) {
    for (const tool::Entity s : {selected, emPrevSelected_}) {
      if (cw.alive(s) && cw.hasByIndex<MeshRenderer>(s.index) && s.index < emEntry_.size()) {
        EmEntry& en = emEntry_[s.index];
        if (en.state == 4) {
          const std::uint8_t wantSel = (s == selected) ? 1 : 0;
          if (en.sel != wantSel) { en.sel = wantSel; listsDirty = true; }
        } else {
          work.push_back({s.index, 3, {}});
        }
      }
    }
  }

  const auto tApply0 = Clock::now();
  emMark("em:scan", tScan0);
  double msModel = 0, msTex = 0, msReg = 0, msMat = 0;   // spikes.log: onde a aplicacao pesa
  auto acc = [](double& m, Clock::time_point a) { m += std::chrono::duration<double, std::milli>(Clock::now() - a).count(); };
  { const double ms = std::chrono::duration<double, std::milli>(tApply0 - tScan0).count(); emSync_.scanMs += ms; if (!mrDirty) { emSync_.cleanScanMs += ms; ++emSync_.cleanSyncs; } }
  // ---- Passada 2 (serial): registra/atualiza/remove no Entity Manager ----
  bool staticBatchDirty = emStaticDirty_ || first || assetsChanged || reflChanged || mrDirty;
  for (std::uint32_t i : gone) {
    EmEntry& en = emEntry_[i];
    if (en.state == 4) staticBatchDirty = true;
    else if (en.state == 1) {
      if (const auto* mrp = cw.getByIndex<MeshRenderer>(i); mrp && mrp->shape == 3 && mrp->node >= 0) staticBatchDirty = true;
    }
    if (!en.h.isNull()) { emr.remove(en.h); ++emSync_.removed; }
    if (auto mp = emMultiParts_.find(static_cast<std::uint32_t>(i)); mp != emMultiParts_.end()) {
      for (const auto eh : mp->second) { emr.remove(eh); ++emSync_.removed; }
      emMultiParts_.erase(mp);
    }
    if (en.state == 2 || en.casts) listsDirty = true;
    en = EmEntry{};
  }
  MaterialMemo memo;
  struct SubPartSpec { tool::render::EmMeshId mesh = tool::render::kEmNone; tool::Material mat; };
  std::vector<SubPartSpec> extraSpecs;
  if (first && mv.n > 0) emr.reserve(emr.size() + mv.n);
  const auto applyWorkEntity = [&](std::uint32_t i, bool selOnly = false) {
    if (!cw.aliveIndex(i)) return;
    const tool::Entity e{i, cw.generationAt(i)};
    const MeshRenderer* mrp = cw.getByIndex<MeshRenderer>(i);
    if (!mrp || !cw.hasByIndex<Transform>(i)) return;
    const MeshRenderer& mr = *mrp;
    EmEntry& en = emEntry_[i];
    const tool::Mat4 w = worldMat(e);
    const auto* fx = cw.getByIndex<MeshImportFix>(i);
    const tool::Mat4 emW = fx ? drawMat(e) : w;
    const bool oddFlip = fx && (fx->flip[0] * fx->flip[1] * fx->flip[2] < 0.f);
    if (en.gen != e.generation) {
      if (!en.h.isNull()) { emr.remove(en.h); en.h = tool::kNullHandle; }
      if (auto mp = emMultiParts_.find(i); mp != emMultiParts_.end()) {
        for (const auto eh : mp->second) emr.remove(eh);
        emMultiParts_.erase(mp);
      }
    }   // indice reaproveitado por outra entidade
    const std::uint8_t oldState = en.state; const std::uint8_t oldCasts = en.casts;
    std::uint8_t state = 2;
    tool::Material mat;
    tool::render::EmMeshId meshId = tool::render::kEmNone;
    extraSpecs.clear();
    if (cw.has<Inactive>(e)) state = 3;                              // inativo: nem o EM nem a CPU desenham
    // Selecionado ou espelho planar: a CPU desenha. Objetos com SSS/SSP local permanecem GPU-driven no EntityManager!
    else if (e == selected || cw.hasByIndex<PlanarMirrorComp>(i) || isSkinned(e)) state = 2;   // skinning muda a malha todo quadro: so a CPU acompanha
    else if (mr.shape == 3 && mr.node >= 0) {
      // No de modelo 3D importado (1 ou N materiais/submeshes do Blender): envia TODOS os submeshes opacos direto ao EntityManager GPU!
      auto tm = Clock::now(); const auto* lm = lib.model(mr.modelPath()); acc(msModel, tm);
      if (lm && static_cast<std::size_t>(mr.node) < lm->data.nodes.size() && !cw.hasByIndex<PartOverrides>(i) && tool::render::isAffineFinite(emW)) {
        const auto& np = lm->data.nodes[static_cast<std::size_t>(mr.node)].parts;
        if (!np.empty()) {
          bool allOk = true;
          for (std::size_t pi = 0; pi < np.size(); ++pi) {
            const tool::assets::ModelPart& part = lm->data.parts[static_cast<std::size_t>(np[pi])];
            tool::Material pm = part.material;
            pm.castShadow = mr.castShadow; pm.receiveShadow = mr.receiveShadow;
            const tool::Vec3 emAdd = emissionOf(mr);
            pm.emissive = {pm.emissive.x + emAdd.x, pm.emissive.y + emAdd.y, pm.emissive.z + emAdd.z};
            pm.opacity = std::min(pm.opacity, mr.opacity);
            applyFog(pm, mr);
            pm.sspEnabled = mr.sspEnabled;   // flags por objeto (bit 21 do texInfo.z) nas partes de modelo
            applyLocalSssToMaterial(e, mr, pm);
            if (oddFlip) pm.doubleSided = true;   // espelho impar inverte o winding: evita backface culling invertido
            tm = Clock::now();
            if (np.size() == 1) {
              if (mr.textureId != 0) pm.albedoMap = lib.texture(mr.texturePath());
              if (mr.normalMapId != 0) { pm.normalMap = lib.texture(mr.normalMapPath()); pm.normalStrength = mr.normalStrength; }
            }
            const bool emissive = pm.emissive.x > 0.f || pm.emissive.y > 0.f || pm.emissive.z > 0.f;
            acc(msTex, tm); tm = Clock::now();
            const tool::render::EmMeshId pmid = emr.registerMesh(part.meshRef(), /*generateLods=*/mv.n < 16);
            acc(msReg, tm);
            if (pmid == tool::render::kEmNone || pm.opacity < 1.f || emissive || pm.shaderMode != 0 || pm.transmission > 0.004f || pm.fogAmount > 0.f || pm.sspEnabled) { allOk = false; break; }
            if (pi == 0) { meshId = pmid; mat = pm; }
            else extraSpecs.push_back({pmid, pm});
          }
          if (allOk && meshId != tool::render::kEmNone) state = 1;
        }
      }
    } else if (const tool::Mesh* mesh = [&] { const auto t = Clock::now(); const tool::Mesh* r = meshOf(mr); acc(msModel, t); return r; }()) {
      auto tm = Clock::now();
      mat = materialFor(e, mr, memo, false);
      applyLocalSssToMaterial(e, mr, mat);
      if (oddFlip) mat.doubleSided = true;
      const tool::Vec3 em3 = mat.emissive;
      const bool emissive = em3.x > 0.f || em3.y > 0.f || em3.z > 0.f;
      acc(msMat, tm); tm = Clock::now();
      meshId = emr.registerMesh(*mesh);
      acc(msReg, tm);
      if (meshId != tool::render::kEmNone && mat.opacity >= 1.f && !mat.alphaBlend && !emissive && mat.shaderMode == 0 && mat.transmission <= 0.004f && mat.fogAmount <= 0.f && !mat.sspEnabled && tool::render::isAffineFinite(emW)) state = 1;
    }
    en.casts = 0;
    if (state == 1) {
      const tool::render::EmMaterialId matId = emr.registerMaterial(tool::render::makeMaterialKey(mat));
      const std::uint32_t lid = entityRenderLayer(e) & 63u;
      // Bits de reflexo da camada (SSR) vao para o proxy: o prepasso os grava no GBuf (ver prepass.hlsl).
      tool::render::ProxyParams params = tool::render::makeProxyParams(mat);
      tool::render::setProxyReflectionBits(params, projSettings.renderLayers.reflectionBitsOf(lid));
      const std::uint32_t flags = tool::render::kProxyVisible | (mat.castShadow ? tool::render::kProxyCastShadow : 0u) | (lid << 8);
      if (emr.alive(en.h)) {
        emr.setMeshMaterial(en.h, meshId, matId); emr.setParams(en.h, params, flags); emr.setWorld(en.h, emW); ++emSync_.refreshed;
      } else {
        tool::render::EntityManager::ProxyDesc d;
        d.mesh = meshId; d.material = matId; d.world = emW; d.params = params; d.flags = flags; d.owner = (static_cast<std::uint64_t>(e.generation) << 32) | i;
        en.h = emr.add(d); ++emSync_.added;
        if (en.h.isNull()) state = 2;
      }
      en.casts = mat.castShadow ? 1 : 0;
      // Submeshes extras (modelos multi-material): atualiza ou recria handles em emMultiParts_[i].
      if (state == 1 && !extraSpecs.empty()) {
        auto& vec = emMultiParts_[i];
        while (vec.size() > extraSpecs.size()) { emr.remove(vec.back()); vec.pop_back(); ++emSync_.removed; }
        vec.resize(extraSpecs.size(), tool::kNullHandle);
        for (std::size_t ei = 0; ei < extraSpecs.size(); ++ei) {
          const tool::render::EmMaterialId ematId = emr.registerMaterial(tool::render::makeMaterialKey(extraSpecs[ei].mat));
          tool::render::ProxyParams eparams = tool::render::makeProxyParams(extraSpecs[ei].mat);
          tool::render::setProxyReflectionBits(eparams, projSettings.renderLayers.reflectionBitsOf(lid));
          const std::uint32_t eflags = tool::render::kProxyVisible | (extraSpecs[ei].mat.castShadow ? tool::render::kProxyCastShadow : 0u) | (lid << 8);
          if (emr.alive(vec[ei])) {
            emr.setMeshMaterial(vec[ei], extraSpecs[ei].mesh, ematId); emr.setParams(vec[ei], eparams, eflags); emr.setWorld(vec[ei], emW);
          } else {
            tool::render::EntityManager::ProxyDesc d;
            d.mesh = extraSpecs[ei].mesh; d.material = ematId; d.world = emW; d.params = eparams; d.flags = eflags;
            d.owner = (static_cast<std::uint64_t>(e.generation) << 32) | i;
            vec[ei] = emr.add(d); ++emSync_.added;
          }
        }
      } else if (auto mp = emMultiParts_.find(i); mp != emMultiParts_.end()) {
        for (const auto eh : mp->second) { emr.remove(eh); ++emSync_.removed; }
        emMultiParts_.erase(mp);
      }
    }
    if (state != 1 && !en.h.isNull()) { emr.remove(en.h); en.h = tool::kNullHandle; ++emSync_.removed; }
    if (state != 1) {
      if (auto mp = emMultiParts_.find(i); mp != emMultiParts_.end()) {
        for (const auto eh : mp->second) { emr.remove(eh); ++emSync_.removed; }
        emMultiParts_.erase(mp);
      }
    }
    en.state = state; en.gen = e.generation; en.sel = (e == selected) ? 1 : 0;
    en.sigMr = mrSigOf(i, e.generation, mr);
    if (!selOnly && (oldState == 4 || (state == 1 && mr.shape == 3 && mr.node >= 0))) staticBatchDirty = true;
    if (state == 2 || oldState == 2 || en.casts != oldCasts || (state == 1) != (oldState == 1)) listsDirty = true;
  };
  for (const Work& wk : work) {
    const std::uint32_t i = wk.idx;
    if (wk.kind == 2) {   // so a matriz (ja calculada): sem tocar em mais nada
      EmEntry& en2 = emEntry_[i];
      if (en2.state == 1) {
        if (emr.setWorld34(en2.h, wk.m, emTeleport_)) ++emSync_.moved;
        if (auto mp = emMultiParts_.find(i); mp != emMultiParts_.end()) {
          for (const auto eh : mp->second) emr.setWorld34(eh, wk.m, emTeleport_);
        }
        if (const auto* mrp = cw.getByIndex<MeshRenderer>(i); mrp && mrp->shape == 3 && mrp->node >= 0) staticBatchDirty = true;
      }
      continue;
    }
    applyWorkEntity(i, wk.kind == 3);
  }
  emPrevSelected_ = selected;
  emMark("em:apply", tApply0);
  for (auto [n, v] : {std::pair{"em:model", msModel}, {"em:tex", msTex}, {"em:register", msReg}, {"em:material", msMat}}) if (v > 0.5) tool::passCpuLog().add(n, v);
  const auto tBatch0 = Clock::now();

  // ---- Spatial Static Batching (celula 16m): funde nos estaticos (shape=3, node>=0) com count==1 em lotes GPU ----
  if (staticBatchDirty) {
    if (emDeferStaticBatch && !first && !assetsChanged) {
      emStaticDirty_ = true;
    } else {
    for (auto& b : emStaticBatches_) {
      if (!b.h.isNull() && emr.remove(b.h)) ++emSync_.removed;
      if (b.meshId != tool::render::kEmNone) emr.releaseMesh(b.meshId);
      else if (b.mesh) emr.forgetMeshSource(*b.mesh);
    }
    emStaticBatches_.clear();
    // Restaura membros antigos do lote que ainda estao vivos antes de reavaliar os candidatos.
    for (const std::uint32_t mi : emStaticMembers_) {
      if (mi < emEntry_.size() && emEntry_[mi].state == 4 && cw.aliveIndex(mi) && !cw.dormantAt(mi) &&
          cw.hasByIndex<Transform>(mi) && cw.hasByIndex<MeshRenderer>(mi)) {
        emEntry_[mi].state = 0;
        applyWorkEntity(mi);
      }
    }
    emStaticMembers_.clear();

    struct BatchCand {
      std::uint32_t entityIdx = 0;
      int partSlot = -1;   // -1 = en.h, >= 0 = emMultiParts_[entityIdx][partSlot]
      tool::render::ProxyHandle ph = tool::kNullHandle;
      em_detail::StaticBatchKey key;
      const tool::Mesh* src = nullptr;
      tool::render::Mat34 world{};
      std::uint32_t tris = 0;
    };
    std::vector<BatchCand> cands;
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
      k.matId = emr.materialAt(d);
      k.params = emr.paramsAt(d);
      k.flags = emr.flagsAt(d);
      k.cx = cellOf(px); k.cy = cellOf(py); k.cz = cellOf(pz);
      cands.push_back({entityIdx, partSlot, ph, k, src, mw, tris});
    };
    for (std::size_t p = 0; p < mv.n; ++p) {
      const std::uint32_t i = mv.idx[p];
      if (!cw.aliveIndex(i) || cw.dormantAt(i) || !cw.hasByIndex<Transform>(i)) continue;
      if (i >= emEntry_.size() || emEntry_[i].state != 1) continue;
      const MeshRenderer& mr = mv.data[p];
      if (mr.shape != 3 || mr.node < 0) continue;
      if (cw.hasByIndex<MoverComp>(i)) continue;
      if (const auto* pc = cw.getByIndex<PhysicsComp>(i); pc && pc->body == 1) continue;
      if (!emEntry_[i].h.isNull()) pushProxyCand(i, -1, emEntry_[i].h);
      if (auto mp = emMultiParts_.find(i); mp != emMultiParts_.end()) {
        for (std::size_t si = 0; si < mp->second.size(); ++si) {
          if (!mp->second[si].isNull()) pushProxyCand(i, static_cast<int>(si), mp->second[si]);
        }
      }
    }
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
            const BatchCand& c = cands[list[pos]];
            if (!chunk.empty() && (chunkTris + c.tris > 48000u || chunkVerts + c.src->pos.size() > 0x7FFFFFFFu)) break;
            chunkTris += c.tris;
            chunkVerts += c.src->pos.size();
            chunk.push_back(list[pos]);
            ++pos;
          }
          if (chunk.size() < 2) continue;

          bool anyUv = false;
          for (const std::size_t ci : chunk) {
            const tool::Mesh* s = cands[ci].src;
            if (s->uv.size() == s->pos.size() * 2) { anyUv = true; break; }
          }
          auto merged = std::make_unique<tool::Mesh>();
          merged->pos.reserve(chunkVerts);
          merged->normal.reserve(chunkVerts);
          if (anyUv) merged->uv.reserve(chunkVerts * 2);
          merged->idx.reserve(static_cast<std::size_t>(chunkTris) * 3);

          for (const std::size_t ci : chunk) {
            const BatchCand& c = cands[ci];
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
          if (merged->pos.empty() || merged->idx.size() < 3) continue;
          const tool::render::EmMeshId bMeshId = emr.registerMesh(*merged, /*generateLods=*/false);
          if (bMeshId == tool::render::kEmNone) continue;
          tool::render::EntityManager::ProxyDesc bd;
          bd.mesh = bMeshId; bd.material = bkey.matId; bd.world = tool::Mat4::identity();
          bd.params = bkey.params; bd.flags = bkey.flags; bd.owner = 0;
          const tool::render::ProxyHandle bh = emr.add(bd);
          if (bh.isNull()) { emr.releaseMesh(bMeshId); continue; }
          ++emSync_.added;
          emr.forgetMeshSource(*merged);
          emStaticBatches_.push_back({nullptr, bMeshId, bh});

          for (const std::size_t ci : chunk) {
            const BatchCand& c = cands[ci];
            const tool::render::EmMeshId oldMesh = emr.meshOf(c.ph);
            if (emr.remove(c.ph)) {
              ++emSync_.removed;
              if (oldMesh != tool::render::kEmNone && emr.mesh(oldMesh).refs == 0) emr.releaseMesh(oldMesh);
            }
            if (c.partSlot < 0) emEntry_[c.entityIdx].h = tool::kNullHandle;
            else emMultiParts_[c.entityIdx][static_cast<std::size_t>(c.partSlot)] = tool::kNullHandle;
            if (emEntry_[c.entityIdx].state != 4) {
              emEntry_[c.entityIdx].state = 4;
              emStaticMembers_.push_back(c.entityIdx);
            }
          }
        }
      }
      for (const std::uint32_t mi : emStaticMembers_) {
        if (auto mp = emMultiParts_.find(mi); mp != emMultiParts_.end()) {
          auto& vec = mp->second;
          vec.erase(std::remove_if(vec.begin(), vec.end(), [](const tool::render::ProxyHandle h) { return h.isNull(); }), vec.end());
          if (vec.empty()) emMultiParts_.erase(mp);
        }
      }
    }
    emr.compactGroups();
    emStaticDirty_ = false;
    }
  }
  emMark("em:static batch", tBatch0);
  const auto tPost0 = Clock::now();
  { const double ms = std::chrono::duration<double, std::milli>(Clock::now() - tApply0).count(); emSync_.applyMs += ms; if (!mrDirty) emSync_.cleanApplyMs += ms; }

  // ---- Chunks de blocos (VoxelChunk) -> EntityManager (Mega-Buffer + GPU Culling + LOD0/1/2 + CSM GPU) ----
  const bool chunksDirty = first || assetsChanged || reflChanged || !emKeyValid_ ||
                           key[11] != emKey_[11] || key[0] != emKey_[0] || key[2] != emKey_[2] || key[3] != emKey_[3] || key[4] != emKey_[4];
  const auto cv = cw.denseView<VoxelChunk>();
  if (chunksDirty && (cv.n > 0 || !emChunks_.empty())) {
    auto& grid = emScratch_.grid;
    grid.clear();
    grid.reserve(cv.n);
    for (std::size_t p = 0; p < cv.n; ++p) {
      const std::uint32_t i = cv.idx[p];
      if (!cw.aliveIndex(i) || cw.dormantAt(i) || cw.hasByIndex<Inactive>(i) || !cw.hasByIndex<Transform>(i)) continue;
      const VoxelChunk& vc = cv.data[p];
      const tool::Mat4 wm = worldMat(tool::Entity{i, cw.generationAt(i)});
      const float s = vc.cell * kChunkSize;
      if (s <= 0.f) continue;
      const float px = wm.m[3][0] / s, py = wm.m[3][1] / s, pz = wm.m[3][2] / s;
      const int gx = static_cast<int>(std::lround(px)), gy = static_cast<int>(std::lround(py)), gz = static_cast<int>(std::lround(pz));
      if (std::fabs(px - gx) < 1e-3f && std::fabs(py - gy) < 1e-3f && std::fabs(pz - gz) < 1e-3f) grid[{gx, gy, gz}] = &vc;
    }
    if (++emChunkSeenStamp_ == 0) { for (auto& kv : emChunks_) kv.second.seen = 0; emChunkSeenStamp_ = 1; }
    for (std::size_t p = 0; p < cv.n; ++p) {
      const std::uint32_t i = cv.idx[p];
      if (!cw.aliveIndex(i) || cw.dormantAt(i) || cw.hasByIndex<Inactive>(i) || !cw.hasByIndex<Transform>(i)) continue;
      const tool::Entity ce{i, cw.generationAt(i)};
      const VoxelChunk& vc = cv.data[p];
      const tool::Mat4 wm = worldMat(ce);
      const float s = vc.cell * kChunkSize;
      ChunkNeighbors nb{};
      if (s > 0.f) {
        const int gx = static_cast<int>(std::lround(wm.m[3][0] / s)), gy = static_cast<int>(std::lround(wm.m[3][1] / s)), gz = static_cast<int>(std::lround(wm.m[3][2] / s));
        auto neighborAt = [&](int dx, int dy, int dz) -> const VoxelChunk* { auto it = grid.find({gx + dx, gy + dy, gz + dz}); return it == grid.end() ? nullptr : it->second; };
        nb = {neighborAt(1, 0, 0), neighborAt(-1, 0, 0), neighborAt(0, 1, 0), neighborAt(0, -1, 0), neighborAt(0, 0, 1), neighborAt(0, 0, -1)};
      }
      ChunkMeshes& cm = chunkMeshesOf(ce, vc, nb);
      const std::uint64_t chunkSig = cm.stamp ^ em_detail::hashBytes(vc.palette, sizeof vc.palette);
      const std::uint32_t lid = entityRenderLayer(ce) & 63u;
      const std::uint32_t reflBits = projSettings.renderLayers.reflectionBitsOf(lid);
      const std::uint32_t lkey = lid | (reflBits << 8);   // identidade da camada para o cache do bloco (muda com os bits de reflexo)
      const bool affine = tool::render::isAffineFinite(wm);
      const tool::render::Mat34 m34 = affine ? tool::render::toMat34(wm) : tool::render::Mat34{};
      EmChunkEntry& en = emChunks_[i];
      if (en.gen != ce.generation) {
        for (auto& h : en.h) if (!h.isNull()) { emr.remove(h); h = tool::kNullHandle; ++emSync_.removed; }
        en = EmChunkEntry{};
        en.gen = ce.generation;
      }
      en.seen = emChunkSeenStamp_;
      if (en.hasWorld && en.sig == chunkSig && en.layer == lkey && affine) {
        if (!(en.world == m34)) {
          for (int t = 1; t < kBlockTypes; ++t) if (emr.alive(en.h[t]) && emr.setWorld34(en.h[t], m34, emTeleport_)) ++emSync_.moved;
          en.world = m34;
        }
        continue;
      }
      for (int t = 1; t < kBlockTypes; ++t) {
        const tool::Mesh& m = cm.byType[t];
        if (m.idx.empty() || !affine) {
          if (!en.h[t].isNull()) { emr.remove(en.h[t]); en.h[t] = tool::kNullHandle; ++emSync_.removed; }
          continue;
        }
        const tool::render::EmMeshId meshId = emr.registerMesh(m);
        if (meshId == tool::render::kEmNone) {
          if (!en.h[t].isNull()) { emr.remove(en.h[t]); en.h[t] = tool::kNullHandle; ++emSync_.removed; }
          continue;
        }
        const tool::Material mat{{vc.palette[t][0], vc.palette[t][1], vc.palette[t][2]}, 0.8f, 0.f, true, true};
        const tool::render::EmMaterialId matId = emr.registerMaterial(tool::render::makeMaterialKey(mat));
        tool::render::ProxyParams params = tool::render::makeProxyParams(mat);
        tool::render::setProxyReflectionBits(params, reflBits);
        const std::uint32_t flags = tool::render::kProxyVisible | tool::render::kProxyCastShadow | tool::render::kProxyStatic | (lid << 8);
        if (emr.alive(en.h[t])) {
          emr.setMeshMaterial(en.h[t], meshId, matId); emr.setParams(en.h[t], params, flags); emr.setWorld34(en.h[t], m34, emTeleport_); ++emSync_.refreshed;
        } else {
          tool::render::EntityManager::ProxyDesc d;
          d.mesh = meshId; d.material = matId; d.world = wm; d.params = params; d.flags = flags;
          d.owner = (static_cast<std::uint64_t>(ce.generation) << 32) | i;
          en.h[t] = emr.add(d); ++emSync_.added;
        }
      }
      en.sig = chunkSig; en.layer = lkey; en.world = m34; en.hasWorld = affine;
    }
    for (auto it = emChunks_.begin(); it != emChunks_.end(); ) {
      if (it->second.seen != emChunkSeenStamp_) {
        for (auto& h : it->second.h) if (!h.isNull()) { emr.remove(h); ++emSync_.removed; }
        it = emChunks_.erase(it);
      } else {
        ++it;
      }
    }
    grid.clear();
  }

  // ---- listas da CPU: so refeitas quando alguem entrou/saiu delas ----
  if (listsDirty) {
    const bool buildCpuShadows = !gpu.entityManagerShadowsSupported();
    emCpuList_.clear(); emShadowList_.clear();
    for (std::size_t i = 0; i < emEntry_.size(); ++i) {
      const EmEntry& en = emEntry_[i];
      if (en.state == 2 || (en.state == 4 && i == selIdx && en.gen == selGen)) emCpuList_.push_back(tool::Entity{static_cast<std::uint32_t>(i), en.gen});
      else if (buildCpuShadows && (en.state == 1 || en.state == 4) && en.casts) emShadowList_.push_back(tool::Entity{static_cast<std::uint32_t>(i), en.gen});
    }
  }
  // A lista de matrizes mudadas do cache foi consumida (a passada completa comparou todas): recomeca vazia; mudancas novas vao para a proxima.
  for (const std::uint32_t d : wmDirty_) if (d < wmDirtyFlag_.size()) wmDirtyFlag_[d] = 0;
  wmDirty_.clear(); wmDirtyAll_ = false;
  emChangeMark_ = mark;
  emKey_ = key; emKeyValid_ = true;
  syncGrassToEm();
  ++emSync_.syncs;
  emMark("em:post", tPost0);
  emSync_.lastMs = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
  emSync_.totalMs += emSync_.lastMs;
}

}  // namespace editor
