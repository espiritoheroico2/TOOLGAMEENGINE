// Passe de emissao: redesenha os emissivos em glow_, a entrada do bloom. Dono do pipeline e do buffer de instancias; montar
// os lotes continua no renderer.
#pragma once
#include <span>
#include <string>

#include "tool/render/instance_batch.hpp"
#include "tool/render/pass_common.hpp"
#include "tool/render/render_graph.hpp"
#include "tool/render/render_stats.hpp"
#include "tool/rhi/rhi.hpp"

namespace tool::render {

class EmissionPass {
public:
  struct Batch { rhi::BufferId vertex, index; u32 indexCount, instances, first; };
  struct Frame {
    rhi::TextureId glow, depth;
    rhi::BufferId frameCb, identity;   // identity nulo = sem instance buffer
    std::span<const InstanceGPU> instances;
    std::span<const Batch> batches;
  };

  // O renderer compila e cria (init e recarga de shader, junto com o resto do pbr) e entrega o resultado em adopt().
  static rhi::ShaderDesc shaderDesc(const std::string& pbrHlsl, bool separateSamplers);
  static rhi::PipelineDesc pipelineDesc(rhi::ShaderId vs, rhi::ShaderId ps, bool reversedZ);
  void adopt(rhi::IDevice& dev, rhi::ShaderId ps, rhi::PipelineId pipe);   // destroi os antigos e fica com os novos
  void release(rhi::IDevice& dev);
  bool ready() const { return !pipe_.isNull(); }

  static void declare(RenderGraph& graph, ImageBit depth, ImageBit glow);
  // Sempre limpa glow. False = sem buffer de instancias.
  bool run(rhi::IDevice& dev, const Frame& frame, RenderViewStats& stats);

private:
  rhi::ShaderId ps_;
  rhi::PipelineId pipe_;
  rhi::BufferId instBuf_;
  u32 instCap_ = 0;
};

}  // namespace tool::render
