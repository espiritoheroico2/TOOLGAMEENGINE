#include "tool/render/sss_pass.hpp"

#include <algorithm>

namespace tool::render {
namespace {

struct SssCB { Mat4 viewProj; f32 screenInfo[4]; f32 blurDir[4]; };
static_assert(sizeof(SssCB) == 96 && sizeof(SssPass::Instance) == 80, "layout do SSS separavel (sss_separable.hlsl)");

}  // namespace

void SssPass::init(rhi::IDevice& dev, const std::string& hlsl, rhi::Format colorFormat, bool reversedZ, const MakeShader& makeShader) {
  release(dev);
  rhi::ShaderDesc vs; vs.stage = rhi::ShaderStage::Vertex; vs.source = hlsl;
  rhi::ShaderDesc ps = vs; ps.stage = rhi::ShaderStage::Pixel;
  vs.name = "sss_mask.vs"; vs.entry = "MaskVS"; maskVs_ = makeShader(vs);
  ps.name = "sss_mask.ps"; ps.entry = "MaskPS"; maskPs_ = makeShader(ps);
  vs.name = "sss_blur.vs"; vs.entry = "BlurVS"; blurVs_ = makeShader(vs);
  ps.name = "sss_blur_h.ps"; ps.entry = "BlurH_PS"; blurHPs_ = makeShader(ps);
  ps.name = "sss_blur_v.ps"; ps.entry = "BlurV_PS"; blurVPs_ = makeShader(ps);

  rhi::PipelineDesc m; m.vs = maskVs_; m.ps = maskPs_; m.name = "sss_mask";
  m.depthReverse = reversedZ; m.depthTest = true; m.depthWrite = false;   // so testa contra o depth do prepasso
  m.layout = {{3, 0}, {3, 12}, {2, 24}}; m.vertexStride = 32; m.instanceIndexSlot = true;
  m.uniformNames = {"SssCB"}; m.storageNames = {"SssMaskInstances"};
  m.color = rhi::Format::RGBA16F; m.cull = rhi::CullMode::Back;
  maskPipe_ = dev.createPipeline(m);
  m.name = "sss_mask_ds"; m.cull = rhi::CullMode::None;
  maskPipeDs_ = dev.createPipeline(m);
  rhi::PipelineDesc b = fullscreenPipeline("sss_blur_h", blurVs_, blurHPs_, "SssCB", {"SssMask", "GBuf", "Src"}, rhi::Format::RGBA16F);
  blurHPipe_ = dev.createPipeline(b);
  b.name = "sss_blur_v"; b.ps = blurVPs_; b.color = colorFormat;
  blurVPipe_ = dev.createPipeline(b);
  cb_ = dev.createBuffer({sizeof(SssCB), rhi::BufferUsage::Uniform, true}, nullptr);
}

void SssPass::release(rhi::IDevice& dev) {
  for (auto* h : {&maskPipe_, &maskPipeDs_, &blurHPipe_, &blurVPipe_, &cb_, &instBuf_, &maskVs_, &maskPs_, &blurVs_, &blurHPs_, &blurVPs_})
    if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
  instCap_ = 0;
  inst_.clear();
}

void SssPass::declare(RenderGraph& graph, const Bits& b) {
  // A cor e lida pelo borrao H e reescrita pelo V: passes diferentes, por isso nao ha leitura da propria saida.
  graph.add({"sss mask", b.depth, b.mask});
  graph.add({"sss blur H", b.mask | b.gbuf | b.color, b.tmp});
  graph.add({"sss blur V", b.mask | b.gbuf | b.tmp, b.color});
}

bool SssPass::run(rhi::IDevice& dev, std::span<const Mask> masks, const Images& img, const View& view, rhi::BufferId identity,
                  const FullscreenTriangle& tri, PassStats* stat) {
  if (!ready() || masks.empty() || img.gbuf.isNull() || img.mask.isNull() || img.tmp.isNull()) return false;
  inst_.resize(masks.size());
  for (size_t i = 0; i < masks.size(); ++i) {
    const Mask& m = masks[i];
    inst_[i] = {m.world, {std::max(m.scatter.x, 0.f), std::max(m.scatter.y, 0.f), std::max(m.scatter.z, 0.f), std::max(m.radius, 0.f)}};
  }
  if (!growBuffer(dev, instBuf_, instCap_, inst_.size(), sizeof(Instance))) return false;
  dev.updateBuffer(instBuf_, inst_.data(), inst_.size() * sizeof(Instance));

  SssCB cb{};
  cb.viewProj = view.viewProj;
  cb.screenInfo[0] = static_cast<f32>(view.width);
  cb.screenInfo[1] = static_cast<f32>(view.height);
  cb.screenInfo[2] = view.ortho   // pixels por metro (orto) ou a 1 m de distancia (perspectiva)
    ? (static_cast<f32>(view.height) / std::max(view.orthoHeight, 1e-3f))
    : (0.5f * static_cast<f32>(view.height) * view.proj11);
  cb.screenInfo[3] = view.ortho ? 1.f : 0.f;
  dev.updateBuffer(cb_, &cb, sizeof cb);

  {
    auto c = dev.beginCommands();
    c->begin(img.mask, img.depth, 0.f, 0.f, 0.f, 0.f, rhi::kDepthLoad);
    rhi::PipelineId cur;
    for (size_t i = 0; i < masks.size(); ++i) {
      const Mask& m = masks[i];
      const rhi::PipelineId want = (m.doubleSided && !maskPipeDs_.isNull()) ? maskPipeDs_ : maskPipe_;
      if (want != cur) {   // trocar o pipeline perde o que estava ligado
        cur = want;
        c->setPipeline(cur);
        c->setUniform(0, cb_);
        c->setStorage(0, instBuf_);
      }
      c->setVertexBuffer(m.vertex);
      c->setIndexBuffer(m.index);
      if (!identity.isNull()) c->setInstanceBuffer(identity);
      c->drawIndexed(m.indexCount, 1, static_cast<u32>(i));
      if (stat) stat->recordDraw(m.indexCount, 1);
    }
    c->end(); dev.submit(*c);
  }

  cb.blurDir[0] = 1.f; cb.blurDir[1] = 0.f;
  dev.updateBuffer(cb_, &cb, sizeof cb);
  drawFullscreen(dev, tri, img.tmp, {}, blurHPipe_, {cb_}, {img.mask, img.gbuf, img.color}, kNullHandle, stat);

  cb.blurDir[0] = 0.f; cb.blurDir[1] = 1.f;
  dev.updateBuffer(cb_, &cb, sizeof cb);
  drawFullscreen(dev, tri, img.color, {}, blurVPipe_, {cb_}, {img.mask, img.gbuf, img.tmp}, kNullHandle, stat);
  return true;
}

}  // namespace tool::render
