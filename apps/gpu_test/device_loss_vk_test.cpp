// Perda de dispositivo no Vulkan sem tocar na GPU: o Vulkan nao tem um RemoveDevice, entao o teste troca o ponteiro global do
// volk (usado pelo DiligentCore) por um que devolve VK_ERROR_DEVICE_LOST. O erro passa pelo mesmo caminho do driver
// (patch: SetDeviceLost -> GetDeviceStatus -> isLost -> TOOL-E155) e nada e enviado a GPU, sem risco de TDR.
#include "tool/rhi/diligent_device.hpp"
#include <volk.h>
#include <cstdio>
#include <string>

using namespace tool;

namespace {
int failures = 0;
int injected = 0;
void check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHA", what);
  if (!ok) ++failures;
}
void frame(rhi::IDevice& dev) { dev.beginFrame(); dev.endFrame(); }
VKAPI_ATTR VkResult VKAPI_CALL lostSubmit(VkQueue, uint32_t, const VkSubmitInfo*, VkFence) {
  ++injected;
  return VK_ERROR_DEVICE_LOST;
}
} // namespace

int main() {
  rhi::DeviceInfo info;
  info.backend = rhi::Backend::Vulkan; info.width = 64; info.height = 64;
  std::string err;
  auto dev = rhi::createDiligentDevice(info, &err);
  if (!dev) { std::fprintf(stderr, "FALHA ao criar Vulkan: %s\n", err.c_str()); return 1; }
  for (int i = 0; i < 4; ++i) frame(*dev);
  check(!dev->isLost(), "dispositivo novo esta saudavel");

  const PFN_vkQueueSubmit real = vkQueueSubmit;
  vkQueueSubmit = lostSubmit;
  for (int i = 0; i < 4; ++i) frame(*dev);
  check(injected > 0, "o DiligentCore chamou o envio interceptado");
  check(dev->isLost(), "a perda e percebida");
  for (int i = 0; i < 4; ++i) frame(*dev);   // trava = TIMEOUT do ctest
  dev.reset();
  check(true, "quadros depois da perda e destruicao terminam");
  vkQueueSubmit = real;

  dev = rhi::createDiligentDevice(info, &err);
  check(dev != nullptr, "um dispositivo novo pode ser criado");
  if (dev) { for (int i = 0; i < 4; ++i) frame(*dev); check(!dev->isLost(), "o dispositivo novo desenha"); }
  return failures ? 1 : 0;
}
