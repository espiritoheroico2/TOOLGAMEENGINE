#include "tool/render/ao_pass.hpp"

#include <algorithm>

namespace tool::render {
namespace {

// Os static_assert dos cbuffers (SsaoGPU, GtaoGPU) ja estao nos headers do LightPrism.
rhi::ShaderId pixelShader(const MakeShader& make, const std::string& hlsl, const char* name, const char* entry) {
  rhi::ShaderDesc s; s.stage = rhi::ShaderStage::Pixel; s.source = hlsl; s.name = name; s.entry = entry;
  return make(s);
}

}  // namespace

void AoPass::initSsao(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, const MakeShader& makeShader) {
  ssaoPs_ = pixelShader(makeShader, hlsl, "ssao.ps", "SsaoMain");
  ssaoBlurPs_ = pixelShader(makeShader, hlsl, "ssaoblur.ps", "SsaoBlur");
  constexpr rhi::Format ao = rhi::Format::R8;   // AO em 1 canal (0..1)
  ssaoPipe_ = dev.createPipeline(fullscreenPipeline("ssao", fullscreenVs, ssaoPs_, "SsaoCB", {"GBuf"}, ao));
  ssaoBlurPipe_ = dev.createPipeline(fullscreenPipeline("ssaoblur", fullscreenVs, ssaoBlurPs_, "SsaoCB", {"GBuf", "RawAo"}, ao));
  ssaoCb_ = dev.createBuffer({sizeof(LightPrism::Ssao::SsaoGPU), rhi::BufferUsage::Uniform, true}, nullptr);
}

void AoPass::initGtao(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, const MakeShader& makeShader) {
  gtaoPs_ = pixelShader(makeShader, hlsl, "gtao.ps", "GtaoMain");
  gtaoBlurPs_ = pixelShader(makeShader, hlsl, "gtaoblur.ps", "GtaoBlur");
  gtaoUpPs_ = pixelShader(makeShader, hlsl, "gtaoup.ps", "GtaoUpsample");
  constexpr rhi::Format ao = rhi::Format::R8;
  gtaoPipe_ = dev.createPipeline(fullscreenPipeline("gtao", fullscreenVs, gtaoPs_, "GtaoCB", {"GBuf"}, ao));
  gtaoBlurPipe_ = dev.createPipeline(fullscreenPipeline("gtaoblur", fullscreenVs, gtaoBlurPs_, "GtaoCB", {"GBuf", "RawAo"}, ao));
  gtaoUpPipe_ = dev.createPipeline(fullscreenPipeline("gtaoup", fullscreenVs, gtaoUpPs_, "GtaoCB", {"GBuf", "RawAo"}, ao));
  gtaoCb_ = dev.createBuffer({sizeof(LightPrism::Gtao::GtaoGPU), rhi::BufferUsage::Uniform, true}, nullptr);
}

void AoPass::release(rhi::IDevice& dev) {
  for (auto* h : {&ssaoPipe_, &ssaoBlurPipe_, &gtaoPipe_, &gtaoBlurPipe_, &gtaoUpPipe_, &ssaoCb_, &gtaoCb_,
                  &ssaoPs_, &ssaoBlurPs_, &gtaoPs_, &gtaoBlurPs_, &gtaoUpPs_})
    if (!h->isNull()) { dev.destroy(*h); *h = kNullHandle; }
  dropTargets(dev, gtaoRaw_);
  dropTargets(dev, gtaoBlur_);
}

void AoPass::updateSsao(rhi::IDevice& dev, const LightPrism::Ssao::SsaoConfig& cfg, const Mat4& proj, u32 width, u32 height) {
  if (ssaoCb_.isNull()) return;
  float proj4[4][4];
  for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c) proj4[r][c] = proj.m[c][r];
  const LightPrism::Ssao::SsaoGPU g = LightPrism::Ssao::MakeSsaoGPU(cfg, width, height, proj4);
  dev.updateBuffer(ssaoCb_, &g, sizeof g);
}

void AoPass::updateGtao(rhi::IDevice& dev, const LightPrism::Gtao::GtaoConfig& cfg, const Mat4& proj, u32 width, u32 height) {
  if (gtaoCb_.isNull()) return;
  const LightPrism::Gtao::GtaoGPU g = LightPrism::Gtao::MakeGtaoGPU(cfg, width, height, proj.m[0][0], proj.m[1][1]);
  dev.updateBuffer(gtaoCb_, &g, sizeof g);
}

void AoPass::declare(RenderGraph& graph, Method method, const Bits& b) {
  if (method == Method::Ssao) {
    graph.add({"ssao", b.gbuf, b.raw});
    graph.add({"ssao blur", b.gbuf | b.raw, b.out});
    return;
  }
  graph.add({"gtao", b.gbuf, b.raw});
  graph.add({"gtao blur", b.gbuf | b.raw, b.blur});
  graph.add({"gtao upsample", b.gbuf | b.blur, b.out});
}

bool AoPass::run(rhi::IDevice& dev, Method method, const Images& img, const FullscreenTriangle& tri, u32 width, u32 height,
                 RenderViewStats& stats) {
  // Alvo nulo em begin() desenharia no backbuffer.
  if (img.gbuf.isNull() || img.out.isNull()) return false;
  PassStats& main = stats.passes[static_cast<std::size_t>(RenderPassId::Ssao)];
  PassStats& blurStat = stats.passes[static_cast<std::size_t>(RenderPassId::SsaoBlur)];

  if (method == Method::Ssao) {
    if (!ssaoReady() || img.raw.isNull()) return false;
    constexpr std::array<f32, 4> white{1.f, 1.f, 1.f, 1.f};
    {
      PassTimer t{main};
      drawFullscreen(dev, tri, img.raw, white, ssaoPipe_, {ssaoCb_}, {img.gbuf}, kNullHandle, &main);
    }
    PassTimer t{blurStat};
    drawFullscreen(dev, tri, img.out, white, ssaoBlurPipe_, {ssaoCb_}, {img.gbuf, img.raw}, kNullHandle, &blurStat);
    return true;
  }

  if (!gtaoReady()) return false;
  const u32 hw = std::max(1u, width / 2), hh = std::max(1u, height / 2);
  const rhi::TextureId raw = cachedTarget(dev, gtaoRaw_, hw, hh, rhi::Format::R8);
  const rhi::TextureId blur = cachedTarget(dev, gtaoBlur_, hw, hh, rhi::Format::R8);
  if (raw.isNull() || blur.isNull()) return false;
  // Os desenhos do GTAO nunca entraram nas estatisticas, so o tempo.
  {
    PassTimer t{main};
    drawFullscreen(dev, tri, raw, {}, gtaoPipe_, {gtaoCb_}, {img.gbuf});
  }
  PassTimer t{blurStat};
  drawFullscreen(dev, tri, blur, {}, gtaoBlurPipe_, {gtaoCb_}, {img.gbuf, raw});
  drawFullscreen(dev, tri, img.out, {}, gtaoUpPipe_, {gtaoCb_}, {img.gbuf, blur});
  return true;
}

}  // namespace tool::render
