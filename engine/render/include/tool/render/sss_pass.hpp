// SSS separavel em espaco de tela (sss_separable.hlsl): mascara das malhas com SSS fisico e borrao H/V sobre a cor. Dono dos
// shaders, pipelines, cbuffer e buffer de instancias; as imagens (mascara e temporaria) e os perfis sao do renderer.
#pragma once
#include <span>
#include <string>
#include <vector>

#include "tool/math/math.hpp"
#include "tool/render/pass_common.hpp"
#include "tool/render/render_graph.hpp"

namespace tool::render {

class SssPass {
public:
  // Uma malha na mascara.
  struct Mask { rhi::BufferId vertex, index; u32 indexCount; Mat4 world; Vec3 scatter; f32 radius; bool doubleSided; };
  struct Images { rhi::TextureId gbuf, depth, color, mask, tmp; };   // mask e tmp: RGBA16F, do tamanho da cor
  struct View { Mat4 viewProj; f32 proj11, orthoHeight; bool ortho; u32 width, height; };
  struct Instance { Mat4 world; f32 scatterRadius[4]; };   // igual a SssMaskInstances no HLSL

  void init(rhi::IDevice& dev, const std::string& hlsl, rhi::Format colorFormat, bool reversedZ, const MakeShader& makeShader);
  void release(rhi::IDevice& dev);
  // O pipeline de duas faces nao conta: sem ele a malha usa o de uma face.
  bool ready() const { return !maskPipe_.isNull() && !blurHPipe_.isNull() && !blurVPipe_.isNull() && !cb_.isNull(); }

  struct Bits { ImageBit gbuf, depth, color, mask, tmp; };
  static void declare(RenderGraph& graph, const Bits& bits);

  // `identity`: buffer de instancia identidade do renderer (pode ser nulo). False = nada foi desenhado.
  bool run(rhi::IDevice& dev, std::span<const Mask> masks, const Images& images, const View& view, rhi::BufferId identity,
           const FullscreenTriangle& tri, PassStats* stat = nullptr);

private:
  rhi::ShaderId maskVs_, maskPs_, blurVs_, blurHPs_, blurVPs_;
  rhi::PipelineId maskPipe_, maskPipeDs_, blurHPipe_, blurVPipe_;
  rhi::BufferId cb_, instBuf_;
  u32 instCap_ = 0;
  std::vector<Instance> inst_;
};

}  // namespace tool::render
