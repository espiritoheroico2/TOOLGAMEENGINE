// Luz volumetrica na GPU (volumetric.hlsl): marcha em meia resolucao, borrao e juncao. Dono dos shaders, pipelines,
// cbuffer e alvos; os parametros da luz vem de volumetric.hpp via LightFrame.
#pragma once
#include <array>
#include <chrono>
#include <string>

#include "tool/math/math.hpp"
#include "tool/render/pass_common.hpp"
#include "tool/render/render_graph.hpp"

namespace tool { struct LightFrame; }

namespace tool::render {

namespace detail {
// Avanca o relogio da poeira (s). Com passo fixo nao le steady_clock; exposto para teste.
double stepVolumetricClock(std::chrono::steady_clock::time_point& last);
// Passo fixo (s) do relogio volumetrico nesta thread; < 0 desliga. Devolve o anterior.
double volumetricFixedDtOverride(double dtSeconds);
// explicitDt >= 0 vale; senao TOOL_FIXED_DT/TOOL_DETERMINISTIC (lidos uma vez por processo); senao -1.
double resolveFixedDtSeconds(double explicitDt);
}  // namespace detail

class VolumetricPass {
public:
  struct Frame { const LightFrame& light; const Mat4& view; const Mat4& proj; Vec3 eye, sunToward; u32 width, height, csmCount, pointCount; };
  struct Images { rhi::TextureId gbuf, source; std::array<rhi::TextureId, 4> csm, point; };   // vaga sem mapa = textura branca
  struct Shadows { rhi::BufferId csm, point; };

  // `colorFormat`: formato da imagem de saida.
  void init(rhi::IDevice& dev, const std::string& hlsl, rhi::ShaderId fullscreenVs, rhi::Format colorFormat, const MakeShader& makeShader);
  void release(rhi::IDevice& dev);
  bool ready() const { return ready_; }
  // Sobe o cbuffer do quadro. False = nada para desenhar.
  bool update(rhi::IDevice& dev, const Frame& frame);

  struct Bits { ImageBit gbuf, source, half, blur, out; };
  static void declare(RenderGraph& graph, const Bits& bits);

  // Devolve a imagem escrita, ou nulo se um alvo nao pode ser criado (a imagem de entrada segue valendo).
  rhi::TextureId run(rhi::IDevice& dev, const Images& images, const Shadows& shadows, const FullscreenTriangle& tri, u32 width, u32 height, PassStats* stat = nullptr);

private:
  bool ready_ = false;
  rhi::Format colorFmt_ = rhi::Format::None;
  rhi::ShaderId marchPs_, blurPs_, applyPs_;
  rhi::PipelineId marchPipe_, blurPipe_, applyPipe_;
  rhi::BufferId cb_;
  TargetLru halfLru_, blurLru_, outLru_;
  std::chrono::steady_clock::time_point last_{};
  double phase_ = 0.0;        // fase acumulada da poeira (mudar velocidade nao causa salto)
  double motesPhase_ = 0.0;   // fase acumulada das particulas finas (motes) nos feixes
};

}  // namespace tool::render
