// Particulas na GPU (particles.hlsl): um quad por particula, mais o brilho dos emissivos para o bloom. Dono dos shaders,
// pipelines e buffers; as imagens sao do renderer.
#pragma once
#include <span>
#include <string>
#include <vector>

#include "tool/math/math.hpp"
#include "tool/render/pass_common.hpp"
#include "tool/render/render_graph.hpp"
#include "tool/render/render_stats.hpp"
#include "tool/rhi/rhi.hpp"

namespace tool {

// Um quad por particula (igual a tool::particles::QuadInstance, 32 B).
struct ParticleQuadGPU { f32 c[3]; f32 size; f32 rot; u32 color; u32 material; f32 temp; };
static_assert(sizeof(ParticleQuadGPU) == 32, "layout das particulas na GPU");
// Um lote de particulas de um efeito. `quads` fica valido ate o fim de GpuRenderer::end() (o renderer nao copia na chamada).
// shader: 0 = alfa (quads ja ordenados de tras para frente), 1 = aditivo, 2 = bloom (aditivo + brilho para o bloom).
struct ParticleDraw { const ParticleQuadGPU* quads = nullptr; u32 count = 0; u32 shader = 0; f32 emissive = 0; f32 soft = 0; bool is2D = false; };

namespace render {

class ParticlePass {
public:
  // Sol e ambiente do quadro; valid = false enquanto ninguem chamou setLighting.
  struct Light { bool valid = false, hasSun = false; Vec3 sunDir{0.f, 1.f, 0.f}, sunColor{1.f, 1.f, 1.f}, ambient{0.28f, 0.33f, 0.42f}; f32 sunIntensity = 0.f; };
  struct Images { rhi::TextureId target, depth, gbuf, glow; };   // glow nulo = sem passe de brilho

  // `colorFormat`: formato da cena.
  void init(rhi::IDevice& dev, const std::string& hlsl, rhi::Format colorFormat, bool reversedZ, const MakeShader& makeShader);
  void release(rhi::IDevice& dev);
  bool ready() const;

  struct Bits { ImageBit gbuf, depth, target, glow; };
  static void declare(RenderGraph& graph, const Bits& bits);
  static void declareGlow(RenderGraph& graph, const Bits& bits);
  static bool wantsGlow(std::span<const ParticleDraw> draws);

  // False = sem buffer. `drawn` soma so o passe principal.
  bool run(rhi::IDevice& dev, std::span<const ParticleDraw> draws, const Images& images, rhi::BufferId frameCb, const Light& light,
           bool softReady, RenderViewStats& stats, u32& drawn);

private:
  rhi::ShaderId vs_, psAlpha_, psAdd_, psGlow_;
  rhi::PipelineId pipeAlpha_, pipeAdd_, pipeGlow_;
  rhi::BufferId vb_, ib_, cb_, buf_;
  u32 cap_ = 0;
  std::vector<ParticleQuadGPU> cpu_;   // juncao dos lotes para um upload so
};

}  // namespace render
}  // namespace tool
