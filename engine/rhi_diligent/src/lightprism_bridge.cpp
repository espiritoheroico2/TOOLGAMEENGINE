// ToolEngine - ponte entre o RHI Diligent e o backend Diligent da Light Prism (third_party/LightPrism).
// Compila so com TOOL_WITH_DILIGENT. A Light Prism usa o MESMO dispositivo e o MESMO contexto imediato do RHI,
// entao as dispatches de clusters e as leituras dos shaders de iluminacao ficam em ordem na mesma fila.
#include "tool/rhi/diligent_device.hpp"

#include "LightPrism/Backends/DiligentDevice.hpp"
#include "RenderDevice.h"

#include <cstdlib>
#include <filesystem>

namespace tool::rhi {

// Cria o dispositivo da Light Prism sobre o device e o contexto Diligent de dev. Nulo se dev nao for Diligent.
std::unique_ptr<LightPrism::IGraphicsDevice> createLightPrismDevice(IDevice& dev) {
  auto* device = static_cast<Diligent::IRenderDevice*>(dev.nativeDevice());
  auto* context = static_cast<Diligent::IDeviceContext*>(dev.nativeContext());
  if (!device || !context) return nullptr; // backend sem Diligent (Null): a iluminacao GPU nao existe
  // Mesmo cache de bytecode do RHI (so D3D12/Vulkan expoem bytecode); TOOL_SHADER_CACHE=0 desliga os dois.
  LightPrism::DiligentDeviceOptions opt;
  const auto type = device->GetDeviceInfo().Type;
  const char* off = std::getenv("TOOL_SHADER_CACHE");
  if ((type == Diligent::RENDER_DEVICE_TYPE_D3D12 || type == Diligent::RENDER_DEVICE_TYPE_VULKAN) && !(off && off[0] == '0')) {
    const char* la = std::getenv("LOCALAPPDATA");
    opt.bytecodeCacheDir = ((la ? std::filesystem::path(la) / "ToolEngine" : std::filesystem::path(".")) / "shadercache" / "lightprism").string();
  }
  return LightPrism::CreateDiligentDevice(device, context, opt);
}

} // namespace tool::rhi
