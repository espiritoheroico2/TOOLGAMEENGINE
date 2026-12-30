#pragma once
// Decisao do present(): Vulkan/D3D12 com swapchain primaria ja fazem Flush/FinishFrame dentro de Present().
// Funcao pura (sem Diligent) para o teste cobrir as combinacoes sem GPU.
#include "tool/rhi/rhi.hpp"

namespace tool::rhi {

struct PresentPolicy {
  bool doesFlush;   // Present() ja faz Flush(): o present() nao chama ctx->Flush() antes
  bool didFinish;   // Present() ja fez FinishFrame(): o present() nao chama FinishFrame() depois
};

// primary = swapchain->GetDesc().IsPrimary (so vale com doPresent).
inline PresentPolicy presentPolicy(Backend backend, bool doPresent, bool primary) {
  const bool flushes = doPresent && (backend == Backend::D3D12 || backend == Backend::Vulkan);
  return {flushes, flushes && primary};
}

}  // namespace tool::rhi
