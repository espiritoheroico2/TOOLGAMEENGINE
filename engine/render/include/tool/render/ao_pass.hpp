// Oclusao ambiente na GPU: SSAO (ssao.hlsl, resolucao cheia) e GTAO (gtao.hlsl, meia resolucao). Dono dos shaders,
// pipelines, buffers e alvos de meia resolucao; GBuf, bruto do SSAO e saida sao do renderer.
#pragma once
#include <string>

#include "tool/math/math.hpp"
#include "tool/render/pass_common.hpp"
#include "tool/render/render_graph.hpp"

#include "LightPrism/Post/Gtao.hpp"
#include "LightPrism/Post/Ssao.hpp"

namespace tool::render {

class AoPass {
public:
  enum class Method : u8 { Ssao, Gtao };
  struct Images { rhi::TextureId gbuf, raw /* so no SSAO */, out; };

  void initSsao(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, const MakeShader& makeShader);
  void initGtao(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, const MakeShader& makeShader);
  void release(rhi::IDevice& dev);
  bool ssaoReady() const { return !ssaoPipe_.isNull() && !ssaoBlurPipe_.isNull() && !ssaoCb_.isNull(); }
  bool gtaoReady() const {
    return !gtaoPs_.isNull() && !gtaoBlurPs_.isNull() && !gtaoUpPs_.isNull() && !gtaoPipe_.isNull() && !gtaoBlurPipe_.isNull() &&
           !gtaoUpPipe_.isNull() && !gtaoCb_.isNull();
  }

  void updateSsao(rhi::IDevice& dev, const LightPrism::Ssao::SsaoConfig& cfg, const Mat4& proj, u32 width, u32 height);
  void updateGtao(rhi::IDevice& dev, const LightPrism::Gtao::GtaoConfig& cfg, const Mat4& proj, u32 width, u32 height);

  struct Bits { ImageBit gbuf, raw, blur /* so no GTAO */, out; };
  static void declare(RenderGraph& graph, Method method, const Bits& bits);

  // False = nada escrito em `out`: o renderer usa a textura branca.
  bool run(rhi::IDevice& dev, Method method, const Images& images, const FullscreenTriangle& tri, u32 width, u32 height, RenderViewStats& stats);

private:
  rhi::ShaderId ssaoPs_, ssaoBlurPs_, gtaoPs_, gtaoBlurPs_, gtaoUpPs_;
  rhi::PipelineId ssaoPipe_, ssaoBlurPipe_, gtaoPipe_, gtaoBlurPipe_, gtaoUpPipe_;
  rhi::BufferId ssaoCb_, gtaoCb_;
  TargetLru gtaoRaw_, gtaoBlur_;
};

}  // namespace tool::render
