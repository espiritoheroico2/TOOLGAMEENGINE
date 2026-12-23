// ToolEngine - GpuScene (EM2): copia PERSISTENTE do EntityManager na GPU + culling com LOD em compute.
//
// O que vive na GPU (so Vulkan/D3D12: precisa de compute + draw indireto):
//   - Inst   : InstanceGPU (160 B) por proxy, indexado pelo indice denso do EntityManager. Gravado so no que MUDOU.
//   - Meta   : (grupo, flags) por proxy.
//   - Groups : tabela de grupos (esfera da malha, faixas de VisIdx, faixas de indices de cada LOD). Regravada so quando a tabela muda.
//   - VisIdx : indices das instancias visiveis, uma faixa por (grupo, LOD).  Args: DrawIndexedIndirectArgs por (grupo, LOD).
//   - malhas combinadas (todos os LODs) em vertex/index buffers proprios.
// Por quadro (entity_cull.hlsl): scatter dos sujos -> reset dos args -> culling (frustum + tamanho minimo + LOD).
// Objeto parado custa zero: nada e enviado, so o dispatch do culling (1 thread por instancia, na GPU).
// O desenho (opaco e prepasso) e feito pelo GpuRenderer com drawIndexedIndirect por (grupo, LOD).
#pragma once
#include "tool/core/parallel.hpp"
#include "tool/render/entity_manager.hpp"
#include "tool/render/frustum_cull.hpp"
#include "tool/rhi/rhi.hpp"

#include <chrono>
#include <string>
#include <vector>

namespace tool::render {

// Layouts iguais aos do entity_cull.hlsl.
struct EmGroupGPU { f32 sphere[4]; u32 info[4]; u32 lodFirst[4]; u32 lodIndices[4]; i32 lodBase[4]; };
struct EmFullPacket { u32 head[4]; InstanceGPU inst; };
struct EmXformPacket { u32 head[4]; f32 world[16]; };
struct EmCullCB { f32 planes[6][4]; f32 camPos[4]; f32 params[4]; u32 counts[4]; u32 layerMask[4]; f32 layerLod[64][4]; };
struct EmScatterCB { u32 counts[4]; };
static_assert(sizeof(EmGroupGPU) == 80 && sizeof(EmFullPacket) == 176 && sizeof(EmXformPacket) == 80 && sizeof(EmCullCB) == 1184 && sizeof(EmScatterCB) == 16,
              "layout dos buffers do Entity Manager na GPU");

// Ajustes do culling por tamanho na tela, mascara de RenderLayers e LOD Dissolve por distancia/camada.
struct EmCullSettings {
  f32 minPixels = 0.5f;      // raio projetado menor que isto: o objeto some (menos de ~1 pixel)
  f32 lodPixels1 = 24.f;     // raio projetado menor que isto: LOD1
  f32 lodPixels2 = 8.f;      // idem: LOD2
  f32 lodHeightScale = 1.f;  // compensa renderScale/FSR para que o LOD dependa da resolucao de tela, nao do target reduzido
  bool frustum = true;       // false: nao descarta por frustum (Settings: frustum culling desligado)
  f32 ignoreCullDist = 0.f;  // metros: distancia ao redor da camera que ignora frustum culling (SSR)
  u64 layerMask = ~0ull;     // bits das RenderLayers visiveis nesta camera
  f32 layerLod[64][4];       // por camada (0..63): {lod1Dist, lod2Dist, cullDist, 0}
  EmCullSettings() {
    for (int i = 0; i < 64; ++i) { layerLod[i][0] = 1e9f; layerLod[i][1] = 1e9f; layerLod[i][2] = 1e9f; layerLod[i][3] = 0.f; }
  }
};

// Vista para o culling.
struct EmView {
  Frustum frustum;
  f32 eye[3] = {0, 0, 0};
  f32 pxScale = 1.f;         // perspectiva: 0,5 * altura * P11 (px*dist por unidade); ortografica: altura / alturaOrtografica
  bool ortho = false;
};

class GpuScene {
public:
  GpuScene() = default;
  GpuScene(const GpuScene&) = delete;
  GpuScene& operator=(const GpuScene&) = delete;
  ~GpuScene() { release(); }

  // Compila os computes de entity_cull.hlsl. `source` = HLSL ja achatado (includes resolvidos). Falha deixa ready() falso.
  bool init(rhi::IDevice& dev, const std::string& source) {
    release();
    dev_ = &dev;
    if (!dev.supportsCompute() || !dev.supportsIndirect()) return false;
    auto cs = [&](const char* entry, const char* name) {
      rhi::ShaderDesc d; d.stage = rhi::ShaderStage::Compute; d.entry = entry; d.name = name; d.source = source;
      return dev.createShader(d);
    };
    shFull_ = cs("EmScatterFullCS", "em_scatter_full.cs"); shXform_ = cs("EmScatterXformCS", "em_scatter_xform.cs");
    shReset_ = cs("EmResetCS", "em_reset.cs"); shCull_ = cs("EmCullCS", "em_cull.cs");
    if (shFull_.isNull() || shXform_.isNull() || shReset_.isNull() || shCull_.isNull()) { release(); return false; }
    rhi::PipelineDesc p; p.name = "em_scatter_full"; p.cs = shFull_;
    p.uniformNames = {"EmScatterCB"}; p.storageNames = {"FullUpds", "Groups"}; p.storageRWNames = {"Inst", "Meta", "Bounds"};
    pipeFull_ = dev.createPipeline(p);
    p = {}; p.name = "em_scatter_xform"; p.cs = shXform_;
    p.uniformNames = {"EmScatterCB"}; p.storageNames = {"XformUpds", "Groups"}; p.storageRWNames = {"Inst", "Bounds"};
    pipeXform_ = dev.createPipeline(p);
    p = {}; p.name = "em_reset"; p.cs = shReset_;
    p.uniformNames = {"EmCullCB"}; p.storageNames = {"Groups"}; p.storageRWNames = {"Args"};
    pipeReset_ = dev.createPipeline(p);
    p = {}; p.name = "em_cull"; p.cs = shCull_;
    p.uniformNames = {"EmCullCB"}; p.storageNames = {"BoundsRO", "MetaRO", "Groups"}; p.storageRWNames = {"Args", "VisIdx"};
    pipeCull_ = dev.createPipeline(p);
    cullCb_ = dev.createBuffer({sizeof(EmCullCB), rhi::BufferUsage::Uniform, true}, nullptr);
    scatterCb_ = dev.createBuffer({sizeof(EmScatterCB), rhi::BufferUsage::Uniform, true}, nullptr);
    ready_ = !pipeFull_.isNull() && !pipeXform_.isNull() && !pipeReset_.isNull() && !pipeCull_.isNull() && !cullCb_.isNull() && !scatterCb_.isNull();
    if (!ready_) release();
    return ready_;
  }

  bool ready() const { return ready_; }

  void release() {
    if (!dev_) return;
    meshes_.clear();
    for (auto* h : {&megaVb_, &megaIb_, &inst_, &meta_, &bounds_, &groups_, &vis_, &args_, &fullPack_, &xformPack_, &cullCb_, &scatterCb_,
                    &pipeFull_, &pipeXform_, &pipeReset_, &pipeCull_, &shFull_, &shXform_, &shReset_, &shCull_})
      if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
    megaVbCap_ = megaIbCap_ = 0; megaVbUsed_ = megaIbUsed_ = 0;
    instCap_ = groupsCap_ = visCap_ = argsCap_ = fullPackCap_ = xformPackCap_ = 0;
    count_ = groupCount_ = 0; ready_ = false; needBulk_ = true; emUid_ = 0;
    dev_ = nullptr;
  }

  // Sincroniza com o EntityManager: malhas, tabela de grupos e instancias sujas (scatter) ou tudo (bulk). Fora de qualquer render pass.
  // Devolve false se faltou algum recurso (o chamador desenha pelo caminho da CPU neste quadro).
  bool update(EntityManager& em) {
    if (!ready_) return false;
    const auto t0 = std::chrono::steady_clock::now();
    bytesLast_ = 0; fullLast_ = xformLast_ = 0; bulkLast_ = false;
    if (em.uid() != emUid_) {   // outro Entity Manager (cena nova): nada do que a GPU guardou vale
      meshes_.clear(); megaVbUsed_ = megaIbUsed_ = 0; needBulk_ = true; groupCount_ = 0; emUid_ = em.uid();
    }
    EmUpdates up;
    em.takeUpdates(up);
    if (up.rebuild || up.layoutChanged || up.meshesChanged) em.layout();
    const u32 n = em.size();
    count_ = n;
    const bool meshesRebuilt = (up.meshesChanged || meshes_.size() != em.meshCount() || megaVb_.isNull()) ? uploadMeshes(em) : false;
    bool ok = true;
    // Capacidade de instancias: cresce com folga e obriga a regravar tudo (os buffers novos nascem vazios).
    if (n > instCap_) {
      const u32 cap = std::max<u32>(1024u, n + n / 4u);
      if (!inst_.isNull()) dev_->destroy(inst_);
      if (!meta_.isNull()) dev_->destroy(meta_);
      if (!bounds_.isNull()) dev_->destroy(bounds_);
      inst_ = dev_->createBuffer({static_cast<size_t>(cap) * sizeof(InstanceGPU), rhi::BufferUsage::StorageRW, false, static_cast<u32>(sizeof(InstanceGPU))}, nullptr);
      meta_ = dev_->createBuffer({static_cast<size_t>(cap) * 8u, rhi::BufferUsage::StorageRW, false, 8u}, nullptr);
      bounds_ = dev_->createBuffer({static_cast<size_t>(cap) * 16u, rhi::BufferUsage::StorageRW, false, 16u}, nullptr);
      if (inst_.isNull() || meta_.isNull() || bounds_.isNull()) { instCap_ = 0; needBulk_ = true; ok = false; }
      else { instCap_ = cap; needBulk_ = true; }
    }
    // Tabela de grupos so sobe quando grupos/malhas/layout realmente mudam (nao em up.rebuild puro de instancias).
    if (ok && (up.layoutChanged || up.meshesChanged || meshesRebuilt || needBulk_ || groupCount_ != em.groupCount() || layoutSerial_ == 0)) ok = uploadGroups(em);
    if (ok && !ensureVisArgs(em)) ok = false;
    if (!ok) { needBulk_ = true; ++failures_; return false; }
    const size_t pending = up.full.size() + up.xform.size();
    if (needBulk_ || meshesRebuilt || up.rebuild || up.full.size() > kScatterMaxPerFrame) {
      bulkUpload(em, n);
      needBulk_ = false; bulkLast_ = true;
      ++contentSerial_;
    } else if (pending > 0) {
      scatterFull(em, up.full);
      scatterXform(em, up.xform);
      ++contentSerial_;
    }
    em.statsMutable().uploadBytes = bytesLast_;
    em.statsMutable().syncMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return true;
  }

  // Reset dos args + culling por instancia. shadowMode = true (EM3): exige kProxyCastShadow e testa os 4 planos laterais.
  bool cull(const EmView& v, const EmCullSettings& s, bool shadowMode = false) {
    const f32 inside = (s.frustum || shadowMode) ? 0.f : 1e30f;   // frustum desligado: planos que nunca excluem
    const bool usePlanes = shadowMode || s.frustum;
    if (!ready_ || count_ == 0 || groupCount_ == 0 || inst_.isNull() || bounds_.isNull() || vis_.isNull() || args_.isNull()) { culled_ = false; return false; }
    EmCullCB cb{};
    for (int p = 0; p < 6; ++p) {
      cb.planes[p][0] = usePlanes ? v.frustum.p[p].n[0] : 0.f; cb.planes[p][1] = usePlanes ? v.frustum.p[p].n[1] : 0.f; cb.planes[p][2] = usePlanes ? v.frustum.p[p].n[2] : 0.f;
      cb.planes[p][3] = usePlanes ? v.frustum.p[p].d : inside;
    }
    cb.camPos[0] = v.eye[0]; cb.camPos[1] = v.eye[1]; cb.camPos[2] = v.eye[2]; cb.camPos[3] = s.ignoreCullDist;
    cb.params[0] = v.pxScale * std::max(1.f, s.lodHeightScale); cb.params[1] = s.minPixels; cb.params[2] = s.lodPixels1; cb.params[3] = s.lodPixels2;
    cb.counts[0] = count_; cb.counts[1] = v.ortho ? 1u : 0u; cb.counts[2] = groupCount_; cb.counts[3] = shadowMode ? 1u : 0u;
    cb.layerMask[0] = static_cast<u32>(s.layerMask & 0xffffffffull);
    cb.layerMask[1] = static_cast<u32>(s.layerMask >> 32);
    cb.layerMask[2] = 0u; cb.layerMask[3] = 0u;
    std::memcpy(cb.layerLod, s.layerLod, sizeof cb.layerLod);
    dev_->updateBuffer(cullCb_, &cb, sizeof cb);
    // Single-submit: EmResetCS + barreira automatica de estado + EmCullCS na mesma command list (metade dos submits por passe).
    {
      auto c = dev_->beginCommands();
      c->setPipeline(pipeReset_);
      c->setUniform(0, cullCb_);
      c->setStorage(0, groups_);
      c->setStorageRW(0, args_);
      c->dispatch((groupCount_ * kEmMaxLods + 63u) / 64u, 1, 1);
      c->setPipeline(pipeCull_);
      c->setUniform(0, cullCb_);
      c->setStorage(0, bounds_);
      c->setStorage(1, meta_);
      c->setStorage(2, groups_);
      c->setStorageRW(0, args_);
      c->setStorageRW(1, vis_);
      const u32 blocks = (count_ + 63u) / 64u;
      c->dispatch(std::min(blocks, 4096u), (blocks + 4095u) / 4096u, 1);   // 2D: a thread le o indice por (y * 4096 + x) * 64 + tid
      dev_->submit(*c);
    }
    culled_ = true;
    return true;
  }
  // Zera um buffer de args indiretos externo (ex.: emOccArgs_ da oclusao Hi-Z) com indexCount/firstIndex/baseVertex de cada (grupo, LOD).
  void resetArgs(rhi::BufferId dstArgs) {
    if (!ready_ || groupCount_ == 0 || groups_.isNull() || dstArgs.isNull()) return;
    auto c = dev_->beginCommands();
    c->setPipeline(pipeReset_);
    c->setUniform(0, cullCb_);
    c->setStorage(0, groups_);
    c->setStorageRW(0, dstArgs);
    c->dispatch((groupCount_ * kEmMaxLods + 63u) / 64u, 1, 1);
    dev_->submit(*c);
  }
  // O ultimo cull() deste quadro/vista rodou (Args/VisIdx validos para os draws indiretos e para readLodCounts).
  bool culledThisFrame() const { return culled_; }

  // ---- acesso para o desenho (GpuRenderer) ----
  rhi::BufferId instances() const { return inst_; }
  rhi::BufferId bounds() const { return bounds_; }
  rhi::BufferId groups() const { return groups_; }
  rhi::BufferId visible() const { return vis_; }
  rhi::BufferId args() const { return args_; }
  // Mega-Buffer Unificado: todas as malhas do EntityManager em 1 VB + 1 IB globais (baseVertex/firstIndex em EmGroupGPU).
  struct MeshGpu { i32 vertexOffset = 0; u32 indexOffset = 0; u32 version = 0; };
  rhi::BufferId megaVertex() const { return megaVb_; }
  rhi::BufferId megaIndex() const { return megaIb_; }
  rhi::BufferId megaVb() const { return megaVb_; }
  rhi::BufferId megaIb() const { return megaIb_; }
  const MeshGpu* meshGpu(u32 id) const { return id < meshes_.size() ? &meshes_[id] : nullptr; }
  rhi::BufferId meshVertex(EmMeshId id) const { return id < meshes_.size() ? megaVb_ : kNullHandle; }
  rhi::BufferId meshIndex(EmMeshId id) const { return id < meshes_.size() ? megaIb_ : kNullHandle; }
  // Faixa do LOD 0 de uma malha no mega-buffer (indice e vertice ja somados aos deslocamentos globais). Usada pelo passe de velocidade
  // de objetos, que desenha direto (sem a lista de visiveis do culling).
  bool meshLod0(const EntityManager& em, EmMeshId id, rhi::DrawIndexedIndirectArgs& out) const {
    if (id >= meshes_.size() || id >= em.meshCount() || em.mesh(id).lodCount == 0) return false;
    const EmMeshLod& l = em.mesh(id).lod[0];
    out.indexCount = l.indexCount; out.instanceCount = 1;
    out.firstIndex = meshes_[id].indexOffset + l.firstIndex; out.baseVertex = meshes_[id].vertexOffset + l.baseVertex; out.firstInstance = 0;
    return l.indexCount > 0;
  }
  u32 instanceCount() const { return count_; }
  u32 groupCountGpu() const { return groupCount_; }
  u64 layoutSerial() const { return layoutSerial_; }   // NUNCA volta (nem ao trocar de Entity Manager): quem guarda o ultimo valor compara so ele. Sobe quando a tabela de grupos/malhas foi regravada (o desenho refaz o que depende dela)
  u64 contentSerial() const { return contentSerial_; } // sobe quando instancias/transformacoes mudaram (invalida cache de point shadow)

  // ---- estatisticas do ultimo update ----
  u64 bytesLast() const { return bytesLast_; }
  u32 fullLast() const { return fullLast_; }
  u32 xformLast() const { return xformLast_; }
  bool bulkLast() const { return bulkLast_; }
  u64 failures() const { return failures_; }

  // Le da GPU (SINCRONO: so teste/bench) a contagem de instancias que o ultimo culling mandou desenhar, por LOD.
  bool readLodCounts(u32 out[kEmMaxLods], u32& total) {
    for (u32 l = 0; l < kEmMaxLods; ++l) out[l] = 0;
    total = 0;
    if (!culled_ || args_.isNull()) return false;
    std::vector<u8> raw;
    if (!dev_->readBuffer(args_, raw) || raw.size() < static_cast<size_t>(groupCount_) * kEmMaxLods * sizeof(rhi::DrawIndexedIndirectArgs)) return false;
    for (u32 g = 0; g < groupCount_; ++g)
      for (u32 l = 0; l < kEmMaxLods; ++l) {
        rhi::DrawIndexedIndirectArgs a{};
        std::memcpy(&a, raw.data() + (static_cast<size_t>(g) * kEmMaxLods + l) * sizeof a, sizeof a);
        out[l] += a.instanceCount; total += a.instanceCount;
      }
    return true;
  }

private:
  static constexpr size_t kScatterChunk = 16384;          // entradas por dispatch de scatter (cada pacote cabe no heap dinamico)
  static constexpr size_t kScatterMaxPerFrame = 131072;   // acima disto, regrava tudo em fatias (menos pressao no heap dinamico)

  // Mega-Buffer Unificado com sub-alocador incremental (Escopo 01):
  // - Malhas novas ou atualizadas que cabem na capacidade atual entram via updateBufferRange (zero rebuild do resto);
  // - So realoca e compacta tudo quando a arena estoura (crescimento 1.5x amortizado O(1)).
  bool uploadMeshes(const EntityManager& em) {
    const u32 mc = em.meshCount();
    if (mc == 0) { meshes_.clear(); megaVbUsed_ = megaIbUsed_ = 0; return false; }
    bool anyDirty = meshes_.size() != mc || megaVb_.isNull() || megaIb_.isNull();
    if (!anyDirty) {
      for (u32 id = 0; id < mc; ++id) if (meshes_[id].version != em.mesh(id).version) { anyDirty = true; break; }
    }
    if (!anyDirty) return false;

    auto packVerts = [](const Mesh& m, f32* dst) {
      const size_t nv = m.pos.size();
      const bool uv = m.uv.size() == nv * 2;
      for (size_t i = 0; i < nv; ++i, dst += 8) {
        dst[0] = m.pos[i].x;    dst[1] = m.pos[i].y;    dst[2] = m.pos[i].z;
        dst[3] = m.normal[i].x; dst[4] = m.normal[i].y; dst[5] = m.normal[i].z;
        dst[6] = uv ? m.uv[2 * i] : 0.f;
        dst[7] = uv ? m.uv[2 * i + 1] : 0.f;
      }
    };

    // Tenta caminho incremental (append na arena existente) se o Mega-Buffer ja existe e todas as malhas sujas cabem.
    if (!megaVb_.isNull() && !megaIb_.isNull() && meshes_.size() <= mc) {
      size_t addVerts = 0, addIdx = 0;
      for (u32 id = 0; id < mc; ++id) {
        if (id < meshes_.size() && meshes_[id].version == em.mesh(id).version) continue;
        const Mesh& m = em.mesh(id).combined;
        addVerts += m.pos.size(); addIdx += m.idx.size();
      }
      const size_t needVbBytes = (megaVbUsed_ + addVerts) * 8u * sizeof(f32);
      const size_t needIbBytes = (megaIbUsed_ + addIdx) * sizeof(u32);
      if (needVbBytes <= megaVbCap_ && needIbBytes <= megaIbCap_) {
        if (meshes_.size() < mc) meshes_.resize(mc);
        std::vector<f32> vb;
        for (u32 id = 0; id < mc; ++id) {
          const EmMeshRecord& r = em.mesh(id);
          if (meshes_[id].version == r.version && r.version != 0) continue;
          const Mesh& m = r.combined;
          const i32 vOff = static_cast<i32>(megaVbUsed_);
          const u32 iOff = static_cast<u32>(megaIbUsed_);
          meshes_[id] = MeshGpu{vOff, iOff, r.version};
          if (!m.pos.empty() && !m.idx.empty()) {
            vb.resize(m.pos.size() * 8u);
            packVerts(m, vb.data());
            const size_t vBytes = vb.size() * sizeof(f32), iBytes = m.idx.size() * sizeof(u32);
            dev_->updateBufferRange(megaVb_, megaVbUsed_ * 8u * sizeof(f32), vb.data(), vBytes);
            dev_->updateBufferRange(megaIb_, megaIbUsed_ * sizeof(u32), m.idx.data(), iBytes);
            megaVbUsed_ += m.pos.size();
            megaIbUsed_ += m.idx.size();
            bytesLast_ += vBytes + iBytes;
          }
        }
        ++layoutSerial_;
        return true;
      }
    }

    // Compactacao / realocacao completa (primeira vez ou quando a arena cresceu alem da capacidade).
    meshes_.assign(mc, MeshGpu{});
    size_t totalVerts = 0, totalIdx = 0;
    for (u32 id = 0; id < mc; ++id) {
      const Mesh& m = em.mesh(id).combined;
      totalVerts += m.pos.size();
      totalIdx += m.idx.size();
    }
    if (totalVerts == 0 || totalIdx == 0) { megaVbUsed_ = megaIbUsed_ = 0; return false; }
    std::vector<f32> vb(totalVerts * 8u);
    std::vector<u32> ib(totalIdx);
    i32 vOff = 0; u32 iOff = 0;
    for (u32 id = 0; id < mc; ++id) {
      const EmMeshRecord& r = em.mesh(id);
      const Mesh& m = r.combined;
      meshes_[id] = MeshGpu{vOff, iOff, r.version};
      if (!m.pos.empty()) packVerts(m, vb.data() + static_cast<size_t>(vOff) * 8u);
      if (!m.idx.empty()) std::memcpy(ib.data() + iOff, m.idx.data(), m.idx.size() * sizeof(u32));
      vOff += static_cast<i32>(m.pos.size());
      iOff += static_cast<u32>(m.idx.size());
    }
    const size_t vbBytes = vb.size() * sizeof(f32), ibBytes = ib.size() * sizeof(u32);
    const bool rt = dev_->supportsRayTracing();
    if (vbBytes > megaVbCap_ || megaVb_.isNull()) {
      if (!megaVb_.isNull()) dev_->destroy(megaVb_);
      megaVbCap_ = std::max<size_t>(vbBytes + vbBytes / 2u, std::max<size_t>(megaVbCap_ + megaVbCap_ / 2u, 65536u));
      megaVb_ = dev_->createBuffer({megaVbCap_, rhi::BufferUsage::Vertex, false, 0u, false, rt}, nullptr);
    }
    if (ibBytes > megaIbCap_ || megaIb_.isNull()) {
      if (!megaIb_.isNull()) dev_->destroy(megaIb_);
      megaIbCap_ = std::max<size_t>(ibBytes + ibBytes / 2u, std::max<size_t>(megaIbCap_ + megaIbCap_ / 2u, 32768u));
      megaIb_ = dev_->createBuffer({megaIbCap_, rhi::BufferUsage::Index, false, 0u, false, rt}, nullptr);
    }
    if (!megaVb_.isNull() && !megaIb_.isNull()) {
      dev_->updateBuffer(megaVb_, vb.data(), vbBytes);
      dev_->updateBuffer(megaIb_, ib.data(), ibBytes);
      megaVbUsed_ = totalVerts;
      megaIbUsed_ = totalIdx;
      bytesLast_ += vbBytes + ibBytes;
    }
    ++layoutSerial_;
    return true;
  }

  bool uploadGroups(const EntityManager& em) {
    const u32 ng = em.groupCount();
    groupCount_ = ng;
    if (ng == 0) { ++layoutSerial_; return true; }
    if (ng > groupsCap_ || groups_.isNull()) {
      const u32 cap = std::max<u32>(64u, ng + ng / 2u);
      if (!groups_.isNull()) dev_->destroy(groups_);
      groups_ = dev_->createBuffer({static_cast<size_t>(cap) * sizeof(EmGroupGPU), rhi::BufferUsage::Storage, false, static_cast<u32>(sizeof(EmGroupGPU))}, nullptr);
      if (groups_.isNull()) { groupsCap_ = 0; return false; }
      groupsCap_ = cap;
    }
    groupsScratch_.assign(ng, {});
    for (u32 g = 0; g < ng; ++g) {
      const EmGroup& gr = em.groups()[g];
      const EmMeshRecord& mr = em.mesh(gr.mesh);
      if (mr.lodCount == 0 || mr.combined.pos.empty()) continue;   // malha liberada (grupo vazio): mantem entrada zerada e evita underflow em lodCount - 1
      const MeshGpu mg = gr.mesh < meshes_.size() ? meshes_[gr.mesh] : MeshGpu{};
      EmGroupGPU& t = groupsScratch_[g];
      t.sphere[0] = mr.bounds.center[0]; t.sphere[1] = mr.bounds.center[1]; t.sphere[2] = mr.bounds.center[2];
      t.sphere[3] = mr.bounds.valid ? mr.bounds.radius : -1.f;   // raio < 0 = bounds invalidos: nunca culla
      t.info[0] = gr.rangeStart; t.info[1] = gr.cap; t.info[2] = mr.lodCount; t.info[3] = 0;
      for (u32 l = 0; l < kEmMaxLods; ++l) {
        const EmMeshLod& ml = mr.lod[std::min(l, mr.lodCount - 1)];
        t.lodFirst[l] = mg.indexOffset + ml.firstIndex; t.lodIndices[l] = ml.indexCount; t.lodBase[l] = mg.vertexOffset + ml.baseVertex;
      }
    }
    dev_->updateBuffer(groups_, groupsScratch_.data(), groupsScratch_.size() * sizeof(EmGroupGPU));
    bytesLast_ += groupsScratch_.size() * sizeof(EmGroupGPU);
    ++layoutSerial_;
    return true;
  }

  // Buffers de saida do culling: indices visiveis (um por faixa de cada grupo) e args (3 por grupo).
  bool ensureVisArgs(const EntityManager& em) {
    const u32 vcap = std::max(1u, em.visibleCapacity());
    if (vcap > visCap_ || vis_.isNull()) {
      const u32 cap = std::max<u32>(vcap, visCap_ + visCap_ / 2u);
      if (!vis_.isNull()) dev_->destroy(vis_);
      vis_ = dev_->createBuffer({static_cast<size_t>(cap) * 4u, rhi::BufferUsage::StorageRW, false, 4u, true}, nullptr);
      if (vis_.isNull()) { visCap_ = 0; return false; }
      visCap_ = cap;
    }
    const u32 ac = std::max(1u, groupCount_ * kEmMaxLods);
    if (ac > argsCap_ || args_.isNull()) {
      const u32 cap = std::max<u32>(ac, argsCap_ + argsCap_ / 2u);
      if (!args_.isNull()) dev_->destroy(args_);
      args_ = dev_->createBuffer({static_cast<size_t>(cap) * sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false, 0u}, nullptr);
      if (args_.isNull()) { argsCap_ = 0; return false; }
      argsCap_ = cap;
    }
    return true;
  }

  // Regrava todas as instancias em fatias (memoria temporaria limitada), preenchidas em paralelo.
  void bulkUpload(const EntityManager& em, u32 n) {
    constexpr u32 kSlice = 65536;
    for (u32 first = 0; first < n; first += kSlice) {
      const u32 cnt = std::min(kSlice, n - first);
      sliceInst_.resize(cnt); sliceMeta_.resize(cnt); sliceBounds_.resize(cnt);
      tool::parallelFor(cnt, 2048, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
          const u32 d = first + static_cast<u32>(k);
          em.fillInstance(d, sliceInst_[k]);
          sliceMeta_[k] = {em.groupAt(d), em.flagsAt(d)};
          const SphereBounds sb = em.sphereAt(d);
          sliceBounds_[k] = sb.valid ? Bounds4{sb.center[0], sb.center[1], sb.center[2], sb.radius}
                                     : Bounds4{0.f, 0.f, 0.f, -1.f};
        }
      });
      dev_->updateBufferRange(inst_, static_cast<size_t>(first) * sizeof(InstanceGPU), sliceInst_.data(), static_cast<size_t>(cnt) * sizeof(InstanceGPU));
      dev_->updateBufferRange(meta_, static_cast<size_t>(first) * 8u, sliceMeta_.data(), static_cast<size_t>(cnt) * 8u);
      dev_->updateBufferRange(bounds_, static_cast<size_t>(first) * 16u, sliceBounds_.data(), static_cast<size_t>(cnt) * 16u);
      bytesLast_ += static_cast<u64>(cnt) * (sizeof(InstanceGPU) + 8u + 16u);
    }
  }

  bool ensurePack(rhi::BufferId& buf, u32& cap, size_t need, size_t stride) {
    if (need <= cap && !buf.isNull()) return true;
    if (!buf.isNull()) dev_->destroy(buf);
    const u32 n = static_cast<u32>(std::max<size_t>(need, 1024));
    // USAGE_DEFAULT (dynamic = false): evita consumir o DynamicHeapSize fixo do Vulkan em uploads grandes de scatter.
    buf = dev_->createBuffer({static_cast<size_t>(n) * stride, rhi::BufferUsage::Storage, false, static_cast<u32>(stride)}, nullptr);
    cap = buf.isNull() ? 0 : n;
    return !buf.isNull();
  }

  void scatterFull(const EntityManager& em, const std::vector<u32>& list) {
    for (size_t at = 0; at < list.size(); at += kScatterChunk) {
      const size_t cnt = std::min(kScatterChunk, list.size() - at);
      if (!ensurePack(fullPack_, fullPackCap_, kScatterChunk, sizeof(EmFullPacket))) { needBulk_ = true; return; }
      packFull_.resize(cnt);
      tool::parallelFor(cnt, 1024, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
          const u32 d = list[at + k];
          EmFullPacket& p = packFull_[k];
          p.head[0] = d; p.head[1] = em.groupAt(d); p.head[2] = em.flagsAt(d); p.head[3] = 0;
          em.fillInstance(d, p.inst);
        }
      });
      dev_->updateBuffer(fullPack_, packFull_.data(), cnt * sizeof(EmFullPacket));
      EmScatterCB cb{{static_cast<u32>(cnt), 0, 0, 0}};
      dev_->updateBuffer(scatterCb_, &cb, sizeof cb);
      auto c = dev_->beginCommands();
      c->setPipeline(pipeFull_);
      c->setUniform(0, scatterCb_);
      c->setStorage(0, fullPack_);
      c->setStorage(1, groups_);
      c->setStorageRW(0, inst_);
      c->setStorageRW(1, meta_);
      c->setStorageRW(2, bounds_);
      c->dispatch(static_cast<u32>((cnt + 63) / 64), 1, 1);
      dev_->submit(*c);
      bytesLast_ += cnt * sizeof(EmFullPacket);
      fullLast_ += static_cast<u32>(cnt);
    }
  }

  void scatterXform(const EntityManager& em, const std::vector<u32>& list) {
    for (size_t at = 0; at < list.size(); at += kScatterChunk) {
      const size_t cnt = std::min(kScatterChunk, list.size() - at);
      if (!ensurePack(xformPack_, xformPackCap_, kScatterChunk, sizeof(EmXformPacket))) { needBulk_ = true; return; }
      packXform_.resize(cnt);
      tool::parallelFor(cnt, 1024, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) {
          const u32 d = list[at + k];
          EmXformPacket& p = packXform_[k];
          p.head[0] = d; p.head[1] = em.groupAt(d); p.head[2] = p.head[3] = 0;
          em.fillWorld(d, p.world);
        }
      });
      dev_->updateBuffer(xformPack_, packXform_.data(), cnt * sizeof(EmXformPacket));
      EmScatterCB cb{{static_cast<u32>(cnt), 0, 0, 0}};
      dev_->updateBuffer(scatterCb_, &cb, sizeof cb);
      auto c = dev_->beginCommands();
      c->setPipeline(pipeXform_);
      c->setUniform(0, scatterCb_);
      c->setStorage(0, xformPack_);
      c->setStorage(1, groups_);
      c->setStorageRW(0, inst_);
      c->setStorageRW(1, bounds_);
      c->dispatch(static_cast<u32>((cnt + 63) / 64), 1, 1);
      dev_->submit(*c);
      bytesLast_ += cnt * sizeof(EmXformPacket);
      xformLast_ += static_cast<u32>(cnt);
    }
  }

  rhi::IDevice* dev_ = nullptr;
  bool ready_ = false, needBulk_ = true, culled_ = false, bulkLast_ = false;
  rhi::ShaderId shFull_, shXform_, shReset_, shCull_;
  rhi::PipelineId pipeFull_, pipeXform_, pipeReset_, pipeCull_;
  rhi::BufferId megaVb_, megaIb_;
  size_t megaVbCap_ = 0, megaIbCap_ = 0, megaVbUsed_ = 0, megaIbUsed_ = 0;
  rhi::BufferId inst_, meta_, bounds_, groups_, vis_, args_, fullPack_, xformPack_, cullCb_, scatterCb_;
  u32 instCap_ = 0, groupsCap_ = 0, visCap_ = 0, argsCap_ = 0, fullPackCap_ = 0, xformPackCap_ = 0;
  u32 count_ = 0, groupCount_ = 0;
  u64 layoutSerial_ = 0, contentSerial_ = 0, bytesLast_ = 0, failures_ = 0, emUid_ = 0;
  u32 fullLast_ = 0, xformLast_ = 0;
  std::vector<MeshGpu> meshes_;
  std::vector<InstanceGPU> sliceInst_;
  struct Meta2 { u32 group, flags; };
  struct Bounds4 { f32 x, y, z, r; };
  std::vector<Meta2> sliceMeta_;
  std::vector<Bounds4> sliceBounds_;
  std::vector<EmFullPacket> packFull_;
  std::vector<EmXformPacket> packXform_;
  std::vector<EmGroupGPU> groupsScratch_;
};

}  // namespace tool::render
