// Ponte entre o editor e o modulo FidelityFX (FSR 4). E o UNICO ponto do editor que chama tool::fidelityfx: o estado do
// editor (EditorState) guarda um FsrSupport e nao conhece os detalhes do SDK. Sem TOOL_EDITOR_GPU, nada e carregado e
// todas as consultas devolvem "nao suportado".
#pragma once

#include <string>

#ifdef TOOL_EDITOR_GPU
#include "tool/rhi/diligent_device.hpp"
#include "tool/fidelityfx/fidelityfx.hpp"
#include "tool/render/gpu_renderer.hpp"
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
    (void)tool::fidelityfx::probeVulkan(vh, true, true);   // Reversed-Z: o renderer usa em Vulkan. O contexto nasce no primeiro despacho
#else
    (void)dev;
#endif
  }

#if defined(TOOL_EDITOR_GPU)
  // Um despacho do FSR 4 (passo 6b de motion_vectors.md): garante o contexto no tamanho, leva as texturas do RHI aos layouts do FFX
  // (leitura nas entradas, GENERAL na saida), grava o upscale no command buffer do Diligent e devolve o controle ao Diligent.
  // Cor RGBA8 sRGB + velocidade RG16F em UV (motionScale = tamanho de render) + profundidade R32F (Reversed-Z conforme o contexto).
  static bool upscale(tool::rhi::IDevice& dev, const tool::GpuRenderer::Fsr4Frame& f) {
    namespace ffx = tool::fidelityfx;
    if (dev.backend() != tool::rhi::Backend::Vulkan) return false;
    bool recreated = false;
    if (!ffx::ensureVulkanContext(f.renderW, f.renderH, f.outW, f.outH, f.depthInverted, recreated)) return false;
    constexpr int kShaderRead = 5, kGeneral = 1;   // VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL / GENERAL
    auto img = [&](tool::rhi::TextureId t, std::uint32_t w, std::uint32_t h) {
      ffx::NativeImage im; im.image = tool::rhi::vulkanImage(dev, t); im.width = w; im.height = h; im.vkFormat = tool::rhi::vulkanFormat(dev, t); return im;
    };
    ffx::UpscalerConfig c;
    c.color = img(f.color, f.renderW, f.renderH); c.depth = img(f.depth, f.renderW, f.renderH);
    c.motionVectors = img(f.motion, f.renderW, f.renderH); c.output = img(f.output, f.outW, f.outH);
    if (!c.color.image || !c.depth.image || !c.motionVectors.image || !c.output.image) return false;
    if (!(tool::rhi::vulkanTransition(dev, f.color, kShaderRead) && tool::rhi::vulkanTransition(dev, f.depth, kShaderRead) &&
          tool::rhi::vulkanTransition(dev, f.motion, kShaderRead) && tool::rhi::vulkanTransition(dev, f.output, kGeneral))) return false;
    c.commandBuffer = tool::rhi::vulkanCommandBuffer(dev);   // envia o pendente e entrega um command buffer limpo
    c.renderWidth = f.renderW; c.renderHeight = f.renderH; c.outputWidth = f.outW; c.outputHeight = f.outH;
    c.jitterX = f.jitterX; c.jitterY = f.jitterY;
    c.motionScaleX = static_cast<float>(f.renderW); c.motionScaleY = static_cast<float>(f.renderH);   // velocidade em UV
    c.deltaTimeMs = f.deltaMs; c.cameraNear = f.nearZ; c.cameraFar = f.farZ; c.cameraFovY = f.fovY;
    c.reset = f.reset || recreated;
    const std::uint32_t code = c.commandBuffer ? ffx::dispatchUpscale(c) : 0xFFFFFFFFu;
    // O Diligent nao viu o que o FFX gravou: anota os layouts finais, envia o command buffer e invalida o cache de estado.
    tool::rhi::vulkanAfterExternal(dev, f.color, kShaderRead); tool::rhi::vulkanAfterExternal(dev, f.depth, kShaderRead);
    tool::rhi::vulkanAfterExternal(dev, f.motion, kShaderRead); tool::rhi::vulkanAfterExternal(dev, f.output, kGeneral);
    tool::rhi::vulkanEndExternal(dev);
    return code == 0;
  }

  // Backend entregue ao GpuRenderer: despacho so se o FSR 4 esta pronto neste dispositivo; vazio caso contrario.
  tool::GpuRenderer::Fsr4Backend backend(tool::rhi::IDevice& dev) const {
    tool::GpuRenderer::Fsr4Backend b;
    if (!fsr4Ready() || dev.backend() != tool::rhi::Backend::Vulkan) return b;
    tool::rhi::IDevice* d = &dev;
    b.dispatch = [d](const tool::GpuRenderer::Fsr4Frame& f) { return upscale(*d, f); };
    b.phaseCount = [](std::uint32_t rw, std::uint32_t ow) { int n = 0; return tool::fidelityfx::queryJitterPhaseCount(rw, ow, n) ? n : 0; };
    return b;
  }
#endif

  // Devolve a memoria do contexto (cerca de 1 GB) quando o FSR 4 nao esta em uso. Repassa `on`.
  bool want(bool on) {
#if defined(TOOL_EDITOR_GPU)
    if (!on) tool::fidelityfx::releaseContext();
#endif
    return on;
  }

  // Derruba o contexto FSR. Deve acontecer antes do dispositivo (o contexto usa o VkDevice).
  void release() {
#if defined(TOOL_EDITOR_GPU)
    tool::fidelityfx::shutdown();
#endif
  }

  // true se esta GPU tem FSR 4 (consulta real do driver).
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
