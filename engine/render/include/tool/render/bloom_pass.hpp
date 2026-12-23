// Bloom na GPU (bloom.hlsl): o brilho dos objetos emissivos vira um halo somado a imagem. Dono dos shaders, pipelines e
// buffer do efeito; as imagens sao do renderer. A versao de CPU esta em bloom.hpp.
#pragma once
#include <string>

#include "tool/render/pass_common.hpp"
#include "tool/render/render_graph.hpp"
#include "tool/render/render_stats.hpp"
#include "tool/rhi/rhi.hpp"

namespace tool::render {

class BloomPass {
public:
  using MakeShader = render::MakeShader;
  using Triangle = FullscreenTriangle;
  struct Images {
    rhi::TextureId source;   // imagem que recebe o halo
    rhi::TextureId glow;     // brilho dos emissivos, resolucao cheia
    rhi::TextureId haloA, haloB;   // meia resolucao
    rhi::TextureId out;      // destino
    rhi::TextureId spare;    // destino quando `out` ja e a propria `source`
  };
  struct Settings { u32 width = 0, height = 0; f32 strength = 0.f; };

  // `colorFormat`: formato do destino.
  void init(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader& makeShader);
  void release(rhi::IDevice& dev);
  bool ready() const { return !thresholdPipe_.isNull() && !blurPipe_.isNull() && !compositePipe_.isNull() && !cb_.isNull(); }

  // Declara os passes do bloom, com um bit por imagem.
  struct Bits { ImageBit source, glow, haloA, haloB, out; };
  static void declare(RenderGraph& graph, const Bits& bits);

  // Devolve a imagem escrita, ou nulo se o bloom nao pode rodar (a imagem de entrada segue valendo).
  rhi::TextureId run(rhi::IDevice& dev, const Images& images, const Triangle& tri, const Settings& settings, RenderViewStats& stats);

private:
  rhi::ShaderId thresholdPs_, blurPs_, compositePs_;
  rhi::PipelineId thresholdPipe_, blurPipe_, compositePipe_;
  rhi::BufferId cb_;
  bool warned_ = false;
};

}  // namespace tool::render
