#include "tool/render/fxaa_pass.hpp"

namespace tool::render {
namespace {

struct FxaaCB { f32 size[2], invSize[2]; };
static_assert(sizeof(FxaaCB) == 16, "layout do FxaaCB (fxaa.hlsl)");

}  // namespace

void FxaaPass::init(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader& makeShader) {
  release(dev);
  color_ = colorFormat;
  rhi::ShaderDesc fs; fs.stage = rhi::ShaderStage::Pixel; fs.source = hlsl; fs.separateSamplers = true;
  fs.name = "fxaa.ps"; fs.entry = "FxaaMain"; ps_ = makeShader(fs);
  rhi::PipelineDesc pd = fullscreenPipeline("fxaa", fullscreenVs, ps_, "FxaaCB", {"Src"}, color_);
  pd.immutableSamplers = {{"LinearClamp", {rhi::FilterMode::Bilinear, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}}};
  pipe_ = dev.createPipeline(pd);
  cb_ = dev.createBuffer({sizeof(FxaaCB), rhi::BufferUsage::Uniform, true}, nullptr);
}

void FxaaPass::release(rhi::IDevice& dev) {
  for (auto* h : {&pipe_, &cb_, &ps_})
    if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
  dropTargets(dev, targets_);
}

void FxaaPass::declare(RenderGraph& graph, ImageBit source, ImageBit out) { graph.add({"fxaa", source, out}); }

rhi::TextureId FxaaPass::run(rhi::IDevice& dev, rhi::TextureId source, const FullscreenTriangle& tri, u32 width, u32 height, PassStats* stat) {
  if (!ready() || source.isNull() || width == 0 || height == 0) return kNullHandle;
  const rhi::TextureId out = cachedTarget(dev, targets_, width, height, color_);
  if (out.isNull()) return kNullHandle;
  const FxaaCB cb{{static_cast<f32>(width), static_cast<f32>(height)}, {1.f / static_cast<f32>(width), 1.f / static_cast<f32>(height)}};
  dev.updateBuffer(cb_, &cb, sizeof cb);
  drawFullscreen(dev, tri, out, {0.f, 0.f, 0.f, 1.f}, pipe_, {cb_}, {source}, kNullHandle, stat);
  return out;
}

}  // namespace tool::render
