// Teste de determinismo da vista Scene na GPU (BUG-384): renderiza a mesma cena N vezes
// recriando o GpuRenderer e compara o readback de cada execucao com a primeira, byte a byte (tolerancia 0),
// reportando o primeiro pixel diferente. Prova so que as N execucoes (padrao 20) saem iguais no backend dado.
// Nao cobre toda ordenacao por ponteiro: a chave de malha tem teste proprio (tests/test_instance_batch.cpp).
// Uso: scene_determinism_gpu_test <vulkan|d3d12|opengl> [N=20] [W=1280] [H=720]
#include "tool/render/gpu_renderer.hpp"
#include "tool/rhi/diligent_device.hpp"

#include "LightPrism/Backends/DiligentDevice.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace tool;

namespace {

constexpr int kDefaultRuns = 20;
constexpr u32 kDefaultW = 1280;
constexpr u32 kDefaultH = 720;
constexpr int kFramesPerRun = 3;

struct PixelDiff {
  size_t diffPixels = 0;
  size_t diffBytes = 0;
  u32 firstX = 0;
  u32 firstY = 0;
  std::array<u8, 4> a{};
  std::array<u8, 4> b{};
};

PixelDiff compareExact(const std::vector<u8>& a, const std::vector<u8>& b, u32 w, u32 h) {
  PixelDiff d{};
  const size_t pixels = static_cast<size_t>(w) * h;
  if (a.size() != pixels * 4u || b.size() != pixels * 4u) {
    d.diffPixels = pixels;
    d.diffBytes = pixels * 4u;
    return d;
  }
  for (size_t i = 0; i < pixels; ++i) {
    const size_t o = i * 4u;
    size_t chDiff = 0;
    for (size_t c = 0; c < 4u; ++c) chDiff += (a[o + c] != b[o + c]) ? 1u : 0u;
    if (chDiff > 0) {
      if (d.diffPixels == 0) {
        d.firstX = static_cast<u32>(i % w);
        d.firstY = static_cast<u32>(i / w);
        d.a = {a[o], a[o + 1], a[o + 2], a[o + 3]};
        d.b = {b[o], b[o + 1], b[o + 2], b[o + 3]};
      }
      ++d.diffPixels;
      d.diffBytes += chDiff;
    }
  }
  return d;
}

struct SceneMeshes {
  // Malhas alocadas no heap a cada execucao para exercitar ordenacao independente de endereco (ASLR).
  std::vector<std::unique_ptr<u8[]>> heapJitter;
  std::unique_ptr<Mesh> ground;
  std::unique_ptr<Mesh> cubeA;
  std::unique_ptr<Mesh> cubeB;
  std::unique_ptr<Mesh> sphere;
  std::unique_ptr<Mesh> panel;
};

SceneMeshes makeMeshes(int runIndex) {
  SceneMeshes s;
  // Desloca enderecos no heap entre execucoes para detectar qualquer ordenacao por ponteiro.
  for (int k = 0; k < (runIndex % 7) + 1; ++k) {
    s.heapJitter.push_back(std::make_unique<u8[]>(static_cast<size_t>((k + 1) * 193)));
  }
  if ((runIndex & 1) == 0) {
    s.ground = std::make_unique<Mesh>(Mesh::plane(6.f));
    s.cubeA = std::make_unique<Mesh>(Mesh::cube(0.5f));
    s.cubeB = std::make_unique<Mesh>(Mesh::cube(0.5f));
    s.sphere = std::make_unique<Mesh>(Mesh::sphere(0.55f));
    s.panel = std::make_unique<Mesh>(Mesh::plane(1.2f));
  } else {
    s.panel = std::make_unique<Mesh>(Mesh::plane(1.2f));
    s.sphere = std::make_unique<Mesh>(Mesh::sphere(0.55f));
    s.cubeB = std::make_unique<Mesh>(Mesh::cube(0.5f));
    s.cubeA = std::make_unique<Mesh>(Mesh::cube(0.5f));
    s.ground = std::make_unique<Mesh>(Mesh::plane(6.f));
  }
  return s;
}

LightingSettings makeLightingSettings() {
  LightingSettings s;
  s.shadows = true;
  s.ssao = true;
  s.aoMethod = 0;
  s.bloom = true;
  s.bloomStrength = 0.5f;
  s.volumetric = true;
  s.vol.intensity = 0.6f;
  s.vol.density = 0.03f;
  // Velocidades > 0 provam que o relogio fixo elimina o desvio de steady_clock entre quadros.
  s.volDust = 0.45f;
  s.volDustSpeed = 1.0f;
  s.volMotes = true;
  s.volMotesSpeed = 0.5f;
  return s;
}

void buildSky(std::array<Texture, 6>& side, SkyboxDraw& sky) {
  for (u32 i = 0; i < 6; ++i) {
    side[i].w = side[i].h = 2;
    side[i].id = 8100u + i;
    side[i].rgba.clear();
    for (u32 p = 0; p < 4; ++p)
      for (u32 k = 0; k < 4; ++k)
        side[i].rgba.push_back(k == 3 ? 255 : static_cast<u8>(45 + 32 * ((i + p + 2 * k) % 6)));
    sky.faces[i] = &side[i];
  }
}

void drawSceneMeshes(GpuRenderer& gpu, const SceneMeshes& m, const SkyboxDraw& sky) {
  const Material groundMat{{0.65f, 0.65f, 0.68f}, 0.85f, 0.f, true, true};
  const Material redMat{{0.85f, 0.28f, 0.2f}, 0.5f, 0.05f, true, true};
  const Material blueMat{{0.25f, 0.55f, 0.9f}, 0.35f, 0.1f, true, true};
  Material emMat{{0.08f, 0.08f, 0.08f}, 0.8f, 0.f, true, true};
  emMat.emissive = {2.5f, 1.2f, 0.4f};
  Material glassMat{{0.2f, 0.6f, 0.95f}, 0.2f, 0.f, false, true};
  glassMat.opacity = 0.45f;
  Material dsMat{{0.35f, 0.75f, 0.4f}, 0.6f, 0.f, true, true};
  dsMat.doubleSided = true;

  gpu.draw(*m.ground, Mat4::identity(), groundMat);
  gpu.draw(*m.cubeA, Mat4::translation({-1.1f, 0.5f, -0.2f}) * Mat4::rotationY(0.45f), redMat);
  gpu.draw(*m.cubeA, Mat4::translation({-0.3f, 0.5f, 0.4f}) * Mat4::rotationY(-0.3f), redMat);
  gpu.draw(*m.cubeB, Mat4::translation({0.0f, 0.5f, -1.1f}), emMat);
  gpu.draw(*m.sphere, Mat4::translation({1.2f, 0.55f, -0.1f}), blueMat);
  gpu.draw(*m.panel, Mat4::translation({0.2f, 0.02f, 0.9f}), dsMat);
  gpu.draw(*m.cubeA, Mat4::translation({0.35f, 0.5f, 1.0f}), glassMat);
  if (gpu.skyboxAvailable()) (void)gpu.drawSkybox(sky);
}

bool renderOnce(rhi::IDevice& dev, u32 w, u32 h, int runIndex, std::vector<u8>& outRgba) {
  GpuRenderer gpu;
  if (!gpu.init(dev, rhi::createLightPrismDevice(dev), std::string(TOOL_SOURCE_DIR) + "/assets/shaders", w, h)) {
    std::fprintf(stderr, "FALHA: init do GpuRenderer na execucao %d\n", runIndex);
    return false;
  }
  gpu.setFixedDeltaSeconds(1.f / 60.f);
  gpu.setPersistentTime(0.f);
  gpu.resetMotionHistory();
  gpu.setMotionView(0);
  gpu.setMotionVectorsWanted(true);
  gpu.setBloom(true, 0.5f);
  gpu.setFxaa(true);

  PostFx fx;
  fx.enabled = true;
  fx.exposure = 0.15f;
  fx.vignette = 0.2f;
  fx.grain = 0.15f;
  fx.grainSize = 2;
  fx.grainSeed = 42;
  gpu.setPostFx(fx);

  Camera cam;
  cam.eye = {3.2f, 2.4f, 4.8f};
  cam.target = {0.f, 0.5f, 0.f};
  Light sun;
  sun.type = LightType::Directional;
  sun.direction = {-0.45f, -1.f, -0.35f};
  sun.intensity = 1.6f;
  sun.castShadow = true;
  Light lamp;
  lamp.type = LightType::Point;
  lamp.position = {-1.4f, 2.2f, 1.4f};
  lamp.range = 12.f;
  lamp.intensity = 6.f;
  lamp.castShadow = true;

  LightRig rig;
  rig.configure(makeLightingSettings());
  const Mat4 view = Mat4::lookAt(cam.eye, cam.target, cam.up);
  const Mat4 proj = cam.projection(static_cast<f32>(w), static_cast<f32>(h));
  rig.build({sun, lamp}, {0.15f, 0.16f, 0.2f}, cam.eye, view, proj.m[0][0], proj.m[1][1], cam.nearZ, cam.farZ);

  const SceneMeshes m = makeMeshes(runIndex);
  std::array<Texture, 6> skySide;
  SkyboxDraw sky;
  buildSky(skySide, sky);

  for (int fr = 0; fr < kFramesPerRun; ++fr) {
    // Pausa real entre quadros garante que qualquer vazamento de steady_clock mude a imagem.
    if (fr > 0) std::this_thread::sleep_for(std::chrono::milliseconds(1 + (runIndex % 3)));
    gpu.begin(cam, {0.02f, 0.025f, 0.035f}, gpu.skyboxAvailable() ? 0.f : 1.f);
    if (!gpu.setLighting(rig, view, proj, false, 0u, 0)) {
      std::fprintf(stderr, "FALHA: setLighting na execucao %d: %s\n", runIndex, gpu.lastError().c_str());
      return false;
    }
    drawSceneMeshes(gpu, m, sky);
    gpu.end();
    dev.present();
  }

  u32 rw = 0, rh = 0;
  if (!gpu.readback(outRgba, rw, rh) || rw != w || rh != h || outRgba.size() != static_cast<size_t>(w) * h * 4u) {
    std::fprintf(stderr, "FALHA: readback na execucao %d (%ux%u)\n", runIndex, rw, rh);
    return false;
  }
  return true;
}

bool setupBackend(const std::string& which, u32 w, u32 h, rhi::DeviceInfo& info, SDL_Window*& win) {
  info.width = w;
  info.height = h;
  if (which == "vulkan") info.backend = rhi::Backend::Vulkan;
  else if (which == "d3d12") info.backend = rhi::Backend::D3D12;
  else if (which == "opengl") info.backend = rhi::Backend::GLES;
  else {
    std::fprintf(stderr, "backend desconhecido: %s\n", which.c_str());
    return false;
  }
  if (info.backend == rhi::Backend::GLES) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
      std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
      return false;
    }
#if defined(_WIN32)
    win = SDL_CreateWindow("determinism", static_cast<int>(w), static_cast<int>(h), SDL_WINDOW_HIDDEN);
    if (!win) { std::fprintf(stderr, "janela: %s\n", SDL_GetError()); return false; }
    info.nativeWindow = SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    win = SDL_CreateWindow("determinism", static_cast<int>(w), static_cast<int>(h), SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL);
    if (win && !SDL_GL_CreateContext(win)) std::fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError());
    if (!win) { std::fprintf(stderr, "janela: %s\n", SDL_GetError()); return false; }
    const SDL_PropertiesID p = SDL_GetWindowProperties(win);
    info.nativeWindow = reinterpret_cast<void*>(static_cast<uintptr_t>(SDL_GetNumberProperty(p, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)));
    info.nativeDisplay = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
#endif
  }
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  const std::string which = argc > 1 ? argv[1] : "vulkan";
  const int runs = argc > 2 ? std::max(2, std::atoi(argv[2])) : kDefaultRuns;
  const u32 w = argc > 3 ? static_cast<u32>(std::max(64, std::atoi(argv[3]))) : kDefaultW;
  const u32 h = argc > 4 ? static_cast<u32>(std::max(64, std::atoi(argv[4]))) : kDefaultH;

  rhi::DeviceInfo info;
  SDL_Window* win = nullptr;
  if (!setupBackend(which, w, h, info, win)) return 2;

  std::string err;
  auto dev = rhi::createDiligentDevice(info, &err);
  if (!dev) {
    std::fprintf(stderr, "FALHA ao criar %s: %s\n", which.c_str(), err.c_str());
    if (win) { SDL_DestroyWindow(win); SDL_Quit(); }
    return 1;
  }
  std::printf("backend=%s adaptador=%s resolucao=%ux%u execucoes=%d\n",
              rhi::toString(dev->backend()), dev->deviceName().c_str(), w, h, runs);

  const size_t errBefore = debug().count(Severity::Error);
  std::vector<u8> refRgba, curRgba;
  if (!renderOnce(*dev, w, h, 0, refRgba)) {
    dev.reset();
    if (win) { SDL_DestroyWindow(win); SDL_Quit(); }
    return 1;
  }

  int failures = 0;
  for (int r = 1; r < runs; ++r) {
    if (!renderOnce(*dev, w, h, r, curRgba)) {
      ++failures;
      break;
    }
    const PixelDiff d = compareExact(refRgba, curRgba, w, h);
    if (d.diffPixels > 0) {
      ++failures;
      std::fprintf(stderr,
                   "FALHA determinismo execucao %d/%d: %zu pixel(s) / %zu byte(s) diferentes; "
                   "primeiro pixel=(%u,%u) ref=(%u,%u,%u,%u) atual=(%u,%u,%u,%u)\n",
                   r + 1, runs, d.diffPixels, d.diffBytes, d.firstX, d.firstY,
                   d.a[0], d.a[1], d.a[2], d.a[3], d.b[0], d.b[1], d.b[2], d.b[3]);
    }
  }
  if (debug().count(Severity::Error) != errBefore) {
    std::fprintf(stderr, "FALHA: o renderizador reportou %zu erro(s) durante o teste\n",
                 debug().count(Severity::Error) - errBefore);
    ++failures;
  }
  std::printf("%s: %d/%d execucoes identicas byte a byte (%ux%u, backend=%s)\n",
              failures ? "FALHA" : "OK", runs - failures, runs, w, h, which.c_str());

  dev.reset();
  if (win) { SDL_DestroyWindow(win); SDL_Quit(); }
  return failures ? 1 : 0;
}
