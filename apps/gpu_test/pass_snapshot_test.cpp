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
  // Passes que ainda moram no renderizador (plano 03, etapa 1): cada um tem foto antes de sair de la.
  bool sunShadow = true, lampShadow = false, shadowCache = false, mirror = false, sky = false, deferred = false, resize = false;
  bool horizon = false;                 // camera mais alta: sem isto o chao cobre a tela e o ceu nao aparece na foto
  bool probes = false;
  enum class Motion { Off, Still, Object, Camera } motion = Motion::Off;   // a foto e a velocidade, nao a cor
  bool rtSun = false, rtRefl = false, rtGi = false, rtAo = false, rtLamp = false, temporal = false;
  int rtBackend = 2, rtScale = 0;       // 1 = BVH da Light Prism, 2 = DXR/RayQuery, 3 = hibrido
  bool same = false;                    // true = tem de sair IGUAL a `versus` (cache e volta de tamanho nao mudam a imagem)
  bool rt() const { return rtSun || rtRefl || rtGi || rtAo || rtLamp; }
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
      one("post_correcao_de_cor", [](Case& c) { c.fx = post([](PostFx& f) { f.grade.temperature = 0.6f; f.grade.lift[2] = 0.1f; f.grade.gamma[1] = 1.4f; }); }),
      one("post_preto_branco", [](Case& c) { c.fx = post([](PostFx& f) { f.bw = 1.f; }); }),
      one("post_mira", [](Case& c) { c.fx = post([](PostFx& f) { f.crossStyle = 4; f.crossSize = 16.f; f.crossColor[2] = 0.f; }); }),
      one("ssao", [](Case& c) { c.ao = Ao::Ssao; }),
      one("gtao", [](Case& c) { c.ao = Ao::Gtao; }),
      one("ssr", [](Case& c) { c.ssr = true; }),
      one("sss", [](Case& c) { c.sss = true; }),
      one("fsr1", [](Case& c) { c.fsr = true; }),
      one("sem_sombra_do_sol", [](Case& c) { c.sunShadow = false; }),
      one("sombra_pontual", [](Case& c) { c.lampShadow = true; }),
      one("sombras_do_cache", [](Case& c) { c.lampShadow = c.shadowCache = true; c.versus = "sombra_pontual"; c.same = true; }),
      one("espelho", [](Case& c) { c.mirror = true; }),
      one("horizonte", [](Case& c) { c.horizon = true; }),
      one("ceu", [](Case& c) { c.horizon = c.sky = true; c.versus = "horizonte"; }),
      one("diferido", [](Case& c) { c.deferred = true; c.same = true; }),   // o outro caminho tem de dar a mesma imagem
      one("tamanho_vai_e_volta", [](Case& c) { c.resize = true; c.same = true; }),
      one("velocidade_parada", [](Case& c) { c.motion = Case::Motion::Still; }),
      one("velocidade_objeto", [](Case& c) { c.motion = Case::Motion::Object; c.versus = "velocidade_parada"; }),
      one("velocidade_camera", [](Case& c) { c.motion = Case::Motion::Camera; c.versus = "velocidade_parada"; }),
      one("sondas_gi", [](Case& c) { c.probes = true; }),
      one("rt_sol", [](Case& c) { c.rtSun = true; c.versus = "sem_sombra_do_sol"; }),
      one("rt_reflexo", [](Case& c) { c.rtRefl = true; }),
      one("rt_gi", [](Case& c) { c.rtGi = true; }),
      one("rt_ao", [](Case& c) { c.rtAo = true; }),
      one("rt_luz_local", [](Case& c) { c.rtLamp = true; }),
      one("rt_junto_meia_temporal", [](Case& c) { c.rtSun = c.rtRefl = c.rtGi = c.rtAo = c.temporal = true; c.rtScale = 1; }),
      one("lp_reflexo", [](Case& c) { c.rtRefl = true; c.rtBackend = 1; }),
      one("lp_gi", [](Case& c) { c.rtGi = true; c.rtBackend = 1; }),
      one("lp_ao", [](Case& c) { c.rtAo = true; c.rtBackend = 1; }),
      one("lp_junto_meia_temporal", [](Case& c) { c.rtRefl = c.rtGi = c.rtAo = c.temporal = true; c.rtBackend = 1; c.rtScale = 1; }),
      one("hibrido", [](Case& c) { c.rtRefl = c.rtGi = c.rtAo = true; c.rtBackend = 3; }),
      one("tudo", [](Case& c) {
        c.bloom = c.glow = c.volumetric = c.fxaa = c.ssr = c.sss = c.fsr = true; c.ao = Ao::Gtao;
        c.fx = post([](PostFx& f) { f.exposure = -0.2f; f.contrast = 1.15f; f.saturation = 1.3f; f.vignette = 0.5f; f.sharpen = 0.4f; f.chromatic = 0.5f;
                                    f.grain = 0.2f; f.grainSeed = 7; f.filterColor[2] = 0.6f; f.filterStrength = 0.3f; f.bw = 0.2f; f.crossStyle = 1; });
      }),
  };
}

// A mesma cena para a BVH da Light Prism: no editor quem monta e o proprio editor.
struct RtScene {
  std::vector<LightPrism::Rt::Triangle> tris;
  std::vector<RtInstInfo> info;
  void add(const Mesh& m, const Mat4& w, const Material& mat) {
    for (size_t i = 0; i + 2 < m.idx.size(); i += 3) {
      LightPrism::Vec3 p[3];
      for (size_t k = 0; k < 3; ++k) { const Vec3 v = w.transformPoint(m.pos[m.idx[i + k]]); p[k] = {v.x, v.y, v.z}; }
      tris.push_back({p[0], p[1], p[2]});
      RtInstInfo t{};
      t.albedoRough[0] = mat.albedo.x; t.albedoRough[1] = mat.albedo.y; t.albedoRough[2] = mat.albedo.z; t.albedoRough[3] = mat.roughness;
      t.emissiveMetal[0] = mat.emissive.x; t.emissiveMetal[1] = mat.emissive.y; t.emissiveMetal[2] = mat.emissive.z; t.emissiveMetal[3] = mat.metallic;
      info.push_back(t);
    }
  }
  void upload(GpuRenderer& gpu) const {
    LightPrism::Rt::Bvh bvh; bvh.Build(tris);
    const LightPrism::Rt::FlatBvh flat = LightPrism::Rt::ExportFlat(bvh);
    std::vector<RtInstInfo> leaf(flat.triIndex.size());
    for (size_t k = 0; k < leaf.size(); ++k) leaf[k] = info[flat.triIndex[k]];
    gpu.setLightPrismBvh(flat, leaf, 1u);
  }
};

// Velocidade em pixels -> cor: 128 = parado, 8 niveis por pixel.
bool shootMotion(rhi::IDevice& dev, const GpuRenderer& gpu, Image& out) {
  std::vector<float> rg;
  if (gpu.motionTexture().isNull() || !dev.readTextureRg16f(gpu.motionTexture(), rg, out.w, out.h) || rg.size() < static_cast<size_t>(out.w) * out.h * 2) return false;
  out.rgb.assign(static_cast<size_t>(out.w) * out.h * 3, 128);
  const float size[2] = {static_cast<float>(out.w), static_cast<float>(out.h)};
  for (size_t i = 0; i < static_cast<size_t>(out.w) * out.h; ++i)
    for (size_t k = 0; k < 2; ++k) out.rgb[i * 3 + k] = static_cast<u8>(std::clamp(128.f + 8.f * rg[i * 2 + k] * size[k], 0.f, 255.f));
  return true;
}

// "" = a API tem o que o caso pede.
std::string missing(rhi::IDevice& dev, const GpuRenderer& gpu, const Case& c) {
  if (c.ao == Ao::Gtao && !gpu.gtaoAvailable()) return "gtao";
  if (c.sss && !gpu.sssAvailable()) return "sss";
  if (c.fxaa && !gpu.fxaaReady()) return "fxaa";
  if (c.fx.active() && !gpu.postFxReady()) return "postfx";
  if (c.fsr && !gpu.fsr1Available()) return "fsr1";
  if (c.ssr && debug().hasCode("TOOL-W150")) return "ssr";
  if (c.sky && !gpu.skyboxAvailable()) return "ceu";
  if (c.probes && !gpu.ddgi2Available()) return "sondas";
  if (c.motion != Case::Motion::Off && !gpu.persistentSupported()) return "velocidade";
  if (c.rt() && c.rtBackend != 1 && !dev.supportsRayTracing()) return "ray tracing da placa";
  if (c.rt() && c.rtBackend != 2 && !gpu.rtLightPrismReady()) return "ray tracing da Light Prism";
  return {};
}

LightingSettings settingsOf(const Case& c) {
  LightingSettings s;
  s.rayTracing = c.rt();
  s.rtShadows = c.rtSun; s.rtReflections = c.rtRefl; s.rtGi = c.rtGi; s.rtAo = c.rtAo; s.rtLocalShadows = c.rtLamp;
  s.rtBackend = c.rtBackend; s.rtScale = c.rtScale; s.rtTemporal = c.temporal;
  s.probeGi = c.probes;
  if (c.deferred) s.renderPath = RenderPath::Deferred;
  s.ssao = c.ao != Ao::Off; s.aoMethod = c.ao == Ao::Ssao ? 1 : 0; s.ssaoRadius = 0.8f; s.ssaoPower = 2.f;
  s.ssr = c.ssr;
  s.volumetric = c.volumetric; s.vol.intensity = 0.6f; s.vol.density = 0.03f;
  // velocidade 0: a fase da poeira avanca pelo relogio; parada, o shader recebe sempre o mesmo tempo
  s.volDust = 0.5f; s.volDustSpeed = 0.f; s.volMotes = true; s.volMotesSpeed = 0.f;
  return s;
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
  if (const std::string what = missing(dev, gpu, c); !what.empty()) return "nao suportado (" + what + ")";

  Camera cam; cam.eye = {3.f, 2.4f, 4.6f}; cam.target = {0, c.horizon ? 2.2f : 0.3f, 0};
  Light sun; sun.type = LightType::Directional; sun.direction = {-0.5f, -1.f, -0.4f}; sun.intensity = 1.2f; sun.castShadow = c.sunShadow;
  Light lamp; lamp.type = LightType::Point; lamp.position = {-1.5f, 2.2f, 1.5f}; lamp.range = 10.f; lamp.intensity = 4.f; lamp.castShadow = c.lampShadow || c.rtLamp;

  LightRig rig; rig.configure(settingsOf(c));
  Mat4 view = Mat4::lookAt(cam.eye, cam.target, cam.up);
  const Mat4 proj = cam.projection(static_cast<f32>(kW), static_cast<f32>(kH));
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

  Texture side[6];
  SkyboxDraw sky;
  for (u32 i = 0; i < 6; ++i) {
    side[i].w = side[i].h = 2; side[i].id = 7100u + i;
    for (u32 p = 0; p < 4; ++p) for (u32 k = 0; k < 4; ++k) side[i].rgba.push_back(k == 3 ? 255 : static_cast<u8>(40 + 35 * ((i + p + 2 * k) % 6)));
    sky.faces[i] = &side[i];
  }
  RtScene rtScene;
  if (c.rt() && c.rtBackend != 2) {
    rtScene.add(ground, Mat4{}, groundMat); rtScene.add(mirror, Mat4::translation({0, 0.01f, 0.6f}), mirrorMat); rtScene.add(cube, cubeW, cubeMat);
    rtScene.add(cube, Mat4::translation({0, 0.5f, -1.2f}), emMat); rtScene.add(sphere, ballW, ballMat);
    rtScene.upload(gpu);
  }
  if (c.probes) {   // no editor quem manda estes valores e gi_sync.cpp
    GpuRenderer::Ddgi2Settings s;
    s.enabled = s.hasSun = s.hasFocusPos = true;
    s.skyZenith = {0.23f, 0.23f, 0.29f}; s.skyHorizon = {0.19f, 0.19f, 0.24f}; s.skyGround = {0.07f, 0.07f, 0.09f};
    s.sunToLight = normalize(sun.direction) * -1.f; s.sunIrradiance = {1.2f, 1.2f, 1.2f};
    s.focusPos = cam.eye;
    gpu.setDdgi2Params(s);
  }
  render::mirror::Settings mirrorOn; mirrorOn.on = c.mirror; mirrorOn.resScale = 1.f;

  const u32 outW = c.fsr ? 480u : kW, outH = c.fsr ? 270u : kH;
  for (int fr = 0; fr < kFrames; ++fr) {
    gpu.setBloom(c.bloom, 0.8f);
    gpu.setFxaa(c.fxaa);
    gpu.setMotionVectorsWanted(c.motion != Case::Motion::Off);
    if (c.resize && (fr == 2 || fr == 4)) gpu.resize(fr == 2 ? 200u : kW, fr == 2 ? 112u : kH);
    const f32 step = 0.05f * static_cast<f32>(fr);
    if (c.motion == Case::Motion::Camera) { cam.eye.x = 3.f + step; view = Mat4::lookAt(cam.eye, cam.target, cam.up); }
    const Mat4 cubeNow = c.motion == Case::Motion::Object ? Mat4::translation({step, 0.f, 0.f}) * cubeW : cubeW;
    gpu.setPostFx(c.fx);
    if (c.fsr) gpu.setFsr1(true, 0.8f, outW, outH);
    gpu.begin(cam, {0.02f, 0.025f, 0.035f});
    if (!gpu.setLighting(rig, view, proj, c.shadowCache, c.shadowCache ? 1u : 0u, 0)) return "FALHA: luz: " + gpu.lastError();
    gpu.draw(ground, Mat4{}, groundMat);
    if (c.mirror) gpu.drawMirror(mirror, Mat4::translation({0, 0.01f, 0.6f}), mirrorMat, mirrorOn);
    else gpu.draw(mirror, Mat4::translation({0, 0.01f, 0.6f}), mirrorMat);
    gpu.setMotionKey(1);
    gpu.draw(cube, cubeNow, cubeMat);
    gpu.setMotionKey(0);
    if (c.sky && !gpu.drawSkybox(sky)) return "FALHA: ceu recusado";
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

  // O passe pedido rodou mesmo? Sem isto, uma foto do caminho reserva passaria.
  if (c.rtSun && c.rtBackend == 2 && !gpu.sunShadowActive()) return "FALHA: sol por raio nao ativou";
  if ((c.rtRefl || c.rtGi || c.rtAo || c.rtLamp) && gpu.rtDispatchCount() == 0u) return "FALHA: o ray tracing nao disparou";
  if (c.rtBackend == 1 && !gpu.rtLightPrismActive()) return "FALHA: ray tracing da Light Prism nao ativou";
  if (c.deferred && debug().hasCode("TOOL-W159")) return "nao suportado (diferido)";
  if (c.probes && !gpu.ddgi2Active()) return "FALHA: sondas nao ativaram";
  if (c.motion != Case::Motion::Off) return shootMotion(dev, gpu, out) ? "" : "FALHA: sem velocidade";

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
      if (c.same) { if (!other || d.max > kMaxDiff) { ok = false; line += " FALHA: devia sair igual"; } }
      else if (!other || d.pixels < kMinChanged) { ok = false; line += " FALHA: o efeito nao mudou a imagem"; }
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
