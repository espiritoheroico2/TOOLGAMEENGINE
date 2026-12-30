// Helpers comuns dos autotestes para criar dispositivos RHI/FSR sem Diligent.
#pragma once

#include "fsr_support.hpp"
#include "tool/render/gpu_renderer.hpp"
#include "tool/rhi/rhi.hpp"

#ifdef TOOL_EDITOR_GPU
#include "tool/fidelityfx/fidelityfx.hpp"
#include "tool/rhi/diligent_device.hpp"
#endif

#include <cstdio>
#include <memory>
#include <string>

namespace editor {

inline std::unique_ptr<tool::rhi::IDevice> createSelftestGpuDevice(
    const tool::rhi::DeviceInfo& di,
    const char* skipLabel = nullptr,
    std::string* err = nullptr) {
#ifdef TOOL_EDITOR_GPU
  (void)skipLabel;
  return tool::rhi::createDiligentDevice(di, err);
#else
  (void)di;
  (void)err;
  if (skipLabel) std::printf("  skip: %s (build sem Diligent)\n", skipLabel);
  return nullptr;
#endif
}

inline std::unique_ptr<LightPrism::IGraphicsDevice> createSelftestLightPrismDevice(
    tool::rhi::IDevice& dev) {
#ifdef TOOL_EDITOR_GPU
  return tool::rhi::createLightPrismDevice(dev);
#else
  (void)dev;
  return nullptr;
#endif
}

inline bool selftestFidelityFxHasContext() {
#ifdef TOOL_EDITOR_GPU
  return tool::fidelityfx::hasContext();
#else
  return false;
#endif
}

inline tool::GpuRenderer::Fsr4Backend selftestFsr4Backend(
    const FsrSupport& fs,
    tool::rhi::IDevice& dev) {
#ifdef TOOL_EDITOR_GPU
  return fs.backend(dev);
#else
  (void)fs;
  (void)dev;
  return {};
#endif
}

} // namespace editor
