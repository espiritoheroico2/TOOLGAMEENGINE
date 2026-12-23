// SSR na GPU (ssr.hlsl): raios na tela em meia resolucao e composicao com a cena. Dono dos shaders, pipelines, cbuffer e
// do alvo de meia; GBuf, entrada e saida sao do renderer.
#pragma once
#include <string>

#include "tool/math/math.hpp"
#include "tool/render/pass_common.hpp"
#include "tool/render/render_graph.hpp"

namespace tool::render {

class SsrPass {
public:
  struct Settings { u32 steps; f32 maxDist, thickness, strength, roughCutoff, blur; };

  // `colorFormat`: formato do destino.
  void init(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader& makeShader);
  void release(rhi::IDevice& dev);
  bool ready() const { return !tracePs_.isNull() && !compPs_.isNull() && !tracePipe_.isNull() && !compPipe_.isNull() && !cb_.isNull(); }

  // Parametros do quadro; `proj` e a projecao da camera.
  void update(rhi::IDevice& dev, const Settings& settings, const Mat4& proj, u32 width, u32 height);

  struct Bits { ImageBit gbuf, source, half, out; };
  static void declare(RenderGraph& graph, const Bits& bits);

  // False = sem o alvo de meia resolucao; a imagem de entrada segue valendo.
  bool run(rhi::IDevice& dev, rhi::TextureId gbuf, rhi::TextureId source, rhi::TextureId out, const FullscreenTriangle& tri,
           u32 width, u32 height, RenderViewStats& stats);

private:
  rhi::ShaderId tracePs_, compPs_;
  rhi::PipelineId tracePipe_, compPipe_;
  rhi::BufferId cb_;
  TargetLru half_;
};

}  // namespace tool::render
