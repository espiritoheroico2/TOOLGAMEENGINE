// GpuRenderer: decide, no fim do quadro, quais cascatas do sol e quais faces de luz local precisam ser redesenhadas.
#include "gpu_renderer_end_internal.hpp"

namespace tool {

namespace {
u64 drawnCastersKey(const ShadowQueue& queue, u64 frame) {
  u64 h = 1469598103934665603ull;
  for (const GpuDraw* d : queue.orderedDraws) {
    const render::GpuMesh& m = *d->mesh;
    render::shadowMix(h, reinterpret_cast<std::uintptr_t>(m.posKey));
    render::shadowMix(h, (static_cast<u64>(m.nVert) << 32) ^ m.nIdx);
    render::shadowMix(h, m.rev);
    render::shadowMix(h, (static_cast<u64>(m.count) << 1) | (d->mat.doubleSided ? 1u : 0u));
    if (m.dynamic) render::shadowMix(h, frame);
    render::shadowMixBytes(h, d->world.m, sizeof d->world.m);
  }
  return h;
}

void remember(render::ShadowMapMark& mark, u64 seen, u64 culling, u64 drawn, const Vec3& eye) {
  mark.seen = seen; mark.culling = culling; mark.drawn = drawn;
  mark.eye[0] = eye.x; mark.eye[1] = eye.y; mark.eye[2] = eye.z;
}
} // namespace

// Tudo o que muda o conjunto desenhado pela GPU sem que nenhum objeto mude: outro Entity Manager, camadas visiveis e regras de LOD.
u64 GpuRenderer::shadowCullingKey(const EndFrameCtx& ctx) const {
  if (!ctx.emShadows) return 0;
  u64 h = 1469598103934665603ull;
  render::shadowMix(h, em_->uid());
  render::shadowMix(h, emCull_.layerMask);
  const f32 px[4] = {emCull_.minPixels, emCull_.lodPixels1, emCull_.lodPixels2, emCull_.lodHeightScale};
  render::shadowMixBytes(h, px, sizeof px);
  render::shadowMixBytes(h, emCull_.layerLod, sizeof emCull_.layerLod);
  return h | 1ull;
}

// Mapa reaproveitado tem a mesma matriz: so um caster dentro dele, ou outra regra de culling, obriga a refazer.
bool GpuRenderer::cascadeNeedsRedraw(const EndFrameCtx& ctx, u32 k) const {
  if (cascadeRender_[k]) return true;
  if (cascadeMark_[k].culling != ctx.shadowCulling) return true;
  return ctx.emShadows && em_->shadowChanges().touched(cascadeMark_[k].seen, ctx.csmFrustums[k], true);
}

void GpuRenderer::buildCascadeQueues(EndFrameCtx& ctx) {
  if (!shadowOn_ || !sunPlan_.cascades) return;
  const u64 head = ctx.emShadows ? em_->shadowChanges().head() : 0;
  auto& stats = stats_.shadowCache;
  for (u32 k = 0; k < shadowCount_; ++k) {
    if (!cascadeRender_[k] && !csmFine_) continue;
    ctx.csmFrustums[k] = render::frustumFromViewProj(cascadeVp_[k].m, dev_->backend() != rhi::Backend::GLES);
    render::ShadowMapMark& mark = cascadeMark_[k];
    ShadowQueue& queue = csmQueues_[k];
    bool redraw = cascadeNeedsRedraw(ctx, k);
    if (redraw || csmCheckDraws_) {
      buildShadowQueue(queue, ctx.csmFrustums[k], true, shadowCasters_, false, cascadeTexel_[k]);
      const u64 drawn = csmFine_ ? drawnCastersKey(queue, frame_) : 0;
      redraw = redraw || drawn != mark.drawn;
      mark.drawn = drawn;
    }
    remember(mark, head, ctx.shadowCulling, mark.drawn, cam_.eye);
    if (!redraw) continue;
    appendShadowInstances(queue);
    if (cascadeRender_[k]) continue;
    cascadeRender_[k] = true; shadowSkip_ = false;
    --stats.csmCascadesReused; ++stats.csmCascadesRendered; ++stats.csmCascadesCastersChanged;
  }
}

void GpuRenderer::buildPointFaceQueue(EndFrameCtx& ctx, u32 light, u32 face) {
  const render::Frustum& volume = ctx.pointFrustums[light][face] =
      render::frustumFromViewProj(pointVp_[light][face].m, dev_->backend() != rhi::Backend::GLES);
  ShadowQueue& queue = pointQueues_[light * kMaxPointShadowFaces + face];
  buildShadowQueue(queue, volume, false, shadowCasters_, false);
  const PointFaceSignature sig = pointShadowFaceSignature(pointLights_[light], face, queue);
  ctx.pointFaceSignatures[light][face] = sig;
  PointFaceCache& cache = pointFaceCache_[light][face];
  const u64 head = ctx.emShadows ? em_->shadowChanges().head() : 0;
  const bool gpuCasterChanged = cache.mark.culling != ctx.shadowCulling ||
      (ctx.emShadows && (render::shadowEyeMoved(cache.mark, cam_.eye.x, cam_.eye.y, cam_.eye.z) ||
                         em_->shadowChanges().touched(cache.mark.seen, volume, false)));
  const bool dirty = shadowFull_ || !cache.valid || !(cache.signature == sig) || gpuCasterChanged;
  ctx.pointFaceDirty[light][face] = dirty;
  auto& stats = stats_.shadowCache;
  if (!dirty) { cache.mark.seen = head; ++stats.pointFacesReused; return; }
  if (!cache.valid) {
    if (cache.targetResetPending) { ++stats.pointFacesTargetReset; cache.targetResetPending = false; }
    else if (!cache.renderFailed) ++stats.pointFacesFirstUse;
  } else if (cache.signature.light != sig.light) ++stats.pointFacesLightChanged;
  else ++stats.pointFacesCastersChanged;
  cache.valid = false;
  remember(cache.mark, head, ctx.shadowCulling, sig.casters, cam_.eye);
  appendShadowInstances(queue);
}

} // namespace tool
