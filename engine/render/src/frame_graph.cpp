#include "tool/render/frame_graph.hpp"

#include "tool/render/bloom_pass.hpp"
#include "tool/render/emission_pass.hpp"
#include "tool/render/fxaa_pass.hpp"
#include "tool/render/particle_pass.hpp"
#include "tool/render/postfx_pass.hpp"
#include "tool/render/sss_pass.hpp"
#include "tool/render/ssr_pass.hpp"
#include "tool/render/volumetric_pass.hpp"

namespace tool::render {

namespace {
// Um bit por versao da imagem: a cor muda de imagem a cada passe, entao cada saida tem o seu.
enum : ImageBit {
  kGBuf = 1u << 0, kDepth = 1u << 1, kColor = 1u << 2, kSssMask = 1u << 3, kSssTmp = 1u << 4, kReflHalf = 1u << 5,
  kFull = 1u << 6, kScreen = 1u << 7, kGlow = 1u << 8, kVolHalf = 1u << 9, kVolBlur = 1u << 10, kVol = 1u << 11,
  kHaloA = 1u << 12, kHaloB = 1u << 13, kLit = 1u << 14, kUp = 1u << 15, kAa = 1u << 16, kFinal = 1u << 17
};
}  // namespace

FramePlan planFrame(const FrameInput& in) {
  FramePlan f; f.last.fill(RenderGraph::kNoPass);
  RenderGraph g;
  ImageBit cur = kColor;   // onde esta a cor da cena ate aqui
  auto done = [&](FramePass p) { f.last[static_cast<size_t>(p)] = g.size() - 1; };

  if (in.emission) { EmissionPass::declare(g, kDepth, kGlow); done(FramePass::Emission); }
  if (in.sss) { SssPass::declare(g, {kGBuf, kDepth, kColor, kSssMask, kSssTmp}); done(FramePass::Sss); }
  for (u32 k = 0; k < in.screen.count; ++k) {
    const ScreenPass& s = in.screen.pass[k];
    const ImageBit out = s.out == ScreenImage::Full ? kFull : kScreen;
    if (s.kind == ScreenPassKind::Ssr) SsrPass::declare(g, {kGBuf, cur, kReflHalf, out});
    else g.add({s.zone, kGBuf | kDepth | cur, out});
    cur = out; done(FramePass::Screen);
  }
  const ParticlePass::Bits part{kGBuf, kDepth, cur, kGlow};
  if (in.particles) { ParticlePass::declare(g, part); done(FramePass::Particles); }
  // Quem limpa o brilho e a emissao: sem ela, a imagem tem lixo do quadro anterior.
  if (in.particleGlow && in.emission) { ParticlePass::declareGlow(g, part); done(FramePass::ParticleGlow); }
  if (in.volumetric) { VolumetricPass::declare(g, {kGBuf, cur, kVolHalf, kVolBlur, kVol}); cur = kVol; done(FramePass::Volumetric); }
  if (in.bloom && in.emission) { BloomPass::declare(g, {cur, kGlow, kHaloA, kHaloB, kLit}); cur = kLit; done(FramePass::Bloom); }
  if (in.upscale) { g.add({"upscale", cur, kUp}); cur = kUp; done(FramePass::Upscale); }
  if (in.fxaa) { FxaaPass::declare(g, cur, kAa); cur = kAa; done(FramePass::Fxaa); }
  if (in.postFx) { PostFxPass::declare(g, cur, kFinal); cur = kFinal; done(FramePass::PostFx); }

  f.plan = g.compile(kGBuf | kDepth | kColor, cur);
  for (u32 k = 0; k < g.size() && k < f.names.size(); ++k) f.names[k] = g.pass(k).name;
  return f;
}

}  // namespace tool::render
