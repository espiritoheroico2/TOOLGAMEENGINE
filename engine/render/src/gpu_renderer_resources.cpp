// ToolEngine - Gerenciamento de recursos, texturas, alvos, EM e hot-reload do GpuRenderer.
#include "tool/render/gpu_renderer.hpp"

#include <cstdlib>

namespace tool {

void GpuRenderer::resize(u32 w, u32 h) {
  if (!dev_) return;
  w_ = std::max(1u, w); h_ = std::max(1u, h);
  const u64 key = (static_cast<u64>(w_) << 32) | h_;
  auto it = targets_.find(key);
  if (it == targets_.end()) {
    Target t;
    t.color = dev_->createTexture({w_, h_, 1, colorFmt_, true}, nullptr);
    t.depth = dev_->createTexture({w_, h_, 1, rhi::Format::D32F, true}, nullptr);
    t.gbuf = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA16F, true}, nullptr);
    it = targets_.emplace(key, t).first;
  }
  it->second.lastUse = frame_;
  color_ = it->second.color; depth_ = it->second.depth; gbuf_ = it->second.gbuf;
  aoRaw_ = ao_ = bloomA_ = bloomB_ = outFull_ = glow_ = ssr_ = sssMask_ = sssTmp_ = kNullHandle;   // nascem no end(), so se o quadro usar (acquireEffectTargets)
  defGbuf0_ = it->second.defGbuf0; defGbuf1_ = it->second.defGbuf1; defGbuf2_ = it->second.defGbuf2; defDepth_ = it->second.defDepth;
  for (auto i = targets_.begin(); i != targets_.end();) {
    const u64 age = frame_ - i->second.lastUse;
    // Os 2 ultimos tamanhos ficam (Scene e Game): recriar os alvos a cada troca de aba custava 17 a 29 ms.
    if ((targets_.size() > 2 && age > 120) || (targets_.size() > 3 && age >= 2)) { destroyTarget(i->second); i = targets_.erase(i); }
    else ++i;
  }
}

bool GpuRenderer::setPersistentScene(const std::vector<PersistentItem>& items) {
  clearPersistentScene();
  if (!persistentSupported() || items.empty()) return false;
  if (pipes_.white.isNull()) pipes_.white = makeWhite();
  struct Key { const Mesh* mesh; u64 meshKey, tex; u32 idx; };
  std::vector<Key> keys;
  keys.reserve(items.size());
  for (size_t i = 0; i < items.size(); ++i) {
    const PersistentItem& it = items[i];
    if (!it.mesh || it.mesh->idx.empty()) continue;
    GpuMesh& g = upload(*it.mesh);
    if (g.index.isNull()) continue;
    keys.push_back({it.mesh, meshSortKey(&g), textureKey(makeDraw(&g, it.world, it.mat)), static_cast<u32>(i)});
  }
  if (keys.empty()) return false;
  // Agrupa por (malha, textura) como o planejador de lotes; ordem estavel preserva a ordem da cena dentro do lote.
  std::stable_sort(keys.begin(), keys.end(), [](const Key& a, const Key& b) { return a.meshKey != b.meshKey ? a.meshKey < b.meshKey : a.tex < b.tex; });
  const size_t n = keys.size();
  std::vector<InstanceGPU> inst(n);
  std::vector<f32> motion(n * 4);
  persistBatches_.clear();
  for (size_t k = 0; k < n; ++k) {
    const PersistentItem& it = items[keys[k].idx];
    GpuMesh& g = upload(*it.mesh);
    const Draw d = makeDraw(&g, it.world, it.mat);
    inst[k] = makeInstanceGPU(d, 1.f);
    std::memcpy(&motion[k * 4], it.motion, sizeof it.motion);
    const bool fresh = persistBatches_.empty() || keys[k].mesh != keys[k - 1].mesh || keys[k].tex != keys[k - 1].tex || persistBatches_.back().count >= 4096u;
    if (fresh) {
      PersistBatch pb;
      pb.mesh = it.mesh; pb.tex = d.tex; pb.ntex = d.ntex; pb.doubleSided = d.mat.doubleSided; pb.textureNearest = d.mat.textureNearest; pb.first = static_cast<u32>(k);
      persistBatches_.push_back(pb);
    }
    ++persistBatches_.back().count;
  }
  const size_t nb = persistBatches_.size();
  if (nb > 65535u) { persistBatches_.clear(); return false; }
  std::vector<CullBatchGPU> cb(nb);
  persistArgsCpu_.assign(nb, rhi::DrawIndexedIndirectArgs{});
  persistMaxCount_ = 0;
  for (size_t b = 0; b < nb; ++b) {
    const PersistBatch& pb = persistBatches_[b];
    const GpuMesh& g = upload(*pb.mesh);
    cb[b].first = pb.first; cb[b].count = pb.count; cb[b].indexCount = g.count; cb[b].argsIndex = static_cast<u32>(b);
    cb[b].sphere[0] = g.bounds.center[0]; cb[b].sphere[1] = g.bounds.center[1]; cb[b].sphere[2] = g.bounds.center[2];
    cb[b].sphere[3] = g.bounds.valid ? g.bounds.radius : -1.f;
    persistArgsCpu_[b].indexCount = g.count;
    persistArgsCpu_[b].firstInstance = pb.first;
    persistMaxCount_ = std::max(persistMaxCount_, pb.count);
  }
  persistInst_ = dev_->createBuffer({n * sizeof(InstanceGPU), rhi::BufferUsage::Storage, false, static_cast<u32>(sizeof(InstanceGPU))}, inst.data());
  persistMotion_ = dev_->createBuffer({n * 4 * sizeof(f32), rhi::BufferUsage::Storage, false, 16u}, motion.data());
  persistBatchBuf_ = dev_->createBuffer({nb * sizeof(CullBatchGPU), rhi::BufferUsage::Storage, false, static_cast<u32>(sizeof(CullBatchGPU))}, cb.data());
  persistCompact_ = dev_->createBuffer({n * sizeof(InstanceGPU), rhi::BufferUsage::StorageRW, false, static_cast<u32>(sizeof(InstanceGPU))}, nullptr);
  persistArgs_ = dev_->createBuffer({nb * sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false, 0u}, nullptr);
  if (persistInst_.isNull() || persistMotion_.isNull() || persistBatchBuf_.isNull() || persistCompact_.isNull() || persistArgs_.isNull()) { clearPersistentScene(); return false; }
  persistCount_ = static_cast<u32>(n);
  persistBuildBytes_ = n * (sizeof(InstanceGPU) + 16u) + nb * sizeof(CullBatchGPU);
  ++persistBuilds_;
  persistReady_ = true;
  return true;
}

void GpuRenderer::clearPersistentScene() {
  if (dev_) for (auto* h : {&persistInst_, &persistMotion_, &persistBatchBuf_, &persistCompact_, &persistArgs_}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
  persistBatches_.clear(); persistArgsCpu_.clear(); persistReady_ = false; persistFrame_ = false; persistCount_ = 0; persistMaxCount_ = 0;
}

rhi::TextureId GpuRenderer::textureFor(const Texture* t, f32& tw, f32& th, render::MipMode mode, f32 alphaCutoff) {
  tw = th = 0.f;
  if (!dev_ || !t || !t->valid() || t->id == 0) return pipes_.white;
  tw = static_cast<f32>(t->w); th = static_cast<f32>(t->h);
  const TexCacheKey key{t->id, mode};
  if (auto it = texs_.find(key); it != texs_.end() && !it->second.isNull()) return it->second;
  rhi::TextureId id = kNullHandle;
  const bool hasRgba = t->rgba.size() == static_cast<size_t>(t->w) * t->h * 4u;
  auto bcBlockBytes = [](rhi::Format fmt) -> size_t {
    switch (fmt) {
    case rhi::Format::BC1_UNORM: case rhi::Format::BC4_UNORM: return 8u;
    case rhi::Format::BC3_UNORM: case rhi::Format::BC5_UNORM: case rhi::Format::BC7_UNORM: return 16u;
    default: return 0u;
    }
  };
  auto uploadBcMips = [&](const std::vector<std::vector<u8>>& mips, rhi::Format fmt) -> rhi::TextureId {
    const size_t blockBytes = bcBlockBytes(fmt);
    if (blockBytes == 0 || mips.empty() || mips.size() > render::mipLevelCount(t->w, t->h)) return kNullHandle;
    std::vector<const void*> subs(mips.size());
    u32 mw = t->w, mh = t->h;
    for (size_t i = 0; i < mips.size(); ++i) {
      if (mips[i].size() != static_cast<size_t>((mw + 3u) / 4u) * ((mh + 3u) / 4u) * blockBytes) return kNullHandle;
      subs[i] = mips[i].data();
      mw = std::max(1u, mw >> 1);
      mh = std::max(1u, mh >> 1);
    }
    return dev_->createTextureMips({t->w, t->h, static_cast<u32>(subs.size()), fmt, false}, subs.data());
  };
  if (t->hasBc1Mips()) id = uploadBcMips(t->bc1Mips, rhi::Format::BC1_UNORM);
  else if (t->hasBc3Mips()) id = uploadBcMips(t->bc3Mips, rhi::Format::BC3_UNORM);
  else if (t->hasBc4Mips()) id = uploadBcMips(t->bc4Mips, rhi::Format::BC4_UNORM);
  else if (t->hasBc5Mips()) id = uploadBcMips(t->bc5Mips, rhi::Format::BC5_UNORM);
  else if (t->hasBc7Mips()) id = uploadBcMips(t->bc7Mips, rhi::Format::BC7_UNORM);
  if (id.isNull()) {
    if (t->hasBc1()) {
      if (hasRgba) {
        auto mips = render::generateMips(t->rgba.data(), t->w, t->h, mode, alphaCutoff);
        std::vector<std::vector<u8>> bcMips(mips.size());
        std::vector<const void*> subs(1 + mips.size());
        subs[0] = t->bc1.data();
        for (size_t i = 0; i < mips.size(); ++i) {
          render::encodeBc1Fast(mips[i].rgba.data(), mips[i].w, mips[i].h, bcMips[i]);
          subs[1 + i] = bcMips[i].data();
        }
        id = dev_->createTextureMips({t->w, t->h, static_cast<u32>(subs.size()), rhi::Format::BC1_UNORM, false}, subs.data());
      } else {
        id = dev_->createTexture({t->w, t->h, 1, rhi::Format::BC1_UNORM, false}, t->bc1.data());
      }
    } else if (t->hasBc3()) {
      id = dev_->createTexture({t->w, t->h, 1, rhi::Format::BC3_UNORM, false}, t->bc3.data());
    } else if (t->hasBc4()) {
      if (hasRgba) {
        auto mips = render::generateMips(t->rgba.data(), t->w, t->h, mode, alphaCutoff);
        std::vector<std::vector<u8>> bcMips(mips.size());
        std::vector<const void*> subs(1 + mips.size());
        subs[0] = t->bc4.data();
        for (size_t i = 0; i < mips.size(); ++i) {
          render::encodeBc4Fast(mips[i].rgba.data(), mips[i].w, mips[i].h, bcMips[i]);
          subs[1 + i] = bcMips[i].data();
        }
        id = dev_->createTextureMips({t->w, t->h, static_cast<u32>(subs.size()), rhi::Format::BC4_UNORM, false}, subs.data());
      } else {
        id = dev_->createTexture({t->w, t->h, 1, rhi::Format::BC4_UNORM, false}, t->bc4.data());
      }
    } else if (t->hasBc5()) {
      id = dev_->createTexture({t->w, t->h, 1, rhi::Format::BC5_UNORM, false}, t->bc5.data());
    } else if (hasRgba) {
      auto mips = render::generateMips(t->rgba.data(), t->w, t->h, mode, alphaCutoff);
      std::vector<const void*> subs(1 + mips.size());
      subs[0] = t->rgba.data();
      for (size_t i = 0; i < mips.size(); ++i) subs[1 + i] = mips[i].rgba.data();
      id = dev_->createTextureMips({t->w, t->h, static_cast<u32>(subs.size()), rhi::Format::RGBA8, false}, subs.data());
    }
  }
  const bool firstTry = texs_.insert_or_assign(key, id).second;   // falhou: guarda nulo (tenta de novo, mas avisa uma vez so)
  if (id.isNull()) { tw = th = 0.f; if (firstTry) debug().report("TOOL-W163", Severity::Warning, "textura " + std::to_string(t->id) + " (" + std::to_string(t->w) + "x" + std::to_string(t->h) + ") nao foi para a GPU: o objeto aparece branco"); return pipes_.white; }
  return id;
}

void GpuRenderer::setSssPrismatic(bool enabled, Vec3 shadow, Vec3 neutral, Vec3 highlight, f32 wrap, f32 strength) {
  sssShadow_[0] = shadow.x; sssShadow_[1] = shadow.y; sssShadow_[2] = shadow.z; sssShadow_[3] = std::clamp(wrap, 0.f, 1.f);
  sssNeutral_[0] = neutral.x; sssNeutral_[1] = neutral.y; sssNeutral_[2] = neutral.z; sssNeutral_[3] = std::clamp(strength, 0.f, 1.f);
  sssHighlight_[0] = highlight.x; sssHighlight_[1] = highlight.y; sssHighlight_[2] = highlight.z; sssHighlight_[3] = enabled ? 1.f : 0.f;
}

void GpuRenderer::setSssProfiles(const SssProfileGPU* profiles, u32 count, bool anyPhysicalSss) {
  sssProfilesCpu_.fill(SssProfileGPU{});
  if (profiles && count > 64u) {
    debug().report("TOOL-W176", Severity::Warning,
      "SssProfileGPU: limite de 64 perfis excedido (" + std::to_string(count - 64u) + " truncado(s))");
  }
  const u32 n = profiles ? std::min(count, 64u) : 0u;
  if (n > 0u) std::memcpy(sssProfilesCpu_.data(), profiles, static_cast<size_t>(n) * sizeof(SssProfileGPU));
  sssCallerCount_ = n;
  sssCallerAnyPhysical_ = anyPhysicalSss;
  sssCallerSet_ = true;
  sssProfilesDirty_ = true;
}

bool GpuRenderer::requestPbrHotReload() {
  if (!dev_ || dev_->backend() == rhi::Backend::GLES || hlslDir_.empty()) return false;
  if (shaderReloadBusy_) return false;
  shaderReloadBusy_ = true;
  const std::string dir = hlslDir_;
  shaderReloadFut_ = std::async(std::launch::async, [dir]() -> std::string {
    std::string out;
    if (!loadHlsl(dir, "pbr.hlsl", out)) return {};
    return out;
  });
  return true;
}

int GpuRenderer::pollPbrHotReload(std::string* msgOut) {
  if (!shaderReloadBusy_ || !shaderReloadFut_.valid()) return 0;
  if (shaderReloadFut_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return 0;
  shaderReloadBusy_ = false;
  const std::string src = shaderReloadFut_.get();
  if (!dev_ || src.empty()) {
    if (msgOut) *msgOut = "Shader reload failed: could not read pbr.hlsl / surface_common.hlsl";
    return -1;
  }
  const std::size_t errBefore = debug().count(Severity::Error);
  rhi::ShaderDesc vs; vs.stage = rhi::ShaderStage::Vertex; vs.entry = "VSMain"; vs.name = "pbr.vs"; vs.source = src; vs.separateSamplers = true;
  rhi::ShaderDesc ps; ps.stage = rhi::ShaderStage::Pixel; ps.entry = "PSMain"; ps.name = "pbr.ps"; ps.source = src; ps.separateSamplers = true;
  const rhi::ShaderId nVs = dev_->createShader(vs);
  const rhi::ShaderId nPs = dev_->createShader(ps);
  const rhi::ShaderId nEmi = dev_->createShader(render::EmissionPass::shaderDesc(src, true));
  rhi::ShaderId nVsEm = kNullHandle;
  if (emReady_) { rhi::ShaderDesc evs = vs; evs.entry = "VSMainEm"; evs.name = "pbr.vsem"; nVsEm = dev_->createShader(evs); }
  auto drop = [&](rhi::ShaderId s) { if (!s.isNull()) dev_->destroy(s); };
  auto dropP = [&](rhi::PipelineId p) { if (!p.isNull()) dev_->destroy(p); };
  if (nVs.isNull() || nPs.isNull() || nEmi.isNull() || (emReady_ && nVsEm.isNull()) || debug().count(Severity::Error) > errBefore) {
    drop(nVs); drop(nPs); drop(nEmi); drop(nVsEm);
    if (msgOut) *msgOut = "Shader compile error (previous working shaders kept active; see Console)";
    return -1;
  }
  rhi::PipelineDesc pd; pd.vs = nVs; pd.ps = nPs; pd.name = "pbr"; pd.depthReverse = reversedZ_;
  pd.layout = {{3, 0}, {3, 12}, {2, 24}}; pd.vertexStride = 32; pd.instanceIndexSlot = true;
  pd.uniformNames = pbrUniformNames(); pd.textureNames = pbrTextureNames(normalSlot_); pd.storageNames = pbrStorageNames();
  pd.immutableSamplers = pbrImmutableSamplers();
  pd.color = colorFmt_;
  const rhi::PipelineId nPipe = dev_->createPipeline(pd);
  rhi::PipelineDesc dd = pd; dd.name = "pbr_ds"; dd.cull = rhi::CullMode::None;
  const rhi::PipelineId nPipeDs = dev_->createPipeline(dd);
  rhi::PipelineDesc td = pd; td.name = "transparent"; td.blend = true; td.depthWrite = false;
  const rhi::PipelineId nTrans = dev_->createPipeline(td);
  rhi::PipelineDesc tds = td; tds.name = "transparent_ds"; tds.cull = rhi::CullMode::None;
  const rhi::PipelineId nTransDs = dev_->createPipeline(tds);
  const rhi::PipelineId nEmiPipe = dev_->createPipeline(render::EmissionPass::pipelineDesc(nVs, nEmi, reversedZ_));
  rhi::PipelineId nPipeEm = kNullHandle, nPipeEmDs = kNullHandle;
  if (emReady_) {
    rhi::PipelineDesc ep = pd; ep.vs = nVsEm; ep.name = "pbr_em"; ep.storageNames = pbrStorageNames(); ep.storageNames.push_back("VisIdx");
    nPipeEm = dev_->createPipeline(ep);
    rhi::PipelineDesc eds = ep; eds.name = "pbr_em_ds"; eds.cull = rhi::CullMode::None;
    nPipeEmDs = dev_->createPipeline(eds);
  }
  if (nPipe.isNull() || nTrans.isNull() || nEmiPipe.isNull() || (emReady_ && (nPipeEm.isNull() || nPipeEmDs.isNull()))) {
    dropP(nPipe); dropP(nPipeDs); dropP(nTrans); dropP(nTransDs); dropP(nEmiPipe); dropP(nPipeEm); dropP(nPipeEmDs);
    drop(nVs); drop(nPs); drop(nEmi); drop(nVsEm);
    if (msgOut) *msgOut = "Pipeline creation error during shader hot-reload (previous shaders kept)";
    return -1;
  }
  // Troca atomica: libera handles antigos e ativa os novos pipelines
  dropP(pipes_.pipe); dropP(pipes_.pipeDs); dropP(pipes_.transPipe); dropP(pipes_.transPipeDs);
  drop(pipes_.vs); drop(pipes_.ps);
  pipes_.pipe = nPipe; pipes_.pipeDs = nPipeDs; pipes_.transPipe = nTrans; pipes_.transPipeDs = nTransDs;
  pipes_.vs = nVs; pipes_.ps = nPs; emission_.adopt(*dev_, nEmi, nEmiPipe);
  if (emReady_) {
    dropP(pipes_.pipeEm); dropP(pipes_.pipeEmDs); drop(pipes_.vsEm);
    pipes_.pipeEm = nPipeEm; pipes_.pipeEmDs = nPipeEmDs; pipes_.vsEm = nVsEm;
  }
  if (msgOut) *msgOut = "Shader hot-reload OK (pbr.hlsl + surface_common.hlsl)";
  return 1;
}

bool GpuRenderer::readGpuVisibleCount(u32& out) {
  out = 0;
  if (!gpuCullFrame_ || !dev_) return false;
  std::vector<u8> raw;
  const size_t nb = opaquePlan_.batches.size();
  if (!dev_->readBuffer(drawArgs_, raw) || raw.size() < nb * sizeof(rhi::DrawIndexedIndirectArgs)) return false;   // args finais (frustum + oclusao)
  for (size_t i = 0; i < nb; ++i) {
    rhi::DrawIndexedIndirectArgs a{};
    std::memcpy(&a, raw.data() + i * sizeof a, sizeof a);
    out += a.instanceCount;
  }
  return true;
}

bool GpuRenderer::benchSync() {
  if (!dev_) return false;
  std::vector<u8> raw;
  if (persistReady_ && !persistArgs_.isNull()) return dev_->readBuffer(persistArgs_, raw);
  if (!emDrawArgs_.isNull()) return dev_->readBuffer(emDrawArgs_, raw);
  if (!drawArgs_.isNull()) return dev_->readBuffer(drawArgs_, raw);
  if (!cullArgsBuf_.isNull()) return dev_->readBuffer(cullArgsBuf_, raw);
  return false;
}

bool GpuRenderer::readGpuVisiblePositions(std::vector<std::array<f32, 3>>& out) {
  out.clear();
  if (!gpuCullFrame_ || !dev_) return false;
  std::vector<u8> args, inst;
  const size_t nb = opaquePlan_.batches.size();
  if (!dev_->readBuffer(drawArgs_, args) || args.size() < nb * sizeof(rhi::DrawIndexedIndirectArgs)) return false;
  if (!dev_->readBuffer(drawCompact_, inst)) return false;
  for (size_t i = 0; i < nb; ++i) {
    rhi::DrawIndexedIndirectArgs a{};
    std::memcpy(&a, args.data() + i * sizeof a, sizeof a);
    for (u32 j = 0; j < a.instanceCount; ++j) {
      const size_t at = (static_cast<size_t>(opaquePlan_.batches[i].first) + j) * sizeof(InstanceGPU);
      if (at + sizeof(InstanceGPU) > inst.size()) return false;
      f32 world[16];
      std::memcpy(world, inst.data() + at, sizeof world);
      out.push_back({world[12], world[13], world[14]});
    }
  }
  return true;
}

void GpuRenderer::forgetTexture(u64 id) {
  if (!dev_) return;
  bool erased = false;
  for (auto m : {render::MipMode::Color, render::MipMode::Normal, render::MipMode::AlphaCutoff}) {
    auto it = texs_.find({id, m});
    if (it != texs_.end()) { if (!it->second.isNull()) dev_->destroy(it->second); texs_.erase(it); erased = true; }
  }
  if (erased) emGroupSerial_ = ~0ull;   // os grupos do Entity Manager guardam handles de textura: refaz
}

u8 GpuRenderer::localSssMode(const Material::LocalSss& s) {
  if constexpr (HasSssMode<Material::LocalSss>::value) {
    if (s.mode != 0) return static_cast<u8>(std::clamp(s.mode, 0, 2));
  }
  return s.enabled ? 2u : 0u;
}

u8 GpuRenderer::localSssProfileIdx(const Material::LocalSss& s) {
  if constexpr (HasSssProfileIdx<Material::LocalSss>::value) {
    return s.profileIdx;
  } else {
    (void)s;
    return 0u;
  }
}

SssProfileGPU GpuRenderer::localSssToGpu(const Material::LocalSss& s) {
  const u8 m = localSssMode(s);
  if (m == 0u) return SssProfileGPU{};
  if constexpr (HasSssToGpu<Material::LocalSss>::value && HasSssMode<Material::LocalSss>::value) {
    if (s.mode != 0) return s.toGpu();
  }
  SssProfileGPU g{};
  g.p0[0] = 2.f;
  g.p2[0] = s.shadow.x; g.p2[1] = s.shadow.y; g.p2[2] = s.shadow.z; g.p2[3] = std::clamp(s.wrap, 0.f, 1.f);
  g.p3[0] = s.neutral.x; g.p3[1] = s.neutral.y; g.p3[2] = s.neutral.z; g.p3[3] = std::clamp(s.strength, 0.f, 1.f);
  g.p4[0] = s.highlight.x; g.p4[1] = s.highlight.y; g.p4[2] = s.highlight.z; g.p4[3] = 0.f;
  return g;
}

void GpuRenderer::prepareSssFrame(const render::Frustum& cameraFrustum) {
  frameSssProfiles_ = sssProfilesCpu_;
  if (sssCallerCount_ == 0u) frameSssProfiles_[0] = SssProfileGPU{};
  u32 nextSlot = std::max<u32>(1u, sssCallerCount_);
  const u32 autoBase = nextSlot;
  bool anyPhys = sssCallerAnyPhysical_ || !sssMaskDraws_.empty();
  auto assignSlot = [&](const Material::LocalSss& s) -> u8 {
    const u8 idx = localSssProfileIdx(s);
    if (idx > 0u && idx < 64u) {
      const SssProfileGPU& prof = frameSssProfiles_[idx];
      if (prof.p0[0] > 0.5f && prof.p0[0] < 1.5f) anyPhys = true;
      return idx;
    }
    if (localSssMode(s) == 0u) return 0u;
    const SssProfileGPU g = localSssToGpu(s);
    if (g.p0[0] > 0.5f && g.p0[0] < 1.5f) anyPhys = true;
    for (u32 k = autoBase; k < nextSlot; ++k) {
      if (std::memcmp(&frameSssProfiles_[k], &g, sizeof g) == 0) return static_cast<u8>(k);
    }
    if (nextSlot < 64u) {
      frameSssProfiles_[nextSlot] = g;
      return static_cast<u8>(nextSlot++);
    }
    return 0u;
  };
  drawSssSlots_.assign(draws_.size(), 0u);
  for (size_t i = 0; i < draws_.size(); ++i) {
    const Draw& d = draws_[i];
    if (d.shadowOnly) continue;
    const u8 slot = assignSlot(d.mat.localSss);
    drawSssSlots_[i] = slot;
    if (slot > 0u) {
      const SssProfileGPU& prof = frameSssProfiles_[slot];
      if (prof.p0[0] > 0.5f && prof.p0[0] < 1.5f) {
        const render::SphereBounds wb = render::transformSphere(d.world.m, d.mesh->bounds);
        if (render::sphereInFrustum(cameraFrustum, wb)) {
          sssMaskDraws_.push_back({d.mesh, d.world, {prof.p1[0], prof.p1[1], prof.p1[2]}, prof.p0[1], d.mat.doubleSided});
        }
      }
    }
  }
  tdrawSssSlots_.assign(tdraws_.size(), 0u);
  for (size_t i = 0; i < tdraws_.size(); ++i) {
    tdrawSssSlots_[i] = assignSlot(tdraws_[i].mat.localSss);
  }
  anyPhysicalSss_ = anyPhys || !sssMaskDraws_.empty();
  if (!pipes_.sssProfilesBuf.isNull() && (nextSlot > autoBase || sssCallerSet_ || sssProfilesDirty_)) {
    GpuZoneScope z(dev_, "upload");
    dev_->updateBuffer(pipes_.sssProfilesBuf, frameSssProfiles_.data(), frameSssProfiles_.size() * sizeof(SssProfileGPU));
    sssProfilesDirty_ = false;
  }
}

bool GpuRenderer::transientAliasEnabled() {
  static const bool enabled = []() {
    const char* v = std::getenv("TOOL_RT_ALIAS");
    return !v || v[0] != '0' || v[1] != '\0';
  }();
  return enabled;
}

rhi::TextureId GpuRenderer::acquireAliasSlot(u64 key, u32 localIdx, u32 w, u32 h, rhi::Format fmt) {
  if (!dev_ || w == 0 || h == 0) return kNullHandle;
  auto& pool = aliasPools_[key];
  for (const AliasSlot& s : pool) {
    if (s.w == w && s.h == h && s.fmt == fmt && s.localIdx == localIdx) return s.tex;
  }
  const rhi::TextureId tex = dev_->createTexture({w, h, 1, fmt, true}, nullptr);
  if (!tex.isNull()) pool.push_back({w, h, fmt, localIdx, tex});
  return tex;
}

void GpuRenderer::acquireEffectTargets(const render::ScreenPlan& plan) {
  auto it = targets_.find((static_cast<u64>(w_) << 32) | h_);
  if (!dev_ || it == targets_.end()) return;
  Target& t = it->second;
  const u32 hw = std::max(1u, w_ / 2), hh = std::max(1u, h_ / 2);
  aoRaw_ = t.aoRaw.acquire(*dev_, ssaoOn_ && !gtaoActive(), {w_, h_, 1, rhi::Format::R8, true}, frame_);
  ao_ = t.ao.acquire(*dev_, ssaoOn_, {w_, h_, 1, rhi::Format::R8, true}, frame_);
  glow_ = t.glow.acquire(*dev_, bloomOn_, {w_, h_, 1, rhi::Format::R11G11B10F, true}, frame_);
  if (!transientAliasEnabled()) {
    bloomA_ = t.bloomA.acquire(*dev_, bloomOn_, {hw, hh, 1, rhi::Format::RGBA16F, true}, frame_);
    bloomB_ = t.bloomB.acquire(*dev_, bloomOn_, {hw, hh, 1, rhi::Format::RGBA16F, true}, frame_);
    ssr_ = t.ssr.acquire(*dev_, plan.uses(render::ScreenImage::Ssr), {w_, h_, 1, colorFmt_, true}, frame_);   // cena + reflexo
    const bool sss = sssFrame();
    sssMask_ = t.sssMask.acquire(*dev_, sss, {w_, h_, 1, rhi::Format::RGBA16F, true}, frame_);
    sssTmp_ = t.sssTmp.acquire(*dev_, sss, {w_, h_, 1, rhi::Format::RGBA16F, true}, frame_);
    outFull_ = t.out.acquire(*dev_, bloomOn_ || plan.uses(render::ScreenImage::Full), {w_, h_, 1, colorFmt_, true}, frame_);
    return;
  }
  const u64 key = (static_cast<u64>(w_) << 32) | h_;
  bloomA_ = bloomB_ = sssMask_ = sssTmp_ = kNullHandle;
  ssr_ = plan.uses(render::ScreenImage::Ssr) ? acquireAliasSlot(key, 0u, w_, h_, colorFmt_) : kNullHandle;
  outFull_ = (bloomOn_ || plan.uses(render::ScreenImage::Full)) ? acquireAliasSlot(key, 1u, w_, h_, colorFmt_) : kNullHandle;
}

void GpuRenderer::runSssSeparable(const Mat4& view, const Mat4& proj) {
  if (sssMask_.isNull() || sssTmp_.isNull()) { passFailed(render::RenderPassId::Sss); return; }
  sssMasks_.clear();
  for (const SssMaskDraw& d : sssMaskDraws_) sssMasks_.push_back({d.mesh->vertex, d.mesh->index, d.mesh->count, d.world, d.scatterColor, d.radius, d.doubleSided});
  sssPass_.run(*dev_, sssMasks_, {gbuf_, depth_, color_, sssMask_, sssTmp_},
               {proj * view, proj.m[1][1], cam_.orthoHeight, cam_.ortho, w_, h_}, identityInstBuf_, screenTri(), &passStats(render::RenderPassId::Sss));
}

void GpuRenderer::planEmission() {
  render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Emission)]};
  emiCpu_.clear(); emiBatches_.clear();
  if (!emission_.ready()) return;
  planQueuedBatches(renderQueues_.emissive, emissionItemsScratch_, emissionPlan_, [&](u32 index) {
    return BatchItem{meshSortKey(draws_[index].mesh), 0};
  }, 4096);
  for (const u32 item : emissionPlan_.order) {
    const Draw& d = draws_[renderQueues_.emissive[item]];
    InstanceGPU inst{};
    std::memcpy(inst.world, &d.world, sizeof d.world);
    inst.emissive[0] = d.mat.emissive.x; inst.emissive[1] = d.mat.emissive.y; inst.emissive[2] = d.mat.emissive.z;
    emiCpu_.push_back(inst);
  }
  for (const InstanceBatch& b : emissionPlan_.batches) {
    const GpuMesh& m = *draws_[renderQueues_.emissive[emissionPlan_.order[b.first]]].mesh;
    emiBatches_.push_back({m.vertex, m.index, m.count, b.count, b.first});
  }
}

static std::array<rhi::TextureDesc, LightPrism::kMaxCsmCascades + 1> shadowTargetDescs(u32 res) {
  std::array<rhi::TextureDesc, LightPrism::kMaxCsmCascades + 1> descs{};
  for (u32 k = 0; k < LightPrism::kMaxCsmCascades; ++k)
    descs[k] = {res, res, 1, rhi::Format::R32F, true};
  descs[LightPrism::kMaxCsmCascades] = {res, res, 1, rhi::Format::D32F, true};
  return descs;
}

void GpuRenderer::prewarmShadowTargets(u32 res) {
  if (!dev_ || res == shW_) return;
  if (shWarmFut_.valid()) {
    if (shWarmRes_ == res) return;
    shWarmFut_.wait();
    dev_->dropPrecreatedTextures();
    shWarmRes_ = 0;
  }
  shWarmRes_ = res;
  rhi::IDevice* dev = dev_;
  shWarmFut_ = std::async(std::launch::async, [dev, descs = shadowTargetDescs(res)]() {
    for (const rhi::TextureDesc& td : descs) dev->precreateTexture(td);
  });
}

void GpuRenderer::ensureShadowTargets(u32 res) {
  if (shW_ == res && !shColor_[0].isNull()) return;
  if (shWarmFut_.valid()) { shWarmFut_.wait(); shWarmRes_ = 0; }
  for (auto& t : shColor_) if (!t.isNull()) dev_->destroy(t);
  if (!shDepth_.isNull()) dev_->destroy(shDepth_);
  const auto descs = shadowTargetDescs(res);
  for (u32 k = 0; k < LightPrism::kMaxCsmCascades; ++k) shColor_[k] = dev_->createTexture(descs[k], nullptr);
  shDepth_ = dev_->createTexture(descs[LightPrism::kMaxCsmCascades], nullptr);
  // Descarta sobras caso o pedido tenha mudado ou nao tenha sido consumido.
  dev_->dropPrecreatedTextures();
  shW_ = res; shRes_ = static_cast<int>(res); shadowValid_ = false;
  csmCache_.Invalidate(); csmKeyValid_ = false;
}

void GpuRenderer::ensurePointTargets(u32 res) {
  bool ready = pointW_ == res && !pointDepth_.isNull();
  for (const auto& t : pointStrip_) ready = ready && !t.isNull();
  if (ready) return;
  for (auto& light : pointFaceCache_) {
    for (PointFaceCache& face : light) {
      const bool hadCachedFace = face.valid;
      face = {};
      face.targetResetPending = hadCachedFace;
    }
  }
  for (auto& t : pointStrip_) if (!t.isNull()) dev_->destroy(t);
  if (!pointDepth_.isNull()) dev_->destroy(pointDepth_);
  for (auto& t : pointStrip_) t = dev_->createTexture({res, 6 * res, 1, rhi::Format::R32F, true}, nullptr);
  pointDepth_ = dev_->createTexture({res, 6 * res, 1, rhi::Format::D32F, true}, nullptr);
  pointW_ = res;
}

void GpuRenderer::releaseTargetCaches() {
  for (render::TargetLru* lru : {&sunVisLru_, &giHalfLru_, &giBlurLru_, &giLru_}) render::dropTargets(*dev_, *lru);
  giTex_ = kNullHandle;
  fsr4Lru_.clear([&](Fsr4Pair o) { dev_->destroy(o.raw); dev_->destroy(o.final); });
  sunVisTex_ = fsr4Raw_ = fsr4Final_ = kNullHandle;
}

void GpuRenderer::bindMaterialTextures(rhi::ICommandList& c, rhi::TextureId albedo, rhi::TextureId normal, bool nearest, u32 normalSlot) const {
  const rhi::TextureId a = albedo.isNull() ? pipes_.white : albedo;
  const rhi::TextureId n = normal.isNull() ? pipes_.white : normal;
  if (dev_->backend() == rhi::Backend::GLES) {
    const rhi::SamplerId smp = activeSampler(nearest);
    c.setTextureSampler(0, a, smp);
    if (normalSlot_) c.setTextureSampler(normalSlot, n, smp);
  } else {
    c.setTexture(0, a);
    if (normalSlot_) c.setTexture(normalSlot, n);
  }
}

GpuRenderer::Draw GpuRenderer::makeDraw(const GpuMesh* g, const Mat4& world, const Material& mat) {
  f32 tw = 0, th = 0;
  if (pipes_.white.isNull() && dev_) pipes_.white = makeWhite();
  const render::MipMode albedoMode = mat.alphaCutoff > 0.f ? render::MipMode::AlphaCutoff : render::MipMode::Color;
  const rhi::TextureId tex = textureFor(mat.albedoMap, tw, th, albedoMode, mat.alphaCutoff > 0.f ? mat.alphaCutoff : 0.5f);
  // Normal map do material: so cria/usa textura se o pipeline tem o slot; sem mapa fica a textura branca (nao e lida: forca 0).
  f32 nw = 0, nh = 0;
  rhi::TextureId ntex = normalSlot_ && mat.normalMap ? textureFor(mat.normalMap, nw, nh, render::MipMode::Normal) : pipes_.white;
  if (nw <= 0.f) ntex = pipes_.white;   // textura invalida: sem normal map
  Draw d{g, world, mat, tex, tw, th, ntex};
  if (nw <= 0.f) d.mat.normalMap = nullptr;   // marca "sem mapa" (makeInstanceGPU zera a forca)
  return d;
}

InstanceGPU GpuRenderer::makeInstanceGPU(const Draw& d, f32 alpha, u8 sssSlot) {
  InstanceGPU inst;
  std::memcpy(inst.world, &d.world, sizeof inst.world);
  inst.color[0] = d.mat.albedo.x; inst.color[1] = d.mat.albedo.y; inst.color[2] = d.mat.albedo.z; inst.color[3] = alpha;
  inst.metallic = d.mat.metallic; inst.roughness = d.mat.roughness;
  const u8 profIdx = sssSlot ? sssSlot : localSssProfileIdx(d.mat.localSss);
  inst.receiveShadow = render::packShadowAndSss(d.mat.receiveShadow, profIdx, d.mat.clampToRect);
  // Material avancado nas sobras do layout de 160 B: tiling xy em pad/texInfo.w, offset xy em emissive.w/fogColor.w,
  // forca do normal map + alpha cutoff empacotados em fogParams.w.
  inst.pad = d.mat.uvTiling[0];
  inst.texInfo[0] = d.tw; inst.texInfo[1] = d.th;
  inst.texInfo[2] = render::packShaderInfo(d.tw > 0.f, d.mat.shaderMode, d.mat.clearcoat, d.mat.transmission, 3u, d.mat.sspEnabled, d.mat.textureNearest, d.mat.alphaBlend);
  inst.texInfo[3] = d.mat.uvTiling[1];
  inst.emissive[0] = d.mat.emissive.x; inst.emissive[1] = d.mat.emissive.y; inst.emissive[2] = d.mat.emissive.z;
  inst.emissive[3] = d.mat.uvOffset[0];
  inst.fogColor[0] = d.mat.fogColor.x; inst.fogColor[1] = d.mat.fogColor.y; inst.fogColor[2] = d.mat.fogColor.z;
  inst.fogColor[3] = d.mat.uvOffset[1];
  inst.fogParams[0] = d.mat.fogStart; inst.fogParams[1] = d.mat.fogEnd; inst.fogParams[2] = d.mat.fogAmount;
  inst.fogParams[3] = packMaterialExtra(d.mat.normalMap ? d.mat.normalStrength : 0.f, d.mat.alphaCutoff);
  return inst;
}

bool GpuRenderer::ensureIdentityInstBuf(u32 needed) {
  if (needed == 0) return true;
  if (needed <= identityInstCap_ && !identityInstBuf_.isNull()) return true;
  u32 cap = identityInstCap_ ? identityInstCap_ : 65536u;
  while (cap < needed) {
    if (cap > (0xFFFFFFFFu >> 1)) { cap = needed; break; }
    cap *= 2u;
  }
  if (!identityInstBuf_.isNull()) { dev_->destroy(identityInstBuf_); identityInstBuf_ = kNullHandle; }
  std::vector<u32> ids(cap);
  for (u32 i = 0; i < cap; ++i) ids[i] = i;
  identityInstBuf_ = dev_->createBuffer({static_cast<size_t>(cap) * sizeof(u32), rhi::BufferUsage::Vertex, false}, ids.data());
  identityInstCap_ = identityInstBuf_.isNull() ? 0u : cap;
  return !identityInstBuf_.isNull();
}

void GpuRenderer::refreshEmGroupDraws() {
  const u64 serial = scene_.layoutSerial();
  const u32 ng = em_->groupCount();
  const bool layoutChanged = (serial != emGroupSerial_ || ng != emGroupDraw_.size());
  if (!layoutChanged && scene_.fullLast() == 0 && !scene_.bulkLast()) return;
  if (pipes_.white.isNull()) pipes_.white = makeWhite();
  if (layoutChanged) {
    emGroupDraw_.assign(ng, EmGroupDraw{});
    emHasDs_ = false;
    emGroupSerial_ = serial;
  }
  for (u32 g : em_->activeGroups()) {
    if (g >= ng) continue;
    EmGroupDraw& d = emGroupDraw_[g];
    if (!d.tex.isNull()) continue;
    const render::EmMaterialKey& k = em_->material(em_->groups()[g].material);
    f32 tw = 0.f, th = 0.f;
    d.tex = k.albedo ? textureFor(static_cast<const Texture*>(k.albedo), tw, th, render::MipMode::Color) : pipes_.white;
    d.ntex = (normalSlot_ && k.normal) ? textureFor(static_cast<const Texture*>(k.normal), tw, th, render::MipMode::Normal) : pipes_.white;
    d.ds = k.doubleSided && !pipes_.pipeEmDs.isNull();
    d.nearest = k.textureNearest;
    emHasDs_ = emHasDs_ || d.ds;
  }
}

void GpuRenderer::recordEmDraws(rhi::ICommandList& c, render::RenderPassId pass, bool withTex, int dsFilter, rhi::BufferId argsBuf,
                   const render::Frustum* frustum, bool shadowSides, u32 normalSlot) {
  const rhi::BufferId vb = scene_.megaVertex(), ib = scene_.megaIndex();
  if (vb.isNull() || ib.isNull()) return;
  c.setVertexBuffer(vb); c.setIndexBuffer(ib);
  if (!identityInstBuf_.isNull()) c.setInstanceBuffer(identityInstBuf_);
  const auto& groups = em_->groups();
  for (u32 g : em_->activeGroups()) {
    if (g >= groups.size() || g >= emGroupDraw_.size()) continue;
    const render::EmGroup& gr = groups[g];
    const EmGroupDraw& gd = emGroupDraw_[g];
    if (gr.count == 0 || (dsFilter >= 0 && (gd.ds ? 1 : 0) != dsFilter)) continue;
    if (frustum && gr.count == 1u) {
      render::SphereBounds gs;
      if (em_->singleGroupSphere(g, gs)) {
        const bool inFr = shadowSides ? render::sphereInFrustumSides(*frustum, gs) : render::sphereInFrustum(*frustum, gs);
        if (!inFr) continue;
      }
    }
    const render::EmMeshRecord& mr = em_->mesh(gr.mesh);
    if (withTex) bindMaterialTextures(c, gd.tex, gd.ntex, gd.nearest, normalSlot);
    for (u32 l = 0; l < mr.lodCount; ++l) {
      c.drawIndexedIndirect(argsBuf, (g * render::kEmMaxLods + l) * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
      stats_.passes[static_cast<std::size_t>(pass)].recordDraw(mr.lod[l].indexCount, gr.count);
      if (pass == render::RenderPassId::Opaque) ++emDraws_;
    }
  }
}

void GpuRenderer::addDraw(Draw&& d) {
  // Chave de movimento: objeto + ordem da peca (modelo com partes desenha varias vezes com a mesma chave). Sem consumidor fica 0 (sem custo).
  if (mvKeyOn_ && mvKey_ && !d.shadowOnly) d.mkey = mvKey_ * 1024u + std::min(mvKeyOrd_++, 1023u);
  (d.mat.transparent() ? tdraws_ : draws_).push_back(std::move(d));
}

bool GpuRenderer::ensureDeferredTargets() {
  if (!dev_ || w_ == 0 || h_ == 0) return false;
  const u64 key = (static_cast<u64>(w_) << 32) | h_;
  auto it = targets_.find(key);
  if (it == targets_.end()) return false;
  Target& t = it->second;
  if (t.defGbuf0.isNull()) t.defGbuf0 = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA8_SRGB, true}, nullptr);
  if (t.defGbuf1.isNull()) t.defGbuf1 = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA16F, true}, nullptr);
  if (t.defGbuf2.isNull()) t.defGbuf2 = dev_->createTexture({w_, h_, 1, rhi::Format::RGBA16F, true}, nullptr);
  if (t.defDepth.isNull()) t.defDepth = dev_->createTexture({w_, h_, 1, rhi::Format::R32F, true}, nullptr);
  defGbuf0_ = t.defGbuf0; defGbuf1_ = t.defGbuf1; defGbuf2_ = t.defGbuf2; defDepth_ = t.defDepth;
  return !defGbuf0_.isNull() && !defGbuf1_.isNull() && !defGbuf2_.isNull() && !defDepth_.isNull();
}

void GpuRenderer::destroyTarget(Target& t) {
  for (const auto& [k, val] : targets_) {
    if (&val != &t) continue;
    if (auto it = aliasPools_.find(k); it != aliasPools_.end()) {
      // Cada TextureId fisico do pool e destruido exatamente uma vez.
      for (const AliasSlot& s : it->second) if (!s.tex.isNull()) dev_->destroy(s.tex);
      aliasPools_.erase(it);
    }
    break;
  }
  for (auto* l : {&t.aoRaw, &t.ao, &t.bloomA, &t.bloomB, &t.out, &t.glow, &t.ssr, &t.sssMask, &t.sssTmp}) l->release(*dev_);
  dev_->destroy(t.color); dev_->destroy(t.depth); dev_->destroy(t.gbuf);
  if (!t.motion.isNull()) dev_->destroy(t.motion);
  if (!t.fsrDepth.isNull()) dev_->destroy(t.fsrDepth);
  if (!t.defGbuf0.isNull()) dev_->destroy(t.defGbuf0);
  if (!t.defGbuf1.isNull()) dev_->destroy(t.defGbuf1);
  if (!t.defGbuf2.isNull()) dev_->destroy(t.defGbuf2);
  if (!t.defDepth.isNull()) dev_->destroy(t.defDepth);
}

} // namespace tool
