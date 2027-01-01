// Troca de API na janela do editor: a mesma janela do SDL passa por SDL/D3D11, OpenGL, D3D12 e Vulkan, e a TELA mostra a cor
// pedida. Ler a tela e o ponto do teste: na mesma janela, o OpenGL apresentava sem erro e a imagem antiga continuava la.
// A faixa recortada no topo e os tons medios pegam imagem de cabeca para baixo, recorte espelhado e gama aplicada duas vezes.
// Uso: window_api_switch_test [direta]   (rodar na raiz; "direta" = sem a janela filha, reproduz o defeito; 77 = tela ilegivel)
#include "../editor/present_window.hpp"
#include "../editor/ui_gpu_backend.hpp"
#include "SpriteUi/Rendering/DrawList.hpp"
#include "tool/rhi/diligent_device.hpp"
#include "tool/rhi/present_rebind.hpp"
#include <SDL3/SDL.h>
#include <cstdio>
#include <memory>
#include <string>
using namespace tool;
namespace SR = ToolEngine::SpriteUi::Rendering;
static constexpr int kStrip[3] = {64, 128, 192}, kStripH = 40;   // faixa do topo, em pixels
static SR::FramePacket strip(float w) {
  SR::FramePacket p;
  p.clipRects.push_back({0.f, 0.f, w, (float)kStripH});
  SR::ClipVolumeGPU v{}; v.rect[2] = w; v.rect[3] = (float)kStripH;
  p.clipVolumes = {SR::NeutralClipVolume(), v};
  SR::SpriteInstanceGPU i{};
  i.transformRow0[0] = w; i.transformRow1[1] = 2.f * kStripH;   // o dobro do recorte: sem ele a faixa vaza
  i.uvRect[2] = i.uvRect[3] = 1.f; i.resourceIds[0] = 1; i.resourceIds[2] = 0;
  for (float& c : i.tint) c = 1.f;
  SR::DrawBatch b{}; b.textureSlice = 1; b.clipIndex = 0; b.instanceCount = 1;
  p.batches.push_back(b); p.instances.push_back(i); p.uberPrimitives.push_back(SR::MakeUIPrimitiveFromInstance(i));
  return p;
}
static HWND hwnd(SDL_Window* w) { return (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(w), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr); }
// Pontos cobertos por outro programa: o Windows so deixa por a janela na frente quem tem o primeiro plano. Nao medidos.
static int covered = 0;
static bool foreign(POINT p) {
  DWORD pid = 0; if (HWND o = WindowFromPoint(p)) GetWindowThreadProcessId(o, &pid);
  const bool f = pid != GetCurrentProcessId(); covered += f; return f;
}
static bool shows(HWND h, int r, int g, int b, const char* what, bool top = false) {
  RECT c; GetClientRect(h, &c); bool ok = true;
  SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);   // outro programa "sempre na frente" cobria a janela
  Sleep(120);
  HDC s = GetDC(nullptr);
  const POINT at[4] = {{c.right / 2, 10}, {c.right / 2, kStripH + 20}, {c.right / 2, c.bottom / 2}, {c.right - 10, c.bottom - 10}};
  const int back[3] = {r, g, b};
  for (POINT p : at) { const int* want = top && p.y < kStripH ? kStrip : back; r = want[0]; g = want[1]; b = want[2];
    ClientToScreen(h, &p); if (foreign(p)) continue;
    COLORREF v = GetPixel(s, p.x, p.y);
    if (abs(GetRValue(v) - r) > 6 || abs(GetGValue(v) - g) > 6 || abs(GetBValue(v) - b) > 6) { std::printf("  %s: tela=%d,%d,%d pedido=%d,%d,%d\n", what, GetRValue(v), GetGValue(v), GetBValue(v), r, g, b); ok = false; } }
  ReleaseDC(nullptr, s);
  POINT m{c.right / 2, c.bottom / 2}; ClientToScreen(h, &m);
  if (HWND over = WindowFromPoint(m); over != h && !foreign(m)) {   // uma janela deste teste por cima da principal: defeito nosso
    char cls[64] = "?"; GetClassNameA(over, cls, sizeof cls);
    std::printf("  %s: o mouse nao chega na janela principal (na frente: %s, deste teste)\n", what, cls); ok = false;
  }
  return ok;
}
static bool screenReadable() {
  HDC s = GetDC(nullptr); const COLORREF v = GetPixel(s, 0, 0); ReleaseDC(nullptr, s);
  if (v == CLR_INVALID) std::printf("tela ilegivel (sessao bloqueada?): teste pulado\n");
  return v != CLR_INVALID;
}

static int finish(int bad) {
  if (!bad && covered) { std::printf("%d ponto(s) cobertos por outro programa: teste pulado, nada foi aprovado\n", covered); return 77; }
  return bad ? 1 : 0;
}

static bool swapNativeWindow(rhi::IDevice& dev, rhi::Backend b, SDL_Window* win, editor::PresentWindow& pw, editor::PresentWindow& back) {
  if (b != rhi::Backend::Vulkan) return true;
  const bool ok = rhi::rebindPresentWindow(dev, back.recreate(hwnd(win)));
  pw.destroy();
  if (!ok) std::printf("  Vulkan: rebindPresentWindow falhou\n");
  return ok;
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  const bool child = argc < 2;
  SDL_Init(SDL_INIT_VIDEO);
  SDL_Window* win = SDL_CreateWindow("janela", 480, 320, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_ALWAYS_ON_TOP);
  editor::PresentWindow pw, back; int bad = 0, size = 0;
  auto sdl = [&](const char* what) { pw.destroy(); SDL_Renderer* r = SDL_CreateRenderer(win, "direct3d11");
    if (!r) { std::printf("[FALHA] %s: %s\n", what, SDL_GetError()); ++bad; return; }
    for (int i = 0; i < 5; ++i) { SDL_PumpEvents(); SDL_SetRenderDrawColor(r, 200, 200, 0, 255); SDL_RenderClear(r); SDL_RenderPresent(r); }
    const bool ok = shows(hwnd(win), 200, 200, 0, what); bad += !ok; std::printf("[%s] %s\n", ok ? "OK" : "FALHA", what); SDL_DestroyRenderer(r); };
  if (!screenReadable()) return 77;
  sdl("SDL Direct3D 11");
  const struct { rhi::Backend b; const char* n; int c[3]; } seq[] = {
    {rhi::Backend::GLES, "OpenGL", {200, 40, 40}}, {rhi::Backend::D3D12, "D3D12", {40, 200, 40}}, {rhi::Backend::Vulkan, "Vulkan", {40, 40, 200}},
    {rhi::Backend::D3D12, "D3D12", {40, 160, 160}}, {rhi::Backend::GLES, "OpenGL", {160, 40, 160}}, {rhi::Backend::Vulkan, "Vulkan", {120, 120, 120}}};
  for (const auto& s : seq) {
    std::printf("... %s\n", s.n);
    rhi::DeviceInfo info; int w, h; SDL_GetWindowSizeInPixels(win, &w, &h);
    info.width = w; info.height = h; info.srgbSwapchain = false; info.presentToWindow = true; info.backend = s.b;
    info.nativeWindow = child ? pw.recreate(hwnd(win)) : hwnd(win);
    std::string err; auto dev = rhi::createDiligentDevice(info, &err);
    if (!dev) { std::printf("[FALHA] %s: %s\n", s.n, err.c_str()); ++bad; continue; }
    { editor::sui::UiGpuBackend ui(*dev); bool ok = ui.init(); ui.setInitialSwapchainSize(w, h);
      const std::uint8_t px[4] = {(std::uint8_t)kStrip[0], (std::uint8_t)kStrip[1], (std::uint8_t)kStrip[2], 255}; ui.setSlice(1, 1, 1, px, false);
      for (int f = 0; f < 24 && ok; ++f) {
        if (f == 8) { ++size; SDL_SetWindowSize(win, 480 + 70 * (size % 3), 320 + 50 * (size % 2)); }
        // Como no Android ao voltar do segundo plano: janela nativa nova, mesmo dispositivo e as mesmas texturas.
        if (f == 16 && child && !swapNativeWindow(*dev, s.b, win, pw, back)) { ok = false; break; }
        SDL_PumpEvents(); SDL_GetWindowSizeInPixels(win, &w, &h); pw.fit(); back.fit();
        dev->beginFrame(); ui.beginFrame(w, h, w, h); ui.setUiMaterials({}); ok = ui.drawPacket(strip((float)w)); ui.flush(s.c[0] / 255.f, s.c[1] / 255.f, s.c[2] / 255.f); dev->endFrame(); ui.endFrame();
      }
      ok = ok && shows(hwnd(win), s.c[0], s.c[1], s.c[2], s.n, true); bad += !ok; std::printf("[%s] %s %dx%d\n", ok ? "OK" : "FALHA", s.n, w, h); }
    dev.reset(); back.destroy();
  }
  sdl("SDL Direct3D 11 de volta");
  std::printf("%d falha(s), %d erro(s) da RHI\n", bad, (int)debug().count(Severity::Error));
  pw.destroy(); SDL_DestroyWindow(win); SDL_Quit();
  return finish(bad);
}
