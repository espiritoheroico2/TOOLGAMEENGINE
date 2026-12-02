// Ponte entre o editor e o modulo FidelityFX (FSR 4). E o UNICO ponto do editor que chama tool::fidelityfx: o estado do
// editor (EditorState) guarda um FsrSupport e nao conhece os detalhes do SDK. Sem TOOL_EDITOR_GPU, nada e carregado e
// todas as consultas devolvem "nao suportado".
#pragma once

#include <string>

#ifdef TOOL_EDITOR_GPU
#include "tool/rhi/diligent_device.hpp"
#include "tool/fidelityfx/fidelityfx.hpp"
#endif

namespace editor {

class FsrSupport {
 public:
  // Consulta o suporte ao FSR 4 no dispositivo (por enquanto so Vulkan). Chamar ao trocar de API.
  void probe(tool::rhi::IDevice& dev) {
#if defined(TOOL_EDITOR_GPU)
    if (dev.backend() != tool::rhi::Backend::Vulkan) return;
    tool::rhi::VulkanNative vn;
    if (!tool::rhi::vulkanNative(dev, vn)) return;
    tool::fidelityfx::VulkanHandles vh;
    vh.instance = vn.instance; vh.physicalDevice = vn.physicalDevice; vh.device = vn.device;
    (void)tool::fidelityfx::initVulkan(vh, 64, 64, 128, 128);
#else
    (void)dev;
#endif
  }

  // Derruba o contexto FSR. Deve acontecer antes do dispositivo (o contexto usa o VkDevice).
  void release() {
#if defined(TOOL_EDITOR_GPU)
    tool::fidelityfx::shutdown();
#endif
  }

  // true se o FSR 4 esta pronto nesta GPU (consulta real do driver e contexto criado).
  bool fsr4Ready() const {
#if defined(TOOL_EDITOR_GPU)
    return tool::fidelityfx::supportsFsr4();
#else
    return false;
#endif
  }

  // Frame generation (FSR 3.1): ainda nao consultado, sempre false.
  bool frameGenReady() const {
#if defined(TOOL_EDITOR_GPU)
    return tool::fidelityfx::supportsFrameGen();
#else
    return false;
#endif
  }

  // Texto de uma linha com o resultado da consulta (mostrado na janela Settings).
  std::string status() const {
#if defined(TOOL_EDITOR_GPU)
    return tool::fidelityfx::fsr4Status();
#else
    return "FSR 4: indisponivel nesta build (sem o modulo FidelityFX)";
#endif
  }
};

} // namespace editor
