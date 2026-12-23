#include "tool/render/emission_pass.hpp"

namespace tool::render {

rhi::ShaderDesc EmissionPass::shaderDesc(const std::string& pbrHlsl, bool separateSamplers) {
  rhi::ShaderDesc s; s.stage = rhi::ShaderStage::Pixel; s.entry = "EmissionPS"; s.name = "pbr.emi"; s.source = pbrHlsl;
  s.separateSamplers = separateSamplers;
  return s;
}

rhi::PipelineDesc EmissionPass::pipelineDesc(rhi::ShaderId vs, rhi::ShaderId ps, bool reversedZ) {
  rhi::PipelineDesc d; d.vs = vs; d.ps = ps; d.name = "emission"; d.depthWrite = false; d.depthTest = true; d.depthReverse = reversedZ;
  // Mesmo layout de vertice do "pbr": o passe usa o vertex shader e as malhas dele.
  d.layout = {{3, 0}, {3, 12}, {2, 24}}; d.vertexStride = 32; d.instanceIndexSlot = true;
  d.color = kGlowFormat;   // tem de ser o formato de glow_ (o Vulkan exige)
  d.uniformNames = {"FrameBuffer"}; d.storageNames = {"Instances"};
  return d;
}

void EmissionPass::adopt(rhi::IDevice& dev, rhi::ShaderId ps, rhi::PipelineId pipe) {
  if (!pipe_.isNull()) dev.destroy(pipe_);
  if (!ps_.isNull()) dev.destroy(ps_);
  ps_ = ps;
  pipe_ = pipe;
}

void EmissionPass::release(rhi::IDevice& dev) {
  adopt(dev, {}, {});
  if (!instBuf_.isNull()) dev.destroy(instBuf_);
  instBuf_ = {};
  instCap_ = 0;
}

// Profundidade entra como leitura: so e testada.
void EmissionPass::declare(RenderGraph& graph, ImageBit depth, ImageBit glow) { graph.add({"emission", depth, glow}); }

bool EmissionPass::run(rhi::IDevice& dev, const Frame& f, RenderViewStats& stats) {
  PassStats& stat = stats.passes[static_cast<std::size_t>(RenderPassId::Emission)];
  PassTimer timer{stat};
  // O upload vem antes da lista: o Vulkan proibe copiar buffer dentro de um passe.
  const bool wanted = ready() && !f.instances.empty();
  const bool upload = wanted && growBuffer(dev, instBuf_, instCap_, f.instances.size(), sizeof(InstanceGPU));
  if (upload) dev.updateBuffer(instBuf_, f.instances.data(), f.instances.size_bytes());
  auto c = dev.beginCommands();
  c->begin(f.glow, kNullHandle, 0.f, 0.f, 0.f, 0.f);
  if (upload) {
    c->setTargets(f.glow, f.depth);
    c->setPipeline(pipe_);
    c->setUniform(0, f.frameCb);
    c->setStorage(0, instBuf_);
    for (const Batch& b : f.batches) {
      c->setVertexBuffer(b.vertex);
      c->setIndexBuffer(b.index);
      if (!f.identity.isNull()) c->setInstanceBuffer(f.identity);
      c->drawIndexed(b.indexCount, b.instances, b.first);
      stat.recordDraw(b.indexCount, b.instances);
    }
  }
  c->end(); dev.submit(*c);
  return upload || !wanted;
}

}  // namespace tool::render
