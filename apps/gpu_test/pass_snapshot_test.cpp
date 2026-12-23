// Foto de cada efeito do GpuRenderer, para provar que tirar passes de gpu_renderer.hpp nao muda a imagem.
// Uso: pass_snapshot_test <vulkan|d3d12|opengl> <prefixo de saida> [prefixo de referencia]
// Grava <prefixo>_<caso>.ppm; com referencia, falha se algum canal diferir mais que 1/255.
#include "tool/render/gpu_renderer.hpp"
#include "tool/rhi/diligent_device.hpp"

#include "LightPrism/Backends/DiligentDevice.hpp"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace tool;

namespace {

constexpr u32 kW = 320, kH = 180;
constexpr int kFrames = 8;            // fixo: efeitos com historia param sempre no mesmo quadro
constexpr int kMaxDiff = 1;           // tolerancia por canal (1/255)
constexpr size_t kMinChanged = 20;    // menos que isso nao prova que o efeito rodou

struct Image { std::vector<u8> rgb; u32 w = 0, h = 0; };

bool writePpm(const std::string& path, const Image& img) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  std::fprintf(f, "P6\n%u %u\n255\n", img.w, img.h);
  const bool ok = std::fwrite(img.rgb.data(), 1, img.rgb.size(), f) == img.rgb.size();
  return std::fclose(f) == 0 && ok;
}

bool readPpm(const std::string& path, Image& img) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  unsigned w = 0, h = 0, maxv = 0;
  bool ok = std::fscanf(f, "P6 %u %u %u", &w, &h, &maxv) == 3 && maxv == 255 && w && h && w <= 4096 && h <= 4096 && std::fgetc(f) != EOF;
  if (ok) {
    img.w = w; img.h = h; img.rgb.resize(static_cast<size_t>(w) * h * 3);
    ok = std::fread(img.rgb.data(), 1, img.rgb.size(), f) == img.rgb.size();
  }
  std::fclose(f);
  return ok;
}

struct Diff { int max = 0; size_t pixels = 0; };   // pixels = quantos passam de kMaxDiff
Diff compare(const Image& a, const Image& b) {
  if (a.w != b.w || a.h != b.h) return {255, static_cast<size_t>(a.w) * a.h};
  Diff d;
  for (size_t i = 0; i < a.rgb.size(); i += 3) {
    int m = 0;
    for (size_t c = 0; c < 3; ++c) m = std::max(m, std::abs(int(a.rgb[i + c]) - int(b.rgb[i + c])));
    d.max = std::max(d.max, m);
    d.pixels += m > kMaxDiff;
  }
  return d;
}

enum class Ao { Off, Ssao, Gtao };
struct Case {
  const char* name;
  const char* versus = "base";          // a imagem que este caso tem de mudar
  bool bloom = false, glow = false, volumetric = false, fxaa = false, ssr = false, sss = false, fsr = false;
  Ao ao = Ao::Off;
  PostFx fx{};
};

PostFx post(void (*edit)(PostFx&)) { PostFx f; f.enabled = true; edit(f); return f; }

std::vector<Case> cases() {
  auto one = [](const char* n, auto edit) { Case c{n}; edit(c); return c; };
  return {
      {"base"},
      one("bloom", [](Case& c) { c.bloom = true; }),
      one("bloom_particulas", [](Case& c) { c.bloom = c.glow = true; c.versus = "bloom"; }),
      one("volumetrico", [](Case& c) { c.volumetric = true; }),
      one("fxaa", [](Case& c) { c.fxaa = true; }),
      one("post_exposicao_contraste", [](Case& c) { c.fx = post([](PostFx& f) { f.exposure = 0.5f; f.contrast = 1.3f; }); }),
      one("post_saturacao_tint", [](Case& c) { c.fx = post([](PostFx& f) { f.saturation = 1.6f; f.tint[0] = 1.f; f.tint[1] = 0.6f; f.tint[2] = 0.4f; f.tintStrength = 0.5f; }); }),
      one("post_vinheta", [](Case& c) { c.fx = post([](PostFx& f) { f.vignette = 0.8f; f.vignetteSize = 0.4f; }); }),
      one("post_nitidez", [](Case& c) { c.fx = post([](PostFx& f) { f.sharpen = 0.8f; }); }),
      one("post_aberracao", [](Case& c) { c.fx = post([](PostFx& f) { f.chromatic = 1.f; f.chromaticOffset = 8.f; }); }),
      one("post_granulado", [](Case& c) { c.fx = post([](PostFx& f) { f.grain = 0.6f; f.grainSize = 2; f.grainSeed = 1234; }); }),
      one("post_filtro", [](Case& c) { c.fx = post([](PostFx& f) { f.filterColor[0] = 0.3f; f.filterColor[1] = 0.8f; f.filterStrength = 0.8f; }); }),
      one("post_preto_branco", [](Case& c) { c.fx = post([](PostFx& f) { f.bw = 1.f; }); }),
      one("post_mira", [](Case& c) { c.fx = post([](PostFx& f) { f.crossStyle = 4; f.crossSize = 16.f; f.crossColor[2] = 0.f; }); }),
      one("ssao", [](Case& c) { c.ao = Ao::Ssao; }),
      one("gtao", [](Case& c) { c.ao = Ao::Gtao; }),
      one("ssr", [](Case& c) { c.ssr = true; }),
      one("sss", [](Case& c) { c.sss = true; }),
      one("fsr1", [](Case& c) { c.fsr = true; }),
      one("tudo", [](Case& c) {
        c.bloom = c.glow = c.volumetric = c.fxaa = c.ssr = c.sss = c.fsr = true; c.ao = Ao::Gtao;
        c.fx = post([](PostFx& f) { f.exposure = -0.2f; f.contrast = 1.15f; f.saturation = 1.3f; f.vignette = 0.5f; f.sharpen = 0.4f; f.chromatic = 0.5f;
                                    f.grain = 0.2f; f.grainSeed = 7; f.filterColor[2] = 0.6f; f.filterStrength = 0.3f; f.bw = 0.2f; f.crossStyle = 1; });
      }),
  };
}

// Cena fixa. Um renderer novo por caso: nada de um efeito (alvo, historia, fase) sobra para o proximo.
// Devolve "" se rodou, "nao suportado ..." se a API nao tem o efeito, ou "FALHA ...".
std::string shoot(rhi::IDevice& dev, Case c, Image& out) {
  GpuRenderer gpu;
  if (!gpu.init(dev, rhi::createLightPrismDevice(dev), std::string(TOOL_SOURCE_DIR) + "/assets/shaders", kW, kH)) return "FALHA: init do renderizador";
  if (!gpu.particlesAvailable()) return "nao suportado (particulas, parte da cena base)";
  std::string dropped;
  if (std::string(c.name) == "tudo") {   // sem o que a API nao tem, ainda vale a foto do resto junto
    if (c.sss && !gpu.sssAvailable()) { c.sss = false; dropped += " sss"; }
    if (c.fsr && !gpu.fsr1Available()) { c.fsr = false; dropped += " fsr1"; }
    if (!gpu.gtaoAvailable()) { c.ao = Ao::Ssao; dropped += " gtao(usa ssao)"; }
    if (!dropped.empty()) std::printf("tudo: nao suportado nesta API:%s\n", dropped.c_str());
  }
  if (c.ao == Ao::Gtao && !gpu.gtaoAvailable()) return "nao suportado (gtao)";
  if (c.sss && !gpu.sssAvailable()) return "nao suportado (sss)";
  if (c.fxaa && !gpu.fxaaReady()) return "nao suportado (fxaa)";
  if (c.fx.active() && !gpu.postFxReady()) return "nao suportado (postfx)";
  if (c.fsr && !gpu.fsr1Available()) return "nao suportado (fsr1)";
  if (c.ssr && debug().hasCode("TOOL-W150")) return "nao suportado (ssr)";

  Camera cam; cam.eye = {3.f, 2.4f, 4.6f}; cam.target = {0, 0.3f, 0};
  Light sun; sun.type = LightType::Directional; sun.direction = {-0.5f, -1.f, -0.4f}; sun.intensity = 1.2f; sun.castShadow = true;
  Light lamp; lamp.type = LightType::Point; lamp.position = {-1.5f, 2.2f, 1.5f}; lamp.range = 10.f; lamp.intensity = 4.f;

  LightingSettings s;
  s.rayTracing = false;
  s.ssao = c.ao != Ao::Off; s.aoMethod = c.ao == Ao::Ssao ? 1 : 0; s.ssaoRadius = 0.8f; s.ssaoPower = 2.f;
  s.ssr = c.ssr;
  s.volumetric = c.volumetric; s.vol.intensity = 0.6f; s.vol.density = 0.03f;
  // velocidade 0: a fase da poeira avanca pelo relogio; parada, o shader recebe sempre o mesmo tempo
  s.volDust = 0.5f; s.volDustSpeed = 0.f; s.volMotes = true; s.volMotesSpeed = 0.f;
  LightRig rig; rig.configure(s);
  const Mat4 view = Mat4::lookAt(cam.eye, cam.target, cam.up), proj = cam.projection(static_cast<f32>(kW), static_cast<f32>(kH));
  rig.build({sun, lamp}, {0.2f, 0.2f, 0.25f}, cam.eye, view, proj.m[0][0], proj.m[1][1], cam.nearZ, cam.farZ);

  const Mesh ground = Mesh::plane(5.f), mirror = Mesh::plane(1.4f), cube = Mesh::cube(0.5f), sphere = Mesh::sphere(0.6f);
  const Material groundMat{{0.7f, 0.7f, 0.7f}, 0.9f, 0.f}, mirrorMat{{0.9f, 0.9f, 0.95f}, 0.05f, 1.f};
  const Material cubeMat{{0.9f, 0.3f, 0.2f}, 0.6f, 0.f}, ballMat{{0.85f, 0.6f, 0.45f}, 0.4f, 0.f};
  Material emMat{{0.05f, 0.05f, 0.05f}, 0.9f, 0.f}; emMat.emissive = Vec3{3.f, 1.4f, 0.3f};
  Material glass{{0.2f, 0.5f, 1.f}, 0.2f, 0.f}; glass.opacity = 0.45f;
  const Mat4 cubeW = Mat4::translation({-1.4f, 0.5f, -0.2f}) * Mat4::rotationY(0.5f), ballW = Mat4::translation({1.4f, 0.6f, -0.2f});

  // Particulas em grade fixa: tres lotes (alfa, aditivo, brilho), um de cada lado.
  std::vector<ParticleQuadGPU> parts[3];
  const Vec3 origin[3] = {{-1.6f, 1.3f, 0.6f}, {-0.2f, 1.5f, 0.2f}, {0.9f, 1.3f, 0.9f}};
  const u32 color[3] = {0xB040E060u, 0xFF2060C0u, 0xFFE0A030u};   // 0xAABBGGRR
  for (int k = 0; k < 3; ++k)
    for (int i = 0; i < 9; ++i)
      parts[k].push_back({{origin[k].x + 0.17f * static_cast<f32>(i % 3), origin[k].y + 0.17f * static_cast<f32>(i / 3), origin[k].z}, 0.14f, 0.3f * static_cast<f32>(i), color[k], 0, 0.f});

  const u32 outW = c.fsr ? 480u : kW, outH = c.fsr ? 270u : kH;
  for (int fr = 0; fr < kFrames; ++fr) {
    gpu.setBloom(c.bloom, 0.75f, 0.8f);
    gpu.setFxaa(c.fxaa);
    gpu.setPostFx(c.fx);
    if (c.fsr) gpu.setFsr1(true, 0.8f, outW, outH);
    gpu.begin(cam, {0.02f, 0.025f, 0.035f});
    if (!gpu.setLighting(rig, view, proj)) return "FALHA: luz: " + gpu.lastError();
    gpu.draw(ground, Mat4{}, groundMat);
    gpu.draw(mirror, Mat4::translation({0, 0.01f, 0.6f}), mirrorMat);
    gpu.draw(cube, cubeW, cubeMat);
    gpu.draw(cube, Mat4::translation({0, 0.5f, -1.2f}), emMat);
    gpu.draw(sphere, ballW, ballMat);
    gpu.draw(cube, Mat4::translation({0.3f, 0.5f, 1.1f}), glass);
    if (c.sss) { gpu.drawSssMask(sphere, ballW, {1.f, 0.35f, 0.2f}, 0.3f); gpu.drawSssMask(ground, Mat4{}, {1.f, 0.35f, 0.2f}, 0.3f); }
    // emissive do lote de brilho so entra no halo do bloom; sem glow a base fica igual
    for (u32 k = 0; k < 3; ++k) gpu.drawParticles({parts[k].data(), static_cast<u32>(parts[k].size()), k, k == 2 && c.glow ? 16.f : 0.f, k == 0 ? 0.3f : 0.f, false});
    gpu.end();
    dev.present();
  }
  if (c.volumetric && !gpu.volumetricActive()) return debug().hasCode("TOOL-W154") ? "nao suportado (volumetrico)" : "FALHA: volumetrico nao ativou";
  if (gpu.particlesDrawn() != 27u) return "FALHA: particulas nao desenhadas";

  std::vector<u8> rgba;
  if (!gpu.readback(rgba, out.w, out.h) || out.w != outW || out.h != outH || rgba.size() != static_cast<size_t>(outW) * outH * 4) return "FALHA: readback";
  out.rgb.resize(static_cast<size_t>(out.w) * out.h * 3);
  for (size_t i = 0; i < static_cast<size_t>(out.w) * out.h; ++i)
    for (size_t k = 0; k < 3; ++k) out.rgb[i * 3 + k] = rgba[i * 4 + k];
  return {};
}

} // namespace

int main(int argc, char** argv) {
  if (argc < 3) { std::fprintf(stderr, "uso: pass_snapshot_test <vulkan|d3d12|opengl> <prefixo de saida> [prefixo de referencia]\n"); return 2; }
  const std::string which = argv[1], outPrefix = argv[2], refPrefix = argc > 3 ? argv[3] : "";
  if (!refPrefix.empty() && refPrefix == outPrefix) { std::fprintf(stderr, "saida e referencia iguais: a comparacao nao provaria nada\n"); return 2; }
  rhi::DeviceInfo info;
  info.width = kW; info.height = kH;
  if (which == "vulkan") info.backend = rhi::Backend::Vulkan;
  else if (which == "d3d12") info.backend = rhi::Backend::D3D12;
  else if (which == "opengl") info.backend = rhi::Backend::GLES;
  else { std::fprintf(stderr, "backend desconhecido: %s\n", which.c_str()); return 2; }

  SDL_Window* win = nullptr;
  if (info.backend == rhi::Backend::GLES) {   // OpenGL precisa de uma janela (oculta) para o contexto
#if defined(_WIN32)
    if (SDL_Init(SDL_INIT_VIDEO)) win = SDL_CreateWindow("snapshot", kW, kH, SDL_WINDOW_HIDDEN);
    if (!win) { std::fprintf(stderr, "janela: %s\n", SDL_GetError()); return 1; }
    info.nativeWindow = SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#else
    std::fprintf(stderr, "opengl: nao suportado fora do Windows nesta ferramenta\n"); return 1;
#endif
  }
  std::string err;
  auto dev = rhi::createDiligentDevice(info, &err);
  if (!dev) { std::fprintf(stderr, "FALHA ao criar %s: %s\n", which.c_str(), err.c_str()); return 1; }
  std::printf("backend=%s adaptador=%s\n", rhi::toString(dev->backend()), dev->deviceName().c_str());

  std::vector<std::pair<std::string, Image>> done;
  int failures = 0, unsupported = 0;
  for (const Case& c : cases()) {
    Image img, ref;
    const size_t errors = debug().count(Severity::Error);
    std::string why = shoot(*dev, c, img);
    if (why.empty() && debug().count(Severity::Error) != errors) why = "FALHA: o renderizador reportou erro";
    const std::string refPath = refPrefix + "_" + c.name + ".ppm";
    const bool hasRef = !refPrefix.empty() && readPpm(refPath, ref);
    if (!why.empty()) {
      // um efeito que a referencia tinha e sumiu nao pode passar como "nao suportado"
      if (hasRef) why = "FALHA: a referencia tem a imagem e agora: " + why;
      const bool fail = why.rfind("FALHA", 0) == 0;
      failures += fail; unsupported += !fail;
      std::printf("%-26s %s\n", c.name, why.c_str());
      std::fflush(stdout);
      continue;
    }
    std::string line;
    bool ok = writePpm(outPrefix + "_" + c.name + ".ppm", img);
    if (!ok) line = " FALHA: nao gravou o PPM";
    if (std::string(c.name) != "base") {
      const Image* other = nullptr;
      for (auto& [n, i] : done) if (n == c.versus) other = &i;
      const Diff d = other ? compare(img, *other) : Diff{};
      line += " muda " + std::to_string(d.pixels) + " px de " + c.versus + " (max " + std::to_string(d.max) + ")";
      if (!other || d.pixels < kMinChanged) { ok = false; line += " FALHA: o efeito nao mudou a imagem"; }
    }
    if (!refPrefix.empty()) {
      if (!hasRef) { ok = false; line += " | FALHA: sem referencia " + refPath; }
      else {
        const Diff d = compare(img, ref);
        line += " | ref: max " + std::to_string(d.max) + ", " + std::to_string(d.pixels) + " px acima";
        if (d.max > kMaxDiff) { ok = false; line += " FALHA: diferente da referencia"; }
      }
    }
    failures += !ok;
    std::printf("%-26s %s%s\n", c.name, ok ? "ok" : "FALHA", line.c_str());
    std::fflush(stdout);
    done.emplace_back(c.name, std::move(img));
  }
  std::printf("%s: %d falha(s), %zu imagem(ns), %d nao suportado(s)\n", failures ? "FALHA" : "OK", failures, done.size(), unsupported);
  dev.reset();
  if (win) { SDL_DestroyWindow(win); SDL_Quit(); }
  return failures ? 1 : 0;
}
