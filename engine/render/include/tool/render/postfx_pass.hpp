// Pos-processamento na GPU (postfx.hlsl; no OpenGL, postfx.ps.430.glsl): exposicao, contraste, saturacao, tint, vinheta,
// nitidez e efeitos de camera. A versao de CPU esta em postfx.hpp.
#pragma once
#include <string>

#include "tool/render/pass_common.hpp"
#include "tool/render/render_graph.hpp"
#include "tool/rhi/rhi.hpp"

namespace tool {
struct PostFx;
}

namespace tool::render {

class PostFxPass {
public:
  void init(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader& makeShader);
  void release(rhi::IDevice& dev);
  bool ready() const { return !ps_.isNull() && !pipe_.isNull() && !cb_.isNull(); }
  static void declare(RenderGraph& graph, ImageBit source, ImageBit out);
  // Nulo = o alvo nao pode ser criado; a entrada segue valendo.
  rhi::TextureId run(rhi::IDevice& dev, rhi::TextureId source, const FullscreenTriangle& tri, u32 width, u32 height, const PostFx& settings, PassStats* stat = nullptr);

private:
  rhi::ShaderId ps_;
  rhi::PipelineId pipe_;
  rhi::BufferId cb_;
  rhi::Format color_{};
  TargetLru targets_;
};

}  // namespace tool::render
