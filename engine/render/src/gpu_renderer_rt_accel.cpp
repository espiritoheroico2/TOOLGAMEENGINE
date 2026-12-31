// ToolEngine - Estruturas de aceleracao RT, BVH, emissores e dispatch RT/DDGI do GpuRenderer.
#include "tool/render/gpu_renderer.hpp"

namespace tool {

void GpuRenderer::setLightPrismEmitters(std::vector<RtEmTri> em, u64 sig) {
  if (!dev_) return;
  if (lpEmValid_ && lpEmSig_ == sig) return;
  uploadEmitters(em, sig);
}

void GpuRenderer::setLightPrismBvh(const LightPrism::Rt::FlatBvh& flat, const std::vector<RtInstInfo>& triMats, u64 sig, const std::vector<f32>* prepVerts4) {
  if (!dev_ || !lpRtReady_) { lpBvhValid_ = false; return; }
  if (flat.Empty() || flat.verts.size() < 9 || triMats.empty()) { lpBvhValid_ = false; lpBvhSig_ = 0; return; }
  if (lpBvhValid_ && !lpTwoLevel_ && lpBvhSig_ == sig) return;
  const size_t nVerts = flat.verts.size() / 3;
  std::vector<f32> verts4Own;
  if (!(prepVerts4 && prepVerts4->size() == nVerts * 4)) {
    verts4Own.assign(nVerts * 4, 0.f);
    for (size_t i = 0; i < nVerts; ++i) {
      verts4Own[i * 4 + 0] = flat.verts[i * 3 + 0];
      verts4Own[i * 4 + 1] = flat.verts[i * 3 + 1];
      verts4Own[i * 4 + 2] = flat.verts[i * 3 + 2];
    }
  }
  const std::vector<f32>& verts4 = verts4Own.empty() ? *prepVerts4 : verts4Own;
  const u32 capN0 = lpBvhNodesCap_, capV0 = lpBvhVertsCap_, capM0 = lpBvhMatsCap_;
  const bool okN = ensureBuffer(lpBvhNodes_, lpBvhNodesCap_, flat.nodes.size(), sizeof(LightPrism::Rt::BvhNode));
  const bool okV = ensureBuffer(lpBvhVerts_, lpBvhVertsCap_, nVerts, sizeof(f32) * 4);
  const bool okM = ensureBuffer(lpBvhMats_, lpBvhMatsCap_, triMats.size(), sizeof(RtInstInfo));
  // Caminho plano = TLAS de uma folha + uma instancia identidade com material por triangulo: o shader e um so.
  LightPrism::Rt::BvhNode wrapNode{};
  for (int c = 0; c < 3; ++c) { wrapNode.bmin[c] = flat.nodes[0].bmin[c]; wrapNode.bmax[c] = flat.nodes[0].bmax[c]; }
  wrapNode.count = 1u;
  LightPrism::Rt::TlInst wrapInst{};
  wrapInst.w2o[0] = wrapInst.w2o[5] = wrapInst.w2o[10] = 1.f;
  wrapInst.flags = LightPrism::Rt::kTlPerTri;
  const bool okW = ensureBuffer(lpTlasNodes_, lpTlasCap_, 1, sizeof(LightPrism::Rt::BvhNode)) && ensureBuffer(lpInst_, lpInstCap_, 1, sizeof(LightPrism::Rt::TlInst));
  if (okN && okV && okM && okW) {
    // Veio do modo de dois niveis: o conteudo dos buffers e de outro formato, entao reenvia tudo (o espelho tambem e outro).
    const bool fromTwoLevel = lpTwoLevel_;
    lpTwoLevel_ = false;
    // Buffer recriado = envio inteiro; senao so os blocos que mudaram (ver uploadChanged).
    uploadChanged(lpBvhNodes_, lpMirrorNodes_, flat.nodes.data(), flat.nodes.size() * sizeof(LightPrism::Rt::BvhNode), fromTwoLevel || capN0 != lpBvhNodesCap_);
    uploadChanged(lpBvhVerts_, lpMirrorVerts_, verts4.data(), verts4.size() * sizeof(f32), fromTwoLevel || capV0 != lpBvhVertsCap_);
    uploadChanged(lpBvhMats_, lpMirrorMats_, triMats.data(), triMats.size() * sizeof(RtInstInfo), fromTwoLevel || capM0 != lpBvhMatsCap_);
    dev_->updateBuffer(lpTlasNodes_, &wrapNode, sizeof wrapNode);   // 32 e 96 bytes por envio: mais barato que comparar
    dev_->updateBuffer(lpInst_, &wrapInst, sizeof wrapInst);
    lpMirrorTlas_.clear(); lpMirrorInst_.clear();
    lpBvhValid_ = true; lpBvhSig_ = sig; lpTlasCount_ = 1u;
    // Lista de emissores (triangulos com emissao) na mesma ordem das folhas: alimenta a amostragem direta de luz do GI.
    std::vector<RtEmTri> em;
    const size_t nTris = std::min(triMats.size(), flat.verts.size() / 9);
    for (size_t k = 0; k < nTris; ++k) {
      const RtInstInfo& m = triMats[k];
      if (m.emissiveMetal[0] + m.emissiveMetal[1] + m.emissiveMetal[2] <= 0.f) continue;
      const f32* p = &flat.verts[k * 9];
      RtEmTri t{};
      for (int c = 0; c < 3; ++c) { t.v0[c] = p[c]; t.e1[c] = p[3 + c] - p[c]; t.e2[c] = p[6 + c] - p[c]; t.emis[c] = m.emissiveMetal[c]; }
      em.push_back(t);
    }
    uploadEmitters(em, sig);
  } else {
    lpBvhValid_ = false; lpBvhSig_ = 0; lpTlasCount_ = 0u;
  }
}

bool GpuRenderer::setLightPrismTwoLevel(const LpTwoLevelUpload& up, u64 sig) {
  if (!dev_ || (!lpRtReady_ && !ddgi_.ready())) { lpBvhValid_ = false; lpTlasCount_ = 0u; return false; }
  if (up.blasNodeCount == 0 || up.blasTriCount == 0 || up.tlasNodeCount == 0 || up.instCount == 0) { lpBvhValid_ = false; lpBvhSig_ = 0; lpTlasCount_ = 0u; return false; }
  if (lpBvhValid_ && lpTwoLevel_ && lpBvhSig_ == sig) return true;
  const u32 capN0 = lpBvhNodesCap_, capV0 = lpBvhVertsCap_, capM0 = lpBvhMatsCap_, capT0 = lpTlasCap_, capI0 = lpInstCap_;
  const bool ok = ensureBuffer(lpBvhNodes_, lpBvhNodesCap_, up.blasNodeCount, sizeof(LightPrism::Rt::BvhNode)) &&
                  ensureBuffer(lpBvhVerts_, lpBvhVertsCap_, up.blasTriCount * 3u, sizeof(f32) * 4) &&
                  ensureBuffer(lpBvhMats_, lpBvhMatsCap_, 1, sizeof(RtInstInfo)) &&
                  ensureBuffer(lpTlasNodes_, lpTlasCap_, up.tlasNodeCount, sizeof(LightPrism::Rt::BvhNode)) &&
                  ensureBuffer(lpInst_, lpInstCap_, up.instCount, sizeof(LightPrism::Rt::TlInst));
  if (!ok) { lpBvhValid_ = false; lpBvhSig_ = 0; lpTlasCount_ = 0u; return false; }
  const bool freshMode = !lpTwoLevel_ || !lpBvhValid_;   // veio do plano (ou do nada): o conteudo dos buffers e de outro formato
  if (freshMode || capM0 != lpBvhMatsCap_) {
    const RtInstInfo zero{};
    dev_->updateBuffer(lpBvhMats_, &zero, sizeof zero);
  }
  constexpr size_t kNodeB = sizeof(LightPrism::Rt::BvhNode), kTriB = sizeof(f32) * 12;
  const bool blasFull = freshMode || capN0 != lpBvhNodesCap_ || capV0 != lpBvhVertsCap_;
  if (blasFull) {
    dev_->updateBuffer(lpBvhNodes_, up.blasNodes, up.blasNodeCount * kNodeB);
    dev_->updateBuffer(lpBvhVerts_, up.blasVerts4, up.blasTriCount * kTriB);
  } else if (up.blasGen != lpBlasGen_) {
    if (up.blasDirtyNode < up.blasNodeCount) dev_->updateBufferRange(lpBvhNodes_, up.blasDirtyNode * kNodeB, up.blasNodes + up.blasDirtyNode, (up.blasNodeCount - up.blasDirtyNode) * kNodeB);
    if (up.blasDirtyTri < up.blasTriCount) dev_->updateBufferRange(lpBvhVerts_, up.blasDirtyTri * kTriB, up.blasVerts4 + up.blasDirtyTri * 12, (up.blasTriCount - up.blasDirtyTri) * kTriB);
  }
  lpBlasGen_ = up.blasGen;
  if (freshMode) { lpMirrorNodes_.clear(); lpMirrorNodes_.shrink_to_fit(); lpMirrorVerts_.clear(); lpMirrorVerts_.shrink_to_fit(); lpMirrorMats_.clear(); }
  // Buffer recriado ou vindo do modo plano = envio inteiro; senao so os blocos de 64 KB diferentes do ultimo envio.
  uploadChanged(lpTlasNodes_, lpMirrorTlas_, up.tlasNodes, up.tlasNodeCount * kNodeB, freshMode || capT0 != lpTlasCap_);
  uploadChanged(lpInst_, lpMirrorInst_, up.inst, up.instCount * sizeof(LightPrism::Rt::TlInst), freshMode || capI0 != lpInstCap_);
  lpTwoLevel_ = true; lpBvhValid_ = true; lpBvhSig_ = sig; lpTlasCount_ = static_cast<u32>(up.tlasNodeCount);
  return true;
}

bool GpuRenderer::prepareSunVis() {
  const auto [w, h] = sunVisSize();
  sunVisTex_ = cachedTarget(sunVisLru_, w_, h_, rhi::Format::R8, false);   // por tamanho (Q-006): Scene e Game nao se destroem
  const bool ok = !sunVisTex_.isNull() && ensureBuffer(sunVisBuf_, sunVisCap_, static_cast<size_t>(w) * h, sizeof(f32), rhi::BufferUsage::StorageRW, false);
  if (!ok && !sunVisWarned_) debug().report("TOOL-W149", Severity::Warning, "sombra do sol por raio sem memoria em " + std::to_string(w_) + "x" + std::to_string(h_) + ": usando as cascatas");
  sunVisWarned_ = !ok;
  return ok;
}

void GpuRenderer::dispatchSunVis(const Mat4& view) {
  const auto [svW, svH] = sunVisSize();
  const Mat4 projNoRev = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), false);   // Proj00/Proj11 nao mudam com o Reversed-Z
  SunVisCB cb{};
  for (int k = 0; k < 3; ++k) {
    cb.right[k] = view.m[k][0];
    cb.up[k] = view.m[k][1];
    cb.fwd[k] = -view.m[k][2];   // a linha 2 da vista aponta para tras da camera
  }
  cb.eye[0] = cam_.eye.x; cb.eye[1] = cam_.eye.y; cb.eye[2] = cam_.eye.z;
  cb.sunTo[0] = sunTo_.x; cb.sunTo[1] = sunTo_.y; cb.sunTo[2] = sunTo_.z;
  cb.size[0] = static_cast<f32>(svW); cb.size[1] = static_cast<f32>(svH); cb.size[2] = projNoRev.m[0][0]; cb.size[3] = projNoRev.m[1][1];
  cb.params[0] = sunMaxDist_; cb.params[1] = 1.f; cb.params[2] = rtSunSoftness_; cb.params[3] = static_cast<f32>(rtSunSamples_);
  cb.fullSize[0] = static_cast<f32>(w_); cb.fullSize[1] = static_cast<f32>(h_);
  dev_->updateBuffer(pipes_.sunVisCb, &cb, sizeof cb);
  auto cl = dev_->beginCommands();
  cl->setPipeline(pipes_.sunVisPipe);
  cl->setUniform(0, pipes_.sunVisCb);
  cl->setTexture(0, gbuf_);
  cl->setStorageRW(0, sunVisBuf_);
  cl->setAccel(0, tlas_);
  cl->dispatch((svW + 7u) / 8u, (svH + 7u) / 8u, 1);

  // Copia o buffer para a textura R8/R32F (SunVisMap) em resolucao cheia.
  // Mesma lista da compute: o buffer vai de UAV (escrita) para SRV (leitura) com a transicao dentro da lista. Em listas
  // separadas a copia lia o buffer antes da compute terminar (medido: a sombra nao aparecia no pbr).
  auto& cp = cl;
  cp->begin(sunVisTex_, kNullHandle, 1.f, 1.f, 1.f, 1.f);
  cp->setPipeline(pipes_.sunVisCopyPipe);
  cp->setUniform(0, pipes_.sunVisCb);
  cp->setTexture(0, gbuf_);
  cp->setStorage(0, sunVisBuf_);
  cp->setVertexBuffer(pipes_.fsVb); cp->setIndexBuffer(pipes_.fsIb);
  cp->drawIndexed(3, 1);
  cp->end(); dev_->submit(*cp);
}

void GpuRenderer::rtDumpCapture(const RtReflCB& cb, u32 rtW, u32 rtH, rhi::TextureId srcTex, bool useLightPrism) {
  RtDumpCap& d = rtDump_;
  d.armed = false;
  const size_t n = static_cast<size_t>(rtW) * rtH;
  std::vector<u8> raw;
  if (!dev_->readBuffer(rtReflBuf_, raw) || raw.size() < n * sizeof(RtPixelOut)) { d.fail = true; return; }
  d.view = mvView_; d.w = rtW; d.h = rtH; d.fullW = w_; d.fullH = h_; d.lp = useLightPrism;
  d.giao.resize(n * 4);
  const RtPixelOut* po = reinterpret_cast<const RtPixelOut*>(raw.data());
  for (size_t i = 0; i < n; ++i) for (int c = 0; c < 4; ++c) d.giao[i * 4 + c] = po[i].giAo[c];
  if (d.wantAux) {
    std::vector<f32> gb, col; u32 gw = 0, gh = 0, cw = 0, ch = 0;
    const bool okG = dev_->readTextureRg16f(gbuf_, gb, gw, gh) && gw == w_ && gh == h_;
    const bool okC = dev_->readTextureRg16f(srcTex, col, cw, ch) && cw == w_ && ch == h_;
    if (!okG) { d.fail = true; return; }
    d.depth.assign(n, 0.f); d.normal.assign(n * 3, 0.f); d.base.assign(n * 3, 0.f); d.mat.assign(n * 2, 0.f);
    for (u32 y = 0; y < rtH; ++y) for (u32 x = 0; x < rtW; ++x) {
      // mesmo pixel cheio que o shader amostra para este pixel do RT
      const u32 fx = std::min(static_cast<u32>((x + 0.5f) * (static_cast<f32>(w_) / rtW)), w_ - 1u);
      const u32 fy = std::min(static_cast<u32>((y + 0.5f) * (static_cast<f32>(h_) / rtH)), h_ - 1u);
      const f32* g = &gb[(static_cast<size_t>(fy) * w_ + fx) * 4];
      const size_t i = static_cast<size_t>(y) * rtW + x;
      if (g[3] <= 0.f) continue;   // ceu: tudo zero
      d.depth[i] = g[3];
      f32 ex = g[0] * 2.f - 1.f, ey = g[1] * 2.f - 1.f, ez = 1.f - std::fabs(ex) - std::fabs(ey);   // OctDecode do shader
      if (ez < 0.f) { const f32 ox = (1.f - std::fabs(ey)) * (ex >= 0.f ? 1.f : -1.f), oy = (1.f - std::fabs(ex)) * (ey >= 0.f ? 1.f : -1.f); ex = ox; ey = oy; }
      const f32 inv = 1.f / std::max(1e-8f, std::sqrt(ex * ex + ey * ey + ez * ez));
      d.normal[i * 3] = ex * inv; d.normal[i * 3 + 1] = ey * inv; d.normal[i * 3 + 2] = ez * inv;
      const u32 zb = static_cast<u32>(g[2] + 0.5f);
      d.mat[i * 2] = static_cast<f32>(zb & 15u) / 15.f; d.mat[i * 2 + 1] = static_cast<f32>((zb >> 4) & 3u) / 3.f;
      if (okC) for (int c = 0; c < 3; ++c) d.base[i * 3 + c] = col[(static_cast<size_t>(fy) * w_ + fx) * 4 + c];
    }
  }
  for (int k = 0; k < 3; ++k) { d.right[k] = cb.right[k]; d.up[k] = cb.up[k]; d.fwd[k] = cb.fwd[k]; }
  d.eye[0] = cam_.eye.x; d.eye[1] = cam_.eye.y; d.eye[2] = cam_.eye.z;
  d.proj[0] = cb.right[3]; d.proj[1] = cb.up[3];
  d.denoiseOn = rtDenoise_; d.denoiseStrength = rtDenoiseStrength_;
  d.settings = "{\"rtBackend\":" + std::to_string(rtBackend_) + ",\"rtScale\":" + std::to_string(rtScale_) + ",\"rtAoRays\":" + std::to_string(rtAoRays_) +
               ",\"rtGiRays\":" + std::to_string(rtGiRays_) + ",\"rtAoRadius\":" + std::to_string(rtAoRadius_) + ",\"rtGiDist\":" + std::to_string(rtGiDist_) +
               ",\"rtGiDirect\":" + (rtGiDirect_ ? "true" : "false") + ",\"rtDenoise\":" + (rtDenoise_ ? "true" : "false") +
               ",\"rtDenoiseStrength\":" + std::to_string(rtDenoiseStrength_) + ",\"rtFlags\":" + std::to_string(static_cast<u32>(cb.eye[3])) +
               ",\"emitters\":" + std::to_string(lpEmCount_) + "}";
  d.ready = true;
}

rhi::BufferId GpuRenderer::recordRtAccum(rhi::ICommandList& cl, u32 rtW, u32 rtH, bool useLightPrism, u32 flags) {
  RtAccumView& v = rtAccum_[mvView_];
  const size_t n = static_cast<size_t>(rtW) * rtH;
  bool ok = true;
  for (int i = 0; i < 2; ++i) {
    ok = ensureBuffer(v.color[i], v.colorCap[i], n, sizeof(RtPixelOut), rhi::BufferUsage::StorageRW, false) && ok;
    ok = ensureBuffer(v.meta[i], v.metaCap[i], n, sizeof(f32) * 4, rhi::BufferUsage::StorageRW, false) && ok;
  }
  if (!ok) { rtAccumUsed_ = false; v.valid = false; return kNullHandle; }
  const u32 sig = flags | (useLightPrism ? 256u : 0u) | (static_cast<u32>(rtScale_) << 9) | (static_cast<u32>(rtBackend_) << 11);
  const bool hist = v.valid && v.w == rtW && v.h == rtH && v.sig == sig && frame_ - v.lastFrame <= 4 && mvHist_[mvView_].hadPrev;
  RtAccumCB ac{};
  ac.sizeParams[0] = static_cast<f32>(rtW); ac.sizeParams[1] = static_cast<f32>(rtH);
  ac.sizeParams[2] = static_cast<f32>(w_); ac.sizeParams[3] = static_cast<f32>(h_);
  ac.accumParams[0] = rtTemporalAlpha_; ac.accumParams[1] = hist ? 1.f : 0.f;
  dev_->updateBuffer(pipes_.rtAccumCb, &ac, sizeof ac);
  const int wr = v.cur, rd = v.cur ^ 1;   // ping-pong: escreve em wr, le a saida do quadro anterior em rd
  cl.beginGpuZone("rt_accum");
  cl.setPipeline(pipes_.rtAccumPipe);
  cl.setUniform(0, pipes_.rtAccumCb);
  cl.setTexture(0, gbuf_);
  cl.setTexture(1, motionTexture());
  cl.setStorage(0, rtReflBuf_);
  cl.setStorage(1, v.color[rd]);
  cl.setStorage(2, v.meta[rd]);
  cl.setStorageRW(0, v.color[wr]);
  cl.setStorageRW(1, v.meta[wr]);
  cl.dispatch((rtW + 7u) / 8u, (rtH + 7u) / 8u, 1);
  cl.endGpuZone();
  v.w = rtW; v.h = rtH; v.sig = sig; v.lastFrame = frame_; v.valid = true; v.cur ^= 1;
  rtAccumUsed_ = hist;
  return v.color[wr];
}

void GpuRenderer::releaseEmBlasCache() {
  if (dev_) {
    for (auto& kv : emBlasCache_) {
      if (!kv.second.blas.isNull()) dev_->destroyAccel(kv.second.blas);
    }
  }
  emBlasCache_.clear();
  emBlasLayoutSerial_ = 0; emBlasUid_ = 0;
  emBlasVb_ = kNullHandle; emBlasIb_ = kNullHandle;
}

void GpuRenderer::releaseSunAccel() {
  if (!tlas_.isNull() && dev_) dev_->destroyAccel(tlas_);
  tlas_ = kNullHandle; tlasCap_ = 0; tlasSig_ = 0;
  lastDrawSig_ = 0; lastEmActive_ = false;
  emAccelInst_.clear(); emRtInstCpu_.clear();
  emAccelContentSerial_ = 0; emAccelLayoutSerial_ = 0; emAccelLayerMask_ = 0; emAccelUid_ = 0;
  emAccelValid_ = false; emAccelNonCasters_ = false;
  releaseEmBlasCache();
  triNormals_.reset();
}

render::DdgiPass::Scene GpuRenderer::ddgiScene() const {
  render::DdgiPass::Scene s{imp_.points, imp_.spots, {}, {}, {}, {}, {}, {}, ddgiPointCount_, ddgiSpotCount_, lpTlasCount_};
  if (ddgiHardware()) { s.rayInstances = rtInstBuf_; s.rayNormals = triNormalsBuf_; s.tlas = tlas_; }
  else if (lpBvhValid_ && lpTwoLevel_) { s.tlasNodes = lpTlasNodes_; s.bvhNodes = lpBvhNodes_; s.bvhVerts = lpBvhVerts_; s.instances = lpInst_; }
  return s;
}

rhi::TextureId GpuRenderer::runDdgi2(const Mat4& view, const Mat4& proj) {
  const u32 hw = std::max(1u, w_ / 2u), hh = std::max(1u, h_ / 2u);
  const rhi::TextureId half = cachedTarget(giHalfLru_, hw, hh, rhi::Format::RGBA16F, false),
                       blur = cachedTarget(giBlurLru_, hw, hh, rhi::Format::RGBA16F, false),
                       full = cachedTarget(giLru_, w_, h_, rhi::Format::RGBA16F, false);
  if (half.isNull() || full.isNull()) { passFailed(render::RenderPassId::ProbeGi); return kNullHandle; }
  GpuZoneScope gpuZone(dev_, "probe_gi");
  render::PassStats& stat = passStats(render::RenderPassId::ProbeGi);
  const f32 weight = indirectOn_ ? 1.f - indirectWeight_ : 1.f;
  if (!ddgi_.run(*dev_, ddgiScene(), {view, proj, cam_.eye, w_, h_, weight, frame_, gbuf_}, half, screenTri(), &stat)) { passFailed(render::RenderPassId::ProbeGi); return kNullHandle; }
  ddgi_.resolve(*dev_, gbuf_, half, blur, full, screenTri(), &stat);
  return full;
}

void GpuRenderer::uploadEmitters(std::vector<RtEmTri>& em, u64 sig) {
  lpEmTotalPower_ = weightEmitters(em);
  lpEmCount_ = static_cast<u32>(em.size());
  if (ensureBuffer(lpEmBuf_, lpEmCap_, std::max<size_t>(1, em.size()), sizeof(RtEmTri)) && !em.empty())
    dev_->updateBuffer(lpEmBuf_, em.data(), em.size() * sizeof(RtEmTri));
  lpEmValid_ = true;
  lpEmSig_ = sig;
}

void GpuRenderer::uploadChanged(rhi::BufferId buf, std::vector<u8>& mirror, const void* data, size_t bytes, bool full) {
  const u8* src = static_cast<const u8*>(data);
  if (full || mirror.size() != bytes) { dev_->updateBuffer(buf, data, bytes); mirror.assign(src, src + bytes); return; }
  constexpr size_t kChunk = 64u * 1024u;
  auto flush = [&](size_t a, size_t e) { dev_->updateBufferRange(buf, a, src + a, e - a); std::memcpy(mirror.data() + a, src + a, e - a); };
  size_t run = SIZE_MAX;
  for (size_t off = 0; off < bytes; off += kChunk) {
    const bool diff = std::memcmp(mirror.data() + off, src + off, std::min(kChunk, bytes - off)) != 0;
    if (diff && run == SIZE_MAX) run = off;
    else if (!diff && run != SIZE_MAX) { flush(run, off); run = SIZE_MAX; }
  }
  if (run != SIZE_MAX) flush(run, bytes);
}


static u64 accelKey(rhi::AccelId id) { return (static_cast<u64>(id.generation) << 32) | id.index; }
static void setTriOffset(RtInstInfo& info, u32 offset) { std::memcpy(&info.layer[1], &offset, sizeof offset); }

// Sobe so o trecho novo da tabela; um buffer que cresceu nasce vazio e recebe tudo.
bool GpuRenderer::uploadTriNormals() {
  const std::span<const u32> n = triNormals_.data();
  const rhi::BufferId before = triNormalsBuf_;
  if (!ensureBuffer(triNormalsBuf_, triNormalsCap_, std::max<size_t>(1, n.size()), sizeof(u32))) return false;
  const size_t first = triNormalsBuf_ == before ? triNormals_.firstDirty() : 0u;
  if (first < n.size()) dev_->updateBufferRange(triNormalsBuf_, first * sizeof(u32), n.data() + first, (n.size() - first) * sizeof(u32));
  triNormals_.markUploaded();
  return true;
}

void GpuRenderer::buildDrawSunAccel() {
  // Primeira etapa da cena de RT: se a tabela de normais juntou sobras, recomeca aqui e o Entity Manager preenche de novo em seguida.
  if (triNormals_.wantsReset()) { triNormals_.reset(); emAccelValid_ = false; }
  accelInst_.clear();
  rtInstCpu_.clear();
  for (size_t i = 0; i < draws_.size(); ++i) {
    const Draw& d = draws_[i];
    if (d.mesh->dynamic || d.mesh->count == 0) continue;
    const rhi::AccelId blas = geomCache_.ensureBlas(*dev_, *d.mesh);
    if (blas.isNull()) continue;
    rhi::AccelInstance inst;
    inst.blas = blas;
    for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) inst.transform[r * 4 + c] = d.world.m[c][r];
    inst.userId = static_cast<u32>(rtInstCpu_.size());
    accelInst_.push_back(inst);
    RtInstInfo info{};
    info.albedoRough[0] = d.mat.albedo.x; info.albedoRough[1] = d.mat.albedo.y; info.albedoRough[2] = d.mat.albedo.z; info.albedoRough[3] = d.mat.roughness;
    info.emissiveMetal[0] = d.mat.emissive.x; info.emissiveMetal[1] = d.mat.emissive.y; info.emissiveMetal[2] = d.mat.emissive.z; info.emissiveMetal[3] = d.mat.metallic;
    info.layer[0] = d.mat.doubleSided ? 1.f : 0.f;
    const auto& normals = d.mesh->triNormals;
    setTriOffset(info, triNormals_.offsetOf(accelKey(blas), [&](std::vector<u32>& out) { out.insert(out.end(), normals.begin(), normals.end()); }));
    rtInstCpu_.push_back(info);
  }
}

void GpuRenderer::buildEmSunAccel(u64 uid, u64 cSer, u64 lSer, bool needNonCasters) {
  const rhi::BufferId megaVb = scene_.megaVb();
  const rhi::BufferId megaIb = scene_.megaIb();
  if (emBlasUid_ != uid || emBlasLayoutSerial_ != lSer || emBlasVb_ != megaVb || emBlasIb_ != megaIb) {
    releaseEmBlasCache();
    emBlasUid_ = uid; emBlasLayoutSerial_ = lSer; emBlasVb_ = megaVb; emBlasIb_ = megaIb;
  }
  if (!emAccelValid_ || emAccelUid_ != uid || emAccelContentSerial_ != cSer || emAccelLayoutSerial_ != lSer ||
      emAccelNonCasters_ != needNonCasters || emAccelLayerMask_ != rtLayerMask_) {
    emAccelInst_.clear();
    emRtInstCpu_.clear();
    const u32 nEm = em_->size();
    for (u32 p = 0; p < nEm; ++p) {
      const u32 fl = em_->flagsAt(p);
      if ((fl & (render::kProxyVisible | render::kProxyNoRayTracing)) != render::kProxyVisible) continue;
      if (!needNonCasters && (fl & render::kProxyCastShadow) == 0u) continue;
      const u32 lid = (fl >> 8u) & 63u;
      if ((rtLayerMask_ & (1ull << lid)) == 0ull) continue;
      const render::EmMeshId meshId = em_->meshAt(p);
      const render::EmMeshRecord& mr = em_->mesh(meshId);
      const render::GpuScene::MeshGpu* mg = scene_.meshGpu(meshId);
      if (!mg || megaVb.isNull() || megaIb.isNull() || mr.lodCount == 0 || mr.lod[0].indexCount < 3 || mr.combined.pos.size() < 3) continue;
      const u32 lod0VertCount = (mr.lodCount > 1 && mr.lod[1].baseVertex > mr.lod[0].baseVertex)
          ? static_cast<u32>(mr.lod[1].baseVertex - mr.lod[0].baseVertex)
          : static_cast<u32>(mr.srcVerts > 0 ? mr.srcVerts : mr.combined.pos.size());
      if (mg->vertexOffset < 0 || mr.lod[0].baseVertex < 0 || lod0VertCount < 3) continue;

      rhi::AccelId blas = kNullHandle;
      auto itBlas = emBlasCache_.find(meshId);
      if (itBlas != emBlasCache_.end() && itBlas->second.version == mg->version &&
          itBlas->second.vertexOffset == mg->vertexOffset && itBlas->second.indexOffset == mg->indexOffset &&
          !itBlas->second.blas.isNull()) {
        blas = itBlas->second.blas;
      } else {
        if (itBlas != emBlasCache_.end() && !itBlas->second.blas.isNull()) dev_->destroyAccel(itBlas->second.blas);
        rhi::AccelGeometry geo;
        geo.vertices = megaVb; geo.vertexStride = 32u; geo.vertexCount = lod0VertCount;
        geo.vertexOffsetBytes = static_cast<u64>(mg->vertexOffset + mr.lod[0].baseVertex) * 32ull;
        geo.indices = megaIb; geo.indexCount = mr.lod[0].indexCount;
        geo.indexOffsetBytes = static_cast<u64>(mg->indexOffset + mr.lod[0].firstIndex) * sizeof(u32);
        geo.indices16 = false;
        blas = dev_->buildBlas(geo);
        if (!blas.isNull()) emBlasCache_[meshId] = EmBlasEntry{blas, mg->version, mg->vertexOffset, mg->indexOffset};
        else if (itBlas != emBlasCache_.end()) emBlasCache_.erase(itBlas);
      }
      if (blas.isNull()) continue;

      rhi::AccelInstance inst; inst.blas = blas;
      const render::Mat34& wm = em_->worldAt(p);
      for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) inst.transform[r * 4 + c] = wm.c[c][r];
      inst.userId = 0;
      emAccelInst_.push_back(inst);
      const render::ProxyParams& pr = em_->paramsAt(p);
      RtInstInfo info{};
      info.albedoRough[0] = pr.color[0]; info.albedoRough[1] = pr.color[1]; info.albedoRough[2] = pr.color[2]; info.albedoRough[3] = pr.roughness;
      info.emissiveMetal[0] = pr.emissive[0]; info.emissiveMetal[1] = pr.emissive[1]; info.emissiveMetal[2] = pr.emissive[2]; info.emissiveMetal[3] = pr.metallic;
      info.layer[0] = em_->material(em_->materialAt(p)).doubleSided ? 1.f : 0.f;
      setTriOffset(info, triNormals_.offsetOf(accelKey(blas), [&](std::vector<u32>& out) {
        const render::EmMeshLod& lod = mr.lod[0];
        render::RtTriangleNormals::append(out, std::span(mr.combined.pos).subspan(static_cast<size_t>(lod.baseVertex)),
                                          std::span(mr.combined.idx).subspan(lod.firstIndex, lod.indexCount));
      }));
      emRtInstCpu_.push_back(info);
    }
    emAccelUid_ = uid; emAccelContentSerial_ = cSer; emAccelLayoutSerial_ = lSer;
    emAccelNonCasters_ = needNonCasters; emAccelLayerMask_ = rtLayerMask_; emAccelValid_ = true;
  }
  const u32 baseId = static_cast<u32>(rtInstCpu_.size());
  const size_t nCached = emAccelInst_.size();
  accelInst_.reserve(accelInst_.size() + nCached);
  rtInstCpu_.reserve(rtInstCpu_.size() + nCached);
  for (size_t k = 0; k < nCached; ++k) {
    rhi::AccelInstance inst = emAccelInst_[k];
    inst.userId = baseId + static_cast<u32>(k);
    accelInst_.push_back(inst);
    rtInstCpu_.push_back(emRtInstCpu_[k]);
  }
}

// Dados que o shader le no acerto. As normais vao antes: a instancia guarda a posicao delas, e malha nova sempre muda `sig`.
void GpuRenderer::uploadRtInstances(u64 sig) {
  if (!uploadTriNormals() || !ensureBuffer(rtInstBuf_, rtInstCap_, rtInstCpu_.size(), sizeof(RtInstInfo))) return;
  dev_->updateBuffer(rtInstBuf_, rtInstCpu_.data(), rtInstCpu_.size() * sizeof(RtInstInfo));
  rtInstSig_ = sig;
}

void GpuRenderer::commitSunTlas(bool needInstBuf, u64 drawSig, bool emActive) {
  triNormals_.settle();
  const u32 n = static_cast<u32>(accelInst_.size());
  u64 sig = 1469598103934665603ull;
  auto mixU = [&](u64 v) { sig ^= v; sig *= 1099511628211ull; };
  auto mixF = [&](f32 v) { u32 bits; std::memcpy(&bits, &v, sizeof bits); mixU(bits); };
  mixU(rtLayerMask_); mixU(n);
  for (u32 i = 0; i < n; ++i) {
    const rhi::AccelInstance& a = accelInst_[i];
    mixU((static_cast<u64>(a.blas.generation) << 32) | a.blas.index);
    for (f32 f : a.transform) mixF(f);
    const RtInstInfo& m = rtInstCpu_[i];
    for (f32 f : m.albedoRough) mixF(f);
    for (f32 f : m.emissiveMetal) mixF(f);
    for (f32 f : m.layer) mixF(f);
  }
  const bool tlasChanged = tlas_.isNull() || tlasSig_ != sig;
  if (tlasChanged) {
    if (!tlas_.isNull() && tlasCap_ < n) {
      dev_->destroyAccel(tlas_); tlas_ = kNullHandle; tlasCap_ = 0; tlasSig_ = 0;
    }
    if (tlas_.isNull()) tlasCap_ = n;
    tlas_ = dev_->buildTlas(accelInst_.data(), n, tlas_);
    if (tlas_.isNull()) { tlasCap_ = 0; tlasSig_ = 0; lastDrawSig_ = 0; lastEmActive_ = false; return; }
    tlasSig_ = sig;
  }
  if (needInstBuf && (tlasChanged || rtInstBuf_.isNull() || rtInstSig_ != sig)) uploadRtInstances(sig);
  lastDrawSig_ = drawSig;
  lastEmActive_ = emActive;
}

void GpuRenderer::buildSunAccel() {
  const bool ddgiDxrWanted = ddgi_.wanted() && ddgi_.hardwareReady();
  const bool needInstBuf = rtRefl_ || rtGi_ || rtAo_ || rtLocalShadows_ || ddgiDxrWanted;
  const bool anyRt = (rtBackend_ != 1) && (rtSun_ || needInstBuf);
  if (!anyRt || !dev_->supportsRayTracing()) { releaseSunAccel(); return; }

  u64 drawSig = 1469598103934665603ull;
  auto mixDrawU = [&](u64 v) { drawSig ^= v; drawSig *= 1099511628211ull; };
  auto mixDrawF = [&](f32 v) { u32 bits; std::memcpy(&bits, &v, sizeof bits); mixDrawU(bits); };
  mixDrawU(rtLayerMask_); mixDrawU(draws_.size());
  for (const Draw& d : draws_) {
    if (d.mesh->dynamic || d.mesh->count == 0) continue;
    mixDrawU((static_cast<u64>(d.mesh->vertex.generation) << 32) | d.mesh->vertex.index);
    mixDrawU((static_cast<u64>(d.mesh->index.generation) << 32) | d.mesh->index.index);
    mixDrawU(d.mesh->count);
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mixDrawF(d.world.m[c][r]);
    mixDrawU(d.mat.castShadow ? 1u : 0u); mixDrawU(d.mat.doubleSided ? 1u : 0u);
    mixDrawF(d.mat.albedo.x); mixDrawF(d.mat.albedo.y); mixDrawF(d.mat.albedo.z); mixDrawF(d.mat.roughness);
    mixDrawF(d.mat.emissive.x); mixDrawF(d.mat.emissive.y); mixDrawF(d.mat.emissive.z); mixDrawF(d.mat.metallic);
  }
  const bool emActive = emFrame_ && em_;
  const bool needNonCasters = rtRefl_ || rtGi_ || rtAo_ || ddgiDxrWanted;
  const u64 cSer = emActive ? scene_.contentSerial() : 0ull;
  const u64 lSer = emActive ? scene_.layoutSerial() : 0ull;
  const u64 uid = emActive ? em_->uid() : 0ull;
  const bool emCacheHit = emActive
    ? (lastEmActive_ && emAccelValid_ && emAccelUid_ == uid && emAccelContentSerial_ == cSer && emAccelLayoutSerial_ == lSer &&
       emAccelNonCasters_ == needNonCasters && emAccelLayerMask_ == rtLayerMask_)
    : !lastEmActive_;
  if (emCacheHit && drawSig == lastDrawSig_ && !tlas_.isNull() &&
      (!needInstBuf || (!rtInstBuf_.isNull() && rtInstSig_ == tlasSig_))) return;

  buildDrawSunAccel();
  if (emActive) buildEmSunAccel(uid, cSer, lSer, needNonCasters);
  if (accelInst_.empty()) { releaseSunAccel(); return; }
  commitSunTlas(needInstBuf, drawSig, emActive);
}

RtReflCB GpuRenderer::buildRtReflCB(const Mat4& view, u32 rtW, u32 rtH, u32 flags, bool dumpCap, bool accumOn) const {
  const Mat4 projNoRev = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), false);
  RtReflCB cb{};
  for (int k = 0; k < 3; ++k) { cb.right[k] = view.m[k][0]; cb.up[k] = view.m[k][1]; cb.fwd[k] = -view.m[k][2]; }
  cb.eye[0] = cam_.eye.x; cb.eye[1] = cam_.eye.y; cb.eye[2] = cam_.eye.z;
  cb.eye[3] = static_cast<f32>(flags | (rtGiDirect_ ? 32u : 0u));
  cb.right[3] = projNoRev.m[0][0]; cb.up[3] = projNoRev.m[1][1]; cb.fwd[3] = rtReflMaxDist_;
  cb.sunDir[0] = sunTo_.x; cb.sunDir[1] = sunTo_.y; cb.sunDir[2] = sunTo_.z; cb.sunDir[3] = rtSunIntensity_;
  cb.sunColor[0] = rtSunColor_.x; cb.sunColor[1] = rtSunColor_.y; cb.sunColor[2] = rtSunColor_.z; cb.sunColor[3] = rtSunHas_ ? 1.f : 0.f;
  cb.skyColor[0] = rtSkyColor_.x; cb.skyColor[1] = rtSkyColor_.y; cb.skyColor[2] = rtSkyColor_.z; cb.skyColor[3] = rtReflStrength_;
  cb.sizeParams[0] = static_cast<f32>(w_); cb.sizeParams[1] = static_cast<f32>(h_);
  cb.sizeParams[2] = rtReflRoughCutoff_; cb.sizeParams[3] = rtDenoiseStrength_;
  cb.aoGiParams[0] = static_cast<f32>(rtAoRays_); cb.aoGiParams[1] = rtAoRadius_;
  cb.aoGiParams[2] = static_cast<f32>(rtGiRays_); cb.aoGiParams[3] = rtGiDist_;
  cb.lightParams[0] = static_cast<f32>(rtLocalLightCount_);
  cb.lightParams[1] = static_cast<f32>(rtW); cb.lightParams[2] = static_cast<f32>(rtH);
  cb.lightParams[3] = rtDenoise_ ? 1.f : 0.f;
  cb.budgetParams[0] = 30.f; cb.budgetParams[1] = 150.f;
  cb.budgetParams[2] = static_cast<f32>(lpEmCount_);
  cb.budgetParams[3] = dumpCap ? static_cast<f32>(rtDump_.seed) : (accumOn ? static_cast<f32>(1u + static_cast<u32>(frame_ % 64u)) : 0.f);
  cb.emParams[0] = (lpEmCount_ > 0) ? lpEmTotalPower_ : 0.f;
  return cb;
}

void GpuRenderer::dispatchRtPass(const Mat4& view, rhi::TextureId srcTex, rhi::TextureId dstTex, bool useLightPrism, u32 flags) {
  ++rtDispatchCount_;
  const u32 div = (rtScale_ == 2) ? 4u : ((rtScale_ == 1) ? 2u : 1u);
  const u32 rtW = std::max(1u, (w_ + div - 1u) / div), rtH = std::max(1u, (h_ + div - 1u) / div);
  if (!ensureBuffer(rtReflBuf_, rtReflCap_, static_cast<size_t>(rtW) * rtH, sizeof(RtPixelOut), rhi::BufferUsage::StorageRW, false)) return;
  if (lpEmBuf_.isNull()) {
    if (!ensureBuffer(lpEmBuf_, lpEmCap_, 1, sizeof(RtEmTri))) return;
    const RtEmTri zero{}; dev_->updateBuffer(lpEmBuf_, &zero, sizeof zero);
  }
  if (!useLightPrism && triNormalsBuf_.isNull()) return;
  const bool dumpCap = rtDump_.armed && (flags & 30u) != 0u && (rtDump_.view < 0 || rtDump_.view == mvView_);
  const bool accumOn = rtTemporal_ && rtAccumReady_ && (flags & 30u) != 0u && !motionTexture().isNull() && !dumpCap;
  const RtReflCB cb = buildRtReflCB(view, rtW, rtH, flags, dumpCap, accumOn);
  rtDxrNee_ = !useLightPrism && rtGiDirect_ && lpEmCount_ > 0 && (flags & 2u) != 0u && !lpEmBuf_.isNull();
  dev_->updateBuffer(pipes_.rtReflCb, &cb, sizeof cb);

  auto cl = dev_->beginCommands();
  if (useLightPrism) {
    cl->setPipeline(pipes_.lpRtPipe); cl->setUniform(0, pipes_.rtReflCb);
    cl->setTexture(0, gbuf_); cl->setTexture(1, srcTex);
    cl->setStorage(0, lpBvhNodes_); cl->setStorage(1, lpBvhVerts_); cl->setStorage(2, lpBvhMats_);
    cl->setStorage(3, rtLightsBuf_); cl->setStorage(4, lpEmBuf_); cl->setStorage(5, lpTlasNodes_); cl->setStorage(6, lpInst_);
    cl->setStorageRW(0, rtReflBuf_);
  } else {
    cl->setPipeline(pipes_.rtReflPipe); cl->setUniform(0, pipes_.rtReflCb);
    cl->setTexture(0, gbuf_); cl->setTexture(1, srcTex);
    cl->setStorage(0, rtInstBuf_); cl->setStorage(1, rtLightsBuf_); cl->setStorage(2, lpEmBuf_); cl->setStorage(3, triNormalsBuf_);
    cl->setStorageRW(0, rtReflBuf_); cl->setAccel(0, tlas_);
  }
  cl->dispatch((rtW + 7u) / 8u, (rtH + 7u) / 8u, 1);

  rhi::BufferId compSrc = rtReflBuf_;
  if (accumOn) { const rhi::BufferId acc = recordRtAccum(*cl, rtW, rtH, useLightPrism, flags); if (!acc.isNull()) compSrc = acc; }
  else if ((flags & 30u) != 0u) rtAccum_[mvView_].valid = false;

  cl->begin(dstTex, kNullHandle, 0.f, 0.f, 0.f, 1.f);
  cl->setPipeline(pipes_.rtReflCompPipe); cl->setUniform(0, pipes_.rtReflCb);
  cl->setTexture(0, srcTex); cl->setTexture(1, gbuf_); cl->setStorage(0, compSrc);
  cl->setVertexBuffer(pipes_.fsVb); cl->setIndexBuffer(pipes_.fsIb);
  recordDraw(*cl, render::RenderPassId::Ssr, 3, 1);
  cl->end(); dev_->submit(*cl);
  if (dumpCap) rtDumpCapture(cb, rtW, rtH, srcTex, useLightPrism);
}

} // namespace tool
