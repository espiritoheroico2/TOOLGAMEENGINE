#include "tool/render/postfx_pass.hpp"

#include <cmath>

#include "tool/render/postfx.hpp"

namespace tool::render {
namespace {

constexpr size_t kCbBytes = 192;   // 12 x float4: grade + aberracao, filtro, P&B, mira e correcao de cor

}  // namespace

void PostFxPass::init(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader& makeShader) {
  release(dev);
  color_ = colorFormat;
  rhi::ShaderDesc fs; fs.stage = rhi::ShaderStage::Pixel; fs.source = hlsl;
  fs.name = "postfx.ps"; fs.entry = "PostFxMain"; ps_ = makeShader(fs);
  pipe_ = dev.createPipeline(fullscreenPipeline("postfx", fullscreenVs, ps_, "PostFxCB", {"Src"}, color_));
  cb_ = dev.createBuffer({kCbBytes, rhi::BufferUsage::Uniform, true}, nullptr);
}

void PostFxPass::release(rhi::IDevice& dev) {
  for (auto* h : {&pipe_, &cb_, &ps_})
    if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
  dropTargets(dev, targets_);
}

void PostFxPass::declare(RenderGraph& graph, ImageBit source, ImageBit out) { graph.add({"postfx", source, out}); }

rhi::TextureId PostFxPass::run(rhi::IDevice& dev, rhi::TextureId source, const FullscreenTriangle& tri, u32 width, u32 height, const PostFx& settings, PassStats* stat) {
  if (!ready() || source.isNull() || width == 0 || height == 0) return kNullHandle;
  const rhi::TextureId out = cachedTarget(dev, targets_, width, height, color_);
  if (out.isNull()) return kNullHandle;
  const PostFx fx = settings.clamped();   // campos novos limitados a faixas seguras (mesma regra da CPU)
  const bool doSat = std::abs(fx.saturation - 1.f) > 1e-3f, doTint = fx.tintStrength > 1e-3f, doVig = fx.vignette > 1e-3f;
  const f32 v0 = fx.vignetteSize * fx.vignetteSize;
  const bool doChroma = fx.chromatic > 1e-3f && fx.chromaticOffset > 1e-3f;   // aberracao ligada?
  const bool doCross = fx.crossStyle > 0 && fx.crossAlpha > 1e-3f;            // mira ligada?
  const ColorGrade::Curve cr = fx.grade.curve(0), cg = fx.grade.curve(1), cb3 = fx.grade.curve(2);
  const f32 cb[] = {
    static_cast<f32>(width), static_cast<f32>(height), 1.f / static_cast<f32>(width), 1.f / static_cast<f32>(height),
    std::exp2(fx.exposure), fx.contrast, doSat ? fx.saturation : 1.f, doTint ? fx.tintStrength : 0.f,
    fx.tint[0], fx.tint[1], fx.tint[2], doVig ? fx.vignette : 0.f,
    v0, 1.f / 1.2f, fx.sharpen > 1e-3f ? fx.sharpen * 0.8f : 0.f, 0.f,
    doChroma ? fx.chromatic * fx.chromaticOffset : 0.f, fx.grain > 1e-3f ? fx.grain : 0.f, static_cast<f32>(fx.grainSize), static_cast<f32>(fx.grainSeed),   // Chroma: deslocamento px, granulado, tamanho, semente
    fx.filterColor[0], fx.filterColor[1], fx.filterColor[2], fx.filterStrength > 1e-3f ? fx.filterStrength : 0.f,   // Filter: cor e forca
    fx.bw > 1e-3f ? fx.bw : 0.f, doCross ? static_cast<f32>(fx.crossStyle) : 0.f, fx.crossSize, fx.crossThickness,   // BwCross: P&B, estilo, tamanho, espessura
    fx.crossGap, doCross ? fx.crossAlpha : 0.f, 0.f, 0.f,                                                          // CrossA: vao, opacidade
    fx.crossColor[0], fx.crossColor[1], fx.crossColor[2], 0.f,                                                     // CrossCol: cor da mira
    cr.lift, cg.lift, cb3.lift, static_cast<f32>(fx.grade.active()),                                                   // Lift: sombras, w = correcao ligada
    cr.gain, cg.gain, cb3.gain, 0.f,                                                                              // Gain: luzes x balanco de branco
    cr.invGamma, cg.invGamma, cb3.invGamma, 0.f};                                                                 // InvGamma: 1 / meios-tons
  static_assert(sizeof cb == kCbBytes, "layout do PostFxCB (postfx.hlsl)");
  dev.updateBuffer(cb_, cb, sizeof cb);
  drawFullscreen(dev, tri, out, {0.f, 0.f, 0.f, 1.f}, pipe_, {cb_}, {source}, kNullHandle, stat);
  return out;
}

}  // namespace tool::render
