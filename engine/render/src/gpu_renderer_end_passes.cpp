// ToolEngine - Passes opacos, transparentes e pos-processamento do GpuRenderer::end() (Processo 018).
#include "gpu_renderer_end_internal.hpp"

namespace tool {

void GpuRenderer::runEndCullAndMirror(EndFrameCtx& ctx) {
  gpuCullFrame_ = gpuCullActive() && ctx.opaqueCount > 0 && !opaquePlan_.batches.empty() && opaquePlan_.batches.size() <= 65535u;
  {
    GpuZoneScope cullZone(dev_, "cull");
    if (gpuCullFrame_) gpuCullFrame_ = runGpuCull(ctx.opaqueCount, ctx.cameraFrustum);
    persistFrame_ = persistReady_ && runPersistCull(ctx.cameraFrustum);
  }
  gpuOccFrame_ = gpuCullFrame_ && gpuOcc_ && occReady_ && !cam_.ortho &&
                 runGpuOcclusion(ctx.opaqueCount, ctx.view, cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_)));
  drawCompact_ = gpuOccFrame_ ? occCompactBuf_ : compactBuf_;
  drawArgs_ = gpuOccFrame_ ? occArgsBuf_ : cullArgsBuf_;
  auto bindScene = [&](rhi::ICommandList* c, rhi::PipelineId p) { bindScenePass(c, p, ctx.aoMap); };
  { GpuZoneScope z(dev_, "mirror"); renderMirrorPass(ctx.fc, ctx.opaqueCount, ctx.cameraFrustum, ctx.emCamView, bindScene); }
}

void GpuRenderer::renderOpaqueDeferredPass(const EndFrameCtx& ctx) {
  recordDeferredGbufPass(ctx);
  renderDeferredLightingAndFwd(ctx);
}

void GpuRenderer::recordDeferredGbufPass(const EndFrameCtx& ctx) {
  const rhi::TextureId mrtTargets[4] = {defGbuf0_, defGbuf1_, defGbuf2_, defDepth_};
  const f32 mrtClears[4][4] = {{0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {ctx.depthClear, 0.f, 0.f, 0.f}};
  cl_ = dev_->beginCommands();
  cl_->beginMrt(mrtTargets, 4, depth_, mrtClears, softReady_ ? rhi::kDepthLoad : ctx.depthClear);
  cl_->setPipeline(pipes_.defGbufPipe);
  cl_->setUniform(0, pipes_.frameCb);
  if (ctx.opaqueCount > 0) cl_->setStorage(0, gpuCullFrame_ ? drawCompact_ : instBuf_);
  u32 batchIndex = 0;
  rhi::PipelineId curPipe = pipes_.defGbufPipe;
  for (const InstanceBatch& b : opaquePlan_.batches) {
    const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
    const rhi::PipelineId want = d.mat.doubleSided ? pipes_.defGbufDsPipe : pipes_.defGbufPipe;
    if (want != curPipe) {
      curPipe = want;
      cl_->setPipeline(curPipe);
      cl_->setUniform(0, pipes_.frameCb);
      if (ctx.opaqueCount > 0) cl_->setStorage(0, gpuCullFrame_ ? drawCompact_ : instBuf_);
    }
    bindMaterialTextures(*cl_, d.tex, d.ntex, d.mat.textureNearest, 1u);
    cl_->setVertexBuffer(d.mesh->vertex); cl_->setIndexBuffer(d.mesh->index);
    if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
    if (gpuCullFrame_) {
      cl_->drawIndexedIndirect(drawArgs_, batchIndex * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
      stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(d.mesh->count, b.count);
    } else recordDraw(*cl_, render::RenderPassId::Opaque, d.mesh->count, b.count, b.first);
    ++batchIndex;
  }
  recordDeferredPersistAndEm(ctx);
  cl_->end(); dev_->submit(*cl_); cl_.reset();
}

void GpuRenderer::recordDeferredPersistAndEm(const EndFrameCtx& ctx) {
  if (persistFrame_) {
    cl_->setPipeline(pipes_.defGbufPipe);
    cl_->setUniform(0, pipes_.frameCb);
    cl_->setStorage(0, persistCompact_);
    rhi::PipelineId curPipe = pipes_.defGbufPipe;
    for (size_t pbi = 0; pbi < persistBatches_.size(); ++pbi) {
      const PersistBatch& pb = persistBatches_[pbi];
      const GpuMesh& g = upload(*pb.mesh);
      const rhi::PipelineId want = pb.doubleSided ? pipes_.defGbufDsPipe : pipes_.defGbufPipe;
      if (want != curPipe) {
        curPipe = want;
        cl_->setPipeline(curPipe);
        cl_->setUniform(0, pipes_.frameCb);
        cl_->setStorage(0, persistCompact_);
      }
      bindMaterialTextures(*cl_, pb.tex, pb.ntex, pb.textureNearest, 1u);
      cl_->setVertexBuffer(g.vertex); cl_->setIndexBuffer(g.index);
      if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
      cl_->drawIndexedIndirect(persistArgs_, static_cast<u32>(pbi * sizeof(rhi::DrawIndexedIndirectArgs)));
      stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(g.count, pb.count);
    }
  }
  if (emFrame_) {
    for (int sweep = 0; sweep < 2; ++sweep) {
      if (sweep == 1 && !emHasDs_) break;
      cl_->setPipeline(sweep ? pipes_.defGbufEmDsPipe : pipes_.defGbufEmPipe);
      cl_->setUniform(0, pipes_.frameCb);
      cl_->setStorage(0, scene_.instances());
      cl_->setStorage(1, emDrawVis_);
      recordEmDraws(*cl_, render::RenderPassId::Opaque, true, sweep, emDrawArgs_, emCull_.frustum ? &ctx.cameraFrustum : nullptr, false, 1u);
    }
  }
}

void GpuRenderer::renderDeferredLightingAndFwd(const EndFrameCtx& ctx) {
  {
    auto dl = dev_->beginCommands();
    dl->begin(color_, kNullHandle, clear_.x, clear_.y, clear_.z, clearAlpha_);
    dl->setPipeline(pipes_.defLightPipe);
    dl->setUniform(0, pipes_.defFrameCb);
    dl->setUniform(1, imp_.globals);
    dl->setUniform(2, imp_.sun);
    dl->setUniform(3, pipes_.csmCb);
    dl->setUniform(4, pipes_.iblCb);
    dl->setUniform(5, imp_.grid);
    dl->setUniform(6, pipes_.pointCb);
    dl->setStorage(0, imp_.points);
    dl->setStorage(1, imp_.spots);
    dl->setStorage(2, imp_.cells);
    dl->setStorage(3, imp_.indices);
    dl->setStorage(4, pipes_.sssProfilesBuf);
    for (u32 k = 0; k < 4; ++k) dl->setTexture(k, shColor_[k < shadowCount_ ? k : 0]);
    for (u32 i = 0; i < 4; ++i) dl->setTexture(4 + i, pointStrip_[i < pointCount_ ? i : 0]);
    dl->setTexture(8, ctx.aoMap);
    dl->setTexture(9, pipes_.brdfTex);
    dl->setTexture(10, sunVisActive_ ? sunVisTex_ : pipes_.white);
    dl->setTexture(11, giTex_.isNull() ? pipes_.giZero : giTex_);
    dl->setTexture(12, defGbuf0_); dl->setTexture(13, defGbuf1_);
    dl->setTexture(14, defGbuf2_); dl->setTexture(15, defDepth_);
    dl->setVertexBuffer(pipes_.fsVb); dl->setIndexBuffer(pipes_.fsIb);
    recordDraw(*dl, render::RenderPassId::Opaque, 3, 1);
    dl->end(); dev_->submit(*dl);
  }
  if (defFwdPlan_.order.empty()) return;
  auto fl = dev_->beginCommands();
  fl->beginKeep(color_, depth_);
  bindScenePass(fl.get(), pipes_.pipe, ctx.aoMap);
  fl->setStorage(4, defFwdInstBuf_);
  rhi::PipelineId curFwd = pipes_.pipe;
  for (const InstanceBatch& b : defFwdPlan_.batches) {
    const Draw& d = draws_[defFwdQueue_[defFwdPlan_.order[b.first]]];
    const rhi::PipelineId want = (d.mat.doubleSided && !pipes_.pipeDs.isNull()) ? pipes_.pipeDs : pipes_.pipe;
    if (want != curFwd) { curFwd = want; bindScenePass(fl.get(), curFwd, ctx.aoMap); fl->setStorage(4, defFwdInstBuf_); }
    bindMaterialTextures(*fl, d.tex, d.ntex, d.mat.textureNearest);
    fl->setVertexBuffer(d.mesh->vertex); fl->setIndexBuffer(d.mesh->index);
    if (!identityInstBuf_.isNull()) fl->setInstanceBuffer(identityInstBuf_);
    recordDraw(*fl, render::RenderPassId::Opaque, d.mesh->count, b.count, b.first);
  }
  fl->end(); dev_->submit(*fl);
}

void GpuRenderer::renderOpaqueForwardPass(const EndFrameCtx& ctx) {
  cl_ = dev_->beginCommands();
  cl_->begin(color_, depth_, clear_.x, clear_.y, clear_.z, clearAlpha_, softReady_ ? rhi::kDepthLoad : ctx.depthClear);
  bindScenePass(cl_.get(), pipes_.pipe, ctx.aoMap);
  if (ctx.opaqueCount > 0) cl_->setStorage(4, gpuCullFrame_ ? drawCompact_ : instBuf_);
  u32 batchIndex = 0;
  rhi::PipelineId curPipe = pipes_.pipe;
  for (const InstanceBatch& b : opaquePlan_.batches) {
    const Draw& d = draws_[renderQueues_.opaque[opaquePlan_.order[b.first]]];
    const rhi::PipelineId want = (d.mat.doubleSided && !pipes_.pipeDs.isNull()) ? pipes_.pipeDs : pipes_.pipe;
    if (want != curPipe) { curPipe = want; bindScenePass(cl_.get(), curPipe, ctx.aoMap); cl_->setStorage(4, gpuCullFrame_ ? drawCompact_ : instBuf_); }
    bindMaterialTextures(*cl_, d.tex, d.ntex, d.mat.textureNearest);
    cl_->setVertexBuffer(d.mesh->vertex); cl_->setIndexBuffer(d.mesh->index);
    if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
    if (gpuCullFrame_) {
      cl_->drawIndexedIndirect(drawArgs_, batchIndex * static_cast<u32>(sizeof(rhi::DrawIndexedIndirectArgs)));
      stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(d.mesh->count, b.count);
    } else recordDraw(*cl_, render::RenderPassId::Opaque, d.mesh->count, b.count, b.first);
    ++batchIndex;
  }
  if (persistFrame_) {
    bindScenePass(cl_.get(), pipes_.pipe, ctx.aoMap);
    cl_->setStorage(4, persistCompact_);
    curPipe = pipes_.pipe;
    for (size_t pbi = 0; pbi < persistBatches_.size(); ++pbi) {
      const PersistBatch& pb = persistBatches_[pbi];
      const GpuMesh& g = upload(*pb.mesh);
      const rhi::PipelineId want = (pb.doubleSided && !pipes_.pipeDs.isNull()) ? pipes_.pipeDs : pipes_.pipe;
      if (want != curPipe) { curPipe = want; bindScenePass(cl_.get(), curPipe, ctx.aoMap); cl_->setStorage(4, persistCompact_); }
      bindMaterialTextures(*cl_, pb.tex, pb.ntex, pb.textureNearest);
      cl_->setVertexBuffer(g.vertex); cl_->setIndexBuffer(g.index);
      if (!identityInstBuf_.isNull()) cl_->setInstanceBuffer(identityInstBuf_);
      cl_->drawIndexedIndirect(persistArgs_, static_cast<u32>(pbi * sizeof(rhi::DrawIndexedIndirectArgs)));
      stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)].recordDraw(g.count, pb.count);
    }
  }
  if (emFrame_) {
    for (int sweep = 0; sweep < 2; ++sweep) {
      if (sweep == 1 && !emHasDs_) break;
      bindScenePass(cl_.get(), sweep ? pipes_.pipeEmDs : pipes_.pipeEm, ctx.aoMap);
      cl_->setStorage(4, scene_.instances());
      cl_->setStorage(6, emDrawVis_);
      recordEmDraws(*cl_, render::RenderPassId::Opaque, true, sweep, emDrawArgs_, emCull_.frustum ? &ctx.cameraFrustum : nullptr, false);
    }
  }
  cl_->end(); dev_->submit(*cl_); cl_.reset();
}

bool GpuRenderer::renderTransparentPass(const EndFrameCtx& ctx) {
  if (tdraws_.empty() || pipes_.transPipe.isNull()) return true;
  render::PassTimer transparentTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Transparent)]};
  GpuZoneScope gpuZone(dev_, "transparent");
  const Vec3 eye = cam_.eye;
  auto dist2 = [&](const Draw& d) { const Vec3 p = d.world.transformPoint({0, 0, 0}); const Vec3 q = p - eye; return dot(q, q); };
  // Estavel: empate fica na ordem de entrada. O slot de SSS e paralelo a tdraws_ e precisa andar junto.
  render::stableSortWithSide(tdraws_, tdrawSssSlots_, sortOrder_, [&](const Draw& a, const Draw& b) {
    if (a.mat.alphaBlend != b.mat.alphaBlend) return b.mat.alphaBlend;
    if (a.mat.alphaBlend && a.mat.sortOrder != b.mat.sortOrder) return a.mat.sortOrder < b.mat.sortOrder;
    return dist2(a) > dist2(b);
  });
  transparentItemsScratch_.clear();
  transparentItemsScratch_.reserve(tdraws_.size());
  for (const Draw& d : tdraws_) transparentItemsScratch_.push_back({meshSortKey(d.mesh), textureKey(d)});
  planAdjacentInstanceBatches(transparentItemsScratch_, transparentPlan_, 4096);
  transCpu_.resize(transparentPlan_.order.size());
  for (size_t i = 0; i < transparentPlan_.order.size(); ++i) {
    const u32 tIdx = transparentPlan_.order[i];
    transCpu_[i] = makeInstanceGPU(tdraws_[tIdx], tdraws_[tIdx].mat.opacity, tdrawSssSlots_[tIdx]);
  }
  if (!transCpu_.empty()) {
    if (!ensureBuffer(transInstBuf_, transInstCap_, transCpu_.size(), sizeof(InstanceGPU))) {
      lastError_ = "storage buffer de instancias transparentes indisponivel";
      return false;
    }
    dev_->updateBuffer(transInstBuf_, transCpu_.data(), transCpu_.size() * sizeof(InstanceGPU));
  }
  auto tl = dev_->beginCommands();
  tl->beginKeep(color_, depth_);
  bindScenePass(tl.get(), pipes_.transPipe, ctx.aoMap);
  if (!transCpu_.empty()) tl->setStorage(4, transInstBuf_);
  rhi::PipelineId curTrans = pipes_.transPipe;
  for (const InstanceBatch& b : transparentPlan_.batches) {
    const Draw& d = tdraws_[transparentPlan_.order[b.first]];
    const rhi::PipelineId want = (d.mat.doubleSided && !pipes_.transPipeDs.isNull()) ? pipes_.transPipeDs : pipes_.transPipe;
    if (want != curTrans) { curTrans = want; bindScenePass(tl.get(), curTrans, ctx.aoMap); if (!transCpu_.empty()) tl->setStorage(4, transInstBuf_); }
    bindMaterialTextures(*tl, d.tex, d.ntex, d.mat.textureNearest);
    tl->setVertexBuffer(d.mesh->vertex); tl->setIndexBuffer(d.mesh->index);
    if (!identityInstBuf_.isNull()) tl->setInstanceBuffer(identityInstBuf_);
    recordDraw(*tl, render::RenderPassId::Transparent, d.mesh->count, b.count, b.first);
  }
  tl->end(); dev_->submit(*tl);
  return true;
}

void GpuRenderer::applyTransientAliases(const render::FramePlan& frame) {
  const u32 hw = std::max(1u, w_ / 2), hh = std::max(1u, h_ / 2);
  const u32 fmtColor = static_cast<u32>(colorFmt_);
  const u32 fmtHalf = static_cast<u32>(rhi::Format::RGBA16F);
  std::array<render::ImageSpec, render::RenderGraph::kMaxImages> specs{};
  specs[3] = specs[4] = {w_, h_, fmtHalf};          // kSssMask, kSssTmp
  specs[6] = specs[7] = specs[14] = {w_, h_, fmtColor};   // kFull, kScreen, kLit
  specs[12] = specs[13] = {hw, hh, fmtHalf};        // kHaloA, kHaloB
  // Nunca aliasa kGBuf(0), kDepth(1), kColor(2), kGlow(8).
  const u32 persistentMask = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 8);
  const render::AliasPlan alias = render::planTransientAliases(frame.plan, specs, persistentMask);
  std::array<u32, render::RenderGraph::kMaxImages> localIdx{};
  for (u32 s = 0; s < alias.physicalCount; ++s) {
    u32 idx = 0;
    const render::ImageSpec* ref = nullptr;
    for (u32 b = 0; b < render::RenderGraph::kMaxImages; ++b) if (alias.slotOf[b] == s) { ref = &specs[b]; break; }
    if (!ref) continue;
    for (u32 p = 0; p < s; ++p) {
      for (u32 b = 0; b < render::RenderGraph::kMaxImages; ++b) if (alias.slotOf[b] == p) { if (specs[b] == *ref) ++idx; break; }
    }
    localIdx[s] = idx;
  }
  const u64 key = (static_cast<u64>(w_) << 32) | h_;
  auto resolve = [&](u32 bit, u32 w, u32 h, rhi::Format fmt) -> rhi::TextureId {
    const u8 s = alias.slotOf[bit];
    return s == render::AliasPlan::kNoSlot ? kNullHandle : acquireAliasSlot(key, localIdx[s], w, h, fmt);
  };
  if (auto t = resolve(3, w_, h_, rhi::Format::RGBA16F); !t.isNull()) sssMask_ = t;
  if (auto t = resolve(4, w_, h_, rhi::Format::RGBA16F); !t.isNull()) sssTmp_ = t;
  if (auto t = resolve(12, hw, hh, rhi::Format::RGBA16F); !t.isNull()) bloomA_ = t;
  if (auto t = resolve(13, hw, hh, rhi::Format::RGBA16F); !t.isNull()) bloomB_ = t;
  const u32 outBit = alias.slotOf[14] != render::AliasPlan::kNoSlot ? 14u : 6u;
  if (auto t = resolve(outBit, w_, h_, colorFmt_); !t.isNull()) outFull_ = t;
  if (auto t = resolve(7, w_, h_, colorFmt_); !t.isNull()) {
    // BloomPass usa ssr_ como spare quando lit == outFull_: nunca compartilha o mesmo handle.
    if (bloomOn_ && t == outFull_) ssr_ = acquireAliasSlot(key, render::RenderGraph::kMaxImages, w_, h_, colorFmt_);
    else ssr_ = t;
  }
}

void GpuRenderer::runPostOpaqueEffects(EndFrameCtx& ctx) {
  const render::ScreenPlan screen = ctx.planScreen(ctx.rtScreenWanted && softReady_, ctx.ssrWanted && softReady_ && !ssr_.isNull(), !outFull_.isNull());
  render::FrameInput want; want.screen = screen;
  want.emission = want.bloom = bloomOn_ && !glow_.isNull();
  want.sss = ctx.sssWanted && softReady_;
  want.particles = !pdraws_.empty() && particles_.ready() && partEnabled_;
  want.particleGlow = want.particles && render::ParticlePass::wantsGlow(pdraws_);
  want.volumetric = volOn_;
  want.upscale = fsrWant_ && (fsrOutW_ != w_ || fsrOutH_ != h_);
  want.fxaa = fxaaOn_ && fxaa_.ready();
  want.postFx = postFxOn_ && postFxPass_.ready();
  const render::FramePlan frame = render::planFrame(want);
  if (transientAliasEnabled() && frame.plan.ok()) applyTransientAliases(frame);
  if (!frame.plan.ok() && !framePlanWarned_) {
    framePlanWarned_ = true;
    debug().report("TOOL-E149", Severity::Error, std::string("plano do quadro invalido no passe '") + frame.errorName() + "'; todos os passes ligados vao rodar");
  }
  auto runs = [&](render::FramePass p, bool wanted) { return wanted && (!frame.plan.ok() || frame.runs(p)); };
  if (runs(render::FramePass::Emission, want.emission)) {
    planEmission();
    if (!emission_.run(*dev_, {glow_, depth_, pipes_.frameCb, identityInstBuf_, emiCpu_, emiBatches_}, stats_))
      lastError_ = "storage buffer de emissao indisponivel";
  }
  if (skyWanted_ && skyReady_) { GpuZoneScope gpuZone(dev_, "skybox"); renderSkybox(); }
  if (!renderTransparentPass(ctx)) passFailed(render::RenderPassId::Transparent);   // o resto do quadro segue
  if (runs(render::FramePass::Sss, want.sss)) {
    GpuZoneScope gpuZone(dev_, "sss");
    ensureSssPass();
    if (sssPass_.ready()) runSssSeparable(ctx.view, ctx.proj);
    else passFailed(render::RenderPassId::Sss);
  }
  rtReflActive_ = false; lpRtActive_ = false; rtAccumUsed_ = false;
  rhi::TextureId lit = color_;
  for (u32 k = 0; k < screen.count; ++k) {
    const render::ScreenPass& p = screen.pass[k];
    GpuZoneScope gpuZone(dev_, p.zone);
    if (p.kind == render::ScreenPassKind::Ssr) {
      if (ssrPass_.run(*dev_, gbuf_, lit, ssr_, screenTri(), w_, h_, stats_)) lit = ssr_;
      else passFailed(render::RenderPassId::Ssr);
      continue;
    }
    const bool lp = p.kind == render::ScreenPassKind::LightPrism;
    const rhi::TextureId dst = p.out == render::ScreenImage::Full ? outFull_ : ssr_;
    dispatchRtPass(ctx.view, lit, dst, lp, p.effects);
    lit = dst; (lp ? lpRtActive_ : rtReflActive_) = true;
  }
  partDrawn_ = 0;
  if (runs(render::FramePass::Particles, want.particles)) {
    GpuZoneScope gpuZone(dev_, "particles");
    const rhi::TextureId glow = runs(render::FramePass::ParticleGlow, want.particleGlow && want.emission) ? glow_ : rhi::TextureId{};
    if (!particles_.run(*dev_, pdraws_, {lit, depth_, gbuf_, glow}, pipes_.frameCb, partLight_, softReady_, stats_, partDrawn_))
      lastError_ = "storage buffer de particulas indisponivel";
  }
  if (runs(render::FramePass::Volumetric, want.volumetric)) {
    GpuZoneScope gpuZone(dev_, "volumetric");
    render::VolumetricPass::Images images{gbuf_, lit, {}, {}};
    for (u32 k = 0; k < 4; ++k) {
      images.csm[k] = k < shadowCount_ ? shColor_[k] : pipes_.white;
      images.point[k] = k < pointCount_ ? pointStrip_[k] : pipes_.white;
    }
    const rhi::TextureId beams = volumetric_.run(*dev_, images, {pipes_.csmCb, pipes_.pointCb}, screenTri(), w_, h_, &passStats(render::RenderPassId::Volumetric));
    if (!beams.isNull()) lit = beams;
    else passFailed(render::RenderPassId::Volumetric);
  }
  runUpscaleAndFinalPost(lit, want, frame);
}

void GpuRenderer::runUpscaleAndFinalPost(rhi::TextureId lit, const render::FrameInput& want, const render::FramePlan& frame) {
  auto runs = [&](render::FramePass p, bool wanted) { return wanted && (!frame.plan.ok() || frame.runs(p)); };
  out_ = lit;
  if (runs(render::FramePass::Bloom, want.bloom)) {
    GpuZoneScope gpuZone(dev_, "bloom");
    const rhi::TextureId halo = bloom_.run(*dev_, {lit, glow_, bloomA_, bloomB_, outFull_, ssr_}, screenTri(), {w_, h_, bloomStr_}, stats_);
    if (!halo.isNull()) out_ = halo;
    else passFailed(render::RenderPassId::BloomComposite);
  }
  fsrActive_ = false;
  if (runs(render::FramePass::Upscale, want.upscale)) {
    rhi::TextureId up;
    if (fsr4Use_) { GpuZoneScope gpuZone(dev_, "fsr4"); up = runFsr4(); fsr4Ran_ = !up.isNull(); }
    if (up.isNull() && fsrOk_) {
      ensureFsrPass();
      if (fsrOk_) up = fsr_.run(out_, w_, h_, fsrOutW_, fsrOutH_, fsrSharp_);
    }
    if (!up.isNull()) { out_ = up; fsrActive_ = true; }
    else {
      fsrOk_ = false;
      if (fsrWhy_.empty()) fsrWhy_ = "falha ao rodar o FSR 1";
      if (!fsrWarned_) { fsrWarned_ = true; debug().report("TOOL-W144", Severity::Warning, "FSR 1 desligado: " + fsrWhy_); }
    }
  }
  const u32 outW = fsrActive_ ? fsrOutW_ : w_, outH = fsrActive_ ? fsrOutH_ : h_;
  if (runs(render::FramePass::Fxaa, want.fxaa)) {
    GpuZoneScope gpuZone(dev_, "fxaa");
    const rhi::TextureId aa = fxaa_.run(*dev_, out_, screenTri(), outW, outH, &passStats(render::RenderPassId::Fxaa));
    if (!aa.isNull()) out_ = aa;
    else passFailed(render::RenderPassId::Fxaa);
  }
  postFxApplied_ = false;
  if (runs(render::FramePass::PostFx, want.postFx)) {
    GpuZoneScope gpuZone(dev_, "Post-processing");
    const rhi::TextureId graded = postFxPass_.run(*dev_, out_, screenTri(), outW, outH, postFx_, &passStats(render::RenderPassId::PostFx));
    if (!graded.isNull()) { out_ = graded; postFxApplied_ = true; }
    else passFailed(render::RenderPassId::PostFx);
  }
}

} // namespace tool
