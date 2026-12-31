// ToolEngine - Contexto interno transitorio compartilhado entre gpu_renderer_end.cpp e gpu_renderer_end_passes.cpp.
#pragma once
#include "tool/render/gpu_renderer.hpp"

#include <array>

namespace tool {

struct GpuRenderer::EndFrameCtx {
  Mat4 view{};
  Mat4 proj{};
  Mat4 vp{};
  render::Frustum cameraFrustum{};
  render::EmView emCamView{};
  FrameCB fc{};

  bool gpuCull = false;
  bool emShadows = false;
  bool useHybrid = false;
  bool useLp = false;
  u32 rtFx = 0;
  bool rtScreenWanted = false;
  bool ssrWanted = false;
  bool sssWanted = false;
  bool useDeferred = false;
  f32 depthClear = 1.f;
  size_t opaqueCount = 0;
  rhi::TextureId aoMap{};

  std::array<render::Frustum, LightPrism::kMaxCsmCascades> csmFrustums{};
  std::array<std::array<render::Frustum, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFrustums{};
  std::array<std::array<bool, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFaceDirty{};
  std::array<std::array<PointFaceSignature, kMaxPointShadowFaces>, kMaxPointShadowLights> pointFaceSignatures{};
  u64 shadowCulling = 0;   // assinatura do culling de sombra da GPU neste quadro (0 = sem Entity Manager)

  render::ScreenPlan planScreen(bool rt, bool ssr, bool hasFull) const {
    return render::planScreenPasses({rt, useHybrid, useLp, rtFx, ssr, hasFull});
  }
};

} // namespace tool
