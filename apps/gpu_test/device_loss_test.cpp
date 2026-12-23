// Provoca a perda real de um dispositivo D3D12 e confere o contrato de IDevice::isLost: a perda e percebida, o quadro seguinte
// nao trava (o TIMEOUT do ctest pega a trava), a destruicao termina e um dispositivo novo funciona.
#include "tool/rhi/diligent_device.hpp"
#include <d3d12.h>
#include <cstdio>
#include <string>

using namespace tool;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHA", what);
  if (!ok) ++failures;
}
void frame(rhi::IDevice& dev) { dev.beginFrame(); dev.endFrame(); }
} // namespace

int main() {
  rhi::DeviceInfo info;
  info.backend = rhi::Backend::D3D12; info.width = 64; info.height = 64;
  std::string err;
  auto dev = rhi::createDiligentDevice(info, &err);
  if (!dev) { std::fprintf(stderr, "FALHA ao criar D3D12: %s\n", err.c_str()); return 1; }
  for (int i = 0; i < 4; ++i) frame(*dev);
  check(!dev->isLost(), "dispositivo novo esta saudavel");

  ID3D12Device5* d5 = nullptr;
  static_cast<ID3D12Device*>(rhi::d3d12Device(*dev))->QueryInterface(IID_PPV_ARGS(&d5));
  if (!d5) { std::fprintf(stderr, "FALHA: ID3D12Device5 indisponivel\n"); return 1; }
  d5->RemoveDevice();
  d5->Release();
  check(dev->isLost(), "a perda e percebida");
  for (int i = 0; i < 4; ++i) frame(*dev);
  dev.reset();
  check(true, "quadros depois da perda e destruicao terminam");

  dev = rhi::createDiligentDevice(info, &err);
  check(dev != nullptr, "um dispositivo novo pode ser criado");
  if (dev) { for (int i = 0; i < 4; ++i) frame(*dev); check(!dev->isLost(), "o dispositivo novo desenha"); }
  return failures ? 1 : 0;
}
