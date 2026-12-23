#include "tool/render/ssr_pass.hpp"

#include <algorithm>
#include <cstddef>

namespace tool::render {
namespace {

// Linhas de 16 bytes, mesmo layout do cbuffer SsrCB de ssr.hlsl.
struct SsrCB {
  f32 proj00, proj11;          // P00 e P11 da projecao
  f32 invW, invH;              // 1 / tamanho da imagem
  u32 w, h, steps;             // tamanho e passos do raio
  f32 maxDist;                 // alcance do raio, metros de view
  f32 thickness, strength;     // espessura aceita e intensidade maxima
  f32 roughCutoff, blur;       // rugosidade de corte e suavizacao 5-tap
};
static_assert(sizeof(SsrCB) == 48, "layout do SsrCB (ssr.hlsl)");

constexpr rhi::Format kHalfFormat = rhi::Format::RGBA16F;

}  // namespace

void SsrPass::init(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader& makeShader) {
  release(dev);
  rhi::ShaderDesc s; s.stage = rhi::ShaderStage::Pixel; s.source = hlsl;
  s.name = "ssr.ps"; s.entry = "SsrMain"; tracePs_ = makeShader(s);
  s.name = "ssr_comp.ps"; s.entry = "SsrCompMain"; compPs_ = makeShader(s);
  tracePipe_ = dev.createPipeline(fullscreenPipeline("ssr", fullscreenVs, tracePs_, "SsrCB", {"GBuf", "Src"}, kHalfFormat));
  compPipe_ = dev.createPipeline(fullscreenPipeline("ssr_comp", fullscreenVs, compPs_, "SsrCB", {"GBuf", "Src", "Refl"}, colorFormat));
  cb_ = dev.createBuffer({sizeof(SsrCB), rhi::BufferUsage::Uniform, true}, nullptr);
}

void SsrPass::release(rhi::IDevice& dev) {
  dropTargets(dev, half_);
  for (auto* h : {&tracePipe_, &compPipe_, &cb_, &tracePs_, &compPs_})
    if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
}

void SsrPass::update(rhi::IDevice& dev, const Settings& set, const Mat4& proj, u32 width, u32 height) {
  SsrCB cb{};
  cb.proj00 = proj.m[0][0]; cb.proj11 = proj.m[1][1];
  cb.invW = 1.f / static_cast<f32>(width); cb.invH = 1.f / static_cast<f32>(height);
  cb.w = width; cb.h = height;
  cb.steps = std::clamp<u32>(set.steps, 1u, 64u);
  cb.maxDist = set.maxDist; cb.thickness = set.thickness; cb.strength = set.strength;
  cb.roughCutoff = set.roughCutoff; cb.blur = set.blur;
  dev.updateBuffer(cb_, &cb, sizeof cb);
}

void SsrPass::declare(RenderGraph& graph, const Bits& b) {
  graph.add({"ssr", b.gbuf | b.source, b.half});
  graph.add({"ssr comp", b.gbuf | b.source | b.half, b.out});
}

bool SsrPass::run(rhi::IDevice& dev, rhi::TextureId gbuf, rhi::TextureId source, rhi::TextureId out, const FullscreenTriangle& tri,
                  u32 width, u32 height, RenderViewStats& stats) {
  if (!ready()) return false;
  const rhi::TextureId half = cachedTarget(dev, half_, std::max(1u, width / 2u), std::max(1u, height / 2u), kHalfFormat);
  if (half.isNull()) return false;
  PassStats& stat = stats.passes[static_cast<std::size_t>(RenderPassId::Ssr)];
  PassTimer timer{stat};
  drawFullscreen(dev, tri, half, {}, tracePipe_, {cb_}, {gbuf, source}, kNullHandle, &stat);
  drawFullscreen(dev, tri, out, {}, compPipe_, {cb_}, {gbuf, source, half}, kNullHandle, &stat);
  return true;
}

}  // namespace tool::render
