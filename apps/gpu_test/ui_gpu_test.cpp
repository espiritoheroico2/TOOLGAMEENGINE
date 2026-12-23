// Interface do editor (UiGpuBackend) na GPU: muitos desenhos com textura no mesmo quadro nao podem gastar o heap de samplers
// do D3D12 (maximizar a janela o esgotava e derrubava o editor), e cada imagem usa o filtro pedido.
// Uso: ui_gpu_test <vulkan|opengl|d3d12>   (rodar na raiz do repositorio)
#include "../editor/ui_gpu_backend.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "tool/rhi/diligent_device.hpp"

#include <SDL3/SDL.h>
#include <cstdio>
#include <string>
#include <vector>

namespace SR = ToolEngine::SpriteUi::Rendering;
using namespace tool;

static void addQuad(SR::FramePacket& p, std::uint32_t slice, float x, float y, float w, float h) {
  SR::SpriteInstanceGPU i{};
  i.transformRow0[0] = w; i.transformRow0[2] = x;
  i.transformRow1[1] = h; i.transformRow1[2] = y;
  i.uvRect[2] = i.uvRect[3] = 1.f;
  for (float& c : i.tint) c = 1.f;
  i.resourceIds[0] = slice; i.resourceIds[2] = SR::NoClipIndex;
  SR::DrawBatch b{};
  b.textureSlice = slice; b.clipIndex = SR::NoClipIndex; b.materialIndex = 0;
  b.firstInstance = static_cast<std::uint32_t>(p.instances.size()); b.instanceCount = 1;
  p.batches.push_back(b);
  p.uberPrimitives.push_back(SR::MakeUIPrimitiveFromInstance(i));
  p.instances.push_back(i);
}

int main(int argc, char** argv) {
  const std::string which = argc > 1 ? argv[1] : "vulkan";
  constexpr int W = 320, H = 180;
  rhi::DeviceInfo info;
  info.width = W; info.height = H; info.srgbSwapchain = false;
  info.backend = which == "d3d12" ? rhi::Backend::D3D12 : which == "opengl" ? rhi::Backend::GLES : rhi::Backend::Vulkan;
  if (!SDL_Init(SDL_INIT_VIDEO)) { std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
  SDL_Window* win = SDL_CreateWindow("ui", W, H, SDL_WINDOW_HIDDEN);
  if (!win) { std::fprintf(stderr, "janela: %s\n", SDL_GetError()); return 1; }
  info.nativeWindow = SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
  std::string err;
  auto dev = rhi::createDiligentDevice(info, &err);
  if (!dev) { std::fprintf(stderr, "FALHA ao criar %s: %s\n", which.c_str(), err.c_str()); return 1; }

  bool ok = true;
  {
    editor::sui::UiGpuBackend ui(*dev);
    ok = ui.init() && ui.usingUberPipeline();
    const std::uint8_t redBlue[8] = {255, 0, 0, 255, 0, 0, 255, 255};
    ui.setSlice(1, 2, 1, redBlue, false);   // vizinho mais proximo
    ui.setSlice(2, 2, 1, redBlue, true);    // bilinear
    SR::FramePacket p;
    p.clipVolumes.push_back(SR::NeutralClipVolume());
    for (int i = 0; i < 600; ++i) addQuad(p, 1u + static_cast<std::uint32_t>(i % 2), static_cast<float>(i % 40) * 8.f, 60.f + static_cast<float>(i / 40) * 8.f, 6.f, 6.f);
    addQuad(p, 1, 0.f, 0.f, 64.f, 20.f);
    addQuad(p, 2, 100.f, 0.f, 64.f, 20.f);

    std::vector<u8> img; u32 w = 0, h = 0;
    for (int f = 0; f < 8 && ok; ++f) {
      dev->beginFrame();
      ui.beginFrame(W, H, W, H);
      ui.setUiMaterials({});
      ok = ui.drawPacket(p) && ui.drawCount() == 602;
      if (f == 7) ok = ok && ui.captureOffscreen(0.f, 0.f, 0.f, img, w, h);
      else ui.flush(0.f, 0.f, 0.f);
      dev->endFrame();
      ui.endFrame();
    }
    if (ok) {
      const auto px = [&](int x) { return &img[(10u * w + static_cast<u32>(x)) * 4u]; };
      const u8 *nearest = px(28), *linear = px(100 + 28);   // um pouco antes do meio: so o bilinear mistura
      std::printf("proximo=%d,%d,%d bilinear=%d,%d,%d\n", nearest[0], nearest[1], nearest[2], linear[0], linear[1], linear[2]);
      ok = nearest[0] > 250 && nearest[2] < 5 && linear[0] > 60 && linear[2] > 60;
    }
    ok = ok && debug().count(Severity::Error) == 0;
  }
  dev.reset();
  SDL_DestroyWindow(win); SDL_Quit();
  std::printf(ok ? "OK\n" : "FALHA\n");
  return ok ? 0 : 1;
}
