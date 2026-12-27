// Fim do quadro no render graph (plano 15): da emissao ao pos-processamento. Funcao pura: recebe o que esta ligado e diz o
// que precisa rodar. A ordem de execucao e a do enum.
#pragma once
#include <array>

#include "tool/core/cpp23_compat.hpp"
#include "tool/render/render_graph.hpp"
#include "tool/render/screen_plan.hpp"

namespace tool::render {

enum class FramePass : u8 { Emission, Sss, Screen, Particles, ParticleGlow, Volumetric, Bloom, Upscale, Fxaa, PostFx, Count };

struct FrameInput {
  ScreenPlan screen;
  bool emission = false, sss = false, particles = false, particleGlow = false, volumetric = false;
  bool bloom = false, upscale = false, fxaa = false, postFx = false;
};

struct FramePlan {
  RenderGraph::Plan plan;
  std::array<u32, toUnderlying(FramePass::Count)> last{};   // ultimo subpasse do grupo; kNoPass = nao declarado
  std::array<const char*, RenderGraph::kMaxPasses> names{};        // para dizer qual passe deu erro
  bool runs(FramePass p) const { return plan.runs(last[toUnderlying(p)]); }
  const char* errorName() const { return plan.errorPass < names.size() && names[plan.errorPass] ? names[plan.errorPass] : "?"; }
};

FramePlan planFrame(const FrameInput& in);

}  // namespace tool::render
