// Troca a janela em que o dispositivo apresenta, sem perder texturas, buffers nem pipelines.
// Existe por causa do Android: ao minimizar, o sistema destroi a superficie, e na volta a janela nativa e outra.
#pragma once
#include "tool/rhi/rhi.hpp"

namespace tool::rhi {

// Refaz a swapchain sobre `nativeWindow` com o mesmo formato. false se o dispositivo nao for Diligent/Vulkan, se nunca
// teve janela ou se a criacao falhar (nesse caso avisa TOOL-E156 e o quadro segue sem apresentar; pode tentar de novo).
bool rebindPresentWindow(IDevice& dev, void* nativeWindow);

}  // namespace tool::rhi
