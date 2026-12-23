#include "tool/render/particle_pass.hpp"

#include <cmath>
#include <cstring>

namespace tool::render {
namespace {

struct PartCB {
  u32 first, is2D, hasSunExt, pad;
  f32 soft[4];
  f32 sunDirIntensity[4];
  f32 sunColor[4];
  f32 ambientColor[4];
};
static_assert(sizeof(PartCB) == 80, "layout das particulas na GPU");

bool glows(const ParticleDraw& d) { return d.shader == 2 && d.emissive > 0.f; }

}  // namespace

void ParticlePass::init(rhi::IDevice& dev, const std::string& hlsl, rhi::Format colorFormat, bool reversedZ, const MakeShader& makeShader) {
  release(dev);
  rhi::ShaderDesc pv; pv.stage = rhi::ShaderStage::Vertex; pv.entry = "VSMain"; pv.name = "particles.vs"; pv.source = hlsl;
  rhi::ShaderDesc pp = pv; pp.stage = rhi::ShaderStage::Pixel;
  pp.entry = "PSAlpha"; pp.name = "particles.alpha"; psAlpha_ = makeShader(pp);
  pp.entry = "PSAdditive"; pp.name = "particles.add"; psAdd_ = makeShader(pp);
  pp.entry = "PSGlow"; pp.name = "particles.glow"; psGlow_ = makeShader(pp);
  vs_ = makeShader(pv);
  // Teste de profundidade ligado, escrita desligada, sem cull (billboards). Slot 0 = FrameBuffer, 1 = PartBuffer.
  rhi::PipelineDesc q; q.vs = vs_; q.name = "particles"; q.depthTest = true; q.depthWrite = false; q.depthReverse = reversedZ; q.cull = rhi::CullMode::None;
  q.layout = {{3, 0}}; q.vertexStride = 12; q.uniformNames = {"FrameBuffer", "PartBuffer"}; q.textureNames = {"GBuf"}; q.storageNames = {"Quads"};
  q.color = colorFormat;
  q.ps = psAlpha_; q.blend = true; pipeAlpha_ = dev.createPipeline(q);
  q.ps = psAdd_; q.blend = false; q.blendAdditive = true; q.name = "particles_add"; pipeAdd_ = dev.createPipeline(q);
  q.ps = psGlow_; q.color = kGlowFormat; q.name = "particles_glow"; pipeGlow_ = dev.createPipeline(q);
  static const f32 qv[12] = {-1.f, -1.f, 0.f, 1.f, -1.f, 0.f, 1.f, 1.f, 0.f, -1.f, 1.f, 0.f};
  static const u32 qi[6] = {0, 1, 2, 0, 2, 3};
  vb_ = dev.createBuffer({sizeof qv, rhi::BufferUsage::Vertex, false}, qv);
  ib_ = dev.createBuffer({sizeof qi, rhi::BufferUsage::Index, false}, qi);
  cb_ = dev.createBuffer({sizeof(PartCB), rhi::BufferUsage::Uniform, true}, nullptr);
}

void ParticlePass::release(rhi::IDevice& dev) {
  for (auto* h : {&vs_, &psAlpha_, &psAdd_, &psGlow_, &pipeAlpha_, &pipeAdd_, &pipeGlow_, &vb_, &ib_, &cb_, &buf_})
    if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
  cap_ = 0;
  cpu_.clear();
}

bool ParticlePass::ready() const {
  return !pipeAlpha_.isNull() && !pipeAdd_.isNull() && !pipeGlow_.isNull() && !vb_.isNull() && !ib_.isNull() && !cb_.isNull();
}

// Profundidade entra como leitura: so e testada.
void ParticlePass::declare(RenderGraph& graph, const Bits& b) { graph.add({"particles", b.gbuf | b.depth, 0, b.target}); }
void ParticlePass::declareGlow(RenderGraph& graph, const Bits& b) { graph.add({"particle glow", b.gbuf | b.depth, 0, b.glow}); }

bool ParticlePass::wantsGlow(std::span<const ParticleDraw> draws) {
  for (const ParticleDraw& d : draws)
    if (glows(d)) return true;
  return false;
}

bool ParticlePass::run(rhi::IDevice& dev, std::span<const ParticleDraw> draws, const Images& img, rhi::BufferId frameCb, const Light& light,
                       bool softReady, RenderViewStats& stats, u32& drawn) {
  if (!ready()) return false;
  if (draws.empty()) return true;
  PassStats& stat = stats.passes[static_cast<std::size_t>(RenderPassId::Particles)];
  PassTimer timer{stat};
  size_t total = 0;
  for (const ParticleDraw& d : draws) total += d.count;
  if (!growBuffer(dev, buf_, cap_, total, sizeof(ParticleQuadGPU))) return false;
  // Um unico upload: com um lote so, direto da memoria do chamador; com varios, junta em cpu_.
  if (draws.size() == 1) {
    dev.updateBuffer(buf_, draws[0].quads, total * sizeof(ParticleQuadGPU));
  } else {
    cpu_.resize(total);
    size_t at = 0;
    for (const ParticleDraw& d : draws) { std::memcpy(cpu_.data() + at, d.quads, d.count * sizeof(ParticleQuadGPU)); at += d.count; }
    dev.updateBuffer(buf_, cpu_.data(), total * sizeof(ParticleQuadGPU));
  }
  // Liga tudo que o pipeline precisa (o setPipeline zera os slots) e desenha o lote.
  auto drawBatch = [&](rhi::ICommandList& c, const ParticleDraw& d, u32 first, rhi::PipelineId pipe, bool glow) {
    c.setPipeline(pipe);
    c.setUniform(0, frameCb);
    c.setStorage(0, buf_);
    c.setTexture(0, img.gbuf);
    PartCB pc{};
    pc.first = first; pc.is2D = d.is2D ? 1u : 0u;
    pc.hasSunExt = light.valid ? 1u : 0u;
    pc.soft[0] = d.soft; pc.soft[1] = glow ? d.emissive : 1.f; pc.soft[2] = softReady ? 1.f : 0.f;
    if (light.valid) {
      pc.sunDirIntensity[0] = light.sunDir.x; pc.sunDirIntensity[1] = light.sunDir.y; pc.sunDirIntensity[2] = light.sunDir.z;
      pc.sunDirIntensity[3] = light.hasSun ? light.sunIntensity : 0.f;
      pc.sunColor[0] = light.sunColor.x; pc.sunColor[1] = light.sunColor.y; pc.sunColor[2] = light.sunColor.z;
      pc.ambientColor[0] = light.ambient.x; pc.ambientColor[1] = light.ambient.y; pc.ambientColor[2] = light.ambient.z;
    }
    dev.updateBuffer(cb_, &pc, sizeof pc);
    c.setUniform(1, cb_);
    c.setVertexBuffer(vb_); c.setIndexBuffer(ib_);
    c.drawIndexed(6, d.count);
    stat.recordDraw(6, d.count);
  };
  {
    auto c = dev.beginCommands();
    c->beginKeep(img.target, img.depth);
    u32 first = 0;
    for (size_t i = 0; i < draws.size();) {
      ParticleDraw merged = draws[i];
      size_t j = i + 1;
      while (j < draws.size() && draws[j].shader == merged.shader && draws[j].is2D == merged.is2D &&
             std::fabs(draws[j].soft - merged.soft) < 1e-5f) {
        merged.count += draws[j].count;
        ++j;
      }
      drawBatch(*c, merged, first, merged.shader == 0 ? pipeAlpha_ : pipeAdd_, false);
      first += merged.count; drawn += merged.count;
      i = j;
    }
    c->end(); dev.submit(*c);
  }
  if (wantsGlow(draws) && !img.glow.isNull()) {
    auto c = dev.beginCommands();
    c->beginKeep(img.glow, img.depth);
    u32 first = 0;
    for (size_t i = 0; i < draws.size();) {
      if (!glows(draws[i])) { first += draws[i].count; ++i; continue; }
      ParticleDraw merged = draws[i];
      size_t j = i + 1;
      while (j < draws.size() && draws[j].shader == 2 && draws[j].is2D == merged.is2D &&
             std::fabs(draws[j].soft - merged.soft) < 1e-5f && std::fabs(draws[j].emissive - merged.emissive) < 1e-5f) {
        merged.count += draws[j].count;
        ++j;
      }
      drawBatch(*c, merged, first, pipeGlow_, true);
      first += merged.count;
      i = j;
    }
    c->end(); dev.submit(*c);
  }
  return true;
}

}  // namespace tool::render
