// ToolEngine - Orquestracao e preparacao de quadro do GpuRenderer::end() (Processo 018).
#include "gpu_renderer_end_internal.hpp"

namespace tool {

void GpuRenderer::sortDrawsByMesh() {
  const size_t n = draws_.size();
  sortKeys_.resize(n);
  bool sorted = true;
  for (size_t i = 0; i < n; ++i) {
    sortKeys_[i] = draws_[i].mesh->vertex.index;
    if (i && sortKeys_[i] < sortKeys_[i - 1]) sorted = false;
  }
  if (sorted) return;
  sortOrder_.resize(n);
  for (size_t i = 0; i < n; ++i) sortOrder_[i] = static_cast<u32>(i);
  std::stable_sort(sortOrder_.begin(), sortOrder_.end(), [&](u32 a, u32 b) { return sortKeys_[a] < sortKeys_[b]; });
  for (MirrorDraw& md : mirrors_)
    md.drawIndex = static_cast<u32>(std::find(sortOrder_.begin(), sortOrder_.end(), md.drawIndex) - sortOrder_.begin());
  render::applyPermutationInPlace(draws_, sortOrder_);
}

void GpuRenderer::setupEndCameraAndMotion(EndFrameCtx& ctx) {
  ctx.view = Mat4::lookAt(cam_.eye, cam_.target, cam_.up);
  ctx.proj = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), reversedZ_);
  ctx.vp = ctx.proj * ctx.view;
  const bool mvConsumers = mvWanted_ || fsr4Use_ || rtTemporalWanted();
  mvOn_ = mvConsumers && mvReady_ && !gbuf_.isNull() && !cam_.ortho;
  mvActive_ = false;
  mvObjDrawn_ = 0;
  fsr4Ran_ = false;
  fsr4Reset_ = false;
  if (!mvOn_) {
    mvHist_[mvView_].reset();
    for (auto& m : mvPrevCpu_) if (!m.empty()) m.clear();
  }
  if (em_)
    em_->setMotionTracking((mvConsumers || (fsr4Wanted_ && fsr4_.dispatch && !fsr4Failed_ && fsrWant_)) &&
                           mvReady_ && !gbuf_.isNull() && mvObjReady_);
  const Mat4 vpFrustum = reversedZ_ ? (cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_), false) * ctx.view) : ctx.vp;
  ctx.cameraFrustum = render::frustumFromViewProj(vpFrustum.m, dev_->backend() != rhi::Backend::GLES);
}

bool GpuRenderer::buildFrustumQueues(EndFrameCtx& ctx) {
  ctx.gpuCull = gpuCullActive();
  const size_t drawTotal = draws_.size();
  queueItems_.resize(drawTotal);
  if (drawTotal > 0) {
    tool::parallelFor(drawTotal, 256, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) {
        const Draw& d = draws_[i];
        if (d.shadowOnly) {
          queueItems_[i] = {false, false, false, false, d.mat.castShadow && d.mesh->count > 0};
          continue;
        }
        const render::SphereBounds worldBounds = render::transformSphere(d.world.m, d.mesh->bounds);
        const bool cameraVisible = render::sphereInFrustum(ctx.cameraFrustum, worldBounds);
        const bool emissive = !(d.mat.emissive.x <= 0.f && d.mat.emissive.y <= 0.f && d.mat.emissive.z <= 0.f);
        queueItems_[i] = {ctx.gpuCull || cameraVisible, false, cameraVisible && emissive,
                          (!ctx.gpuCull || cameraVisible) && !d.mat.skipDepthPrepass,
                          d.mat.castShadow && d.mesh->count > 0};
      }
    });
  }
  render::buildRenderQueues(queueItems_, renderQueues_);
  cpuVisibleOpaque_ = static_cast<u32>(renderQueues_.prepass.size());
  tdraws_.erase(std::remove_if(tdraws_.begin(), tdraws_.end(), [&](const Draw& d) {
    return !render::sphereInFrustum(ctx.cameraFrustum, render::transformSphere(d.world.m, d.mesh->bounds));
  }), tdraws_.end());
  prepareSssFrame(ctx.cameraFrustum);
  if (!ensureBuffer(instBuf_, instCap_, std::max(renderQueues_.opaque.size(), tdraws_.size()), sizeof(InstanceGPU))) {
    lastError_ = "storage buffer de instancias indisponivel";
    releaseImports();
    return false;
  }
  shadowCasters_.clear();
  shadowInstances_.clear();
  shadowCasters_.reserve(draws_.size());
  for (const Draw& d : draws_) {
    if (d.mat.castShadow && d.mesh->count > 0) shadowCasters_.push_back(&d);
  }
  return true;
}

void GpuRenderer::updateEmAndRtPlan(EndFrameCtx& ctx) {
  emFrame_ = false; emDraws_ = 0; emUpdateFailed_ = false;
  if (em_ && emReady_) {
    { GpuZoneScope zone(dev_, "em_scatter"); emFrame_ = scene_.update(*em_); emUpdateFailed_ = !emFrame_; }
    if (emFrame_) {
      refreshEmGroupDraws();
      ctx.emCamView.frustum = ctx.cameraFrustum;
      ctx.emCamView.eye[0] = cam_.eye.x; ctx.emCamView.eye[1] = cam_.eye.y; ctx.emCamView.eye[2] = cam_.eye.z;
      ctx.emCamView.ortho = cam_.ortho;
      const Mat4 projEm = cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_));
      ctx.emCamView.pxScale = cam_.ortho ? static_cast<f32>(h_) / std::max(cam_.orthoHeight, 1e-3f)
                                         : 0.5f * static_cast<f32>(h_) * projEm.m[1][1];
    }
  }
  { CpuPassScope cpuAccel(dev_, "cpu:accel"); buildSunAccel(); }
  ddgi2On_ = ddgi2On_ && ddgiScene().valid();
  const bool dxrScreenAvail = (rtBackend_ != 1) && dev_->supportsRayTracing() && rtReflReady_ && !tlas_.isNull() && !rtInstBuf_.isNull();
  const bool lpScreenAvail = lpRtReady_ && lpBvhValid_ && !lpBvhNodes_.isNull() && !lpBvhVerts_.isNull() &&
                             !lpBvhMats_.isNull() && !lpTlasNodes_.isNull() && !lpInst_.isNull();
  ctx.useHybrid = (rtBackend_ == 3) && dxrScreenAvail && lpScreenAvail;
  const bool useDxr = !ctx.useHybrid && (rtBackend_ == 2 || (rtBackend_ == 0 && dxrScreenAvail)) && dxrScreenAvail;
  ctx.useLp = !ctx.useHybrid && !useDxr && (rtBackend_ == 1 || rtBackend_ == 0) && lpScreenAvail;
  ctx.rtFx = (rtRefl_ ? render::kRtRefl : 0u) | (rtGi_ ? render::kRtGi : 0u) | (rtAo_ ? render::kRtAo : 0u) |
             ((rtLocalShadows_ && rtLocalLightCount_ > 0) ? render::kRtLocalShadows : 0u) | ((ctx.useLp && rtSun_) ? render::kRtSun : 0u);
  const bool rtPossible = rtViewActive_ && ctx.rtFx != 0u && (ctx.useHybrid || useDxr || ctx.useLp);
  ctx.ssrWanted = (!rtRefl_ || !rtViewActive_) && ssrOn_;
  acquireEffectTargets(ctx.planScreen(rtPossible, ctx.ssrWanted, true));
  ctx.rtScreenWanted = rtPossible && !rtLightsBuf_.isNull() && !cam_.ortho && !gbuf_.isNull() && !ssr_.isNull();
  sunVisActive_ = rtSun_ && rtBackend_ != 1 && sunVisReady_ && !tlas_.isNull() && !cam_.ortho && !gbuf_.isNull() && prepareSunVis();
  const bool hasMirror = mirrorReady_ && std::any_of(mirrors_.begin(), mirrors_.end(), [](const MirrorDraw& m) { return m.s.on && m.s.strength > 0.f; });
  sunPlan_ = render::planSunShadow({sunVisActive_, ctx.rtScreenWanted && ctx.useLp && rtSun_, volOn_ && sunBeams_, hasMirror});
  if (shadowOn_ && !sunPlan_.cascades) skipCascades();
}

bool GpuRenderer::buildShadowQueuesForEnd(EndFrameCtx& ctx) {
  shadowCasterBounds_.resize(shadowCasters_.size());
  if (!shadowCasters_.empty() && ((shadowOn_ && !shadowSkip_) || pointOn_)) {
    tool::parallelFor(shadowCasters_.size(), 512, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i)
        shadowCasterBounds_[i] = render::transformSphere(shadowCasters_[i]->world.m, shadowCasters_[i]->mesh->bounds);
    });
  }
  ctx.emShadows = emFrame_ && emShadowReady_;
  for (u32 k = 0; k < shadowCount_ && shadowOn_ && !shadowSkip_; ++k) {
    if (!cascadeRender_[k]) continue;
    ctx.csmFrustums[k] = render::frustumFromViewProj(cascadeVp_[k].m, dev_->backend() != rhi::Backend::GLES);
    buildShadowQueue(csmQueues_[k], ctx.csmFrustums[k], true, shadowCasters_, true, cascadeTexel_[k]);
  }
  for (u32 i = 0; i < pointCount_ && pointOn_; ++i) {
    for (u32 f = 0; f < pointFaces_[i]; ++f) {
      ctx.pointFrustums[i][f] = render::frustumFromViewProj(pointVp_[i][f].m, dev_->backend() != rhi::Backend::GLES);
      ShadowQueue& queue = pointQueues_[i * kMaxPointShadowFaces + f];
      buildShadowQueue(queue, ctx.pointFrustums[i][f], false, shadowCasters_, false);
      PointFaceSignature sig = pointShadowFaceSignature(pointLights_[i], f, queue);
      if (ctx.emShadows) {
        sig.casters = (sig.casters ^ scene_.contentSerial()) * 1099511628211ull;
        sig.casters = (sig.casters ^ scene_.layoutSerial()) * 1099511628211ull;
      }
      ctx.pointFaceSignatures[i][f] = sig;
      PointFaceCache& cache = pointFaceCache_[i][f];
      ctx.pointFaceDirty[i][f] = !cache.valid || !(cache.signature == sig);
      if (ctx.pointFaceDirty[i][f]) {
        if (!cache.valid) {
          if (cache.targetResetPending) { ++stats_.shadowCache.pointFacesTargetReset; cache.targetResetPending = false; }
          else if (!cache.renderFailed) ++stats_.shadowCache.pointFacesFirstUse;
        } else if (cache.signature.light != sig.light) ++stats_.shadowCache.pointFacesLightChanged;
        else ++stats_.shadowCache.pointFacesCastersChanged;
        cache.valid = false;
        appendShadowInstances(queue);
      } else ++stats_.shadowCache.pointFacesReused;
    }
  }
  if (!shadowInstances_.empty() && ensureBuffer(shadowInstBuf_, shadowInstCap_, shadowInstances_.size(), sizeof(ShadowInstanceGPU)))
    dev_->updateBuffer(shadowInstBuf_, shadowInstances_.data(), shadowInstances_.size() * sizeof(ShadowInstanceGPU));
  const size_t maxInstNeeded = std::max({
      renderQueues_.opaque.size(), renderQueues_.prepass.size(), renderQueues_.emissive.size(), tdraws_.size(),
      sssMaskDraws_.size(), shadowInstances_.size(), static_cast<size_t>(persistReady_ ? persistCount_ : 0u),
      static_cast<size_t>(emFrame_ && em_ ? em_->visibleCapacity() : 0u), static_cast<size_t>(mvOn_ ? kMvMaxObjects : 0u)
  });
  if (maxInstNeeded > 0 && !ensureIdentityInstBuf(static_cast<u32>(std::min<size_t>(maxInstNeeded, 0xFFFFFFFFu)))) {
    lastError_ = "buffer de indices de instancia indisponivel";
    releaseImports();
    return false;
  }
  return true;
}

void GpuRenderer::renderCsmShadowPass(const EndFrameCtx& ctx) {
  if (!shadowOn_ || shadowSkip_) return;
  render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::CsmShadow)]};
  GpuZoneScope gpuZone(dev_, "shadow");
  for (u32 k = 0; k < shadowCount_; ++k) {
    if (!cascadeRender_[k]) continue;
    bool emSh = false;
    if (ctx.emShadows) {
      render::EmView shView = ctx.emCamView;
      shView.frustum = ctx.csmFrustums[k];
      emSh = scene_.cull(shView, emCull_, true);
    }
    auto cl = dev_->beginCommands();
    cl->begin(shColor_[k], shDepth_, 1.f, 1.f, 1.f, 1.f);
    ShadowCB sc{};
    sc.lightViewProj = cascadeVp_[k];
    dev_->updateBuffer(pipes_.shCb, &sc, sizeof sc);
    const ShadowQueue& queue = csmQueues_[k];
    if (!queue.plan.batches.empty()) {
      rhi::PipelineId curSh = pipes_.shPipe;
      cl->setPipeline(curSh);
      cl->setUniform(0, pipes_.shCb);
      if (!shadowInstances_.empty()) cl->setStorage(0, shadowInstBuf_);
      for (const InstanceBatch& b : queue.plan.batches) {
        const Draw& d = *queue.orderedDraws[b.first];
        const rhi::PipelineId want = (d.mat.doubleSided && !pipes_.shDsPipe.isNull()) ? pipes_.shDsPipe : pipes_.shPipe;
        if (want != curSh) {
          curSh = want;
          cl->setPipeline(curSh);
          cl->setUniform(0, pipes_.shCb);
          if (!shadowInstances_.empty()) cl->setStorage(0, shadowInstBuf_);
        }
        cl->setVertexBuffer(d.mesh->vertex); cl->setIndexBuffer(d.mesh->index);
        if (!identityInstBuf_.isNull()) cl->setInstanceBuffer(identityInstBuf_);
        recordDraw(*cl, render::RenderPassId::CsmShadow, d.mesh->count, b.count, static_cast<u32>(queue.instanceBase + b.first));
      }
    }
    if (emSh) {
      for (int sweep = 0; sweep < 2; ++sweep) {
        if (sweep == 1 && !emHasDs_) break;
        cl->setPipeline(sweep ? pipes_.shEmDsPipe : pipes_.shEmPipe);
        cl->setUniform(0, pipes_.shCb);
        cl->setStorage(0, scene_.instances());
        cl->setStorage(1, scene_.visible());
        recordEmDraws(*cl, render::RenderPassId::CsmShadow, false, sweep, scene_.args(), &ctx.csmFrustums[k], true);
      }
    }
    cl->end(); dev_->submit(*cl);
  }
  shadowValid_ = true;
}

void GpuRenderer::renderPointShadowPass(const EndFrameCtx& ctx) {
  bool anyDirty = false;
  for (u32 i = 0; i < pointCount_; ++i)
    for (u32 f = 0; f < pointFaces_[i]; ++f) anyDirty = anyDirty || ctx.pointFaceDirty[i][f];
  if (!pointOn_ || !anyDirty) return;
  render::PassTimer timer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::PointShadow)]};
  GpuZoneScope gpuZone(dev_, "shadow");
  for (u32 i = 0; i < pointCount_; ++i) {
    for (u32 f = 0; f < pointFaces_[i]; ++f) {
      if (!ctx.pointFaceDirty[i][f]) continue;
      bool emSh = false;
      if (ctx.emShadows) {
        render::EmView shView = ctx.emCamView;
        shView.frustum = ctx.pointFrustums[i][f];
        emSh = scene_.cull(shView, emCull_, true);
      }
      const std::size_t errorsBefore = debug().count(Severity::Error);
      auto cl = dev_->beginCommands();
      if (!cl) { pointFaceCache_[i][f].renderFailed = true; ++stats_.shadowCache.pointFaceRenderFailures; continue; }
      cl->beginKeep(pointStrip_[i], pointDepth_);
      cl->clearDepth();
      cl->setViewport(0, f * pointRes_, pointRes_, pointRes_);
      cl->setScissor(0, f * pointRes_, pointRes_, pointRes_);
      cl->setPipeline(pipes_.pointClearPipe);
      cl->setVertexBuffer(pipes_.fsVb); cl->setIndexBuffer(pipes_.fsIb);
      recordDraw(*cl, render::RenderPassId::PointShadow, 3, 1);
      ShadowCB sc{};
      sc.lightViewProj = pointVp_[i][f];
      dev_->updateBuffer(pipes_.shCb, &sc, sizeof sc);
      const ShadowQueue& queue = pointQueues_[i * kMaxPointShadowFaces + f];
      if (!queue.plan.batches.empty()) {
        cl->setPipeline(pipes_.ptPipe);
        cl->setUniform(0, pipes_.shCb);
        cl->setStorage(0, shadowInstBuf_);
        for (const InstanceBatch& b : queue.plan.batches) {
          const Draw& d = *queue.orderedDraws[b.first];
          cl->setVertexBuffer(d.mesh->vertex); cl->setIndexBuffer(d.mesh->index);
          if (!identityInstBuf_.isNull()) cl->setInstanceBuffer(identityInstBuf_);
          recordDraw(*cl, render::RenderPassId::PointShadow, d.mesh->count, b.count, static_cast<u32>(queue.instanceBase + b.first));
        }
      }
      if (emSh) {
        cl->setPipeline(pipes_.ptEmPipe);
        cl->setUniform(0, pipes_.shCb);
        cl->setStorage(0, scene_.instances());
        cl->setStorage(1, scene_.visible());
        recordEmDraws(*cl, render::RenderPassId::PointShadow, false, -1, scene_.args(), &ctx.pointFrustums[i][f], true);
      }
      cl->end(); dev_->submit(*cl);
      if (debug().count(Severity::Error) == errorsBefore) {
        PointFaceCache& cache = pointFaceCache_[i][f];
        cache.signature = ctx.pointFaceSignatures[i][f];
        cache.valid = true; cache.renderFailed = false;
        ++stats_.shadowCache.pointFacesRendered;
      } else {
        pointFaceCache_[i][f].renderFailed = true;
        ++stats_.shadowCache.pointFaceRenderFailures;
      }
    }
  }
}

void GpuRenderer::prepareMainFrameAndCull(EndFrameCtx& ctx) {
  FrameCB& fc = ctx.fc;
  fc.viewProj = ctx.vp; fc.view = ctx.view;
  fc.camera[0] = cam_.eye.x; fc.camera[1] = cam_.eye.y; fc.camera[2] = cam_.eye.z;
  fc.sunRt = sunPlan_.shaderMode();
  fc.probeHalf[3] = static_cast<f32>(std::clamp(texFilter_, 0, 6));
  if (aerialFog_.enabled && aerialFog_.density > 0.f && aerialFog_.maxOpacity > 0.f) {
    fc.aerialColor[0] = aerialFog_.color.x; fc.aerialColor[1] = aerialFog_.color.y;
    fc.aerialColor[2] = aerialFog_.color.z; fc.aerialColor[3] = aerialFog_.density;
    fc.aerialParams[0] = aerialFog_.startDist; fc.aerialParams[1] = aerialFog_.heightBase;
    fc.aerialParams[2] = aerialFog_.heightFalloff; fc.aerialParams[3] = std::clamp(aerialFog_.maxOpacity, 0.f, 1.f);
  }
  for (int k = 0; k < 4; ++k) {
    fc.sssShadow[k] = sssShadow_[k];
    fc.sssNeutral[k] = sssNeutral_[k];
    fc.sssHighlight[k] = sssHighlight_[k];
  }
  { GpuZoneScope z(dev_, "upload"); dev_->updateBuffer(pipes_.frameCb, &fc, sizeof fc); }
  ctx.depthClear = reversedZ_ ? 0.f : 1.f;
  emOccFrame_ = false;
  emDrawVis_ = scene_.visible();
  emDrawArgs_ = scene_.args();
  if (emFrame_) {
    { GpuZoneScope zone(dev_, "cull"); emFrame_ = scene_.cull(ctx.emCamView, emCull_, false); }
    if (emFrame_ && gpuOcc_ && occEmReady_ && !cam_.ortho) {
      emOccFrame_ = runEmGpuOcclusion(ctx.view, cam_.projection(static_cast<f32>(w_), static_cast<f32>(h_)), ctx.emCamView.frustum);
      if (emOccFrame_) { emDrawVis_ = emOccVis_; emDrawArgs_ = emOccArgs_; }
    }
  }
}

void GpuRenderer::renderPrepassAndAo(EndFrameCtx& ctx) {
  bool softWanted = false;
  for (const ParticleDraw& pd : pdraws_) softWanted = softWanted || pd.soft > 0.f;
  softWanted = softWanted && !gbuf_.isNull();
  const bool sunVisWanted = sunVisActive_;
  softReady_ = false;
  bool aoReady = false;
  ctx.sssWanted = sssFrame();
  if (ssaoOn_ || softWanted || ssrOn_ || sunVisWanted || ctx.rtScreenWanted || volOn_ || mvOn_ || ddgi2On_ || ctx.sssWanted) {
    planQueuedBatches(renderQueues_.prepass, prepassItemsScratch_, prepassPlan_, [&](u32 index) {
      return BatchItem{reinterpret_cast<u64>(draws_[index].mesh), 0u};
    }, 4096);
    prepassCpu_.resize(prepassPlan_.order.size());
    if (!prepassCpu_.empty()) {
      tool::parallelFor(prepassCpu_.size(), 256, [&](size_t b, size_t e) {
        for (size_t i = b; i < e; ++i) {
          const Draw& d = draws_[renderQueues_.prepass[prepassPlan_.order[i]]];
          prepassCpu_[i].world = d.world;
          prepassCpu_[i].mat[0] = d.mat.metallic; prepassCpu_[i].mat[1] = d.mat.roughness;
          prepassCpu_[i].mat[2] = 3.f; prepassCpu_[i].mat[3] = 0.f;
        }
      });
      if (ensureBuffer(prepassInstBuf_, prepassInstCap_, prepassCpu_.size(), sizeof(PrepassInstanceGPU))) {
        GpuZoneScope z(dev_, "upload");
        dev_->updateBuffer(prepassInstBuf_, prepassCpu_.data(), prepassCpu_.size() * sizeof(PrepassInstanceGPU));
      }
    }
    render::PassTimer prepassTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Prepass)]};
    GpuZoneScope prepassGpuZone(dev_, "prepass");
    auto pl = dev_->beginCommands();
    pl->begin(gbuf_, depth_, 0.f, 0.f, 0.f, 0.f, ctx.depthClear);
    pl->setPipeline(pipes_.prePipe);
    pl->setUniform(0, pipes_.frameCb);
    if (!prepassCpu_.empty()) pl->setStorage(0, prepassInstBuf_);
    for (const InstanceBatch& b : prepassPlan_.batches) {
      const Draw& d = draws_[renderQueues_.prepass[prepassPlan_.order[b.first]]];
      pl->setVertexBuffer(d.mesh->vertex); pl->setIndexBuffer(d.mesh->index);
      if (!identityInstBuf_.isNull()) pl->setInstanceBuffer(identityInstBuf_);
      recordDraw(*pl, render::RenderPassId::Prepass, d.mesh->count, b.count, b.first);
    }
    if (emFrame_) {
      pl->setPipeline(pipes_.preEmPipe);
      pl->setUniform(0, pipes_.frameCb);
      pl->setStorage(0, scene_.instances());
      pl->setStorage(1, emDrawVis_);
      recordEmDraws(*pl, render::RenderPassId::Prepass, false, -1, emDrawArgs_, emCull_.frustum ? &ctx.cameraFrustum : nullptr, false);
    }
    pl->end(); dev_->submit(*pl);
    prepassTimer.stop();
    prepassGpuZone.stop();
    softReady_ = true;
    if (mvOn_) runMotionVectors(ctx.view, ctx.proj, ctx.vp);
    if (sunVisWanted) { GpuZoneScope z(dev_, "sunvis"); dispatchSunVis(ctx.view); }
    giTex_ = ddgi2On_ ? runDdgi2(ctx.view, ctx.proj) : rhi::TextureId{kNullHandle};
    if (ssaoOn_) {
      const bool gtao = gtaoActive();
      GpuZoneScope gpuZone(dev_, gtao ? "gtao" : "ssao");
      aoReady = aoPass_.run(*dev_, gtao ? render::AoPass::Method::Gtao : render::AoPass::Method::Ssao, {gbuf_, aoRaw_, ao_}, screenTri(), w_, h_, stats_);
      if (!aoReady) passFailed(render::RenderPassId::Ssao);
    }
  } else giTex_ = kNullHandle;
  if (pipes_.giZero.isNull()) { const u8 z[4] = {0, 0, 0, 0}; pipes_.giZero = dev_->createTexture({1, 1, 1, rhi::Format::RGBA8, false}, z); }
  if (pipes_.white.isNull()) pipes_.white = makeWhite();
  ctx.aoMap = aoReady ? ao_ : pipes_.white;
}

void GpuRenderer::bindScenePass(rhi::ICommandList* c, rhi::PipelineId p, rhi::TextureId aoMap) const {
  c->setPipeline(p);
  c->setUniform(0, pipes_.frameCb);
  c->setUniform(1, imp_.globals);
  c->setUniform(2, imp_.sun);
  c->setUniform(3, pipes_.csmCb);
  c->setUniform(4, pipes_.iblCb);
  c->setUniform(5, imp_.grid);
  c->setUniform(6, pipes_.pointCb);
  c->setStorage(0, imp_.points);
  c->setStorage(1, imp_.spots);
  c->setStorage(2, imp_.cells);
  c->setStorage(3, imp_.indices);
  c->setStorage(5, pipes_.sssProfilesBuf);
  for (u32 k = 0; k < 4; ++k) c->setTexture(1 + k, shColor_[k < shadowCount_ ? k : 0]);
  for (u32 i = 0; i < 4; ++i) c->setTexture(5 + i, pointStrip_[i < pointCount_ ? i : 0]);
  c->setTexture(9, aoMap);
  c->setTexture(10, pipes_.brdfTex);
  if (normalSlot_) c->setTexture(kSunVisMapSlot, sunVisActive_ ? sunVisTex_ : pipes_.white);
  if (normalSlot_) c->setTexture(kGiMapSlot, giTex_.isNull() ? pipes_.giZero : giTex_);
}

bool GpuRenderer::planDeferredAndOpaqueQueues(EndFrameCtx& ctx) {
  defFwdQueue_.clear();
  defFwdPlan_.order.clear();
  defFwdPlan_.batches.clear();
  const size_t totalSceneCount = draws_.size() + ((emFrame_ && em_) ? static_cast<size_t>(em_->size()) : 0u);
  bool wantDeferred = (renderPath_ == RenderPath::Deferred) || (renderPath_ == RenderPath::PrismPlus && totalSceneCount >= 16u);
  ctx.useDeferred = wantDeferred && defReady_ && ensureDeferredTargets();
  if (wantDeferred && !defReady_ && !defWarned_) {
    defWarned_ = true;
    debug().report("TOOL-W159", Severity::Warning, "Deferred/Prism+ caiu para Forward+ (pipelines deferred indisponiveis neste backend)");
  }
  if (ctx.useDeferred && !renderQueues_.opaque.empty()) {
    size_t keep = 0;
    for (size_t qi = 0; qi < renderQueues_.opaque.size(); ++qi) {
      const u32 drawIdx = renderQueues_.opaque[qi];
      const Draw& d = draws_[drawIdx];
      const bool deferOk = (d.mat.shaderMode == 0) && (d.mat.transmission <= 0.004f) && (d.mat.fogAmount <= 0.f) && !d.mat.sspEnabled;
      if (deferOk) renderQueues_.opaque[keep++] = drawIdx;
      else if (!ctx.gpuCull || render::sphereInFrustum(ctx.cameraFrustum, render::transformSphere(d.world.m, d.mesh->bounds)))
        defFwdQueue_.push_back(drawIdx);
    }
    renderQueues_.opaque.resize(keep);
  }
  planQueuedBatches(renderQueues_.opaque, opaqueItemsScratch_, opaquePlan_, [&](u32 index) {
    const Draw& d = draws_[index];
    return BatchItem{reinterpret_cast<u64>(d.mesh), textureKey(d)};
  }, 4096);
  ctx.opaqueCount = opaquePlan_.order.size();
  instCpu_.resize(ctx.opaqueCount);
  if (ctx.opaqueCount > 0) {
    tool::parallelFor(ctx.opaqueCount, 256, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) {
        const u32 drawIdx = renderQueues_.opaque[opaquePlan_.order[i]];
        instCpu_[i] = makeInstanceGPU(draws_[drawIdx], 1.f, drawSssSlots_[drawIdx]);
      }
    });
    if (!ensureBuffer(instBuf_, instCap_, instCpu_.size(), sizeof(InstanceGPU))) {
      lastError_ = "storage buffer de instancias indisponivel"; releaseImports(); return false;
    }
    GpuZoneScope z(dev_, "upload");
    dev_->updateBuffer(instBuf_, instCpu_.data(), instCpu_.size() * sizeof(InstanceGPU));
  }
  return uploadDeferredExtras(ctx);
}

bool GpuRenderer::uploadDeferredExtras(const EndFrameCtx& ctx) {
  if (!ctx.useDeferred) return true;
  if (!defFwdQueue_.empty()) {
    planQueuedBatches(defFwdQueue_, defFwdItemsScratch_, defFwdPlan_, [&](u32 index) {
      const Draw& d = draws_[index];
      return BatchItem{reinterpret_cast<u64>(d.mesh), textureKey(d)};
    }, 4096);
    defFwdInstCpu_.resize(defFwdPlan_.order.size());
    for (size_t i = 0; i < defFwdPlan_.order.size(); ++i) {
      const u32 drawIdx = defFwdQueue_[defFwdPlan_.order[i]];
      defFwdInstCpu_[i] = makeInstanceGPU(draws_[drawIdx], 1.f, drawSssSlots_[drawIdx]);
    }
    if (!ensureBuffer(defFwdInstBuf_, defFwdInstCap_, defFwdInstCpu_.size(), sizeof(InstanceGPU))) {
      lastError_ = "storage buffer de instancias forward-fallback indisponivel"; releaseImports(); return false;
    }
    GpuZoneScope z(dev_, "upload");
    dev_->updateBuffer(defFwdInstBuf_, defFwdInstCpu_.data(), defFwdInstCpu_.size() * sizeof(InstanceGPU));
  }
  DeferredFrameCB dc{};
  dc.invViewProj = invertMat4(ctx.vp); dc.view = ctx.view;
  dc.camera[0] = cam_.eye.x; dc.camera[1] = cam_.eye.y; dc.camera[2] = cam_.eye.z; dc.sunRt = ctx.fc.sunRt;
  for (int k = 0; k < 4; ++k) { dc.aerialColor[k] = ctx.fc.aerialColor[k]; dc.aerialParams[k] = ctx.fc.aerialParams[k]; }
  dc.screenSize[0] = static_cast<f32>(w_); dc.screenSize[1] = static_cast<f32>(h_);
  dc.isReversedZ = reversedZ_ ? 1.f : 0.f;
  GpuZoneScope z(dev_, "upload");
  dev_->updateBuffer(pipes_.defFrameCb, &dc, sizeof dc);
  return true;
}

void GpuRenderer::end() {
  if (!open_ || !dev_) return;
  open_ = false;
  sortDrawsByMesh();
  EndFrameCtx ctx{};
  setupEndCameraAndMotion(ctx);
  if (!buildFrustumQueues(ctx)) return;
  updateEmAndRtPlan(ctx);
  if (!buildShadowQueuesForEnd(ctx)) return;
  renderCsmShadowPass(ctx);
  renderPointShadowPass(ctx);
  prepareMainFrameAndCull(ctx);
  renderPrepassAndAo(ctx);
  render::PassTimer opaqueTimer{stats_.passes[static_cast<std::size_t>(render::RenderPassId::Opaque)]};
  if (!planDeferredAndOpaqueQueues(ctx)) return;
  runEndCullAndMirror(ctx);
  {
    GpuZoneScope opaqueZone(dev_, "opaque");
    if (ctx.useDeferred) renderOpaqueDeferredPass(ctx);
    else renderOpaqueForwardPass(ctx);
    renderMirrorComposite(ctx.vp, cam_.eye);
    opaqueTimer.stop();
  }
  runPostOpaqueEffects(ctx);
  releaseImports();
  drawCount_ = static_cast<u32>(opaquePlan_.batches.size()) + emDraws_ +
               (ctx.useDeferred ? static_cast<u32>(defFwdPlan_.batches.size()) : 0u);
}

} // namespace tool
