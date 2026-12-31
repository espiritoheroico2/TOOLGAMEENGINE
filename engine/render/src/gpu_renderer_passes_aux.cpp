// ToolEngine - Iluminacao, sombras, culling/oclusao GPU, motion vectors e auxiliares do GpuRenderer.
#include "tool/render/gpu_renderer.hpp"

namespace tool {

namespace {
struct ScopedVolFixedDt {
  double prev;
  explicit ScopedVolFixedDt(f32 dt) : prev(render::detail::volumetricFixedDtOverride(dt >= 0.f ? static_cast<double>(dt) : -1.0)) {}
  ~ScopedVolFixedDt() { render::detail::volumetricFixedDtOverride(prev); }
};

// BUG-013/014/015: filtra castShadow, evita dupla oclusao (HasShadowMap) e escolhe as 32 mais importantes.
void collectRtLocalLights(const LightFrame& fr, const Vec3& eye, std::vector<RtLocalLight>& out) {
  struct Cand { f32 score; u32 order; RtLocalLight light; };
  std::vector<Cand> cands;
  cands.reserve(fr.points.size() + fr.spots.size());
  auto scoreOf = [&](const auto& lg) {
    const f32 dx = lg.position.x - eye.x, dy = lg.position.y - eye.y, dz = lg.position.z - eye.z;
    return lg.intensity / std::max(dx * dx + dy * dy + dz * dz, 1.0f);
  };
  for (const auto& pl : fr.points) {
    if (pl.intensity <= 0.f || pl.radius <= 0.f) continue;
    if (!(pl.flags & LightPrism::LightFlag_CastShadows) || (pl.flags & LightPrism::LightFlag_HasShadowMap)) continue;
    RtLocalLight l{};
    l.posRadius[0] = pl.position.x; l.posRadius[1] = pl.position.y; l.posRadius[2] = pl.position.z; l.posRadius[3] = pl.radius;
    l.colorIntensity[0] = pl.color.x; l.colorIntensity[1] = pl.color.y; l.colorIntensity[2] = pl.color.z; l.colorIntensity[3] = pl.intensity;
    cands.push_back({scoreOf(pl), static_cast<u32>(cands.size()), l});
  }
  for (const auto& sl : fr.spots) {
    if (sl.intensity <= 0.f || sl.radius <= 0.f) continue;
    if (!(sl.flags & LightPrism::LightFlag_CastShadows) || (sl.flags & LightPrism::LightFlag_HasShadowMap)) continue;
    RtLocalLight l{};
    l.posRadius[0] = sl.position.x; l.posRadius[1] = sl.position.y; l.posRadius[2] = sl.position.z; l.posRadius[3] = sl.radius;
    l.colorIntensity[0] = sl.color.x; l.colorIntensity[1] = sl.color.y; l.colorIntensity[2] = sl.color.z; l.colorIntensity[3] = sl.intensity;
    l.dirScale[0] = sl.direction.x; l.dirScale[1] = sl.direction.y; l.dirScale[2] = sl.direction.z; l.dirScale[3] = std::max(1e-4f, sl.spotScale);
    l.spotOffsetPad[0] = sl.spotOffset;
    cands.push_back({scoreOf(sl), static_cast<u32>(cands.size()), l});
  }
  if (cands.size() > 32) {
    // Desempate pela ordem de entrada: evita escolha instavel de luzes com mesmo score.
    std::partial_sort(cands.begin(), cands.begin() + 32, cands.end(),
                      [](const Cand& a, const Cand& b) { return a.score != b.score ? a.score > b.score : a.order < b.order; });
    cands.resize(32);
  }
  for (const Cand& c : cands) out.push_back(c.light);
}
}  // namespace

f32 GpuRenderer::effectiveFixedDt() const {
  return static_cast<f32>(render::detail::resolveFixedDtSeconds(fixedDtSec_ >= 0.f ? static_cast<double>(fixedDtSec_) : -1.0));
}

void GpuRenderer::buildShadowQueue(ShadowQueue& queue, const render::Frustum& frustum, bool csm,
                     const std::vector<const Draw*>& casters, bool appendInstances, f32 texelWorld) {
  shadowItemsScratch_.clear();
  shadowDrawsScratch_.clear();
  queue.orderedDraws.clear();
  queue.plan.order.clear();
  queue.plan.batches.clear();
  queue.instanceBase = 0;
  const size_t n = casters.size();
  shadowDrawsScratch_.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    // Cascata: caster atras do plano proximo ainda projeta. Luz local: fora do alcance a GPU recorta, entao nem entra na fila.
    if (!(csm ? render::sphereInFrustumSides(frustum, shadowCasterBounds_[i]) : render::sphereInFrustum(frustum, shadowCasterBounds_[i]))) continue;
    // CSM: caster menor que 1 texel da cascata nao deixa sombra visivel (so vale com bounds validos)
    if (csm && texelWorld > 0.f && shadowCasterBounds_[i].valid && shadowCasterBounds_[i].radius * 2.f < texelWorld) continue;
    shadowDrawsScratch_.push_back(casters[i]);
  }
  planQueuedBatches(shadowDrawsScratch_, shadowItemsScratch_, queue.plan, [csm](const Draw* d) {
    return BatchItem{meshSortKey(d->mesh), (csm && d->mat.doubleSided) ? 1u : 0u};
  }, 4096);
  queue.orderedDraws.reserve(queue.plan.order.size());
  for (u32 index : queue.plan.order) {
    queue.orderedDraws.push_back(shadowDrawsScratch_[index]);
  }
  if (appendInstances) appendShadowInstances(queue);
}

void GpuRenderer::appendShadowInstances(ShadowQueue& queue) {
  const size_t base = shadowInstances_.size();
  const size_t n = queue.orderedDraws.size();
  queue.instanceBase = base;
  if (n == 0) return;
  shadowInstances_.resize(base + n);
  if (n >= 2048) {
    tool::parallelFor(n, 512, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) shadowInstances_[base + i] = {queue.orderedDraws[i]->world};
    });
  } else {
    for (size_t i = 0; i < n; ++i) shadowInstances_[base + i] = {queue.orderedDraws[i]->world};
  }
}

PointFaceSignature GpuRenderer::pointShadowFaceSignature(const ShadowLight& light, u32 face, const ShadowQueue& queue) const {
  std::uint64_t lightHash = 1469598103934665603ull;
  std::uint64_t casterHash = 1469598103934665603ull;
  auto mixLightU = [&](std::uint64_t value) { lightHash ^= value; lightHash *= 1099511628211ull; };
  auto mixLightF = [&](float value) { std::uint32_t bits; std::memcpy(&bits, &value, sizeof bits); mixLightU(bits); };
  auto mixCasterU = [&](std::uint64_t value) { casterHash ^= value; casterHash *= 1099511628211ull; };
  auto mixCasterF = [&](float value) { std::uint32_t bits; std::memcpy(&bits, &value, sizeof bits); mixCasterU(bits); };
  mixLightU(pointRes_); mixLightU(light.faces); mixLightU(static_cast<u64>(light.type)); mixLightU(face);
  mixLightF(light.position.x); mixLightF(light.position.y); mixLightF(light.position.z);
  mixLightF(light.range); mixLightF(light.nearZ);
  const Mat4& vp = light.vp[face];
  for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixLightF(vp.m[c][r]);
  for (const Draw* d : queue.orderedDraws) {
    mixCasterU(reinterpret_cast<std::uintptr_t>(d->mesh->posKey));
    mixCasterU(d->mesh->nVert); mixCasterU(d->mesh->nIdx); mixCasterU(d->mesh->rev); mixCasterU(d->mesh->count);
    if (d->mesh->dynamic) mixCasterU(frame_);
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixCasterF(d->world.m[c][r]);
  }
  return {lightHash, casterHash};
}

void GpuRenderer::skipCascades() {
  auto& sc = stats_.shadowCache;
  sc.csmCascadesSkipped += sc.csmCascadesRendered + sc.csmCascadesReused;
  sc.csmCascadesRendered = sc.csmCascadesReused = 0;
  shadowSkip_ = true;
  csmCache_.Invalidate(); csmKeyValid_ = false;
}

void GpuRenderer::renderSkyboxTo(rhi::TextureId target, u32 targetW, u32 targetH, const Camera& cam) {
  render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Skybox)]};
  auto unit = [](Vec3 v) { const f32 l = std::sqrt(dot(v, v)); return l > 0.f ? Vec3{v.x / l, v.y / l, v.z / l} : Vec3{0.f, 0.f, -1.f}; };
  auto crs = [](Vec3 a, Vec3 b) { return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
  const Vec3 f = unit(cam.target - cam.eye);
  const Vec3 r = unit(crs(f, cam.up));
  const Vec3 u = crs(r, f);
  SkyCB cb{};
  cb.fwd[0] = f.x; cb.fwd[1] = f.y; cb.fwd[2] = f.z; cb.fwd[3] = std::tan(cam.fovY * 0.5f);
  cb.right[0] = r.x; cb.right[1] = r.y; cb.right[2] = r.z; cb.right[3] = static_cast<f32>(targetW) / static_cast<f32>(std::max(1u, targetH));
  cb.up[0] = u.x; cb.up[1] = u.y; cb.up[2] = u.z;
  for (int i = 0; i < 4; ++i) cb.solid[i] = std::clamp(sky_.solid[i], 0.f, 1.f);
  // A CPU arredonda a cor solida para byte (x * 255 + 0,5): o mesmo aqui, para o byte final bater.
  for (int i = 0; i < 3; ++i) cb.solid[i] = std::floor(cb.solid[i] * 255.f + 0.5f) / 255.f;
  cb.size[0] = static_cast<f32>(targetW); cb.size[1] = static_cast<f32>(targetH);
  rhi::TextureId faces[6];
  for (int i = 0; i < 6; ++i) {
    f32 tw = 0.f, th = 0.f;
    const Texture* t = sky_.faces[i];
    const bool has = t && t->valid() && t->id != 0;
    faces[i] = has ? textureFor(t, tw, th) : pipes_.white;
    const u32 flag = (has && faces[i] != pipes_.white) ? 1u : 0u;   // falha no upload: cor solida
    if (i < 4) cb.hasA[i] = flag; else cb.hasB[i - 4] = flag;
  }
  dev_->updateBuffer(pipes_.skyCb, &cb, sizeof cb);
  auto c = dev_->beginCommands();
  c->beginKeep(target, kNullHandle);
  c->setPipeline(pipes_.skyPipe);
  c->setUniform(0, pipes_.skyCb);
  for (u32 i = 0; i < 6; ++i) c->setTexture(i, faces[i]);
  c->setVertexBuffer(pipes_.fsVb); c->setIndexBuffer(pipes_.fsIb);
  recordDraw(*c, render::RenderPassId::Skybox, 3, 1);
  c->end(); dev_->submit(*c);
}

void GpuRenderer::ensureMirrorTargets(u32 i, f32 resScale) {
  const f32 sc = std::clamp(resScale, 0.25f, 1.f);
  const u32 rw = std::max(1u, static_cast<u32>(static_cast<f32>(w_) * sc));
  const u32 rh = std::max(1u, static_cast<u32>(static_cast<f32>(h_) * sc));
  if (reflW_[i] == rw && reflH_[i] == rh && !reflColor_[i].isNull()) return;
  for (auto* h : {&reflColor_[i], &reflDepth_[i]}) if (!h->isNull()) { dev_->destroy(*h); *h = kNullHandle; }
  reflColor_[i] = dev_->createTexture({rw, rh, 1, colorFmt_, true}, nullptr);
  reflDepth_[i] = dev_->createTexture({rw, rh, 1, rhi::Format::D32F, true}, nullptr);
  reflW_[i] = rw; reflH_[i] = rh;
  if (mirrorFrameCb_[i].isNull()) mirrorFrameCb_[i] = dev_->createBuffer({sizeof(FrameCB), rhi::BufferUsage::Uniform, true}, nullptr);
  if (mirrorCb_[i].isNull()) mirrorCb_[i] = dev_->createBuffer({sizeof(MirrorGPU), rhi::BufferUsage::Uniform, true}, nullptr);
}

void GpuRenderer::renderMirrorComposite(const Mat4& vp, Vec3 eye) {
  if (!mirrorReady_) return;
  bool any = false;
  for (size_t mi = 0; mi < mirrors_.size() && mi < kMaxMirrors; ++mi) {
    if (!mirrorActive_[mi]) continue;
    const MirrorDraw& md = mirrors_[mi];
    MirrorGPU g{};
    g.world = md.world; g.vp = vp; g.reflVp = mirrorVp_[mi];
    g.params[0] = md.s.strength; g.params[1] = reversedZ_ ? 1.f : -1.f;
    g.params[2] = static_cast<f32>(reflW_[mi]); g.params[3] = static_cast<f32>(reflH_[mi]);
    g.eyeFade[0] = eye.x; g.eyeFade[1] = eye.y; g.eyeFade[2] = eye.z; g.eyeFade[3] = md.s.maxDist;
    dev_->updateBuffer(mirrorCb_[mi], &g, sizeof g);
    any = true;
  }
  if (!any) return;
  auto c = dev_->beginCommands();
  c->beginKeep(color_, depth_);
  c->setPipeline(pipes_.mirrorPipe);
  for (size_t mi = 0; mi < mirrors_.size() && mi < kMaxMirrors; ++mi) {
    if (!mirrorActive_[mi]) continue;
    const MirrorDraw& md = mirrors_[mi];
    c->setUniform(0, mirrorCb_[mi]);
    c->setTexture(0, reflColor_[mi]);
    c->setVertexBuffer(md.mesh->vertex); c->setIndexBuffer(md.mesh->index);
    c->drawIndexed(md.mesh->count, 1);
  }
  c->end(); dev_->submit(*c);
}

rhi::TextureId GpuRenderer::runFsr4() {
  if (!mvActive_ || mvTex_.isNull() || fsr4Depth_.isNull() || out_.isNull()) return kNullHandle;
  const Fsr4Pair fp = fsr4Lru_.get(fsrOutW_, fsrOutH_, static_cast<u32>(colorFmt_), [&] {
    Fsr4Pair n;   // STORAGE no bruto: o FFX escreve por compute
    n.raw = dev_->createTexture({fsrOutW_, fsrOutH_, 1, rhi::Format::RGBA16F, true, true}, nullptr);
    n.final = dev_->createTexture({fsrOutW_, fsrOutH_, 1, colorFmt_, true}, nullptr);
    if (n.isNull()) { if (!n.raw.isNull()) dev_->destroy(n.raw); if (!n.final.isNull()) dev_->destroy(n.final); n = {}; }
    return n;
  }, [&](Fsr4Pair o) { dev_->destroy(o.raw); dev_->destroy(o.final); });
  if (fp.isNull()) return kNullHandle;
  fsr4Raw_ = fp.raw; fsr4Final_ = fp.final;
  Fsr4Frame f;
  f.color = out_; f.depth = fsr4Depth_; f.motion = mvTex_; f.output = fsr4Raw_;
  f.renderW = w_; f.renderH = h_; f.outW = fsrOutW_; f.outH = fsrOutH_;
  f.jitterX = fsr4JitPx_[0]; f.jitterY = fsr4JitPx_[1];
  f.deltaMs = fsr4Dt_; f.nearZ = cam_.nearZ; f.farZ = cam_.farZ; f.fovY = cam_.fovY;
  f.depthInverted = reversedZ_;
  f.reset = fsr4Reset_ || fsr4LastView_ != mvView_ || fsr4LastOutW_ != fsrOutW_ || fsr4LastOutH_ != fsrOutH_;   // troca de vista: o contexto FFX e um so
  fsr4LastView_ = mvView_; fsr4LastOutW_ = fsrOutW_; fsr4LastOutH_ = fsrOutH_;
  if (!fsr4_.dispatch(f)) {
    fsr4Failed_ = true;
    debug().report("TOOL-W166", Severity::Warning, "FSR 4 falhou ao despachar: usando FSR 1 a partir de agora");
    return kNullHandle;
  }
  auto c = dev_->beginCommands();
  c->begin(fsr4Final_, kNullHandle, 0.f, 0.f, 0.f, 1.f);
  c->setPipeline(pipes_.mvCopyPipe);
  c->setUniform(0, pipes_.mvCb);
  c->setTexture(0, fsr4Raw_);
  c->setVertexBuffer(pipes_.fsVb); c->setIndexBuffer(pipes_.fsIb);
  c->drawIndexed(3, 1);
  c->end(); dev_->submit(*c);
  return fsr4Final_;
}

bool GpuRenderer::runGpuCull(size_t opaqueCount, const render::Frustum& fr) {
  const size_t nb = opaquePlan_.batches.size();
  if (!ensureBuffer(compactBuf_, compactCap_, opaqueCount, sizeof(InstanceGPU), rhi::BufferUsage::StorageRW, false) ||
      !ensureBuffer(cullBatchBuf_, cullBatchCap_, nb, sizeof(CullBatchGPU)) ||
      !ensureBuffer(cullArgsBuf_, cullArgsCap_, nb, sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false)) return false;
  cullBatchCpu_.resize(nb);
  cullArgsCpu_.assign(nb, rhi::DrawIndexedIndirectArgs{});
  u32 maxCount = 0;
  for (size_t i = 0; i < nb; ++i) {
    const InstanceBatch& b = opaquePlan_.batches[i];
    const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
    CullBatchGPU& cb = cullBatchCpu_[i];
    cb.first = b.first; cb.count = b.count; cb.indexCount = d.mesh->count; cb.argsIndex = static_cast<u32>(i);
    const render::SphereBounds& sb = d.mesh->bounds;
    cb.sphere[0] = sb.center[0]; cb.sphere[1] = sb.center[1]; cb.sphere[2] = sb.center[2];
    cb.sphere[3] = sb.valid ? sb.radius : -1.f;   // raio < 0 = bounds invalidos: nunca culla
    cullArgsCpu_[i].indexCount = d.mesh->count;   // instanceCount = 0: o compute acumula (atomico) so os visiveis
    cullArgsCpu_[i].firstInstance = b.first;
    maxCount = std::max(maxCount, b.count);
  }
  CullCB cc{};
  for (int p = 0; p < 6; ++p) { cc.planes[p][0] = fr.p[p].n[0]; cc.planes[p][1] = fr.p[p].n[1]; cc.planes[p][2] = fr.p[p].n[2]; cc.planes[p][3] = fr.p[p].d; }
  dev_->updateBuffer(pipes_.cullCb, &cc, sizeof cc);
  dev_->updateBuffer(cullBatchBuf_, cullBatchCpu_.data(), nb * sizeof(CullBatchGPU));
  dev_->updateBuffer(cullArgsBuf_, cullArgsCpu_.data(), nb * sizeof(rhi::DrawIndexedIndirectArgs));
  auto cs = dev_->beginCommands();
  cs->setPipeline(pipes_.cullPipe);
  cs->setUniform(0, pipes_.cullCb);
  cs->setStorage(0, cullBatchBuf_);
  cs->setStorage(1, instBuf_);
  cs->setStorageRW(0, compactBuf_);
  cs->setStorageRW(1, cullArgsBuf_);
  cs->dispatch((maxCount + 63u) / 64u, static_cast<u32>(nb), 1);   // x = instancias do lote (64 por grupo), y = lote
  dev_->submit(*cs);
  return true;
}

HizSet* GpuRenderer::ensureHiz() {
  const u64 key = (static_cast<u64>(w_) << 32) | h_;
  auto it = hizSets_.find(key);
  if (it == hizSets_.end()) {
    HizSet s;
    u32 lw = w_, lh = h_;
    while (s.n < kHizMaxLevels) {
      s.lvl[s.n] = dev_->createTexture({lw, lh, 1, rhi::Format::R32F, true}, nullptr);
      if (s.lvl[s.n].isNull()) break;
      ++s.n;
      if (lw == 1 && lh == 1) break;
      lw = std::max(1u, lw >> 1); lh = std::max(1u, lh >> 1);
    }
    s.depth = dev_->createTexture({w_, h_, 1, rhi::Format::D32F, true}, nullptr);
    if (s.n == 0 || s.depth.isNull()) { destroyHiz(s); return nullptr; }
    it = hizSets_.emplace(key, s).first;
  }
  it->second.lastUse = frame_;
  for (auto i = hizSets_.begin(); i != hizSets_.end();) {
    const u64 age = frame_ - i->second.lastUse;
    if ((hizSets_.size() > 2 && age > 120) || (hizSets_.size() > 3 && age >= 2)) { destroyHiz(i->second); i = hizSets_.erase(i); } else ++i;
  }
  return &it->second;
}

void GpuRenderer::destroyHiz(HizSet& s) {
  for (u32 l = 0; l < kHizMaxLevels; ++l) if (!s.lvl[l].isNull()) { dev_->destroy(s.lvl[l]); s.lvl[l] = kNullHandle; }
  if (!s.depth.isNull()) { dev_->destroy(s.depth); s.depth = kNullHandle; }
  s.n = 0;
}

bool GpuRenderer::runPersistCull(const render::Frustum& fr) {
  const size_t nb = persistBatches_.size();
  if (nb == 0 || pipes_.motionPipe.isNull()) return false;
  for (size_t b = 0; b < nb; ++b) persistArgsCpu_[b].indexCount = upload(*persistBatches_[b].mesh).count;   // upload tambem renova lastUse da malha
  MotionCullCB cc{};
  for (int p = 0; p < 6; ++p) { cc.planes[p][0] = fr.p[p].n[0]; cc.planes[p][1] = fr.p[p].n[1]; cc.planes[p][2] = fr.p[p].n[2]; cc.planes[p][3] = fr.p[p].d; }
  cc.time[0] = persistTime_;
  dev_->updateBuffer(pipes_.motionCb, &cc, sizeof cc);
  dev_->updateBuffer(persistArgs_, persistArgsCpu_.data(), nb * sizeof(rhi::DrawIndexedIndirectArgs));
  auto cs = dev_->beginCommands();
  cs->setPipeline(pipes_.motionPipe);
  cs->setUniform(0, pipes_.motionCb);
  cs->setStorage(0, persistBatchBuf_);
  cs->setStorage(1, persistInst_);
  cs->setStorage(2, persistMotion_);
  cs->setStorageRW(0, persistCompact_);
  cs->setStorageRW(1, persistArgs_);
  cs->dispatch((persistMaxCount_ + 63u) / 64u, static_cast<u32>(nb), 1);
  dev_->submit(*cs);
  return true;
}


bool GpuRenderer::uploadClusterLighting(LightRig& rig, const Mat4& view, const Mat4& proj) {
  LightPrism::LightingSystem& sys = rig.system();
  if (!sys.UploadToGPU(*lp_, rig.lastView())) { lastError_ = "Light Prism: falha ao enviar as luzes para a GPU"; return false; }
  LightPrism::ClusterCamera cam = LightPrism::MakeClusterCamera(LightRig::toLp(view), LightRig::toLp(proj), w_, h_, cam_zNear_, cam_zFar_);
  if (!clusters_->Execute(*lp_, sys, rig.lastView(), cam)) { lastError_ = "Light Prism clusters: " + clusters_->LastError(); return false; }

  releaseImports();
  auto imp = [&](LightPrism::IGpuBuffer* b) -> rhi::BufferId {
    if (!b || !b->NativeHandle()) return kNullHandle;
    const rhi::BufferId h = dev_->importBuffer(b->NativeHandle());
    if (!h.isNull()) imports_.push_back(h);
    return h;
  };
  imp_.points = imp(sys.PointLightBuffer()); imp_.spots = imp(sys.SpotLightBuffer());
  imp_.globals = imp(sys.GlobalsBuffer()); imp_.sun = imp(sys.SunBuffer());
  imp_.grid = imp(clusters_->GridBuffer()); imp_.cells = imp(clusters_->LightGridBuffer()); imp_.indices = imp(clusters_->LightIndexBuffer());
  if (imp_.points.isNull() || imp_.spots.isNull() || imp_.globals.isNull() || imp_.sun.isNull() ||
      imp_.grid.isNull() || imp_.cells.isNull() || imp_.indices.isNull()) {
    lastError_ = "Light Prism: buffers de luz indisponiveis"; return false;
  }
  return true;
}

// Guarda as chaves do quadro e diz se os mapas guardados ainda podem valer.
bool GpuRenderer::acceptCsmKeys(bool cacheOn, u64 casterKey, int viewId, u64 lightKey) {
  const bool sameCasters = casterKey == csmCasterKey_, sameView = viewId == shadowView_;
  csmFine_ = cacheOn && lightKey != 0 && casterKey != 0;
  csmCheckDraws_ = csmFine_ && !(sameCasters && sameView);
  const bool same = csmFine_ ? lightKey == csmLightKey_ : casterKey != 0 && sameCasters;
  const bool holds = cacheOn && csmKeyValid_ && same;
  shadowView_ = viewId; csmCasterKey_ = casterKey; csmLightKey_ = lightKey;
  return holds;
}

void GpuRenderer::updateCsmCache(const LightFrame& fr, bool reuse, u64 casterKey, int viewId, u64 lightKey) {
  const bool on = fr.shadows();
  const u32 count = on ? std::min<u32>(fr.csm.gpu.cascadeCount, LightPrism::kMaxCsmCascades) : 0u;
  const int res = on ? std::clamp(static_cast<int>(fr.csm.gpu.shadowMapSize), 128, 4096) : shRes_;
  const bool sameLayout = on && res == static_cast<int>(shW_) && count == shadowCount_;
  shadowOn_ = on; shadowCount_ = count;
  if (on) { CpuPassScope cs(dev_, shW_ == static_cast<u32>(res) ? "csm:targets same" : "csm:targets new"); ensureShadowTargets(static_cast<u32>(res)); }
  const bool keysHold = acceptCsmKeys(on && reuse && !shadowFull_, casterKey, viewId, lightKey);
  if (!keysHold || !sameLayout || !shadowValid_) {
    csmCache_.Invalidate(); csmKeyValid_ = false;
  }
  const u32 csmMask = on ? csmCache_.Update(fr.csm.gpu, false, 4) : 0u;
  LightPrism::CsmGPU csmGpu = fr.csm.gpu;
  bool anyRender = false;
  for (u32 k = 0; k < count; ++k) {
    cascadeVp_[k] = toTool(fr.csm.gpu.cascades[k].viewProj);
    const LightPrism::CsmCascadeGPU& now = fr.csm.gpu.cascades[k];
    cascadeRender_[k] = (csmMask & (1u << k)) != 0u;
    if (cascadeRender_[k]) {
      cascadeRendered_[k] = now; anyRender = true;
      cascadeTexel_[k] = now.texelWorldSize;
      ++stats_.shadowCache.csmCascadesRendered;
    } else {
      ++stats_.shadowCache.csmCascadesReused;
      LightPrism::CsmCascadeGPU& c = csmGpu.cascades[k];
      c.viewProj = cascadeRendered_[k].viewProj; c.texelWorldSize = cascadeRendered_[k].texelWorldSize; c.depthRange = cascadeRendered_[k].depthRange;
    }
  }
  if (on) csmKeyValid_ = reuse && casterKey != 0;
  shadowSkip_ = on && !anyRender;
  csmGpu._pad0 = 0.f; csmGpu._pad1 = 0.f;
  CpuPassScope csUp(dev_, "csm:upload");
  dev_->updateBuffer(pipes_.csmCb, &csmGpu, sizeof(LightPrism::CsmGPU));
}

LightPrism::Ibl::Sh9 GpuRenderer::uploadPointShadowsAndIbl(const LightFrame& fr) {
  pointCount_ = std::min<u32>(static_cast<u32>(fr.shadowLights.size()), kMaxPointShadowLights);
  pointOn_ = pointCount_ > 0;
  pointRes_ = std::clamp<u32>(fr.pointShadowResolution, 64u, 1024u);
  if (pointOn_) ensurePointTargets(pointRes_);
  PointShadowGPU pg{}; pg.count = pointCount_;
  for (u32 i = 0; i < pointCount_; ++i) {
    const ShadowLight& sl = fr.shadowLights[i];
    pointLights_[i] = sl;
    PointShadowLightGPU& L = pg.lights[i];
    L.posType[0] = sl.position.x; L.posType[1] = sl.position.y; L.posType[2] = sl.position.z;
    L.posType[3] = sl.type == LightType::Spot ? 1.f : 0.f;
    pointFaces_[i] = std::min<u32>(sl.faces, kMaxPointShadowFaces);
    L.params[0] = sl.nearZ; L.params[1] = static_cast<f32>(pointFaces_[i]); L.params[2] = static_cast<f32>(pointRes_);
    for (u32 f = 0; f < kMaxPointShadowFaces; ++f) { pointVp_[i][f] = sl.vp[f]; L.vp[f] = sl.vp[f]; }
  }
  dev_->updateBuffer(pipes_.pointCb, &pg, sizeof pg);

  LightPrism::Ibl::Sh9 ambientSh = fr.ambient;
  if (indirectOn_) for (int i = 0; i < 9; ++i) {
    const auto& a = ambientSh.c[i]; const auto& b = indirectSh_.c[i];
    ambientSh.c[i] = LightPrism::Vec3(a.x + (b.x - a.x) * indirectWeight_, a.y + (b.y - a.y) * indirectWeight_, a.z + (b.z - a.z) * indirectWeight_);
  }
  const LightPrism::Ibl::IblGPU ibl = LightPrism::Ibl::MakeIblGPU(ambientSh, 1.0f, 1);
  dev_->updateBuffer(pipes_.iblCb, &ibl, sizeof(ibl));
  partLight_.valid = true; partLight_.hasSun = fr.hasSun;
  const Vec3 st = fr.hasSun ? fr.sunToward : Vec3{0.45f, 0.80f, 0.35f};
  const f32 len = std::sqrt(dot(st, st));
  partLight_.sunDir = (len > 1e-6f) ? Vec3{st.x / len, st.y / len, st.z / len} : Vec3{0.f, 1.f, 0.f};
  partLight_.sunIntensity = fr.hasSun ? fr.sun.intensity : 0.f;
  partLight_.sunColor = {fr.sun.color.x, fr.sun.color.y, fr.sun.color.z};
  partLight_.ambient = {std::max(0.f, ibl.sh[0][0]), std::max(0.f, ibl.sh[0][1]), std::max(0.f, ibl.sh[0][2])};
  return ambientSh;
}

void GpuRenderer::updateRtAndFxState(const LightFrame& fr, const LightPrism::Ibl::Sh9& ambientSh, const Mat4& view, const Mat4& proj) {
  rtBackend_ = std::clamp(fr.rtBackend, 0, 3); rtScale_ = std::clamp(fr.rtScale, 0, 2);
  rtDenoise_ = fr.rtDenoise; rtDenoiseStrength_ = std::clamp(fr.rtDenoiseStrength, 0.f, 20.f); rtTemporal_ = fr.rtTemporal;
  rtSun_ = fr.rtShadows; rtSunSoftness_ = std::max(0.f, fr.rtShadowSoftness); rtSunSamples_ = std::clamp<u32>(fr.rtShadowSamples, 1u, 8u);
  rtRefl_ = fr.rtReflections; rtReflMaxDist_ = std::max(1.f, fr.rtReflectionDistance);
  rtReflStrength_ = fr.ssrStrength; rtReflRoughCutoff_ = fr.ssrRoughCutoff; rtReflBlur_ = fr.ssrBlur;
  rtAo_ = fr.rtAo; rtAoRays_ = std::clamp<u32>(fr.rtAoRays, 1u, kMaxRtAoRays); rtAoRadius_ = std::max(0.05f, fr.rtAoRadius);
  rtGi_ = fr.rtGi; rtGiRays_ = std::clamp<u32>(fr.rtGiRays, 1u, 16u); rtGiDist_ = std::max(0.5f, fr.rtGiDistance);
  rtLocalShadows_ = fr.rtLocalShadowsGpu;
  if (lazyRt_ && !rtPipesBuilt_ && (rtSun_ || rtRefl_ || rtAo_ || rtGi_ || rtLocalShadows_)) ensureRtPipelines(false);
  rtSunHas_ = fr.hasSun; rtSunColor_ = {fr.sun.color.x, fr.sun.color.y, fr.sun.color.z}; rtSunIntensity_ = fr.sun.intensity;
  rtSkyColor_ = {std::max(0.06f, ambientSh.c[0].x * 0.56f), std::max(0.06f, ambientSh.c[0].y * 0.56f), std::max(0.06f, ambientSh.c[0].z * 0.56f)};
  rtLayerMask_ = fr.rtLayerMask; sunTo_ = fr.sunToward; sunMaxDist_ = fr.rtShadowDistance; renderPath_ = fr.renderPath;

  rtLightsCpu_.clear();
  if (rtLocalShadows_) collectRtLocalLights(fr, cam_.eye, rtLightsCpu_);
  rtLocalLightCount_ = static_cast<u32>(rtLightsCpu_.size());
  if (rtLightsCpu_.empty()) rtLightsCpu_.push_back(RtLocalLight{});
  if ((rtRefl_ || rtGi_ || rtAo_ || rtLocalShadows_ || rtSun_) && ensureBuffer(rtLightsBuf_, rtLightsCap_, rtLightsCpu_.size(), sizeof(RtLocalLight))) {
    dev_->updateBuffer(rtLightsBuf_, rtLightsCpu_.data(), rtLightsCpu_.size() * sizeof(RtLocalLight));
  }

  ssrOn_ = false;
  if (fr.ssrOn && (ssrPass_.ready() || ssrPending_)) {
    ensureSsrPass();
    ssrOn_ = ssrPass_.ready();
    if (ssrOn_) ssrPass_.update(*dev_, {fr.ssrSteps, fr.ssrMaxDist, fr.ssrThickness, fr.ssrStrength, fr.ssrRoughCutoff, fr.ssrBlur}, proj, w_, h_);
  }
  ddgiPointCount_ = static_cast<u32>(std::min<size_t>(fr.points.size(), 64u));
  ddgiSpotCount_ = static_cast<u32>(std::min<size_t>(fr.spots.size(), 64u));
  const bool volWanted = fr.volSunOn || !fr.volLocals.empty() || !fr.volWindows.empty();
  volOn_ = false;
  if (volWanted && !cam_.ortho && !gbuf_.isNull() && (volumetric_.ready() || volPending_)) {
    ensureVolumetricPass();
    const ScopedVolFixedDt volClock(fixedDtSec_);
    volOn_ = volumetric_.ready() && volumetric_.update(*dev_, {fr, view, proj, cam_.eye, sunTo_, w_, h_, shadowCount_, pointCount_});
  }
  sunBeams_ = fr.volSunOn || !fr.volWindows.empty();
  ssaoOn_ = fr.ssaoOn; aoMethod_ = std::clamp(fr.aoMethod, 0, 1);
  updateDdgi2();
  if (ddgi2On_) rtGi_ = false;
  rtAoSkipped_ = rtAo_ && (ssaoOn_ || ddgi2On_);
  if (rtAoSkipped_) rtAo_ = false;
  if (gtaoActive()) aoPass_.updateGtao(*dev_, fr.gtao, proj, w_, h_);
  else if (ssaoOn_) aoPass_.updateSsao(*dev_, fr.ssao, proj, w_, h_);
}

bool GpuRenderer::setLighting(LightRig& rig, const Mat4& view, const Mat4& proj, bool reuse, u64 casterKey, int viewId, u64 lightKey) {
  if (!dev_ || !lp_) return false;
  CpuPassScope cpuLighting(dev_, "cpu:lighting");
  { CpuPassScope cs(dev_, "lit:cluster"); if (!uploadClusterLighting(rig, view, proj)) return false; }
  const LightFrame& fr = rig.frame();
  { CpuPassScope cs(dev_, "lit:csm"); updateCsmCache(fr, reuse, casterKey, viewId, lightKey); }
  LightPrism::Ibl::Sh9 ambientSh;
  { CpuPassScope cs(dev_, "lit:point+ibl"); ambientSh = uploadPointShadowsAndIbl(fr); }
  { CpuPassScope cs(dev_, "lit:rt+fx"); updateRtAndFxState(fr, ambientSh, view, proj); }
  lastError_.clear();
  return true;
}

void GpuRenderer::reduceHizPyramid(HizSet* hz, u32 W, u32 H, f32 clearVal) {
  GpuZoneScope zone(dev_, "hiz");
  u32 sw = W, sh = H;
  for (u32 l = 1; l < hz->n; ++l) {
    const u32 dw = std::max(1u, sw >> 1), dh = std::max(1u, sh >> 1);
    HizCB hc{{sw, sh, dw, dh}};
    dev_->updateBuffer(pipes_.hizCb[l], &hc, sizeof hc);
    auto cl = dev_->beginCommands();
    cl->begin(hz->lvl[l], kNullHandle, clearVal, 0.f, 0.f, 0.f);
    cl->setViewport(0, 0, dw, dh); cl->setScissor(0, 0, dw, dh);
    cl->setPipeline(pipes_.hizPipe);
    cl->setUniform(0, pipes_.hizCb[l]);
    cl->setTexture(0, hz->lvl[l - 1]);
    cl->setVertexBuffer(pipes_.fsVb); cl->setIndexBuffer(pipes_.fsIb);
    cl->drawIndexed(3, 1);
    cl->end(); dev_->submit(*cl);
    dev_->transitionToShaderResource(hz->lvl[l]);
    sw = dw; sh = dh;
  }
}

void GpuRenderer::recordEmOccDepth(HizSet* hz, const Mat4& proj, const render::Frustum& camFrustum, u32 ng) {
  constexpr f32 kOccluderMinPx = 8.f;
  const auto& groups = em_->groups();
  const f32 pxScale = 0.5f * static_cast<f32>(h_) * proj.m[1][1];
  GpuZoneScope zone(dev_, "occ_depth");
  OccBatchCB ob{};
  ob.params[0] = pxScale; ob.params[1] = kOccluderMinPx; ob.params[2] = cam_zNear_;
  dev_->updateBuffer(pipes_.occBatchCb, &ob, sizeof ob);
  auto cl = dev_->beginCommands();
  cl->begin(hz->lvl[0], hz->depth, 1e30f, 0.f, 0.f, 0.f, reversedZ_ ? 0.f : 1.f);
  cl->setPipeline(pipes_.occDepthEmPipe);
  cl->setUniform(0, pipes_.frameCb); cl->setUniform(1, pipes_.occBatchCb);
  cl->setStorage(0, scene_.instances()); cl->setStorage(1, scene_.visible()); cl->setStorage(2, scene_.bounds());
  const rhi::BufferId vb = scene_.megaVertex(), ib = scene_.megaIndex();
  if (!vb.isNull() && !ib.isNull() && !identityInstBuf_.isNull()) {
    cl->setVertexBuffer(vb); cl->setIndexBuffer(ib); cl->setInstanceBuffer(identityInstBuf_);
    for (u32 g : em_->activeGroups()) {
      if (g >= ng || g >= emGroupDraw_.size()) continue;
      const render::EmGroup& gr = groups[g];
      if (gr.count == 0 || emGroupDraw_[g].ds) continue;
      if (emCull_.frustum && gr.count == 1u) {
        render::SphereBounds gs;
        if (em_->singleGroupSphere(g, gs) && !render::sphereInFrustum(camFrustum, gs)) continue;
      }
      const render::EmMeshRecord& mr = em_->mesh(gr.mesh);
      if (!mr.bounds.valid || mr.lod[0].indexCount / 3u > kOccluderMaxTris) continue;
      for (u32 l = 0; l < mr.lodCount; ++l) {
        cl->drawIndexedIndirect(scene_.args(), (g * render::kEmMaxLods + l) * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
      }
    }
  }
  cl->end(); dev_->submit(*cl);
  dev_->transitionToShaderResource(hz->lvl[0]);
}

bool GpuRenderer::runEmGpuOcclusion(const Mat4& view, const Mat4& proj, const render::Frustum& camFrustum) {
  if (!em_ || !occEmReady_) return false;
  const auto& groups = em_->groups();
  const u32 ng = static_cast<u32>(groups.size());
  if (ng == 0 || ng * render::kEmMaxLods > 65535u) return false;
  u32 maxCap = 0; bool hasOcc = false;
  for (u32 g : em_->activeGroups()) {
    if (g >= ng || g >= emGroupDraw_.size()) continue;
    const render::EmGroup& gr = groups[g];
    if (gr.count == 0) continue;
    maxCap = std::max(maxCap, gr.cap);
    const render::EmMeshRecord& mr = em_->mesh(gr.mesh);
    if (!emGroupDraw_[g].ds && mr.bounds.valid && mr.lod[0].indexCount / 3u <= kOccluderMaxTris) hasOcc = true;
  }
  if (!hasOcc || maxCap == 0 || (maxCap + 63u) / 64u > 65535u) return false;
  HizSet* hz = ensureHiz();
  if (!hz) return false;
  const u32 vcap = std::max(1u, em_->visibleCapacity());
  if (!ensureBuffer(emOccVis_, emOccVisCap_, vcap, sizeof(u32), rhi::BufferUsage::StorageRW, false, true) ||
      !ensureBuffer(emOccArgs_, emOccArgsCap_, ng * render::kEmMaxLods, sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false)) return false;

  recordEmOccDepth(hz, proj, camFrustum, ng);
  reduceHizPyramid(hz, w_, h_, 1e30f);

  GpuZoneScope zone(dev_, "occlusion");
  for (u32 l = 0; l < hz->n; ++l) dev_->transitionToShaderResource(hz->lvl[l]);
  scene_.resetArgs(emOccArgs_);
  OccCB oc{}; oc.view = view;
  oc.proj[0] = proj.m[0][0]; oc.proj[1] = proj.m[1][1]; oc.proj[2] = cam_zNear_; oc.proj[3] = 1e-4f;
  oc.screen[0] = static_cast<f32>(w_); oc.screen[1] = static_cast<f32>(h_); oc.screen[2] = static_cast<f32>(hz->n);
  dev_->updateBuffer(pipes_.occCb, &oc, sizeof oc);
  auto cs = dev_->beginCommands();
  cs->setPipeline(pipes_.occEmPipe); cs->setUniform(0, pipes_.occCb);
  cs->setStorage(0, scene_.groups()); cs->setStorage(1, scene_.instances()); cs->setStorage(2, scene_.visible());
  cs->setStorageRW(0, scene_.args()); cs->setStorageRW(1, emOccVis_); cs->setStorageRW(2, emOccArgs_);
  for (u32 l = 0; l < kHizMaxLevels; ++l) cs->setTexture(l, hz->lvl[std::min(l, hz->n - 1)]);
  cs->dispatch((maxCap + 63u) / 64u, ng * render::kEmMaxLods, 1);
  dev_->submit(*cs);
  return true;
}

void GpuRenderer::recordGpuOccDepth(HizSet* hz, const Mat4& proj, const std::vector<u32>& occBatches) {
  constexpr f32 kOccluderMinPx = 8.f;
  GpuZoneScope zone(dev_, "occ_depth");
  auto cl = dev_->beginCommands();
  cl->begin(hz->lvl[0], hz->depth, 1e30f, 0.f, 0.f, 0.f, reversedZ_ ? 0.f : 1.f);
  cl->setPipeline(pipes_.occDepthPipe);
  cl->setUniform(0, pipes_.frameCb);
  cl->setStorage(0, compactBuf_);
  cl->setInstanceBuffer(identityInstBuf_);
  for (u32 i : occBatches) {
    const InstanceBatch& b = opaquePlan_.batches[i];
    const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
    OccBatchCB bc{}; bc.first = b.first;
    bc.sphere[0] = cullBatchCpu_[i].sphere[0]; bc.sphere[1] = cullBatchCpu_[i].sphere[1]; bc.sphere[2] = cullBatchCpu_[i].sphere[2]; bc.sphere[3] = cullBatchCpu_[i].sphere[3];
    bc.params[0] = 0.5f * static_cast<f32>(h_) * proj.m[1][1]; bc.params[1] = kOccluderMinPx; bc.params[2] = cam_zNear_;
    dev_->updateBuffer(pipes_.occBatchCb, &bc, sizeof bc);
    cl->setUniform(1, pipes_.occBatchCb);
    cl->setVertexBuffer(d.mesh->vertex); cl->setIndexBuffer(d.mesh->index);
    cl->drawIndexedIndirect(cullArgsBuf_, i * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
  }
  cl->end(); dev_->submit(*cl);
  dev_->transitionToShaderResource(hz->lvl[0]);
}

bool GpuRenderer::runGpuOcclusion(size_t opaqueCount, const Mat4& view, const Mat4& proj) {
  const size_t nb = opaquePlan_.batches.size();
  if (nb == 0 || opaqueCount == 0) return false;
  std::vector<u32> occBatches;
  for (size_t i = 0; i < nb; ++i) {
    const InstanceBatch& b = opaquePlan_.batches[i];
    const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
    if (d.mesh->count / 3 > kOccluderMaxTris || d.mat.doubleSided || !d.mesh->bounds.valid) continue;
    occBatches.push_back(static_cast<u32>(i));
  }
  if (occBatches.empty()) return false;
  HizSet* hz = ensureHiz();
  if (!hz) return false;
  if (!ensureBuffer(occCompactBuf_, occCompactCap_, opaqueCount, sizeof(InstanceGPU), rhi::BufferUsage::StorageRW, false) ||
      !ensureBuffer(occArgsBuf_, occArgsCap_, nb, sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false) ||
      !ensureIdentityInstBuf(static_cast<u32>(std::min<size_t>(opaqueCount, 0xFFFFFFFFu)))) return false;

  recordGpuOccDepth(hz, proj, occBatches);
  reduceHizPyramid(hz, w_, h_, 0.f);

  GpuZoneScope zone(dev_, "occlusion");
  for (u32 l = 0; l < hz->n; ++l) dev_->transitionToShaderResource(hz->lvl[l]);
  OccCB oc{}; oc.view = view;
  oc.proj[0] = proj.m[0][0]; oc.proj[1] = proj.m[1][1]; oc.proj[2] = cam_zNear_; oc.proj[3] = 1e-4f;
  oc.screen[0] = static_cast<f32>(w_); oc.screen[1] = static_cast<f32>(h_); oc.screen[2] = static_cast<f32>(hz->n);
  dev_->updateBuffer(pipes_.occCb, &oc, sizeof oc);
  dev_->updateBuffer(occArgsBuf_, cullArgsCpu_.data(), nb * sizeof(rhi::DrawIndexedIndirectArgs));
  u32 maxCount = 0;
  for (size_t i = 0; i < nb; ++i) maxCount = std::max(maxCount, opaquePlan_.batches[i].count);
  auto cs = dev_->beginCommands();
  cs->setPipeline(pipes_.occPipe); cs->setUniform(0, pipes_.occCb);
  cs->setStorage(0, cullBatchBuf_); cs->setStorage(1, compactBuf_);
  cs->setStorageRW(0, cullArgsBuf_); cs->setStorageRW(1, occCompactBuf_); cs->setStorageRW(2, occArgsBuf_);
  for (u32 l = 0; l < kHizMaxLevels; ++l) cs->setTexture(l, hz->lvl[std::min(l, hz->n - 1)]);
  cs->dispatch((maxCount + 63u) / 64u, static_cast<u32>(nb), 1);
  dev_->submit(*cs);
  return true;
}

size_t GpuRenderer::collectMotionObjects(int vi) {
  mvObjCpu_.clear(); mvArgsCpu_.clear();
  if (mvObjReady_ && emFrame_ && em_ && em_->motionTracking()) {
    mvMovedScratch_ = em_->movedList();
    std::sort(mvMovedScratch_.begin(), mvMovedScratch_.end());
    mvMovedScratch_.erase(std::unique(mvMovedScratch_.begin(), mvMovedScratch_.end()), mvMovedScratch_.end());
    for (const u32 d : mvMovedScratch_) {
      if (mvObjCpu_.size() >= kMvMaxObjects) break;
      if (d >= em_->size() || !em_->movedThisFrame(d) || !(em_->flagsAt(d) & render::kProxyVisible)) continue;
      rhi::DrawIndexedIndirectArgs a;
      if (!scene_.meshLod0(*em_, em_->meshAt(d), a)) continue;
      a.firstInstance = static_cast<u32>(mvObjCpu_.size());
      mvObjCpu_.push_back({render::toMat4(em_->worldAt(d)), render::toMat4(em_->prevWorldAt(d))});
      mvArgsCpu_.push_back(a);
    }
  }
  const size_t emCount = mvObjCpu_.size();
  mvCpuMesh_.clear();
  render::MotionPrevWorlds& pw = mvPrevCpu_[vi];
  if (!mvHist_[vi].hadPrev) pw.clear();
  auto track = [&](const std::vector<Draw>& q) {
    for (const Draw& d : q) {
      Mat4 prev;
      if (!d.mkey || !pw.track(d.mkey, d.world, prev) || mvObjCpu_.size() >= kMvMaxObjects || d.mesh->count == 0) continue;
      mvObjCpu_.push_back({d.world, prev}); mvCpuMesh_.push_back(d.mesh);
    }
  };
  track(draws_); track(tdraws_);
  pw.endFrame();

  const size_t n = mvObjCpu_.size();
  if (n && (!ensureBuffer(mvObjBuf_, mvObjCap_, n, sizeof(MotionObjGPU)) ||
            !ensureBuffer(mvArgsBuf_, mvArgsCap_, n, sizeof(rhi::DrawIndexedIndirectArgs), rhi::BufferUsage::Indirect, false))) mvObjCpu_.clear();
  if (!mvObjCpu_.empty()) {
    dev_->updateBuffer(mvObjBuf_, mvObjCpu_.data(), mvObjCpu_.size() * sizeof(MotionObjGPU));
    if (!mvArgsCpu_.empty()) dev_->updateBuffer(mvArgsBuf_, mvArgsCpu_.data(), mvArgsCpu_.size() * sizeof(rhi::DrawIndexedIndirectArgs));
  }
  return emCount;
}

void GpuRenderer::recordMotionPasses(Target& tgt, size_t emCount) {
  auto c = dev_->beginCommands();
  c->begin(mvTex_, kNullHandle, 0.f, 0.f, 0.f, 0.f);
  c->setPipeline(pipes_.mvCamPipe); c->setUniform(0, pipes_.mvCb); c->setTexture(0, gbuf_);
  c->setVertexBuffer(pipes_.fsVb); c->setIndexBuffer(pipes_.fsIb);
  c->drawIndexed(3, 1);
  c->end(); dev_->submit(*c);
  fsr4Depth_ = kNullHandle;
  if (fsr4Use_) {
    if (tgt.fsrDepth.isNull()) tgt.fsrDepth = dev_->createTexture({w_, h_, 1, rhi::Format::R32F, true}, nullptr);
    fsr4Depth_ = tgt.fsrDepth;
    if (!fsr4Depth_.isNull()) {
      auto d = dev_->beginCommands();
      d->begin(fsr4Depth_, kNullHandle, 0.f, 0.f, 0.f, 0.f);
      d->setPipeline(pipes_.mvDepthPipe); d->setUniform(0, pipes_.mvCb); d->setTexture(0, gbuf_);
      d->setVertexBuffer(pipes_.fsVb); d->setIndexBuffer(pipes_.fsIb);
      d->drawIndexed(3, 1);
      d->end(); dev_->submit(*d);
    }
  }
  if (!mvObjCpu_.empty()) {
    auto o = dev_->beginCommands();
    o->beginKeep(mvTex_, depth_);
    o->setPipeline(pipes_.mvObjPipe); o->setUniform(0, pipes_.mvCb); o->setStorage(0, mvObjBuf_);
    if (!identityInstBuf_.isNull()) o->setInstanceBuffer(identityInstBuf_);
    if (emCount) o->setVertexBuffer(scene_.megaVertex()), o->setIndexBuffer(scene_.megaIndex());
    for (u32 k = 0; k < emCount; ++k) o->drawIndexedIndirect(mvArgsBuf_, k * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
    for (size_t k = 0; k < mvCpuMesh_.size(); ++k) {
      o->setVertexBuffer(mvCpuMesh_[k]->vertex); o->setIndexBuffer(mvCpuMesh_[k]->index);
      o->drawIndexed(mvCpuMesh_[k]->count, 1, static_cast<u32>(emCount + k));
    }
    o->end(); dev_->submit(*o);
  }
}

void GpuRenderer::runMotionVectors(const Mat4& view, const Mat4& proj, const Mat4& vp) {
  GpuZoneScope zone(dev_, "motion");
  auto it = targets_.find((static_cast<u64>(w_) << 32) | h_);
  if (it == targets_.end()) return;
  if (it->second.motion.isNull()) it->second.motion = dev_->createTexture({w_, h_, 1, rhi::Format::RG16F, true}, nullptr);
  mvTex_ = it->second.motion;
  if (mvTex_.isNull()) return;

  const int vi = mvView_;
  if (mvHistW_[vi] != w_ || mvHistH_[vi] != h_ || frame_ - mvHistFrame_[vi] > 4) mvHist_[vi].reset();
  mvHistW_[vi] = w_; mvHistH_[vi] = h_; mvHistFrame_[vi] = frame_;
  Camera camU = cam_; camU.jitterX = camU.jitterY = 0.f;
  const Mat4 vpU = camU.projection(static_cast<f32>(w_), static_cast<f32>(h_), reversedZ_) * view;
  MotionGPU cb{}; cb.viewProj = vp; cb.unjitViewProj = vpU;
  const f32 fixedDt = effectiveFixedDt();
  f32 mvDt = 1.f / 60.f;
  if (fixedDt >= 0.f) {
    mvDt = fixedDt > 0.f ? fixedDt : (1.f / 60.f);
  } else {
    const auto nowT = std::chrono::steady_clock::now();
    mvDt = mvHistT_[vi].time_since_epoch().count() ? std::chrono::duration<f32>(nowT - mvHistT_[vi]).count() : 1.f / 60.f;
    mvHistT_[vi] = nowT;
  }
  cb.prevViewProj = mvHist_[vi].step(vpU, cam_.eye, normalize(cam_.target - cam_.eye), 25.f, mvDt);
  fsr4Reset_ = !mvHist_[vi].hadPrev;
  cb.invView = render::rigidInverse(view);
  cb.proj[0] = proj.m[0][0]; cb.proj[1] = proj.m[1][1];
  cb.invSize[0] = 1.f / static_cast<f32>(w_); cb.invSize[1] = 1.f / static_cast<f32>(h_);
  cb.jitter[0] = cam_.jitterX; cb.jitter[1] = cam_.jitterY;
  cb.depthAB[0] = proj.m[2][2]; cb.depthAB[1] = proj.m[3][2]; cb.depthFar[0] = reversedZ_ ? 0.f : 1.f;
  dev_->updateBuffer(pipes_.mvCb, &cb, sizeof cb);

  const size_t emCount = collectMotionObjects(vi);
  recordMotionPasses(it->second, emCount);
  mvObjDrawn_ = static_cast<u32>(mvObjCpu_.size());
  mvActive_ = true;
}

void GpuRenderer::collectMirrorCpuDraws(u32 i, const MirrorDraw& md, const render::mirror::Plane& pl,
                                        std::vector<MirrorRun>& runs) {
  runs.clear();
  std::vector<InstanceGPU> sel;
  for (const InstanceBatch& b : opaquePlan_.batches) {
    const u32 start = static_cast<u32>(sel.size());
    const Draw* first = nullptr;
    for (u32 k = b.first; k < b.first + b.count; ++k) {
      const u32 drawIdx = renderQueues_.opaque[opaquePlan_.order[k]];
      if (drawIdx == md.drawIndex) continue;
      const Draw& d = draws_[drawIdx];
      Vec3 at{d.world.m[3][0], d.world.m[3][1], d.world.m[3][2]};
      f32 extN = 0.f;
      if (d.mesh && d.mesh->bounds.valid) {
        at = d.world.transformPoint({d.mesh->bounds.center[0], d.mesh->bounds.center[1], d.mesh->bounds.center[2]});
        const Vec3 he = d.mesh->halfExtents;
        extN = std::fabs(dot(Vec3{d.world.m[0][0], d.world.m[0][1], d.world.m[0][2]}, pl.normal)) * he.x +
               std::fabs(dot(Vec3{d.world.m[1][0], d.world.m[1][1], d.world.m[1][2]}, pl.normal)) * he.y +
               std::fabs(dot(Vec3{d.world.m[2][0], d.world.m[2][1], d.world.m[2][2]}, pl.normal)) * he.z;
      }
      if (!render::mirror::receivesReflection(at, pl, md.s.cullRadius, extN)) continue;
      sel.push_back(instCpu_[k]);
      if (!first) first = &d;
    }
    if (first) runs.push_back({start, static_cast<u32>(sel.size()) - start, first});
  }
  if (!runs.empty()) {
    ensureMirrorTargets(i, md.s.resScale);
    if (!ensureBuffer(mirrorInstBuf_[i], mirrorInstCap_[i], sel.size(), sizeof(InstanceGPU))) runs.clear();
    else dev_->updateBuffer(mirrorInstBuf_[i], sel.data(), sel.size() * sizeof(InstanceGPU));
  }
}

void GpuRenderer::setupMirrorEmAndPersist(u32 i, const MirrorDraw& md, const render::mirror::Plane& pl,
                                        const render::EmView& mainEmView, bool hasEm, bool hasPersist,
                                        Camera& mc, Mat4& mview, render::Frustum& mFrustum, bool& emMir, bool& persistMir) {
  const render::mirror::MirroredCamera rc = render::mirror::mirroredCamera(cam_.eye, cam_.target, cam_.up, pl);
  mc = cam_; mc.eye = rc.eye; mc.target = rc.target; mc.up = rc.up;
  if (md.s.cullRadius > 0.f) mc.farZ = std::min(mc.farZ, std::max(mc.nearZ + 0.1f, length(mc.eye - pl.point) + md.s.cullRadius));
  mview = Mat4::lookAt(mc.eye, mc.target, mc.up);
  const Mat4 mproj = mc.projection(static_cast<f32>(reflW_[i]), static_cast<f32>(reflH_[i]), reversedZ_);
  mirrorVp_[i] = mproj * mview;
  if (!hasEm && !hasPersist) return;
  const Mat4 mvpFr = reversedZ_ ? (mc.projection(static_cast<f32>(reflW_[i]), static_cast<f32>(reflH_[i]), false) * mview) : mirrorVp_[i];
  mFrustum = render::frustumFromViewProj(mvpFr.m, dev_->backend() != rhi::Backend::GLES);
  mFrustum.p[4] = {{pl.normal.x, pl.normal.y, pl.normal.z}, -dot(pl.normal, pl.point) - 1e-4f};
  if (hasEm) {
    render::EmView mv = mainEmView; mv.frustum = mFrustum;
    mv.eye[0] = mc.eye.x; mv.eye[1] = mc.eye.y; mv.eye[2] = mc.eye.z; mv.ortho = mc.ortho;
    const Mat4 projStd = mc.projection(static_cast<f32>(reflW_[i]), static_cast<f32>(reflH_[i]), false);
    mv.pxScale = mc.ortho ? static_cast<f32>(reflH_[i]) / std::max(mc.orthoHeight, 1e-3f) : 0.5f * static_cast<f32>(reflH_[i]) * projStd.m[1][1];
    render::EmCullSettings mCull = emCull_; mCull.frustum = true;
    emMir = scene_.cull(mv, mCull, false);
  }
  if (hasPersist) persistMir = runPersistCull(mFrustum);
}

} // namespace tool
