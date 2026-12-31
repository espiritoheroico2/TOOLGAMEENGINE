#include "tool/render/bloom_pass.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

#include "tool/debug/debug.hpp"

namespace tool::render {
namespace {

struct BloomCB { f32 srcSize[2]; f32 haloSize[2]; f32 dir[2]; f32 threshold, strength; };
static_assert(sizeof(BloomCB) == 32, "layout do BloomCB (bloom.hlsl)");

enum class Kind : u8 { Threshold, Blur, Composite };
enum Slot : u8 { kSource, kGlow, kHaloA, kHaloB, kOut, kSlotCount, kNoSlot = 0xFF };
struct Step { const char* name; Kind kind; RenderPassId stat; u8 in0, in1, out; f32 dirX, dirY; };

// O segundo par de blur anda 2 pixels: espalha mais o halo sem pedir outra textura.
constexpr std::array<Step, 6> kSteps{{
  {"bloom extract", Kind::Threshold, RenderPassId::BloomExtract, kGlow, kNoSlot, kHaloA, 0.f, 0.f},
  {"bloom blur H", Kind::Blur, RenderPassId::BloomBlurH, kHaloA, kNoSlot, kHaloB, 1.f, 0.f},
  {"bloom blur V", Kind::Blur, RenderPassId::BloomBlurV, kHaloB, kNoSlot, kHaloA, 0.f, 1.f},
  {"bloom blur H 2", Kind::Blur, RenderPassId::BloomBlurH, kHaloA, kNoSlot, kHaloB, 2.f, 0.f},
  {"bloom blur V 2", Kind::Blur, RenderPassId::BloomBlurV, kHaloB, kNoSlot, kHaloA, 0.f, 2.f},
  {"bloom composite", Kind::Composite, RenderPassId::BloomComposite, kSource, kHaloA, kOut, 0.f, 0.f},
}};

}  // namespace

void BloomPass::init(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader& makeShader) {
  rhi::ShaderDesc s; s.stage = rhi::ShaderStage::Pixel; s.source = hlsl; s.separateSamplers = true;
  s.name = "bloom.thr"; s.entry = "BloomThreshold"; thresholdPs_ = makeShader(s);
  s.name = "bloom.blur"; s.entry = "BloomBlur"; blurPs_ = makeShader(s);
  s.name = "bloom.comp"; s.entry = "BloomComposite"; compositePs_ = makeShader(s);

  const rhi::ImmutableSampler linearClamp{"LinearClamp", {rhi::FilterMode::Bilinear, rhi::AddressMode::Clamp, rhi::AddressMode::Clamp, 1}};
  rhi::PipelineDesc p; p.vs = fullscreenVs; p.layout = {{3, 0}}; p.vertexStride = 12;
  p.depth = rhi::Format::None; p.cull = rhi::CullMode::None; p.uniformNames = {"BloomCB"};
  p.name = "bloomthr"; p.ps = thresholdPs_; p.textureNames = {"Src"}; p.color = rhi::Format::RGBA16F;
  thresholdPipe_ = dev.createPipeline(p);
  p.name = "bloomblur"; p.ps = blurPs_; p.textureNames = {"Halo"};
  p.immutableSamplers = {linearClamp};
  blurPipe_ = dev.createPipeline(p);
  p.name = "bloomcomp"; p.ps = compositePs_; p.textureNames = {"Src", "Halo"}; p.color = colorFormat;
  p.immutableSamplers = {linearClamp};
  compositePipe_ = dev.createPipeline(p);
  cb_ = dev.createBuffer({sizeof(BloomCB), rhi::BufferUsage::Uniform, true}, nullptr);
}

void BloomPass::release(rhi::IDevice& dev) {
  for (auto* h : {&thresholdPipe_, &blurPipe_, &compositePipe_, &cb_, &thresholdPs_, &blurPs_, &compositePs_})
    if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
}

void BloomPass::declare(RenderGraph& graph, const Bits& b) {
  const std::array<ImageBit, kSlotCount> bit{b.source, b.glow, b.haloA, b.haloB, b.out};
  for (const Step& s : kSteps) graph.add({s.name, bit[s.in0] | (s.in1 == kNoSlot ? 0u : bit[s.in1]), bit[s.out]});
}

rhi::TextureId BloomPass::run(rhi::IDevice& dev, const Images& img, const Triangle& tri, const Settings& set, RenderViewStats& stats) {
  // Se um passe de tela falhou, a entrada pode ser a propria imagem de saida: escreve na reserva.
  const rhi::TextureId out = img.out == img.source ? img.spare : img.out;
  if (!ready() || img.source.isNull() || img.glow.isNull() || img.haloA.isNull() || img.haloB.isNull() || out.isNull()) return kNullHandle;

  // Bits pela imagem real: se duas entradas forem a mesma textura, o grafo ve e recusa.
  const std::array<rhi::TextureId, kSlotCount> tex{img.source, img.glow, img.haloA, img.haloB, out};
  std::array<ImageBit, kSlotCount> bit{};
  for (u32 i = 0; i < kSlotCount; ++i)
    bit[i] = 1u << static_cast<u32>(std::find(tex.begin(), tex.end(), tex[i]) - tex.begin());
  RenderGraph graph;
  declare(graph, {bit[kSource], bit[kGlow], bit[kHaloA], bit[kHaloB], bit[kOut]});
  const RenderGraph::Plan plan = graph.compile(bit[kSource] | bit[kGlow], bit[kOut]);
  if (!plan.ok()) {
    if (!warned_) debug().report("TOOL-E165", Severity::Error, std::string("bloom desligado: o passe '") + kSteps[plan.errorPass].name + "' le a imagem que escreve, ou uma imagem que ninguem escreveu");
    warned_ = true;
    return kNullHandle;
  }

  for (u32 k = 0; k < kSteps.size(); ++k) {
    if (!plan.runs(k)) continue;
    const Step& s = kSteps[k];
    PassStats& stat = stats.passes[static_cast<std::size_t>(s.stat)];
    PassTimer timer{stat};
    BloomCB cb{};
    cb.srcSize[0] = static_cast<f32>(set.width); cb.srcSize[1] = static_cast<f32>(set.height);
    cb.haloSize[0] = static_cast<f32>(std::max(1u, set.width / 2)); cb.haloSize[1] = static_cast<f32>(std::max(1u, set.height / 2));
    cb.dir[0] = s.dirX; cb.dir[1] = s.dirY;
    cb.threshold = 0.f;   // o brilho ja traz so o que emite
    cb.strength = set.strength;
    dev.updateBuffer(cb_, &cb, sizeof cb);
    auto c = dev.beginCommands();
    c->begin(tex[s.out], kNullHandle, 0.f, 0.f, 0.f, 1.f);
    c->setPipeline(s.kind == Kind::Threshold ? thresholdPipe_ : s.kind == Kind::Blur ? blurPipe_ : compositePipe_);
    c->setUniform(0, cb_);
    c->setTexture(0, tex[s.in0]);
    if (s.in1 != kNoSlot) c->setTexture(1, tex[s.in1]);
    c->setVertexBuffer(tri.vertex); c->setIndexBuffer(tri.index);
    c->drawIndexed(3, 1); stat.recordDraw(3, 1);
    c->end(); dev.submit(*c);
  }
  return out;
}

}  // namespace tool::render
