// ToolEngine Editor - medicao reproduzivel de suavidade e custo do Probe GI / DDGI (Lote 2b).
// Mede variacao maxima de luminancia entre quadros consecutivos (camera e luz) e custo do passe probe_gi.
// Nao impoe limiares que falhem agora: serve como linha de base para comparar antes e depois do Lote 3.
#pragma once
#include "editor_state.hpp"

#ifdef TOOL_EDITOR_GPU
#include "tool/render/gpu_renderer.hpp"
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace editor {

template <class Check>
inline void runGiMeasureChecks(Editor& ed, Check&& check) {
  (void)ed;
#ifdef TOOL_EDITOR_GPU
  for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
    const std::string tag = bk == tool::rhi::Backend::D3D12 ? "d3d12" : "vulkan";
    constexpr tool::u32 N = 128;
    tool::rhi::DeviceInfo di;
    di.backend = bk;
    di.width = N;
    di.height = N;
    di.gpuTimers = true;   // habilita timestamps para ler a zona probe_gi quando suportado
    auto dev = tool::rhi::createDiligentDevice(di);
    if (!dev) { std::printf("  skip: GI measure (%s sem dispositivo)\n", tag.c_str()); continue; }

    tool::GpuRenderer gr;
    if (!gr.init(*dev, tool::rhi::createLightPrismDevice(*dev), "assets/shaders", N, N)) {
      std::printf("  skip: GI measure (%s init)\n", tag.c_str());
      continue;
    }
    if (!gr.probeGiAvailable()) {
      std::printf("  skip: GI measure (%s probeGi indisponivel)\n", tag.c_str());
      continue;
    }

    const tool::Mesh cube = tool::Mesh::cube();
    struct Box { tool::Vec3 c, s, color; };
    const tool::Vec3 white{0.8f, 0.8f, 0.8f}, red{0.8f, 0.05f, 0.05f}, amb{0.05f, 0.05f, 0.05f};
    const std::vector<Box> scene = {
      {{0.f, -0.25f, 0.f}, {30.f, 0.5f, 30.f}, white},
      {{-2.25f, 2.f, 0.f}, {0.5f, 4.f, 8.f}, red},
      {{0.f, 2.f, -3.f}, {6.f, 4.f, 0.5f}, white},
      {{1.2f, 1.05f, -1.f}, {2.f, 0.2f, 3.5f}, white},   // toldo: deixa o ponto medido na sombra em todo o giro do sol
    };

    // Constroi a BVH de dois niveis uma vez para o caminho DDGI 2.0 na GPU.
    const bool useDdgi2 = gr.ddgi2Available();
    LightPrism::Rt::BlasArena arena;
    LightPrism::Rt::Tlas tlas;
    std::vector<LightPrism::Rt::TlInst> orderedInsts;
    if (useDdgi2) {
      std::vector<LightPrism::Rt::Triangle> tris;
      tris.reserve(cube.idx.size() / 3u);
      for (std::size_t i = 0; i + 2 < cube.idx.size(); i += 3u) {
        const tool::Vec3& a = cube.pos[cube.idx[i + 0u]];
        const tool::Vec3& b = cube.pos[cube.idx[i + 1u]];
        const tool::Vec3& c = cube.pos[cube.idx[i + 2u]];
        tris.push_back({{a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z}});
      }
      const tool::u32 blasId = arena.Add(tris);
      const auto& entry = arena.Get(blasId);
      std::vector<LightPrism::Rt::Aabb> worldBoxes;
      std::vector<LightPrism::Rt::TlInst> rawInsts;
      worldBoxes.reserve(scene.size());
      rawInsts.reserve(scene.size());
      for (const Box& b : scene) {
        const float m[12] = {
          b.s.x, 0.f, 0.f, b.c.x,
          0.f, b.s.y, 0.f, b.c.y,
          0.f, 0.f, b.s.z, b.c.z
        };
        worldBoxes.push_back(LightPrism::Rt::TlWorldBox(m, entry.bounds));
        LightPrism::Rt::TlInst inst{};
        bool mirrored = false;
        (void)LightPrism::Rt::TlInvertAffine(m, inst.w2o, mirrored);
        inst.albedoRough[0] = b.color.x; inst.albedoRough[1] = b.color.y; inst.albedoRough[2] = b.color.z; inst.albedoRough[3] = 1.f;
        inst.blasNode = entry.nodeOff;
        inst.triOffset = entry.triOff;
        rawInsts.push_back(inst);
      }
      tlas.Build(worldBoxes);
      orderedInsts.reserve(tlas.Order().size());
      for (tool::u32 idx : tlas.Order()) orderedInsts.push_back(rawInsts[idx]);
      tool::GpuRenderer::LpTwoLevelUpload up{};
      up.blasNodes = arena.Nodes().data();
      up.blasNodeCount = arena.Nodes().size();
      up.blasVerts4 = arena.Verts4().data();
      up.blasTriCount = arena.TriCount();
      up.blasGen = arena.Gen();
      up.blasDirtyNode = arena.DirtyNodeFrom();
      up.blasDirtyTri = arena.DirtyTriFrom();
      up.tlasNodes = tlas.Nodes().data();
      up.tlasNodeCount = tlas.Nodes().size();
      up.inst = orderedInsts.data();
      up.instCount = orderedInsts.size();
      gr.setLightPrismTwoLevel(up, 1ull);
    }

    // Fallback para o caminho legado em CPU caso ddgi2 nao esteja disponivel.
    auto giCube = std::make_shared<tool::GiMesh>();
    if (!useDdgi2) {
      for (const tool::Vec3& p : cube.pos) giCube->pos.push_back({p.x, p.y, p.z});
      giCube->idx = cube.idx;
      giCube->computeBox();
    }

    constexpr float kSpacing = 1.5f;
    tool::LightingSettings ls;
    ls.ssao = true;    // garante que o prepasso grave o GBuf consumido por runDdgi2
    ls.bloom = false;

    tool::Light sun;
    sun.type = tool::LightType::Directional;
    sun.direction = tool::normalize(tool::Vec3{-0.8f, -0.7f, 0.f});
    sun.intensity = 3.f;
    sun.castShadow = true;

    std::vector<tool::u8> px;
    tool::u32 rw = 0, rh = 0;
    tool::Camera cam;
    tool::Mat4 vpm;
    bool giRanAny = false;
    double gpuMsSum = 0.0;
    int gpuSamples = 0;
    double cpuMsSum = 0.0;
    int cpuSamples = 0;

    auto renderFrame = [&](bool collectCost) {
      const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
      const tool::Mat4 pm = cam.projection(static_cast<float>(N), static_cast<float>(N), false);
      vpm = pm * vm;

      const auto cpuT0 = std::chrono::steady_clock::now();
      if (useDdgi2) {
        tool::GpuRenderer::Ddgi2Settings s;
        s.enabled = true;
        s.dualCascade = true;
        s.multiBounce = true;
        s.intensity = 1.f;
        s.minAmbient = 0.02f;
        s.spacingNear = kSpacing;
        s.spacingFar = std::max(kSpacing * 3.f, 4.5f);
        s.raysPerProbe = 64u;
        s.budget = 256u;
        s.hysteresis = 0.95f;
        s.normalBiasScale = 1.f;
        s.viewBiasScale = 0.8f;
        s.visSharpness = 50.f;
        const tool::Vec3 to = tool::normalize(sun.direction) * -1.f;
        s.sunToLight = to;
        s.sunIrradiance = sun.color * sun.intensity;
        s.hasSun = true;
        s.skyZenith = amb * 1.15f;
        s.skyHorizon = amb * 0.95f;
        s.skyGround = amb * 0.35f;
        s.focusPos = cam.eye;
        s.hasFocusPos = true;
        gr.setDdgi2Params(s);
      } else {
        tool::GiProbesDesc d;
        d.nx = d.nz = 10u; d.ny = 6u; d.spacing = kSpacing;
        tool::GiProbes probes;
        probes.start(d);
        tool::GiLightState gl;
        gl.sky = {amb.x, amb.y, amb.z};
        const tool::Vec3 to = tool::normalize(sun.direction) * -1.f;
        gl.sunToLight = {to.x, to.y, to.z};
        gl.sunIrradiance = LightPrism::Vec3{sun.color.x, sun.color.y, sun.color.z} * sun.intensity;
        std::vector<tool::GiInstance> inst;
        for (const Box& b : scene) {
          tool::GiInstance i;
          i.mesh = giCube;
          i.mat = {b.s.x, 0.f, 0.f, b.c.x, 0.f, b.s.y, 0.f, b.c.y, 0.f, 0.f, b.s.z, b.c.z};
          i.albedo = {b.color.x, b.color.y, b.color.z};
          inst.push_back(i);
        }
        probes.setView({cam.eye.x, cam.eye.y, cam.eye.z});
        probes.submitLight(std::move(gl));
        probes.submitGeometry(std::move(inst));
        tool::GiPublished pub;
        const auto waitDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (!probes.settled() && std::chrono::steady_clock::now() < waitDeadline) {
          probes.tryTake(pub);
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        probes.tryTake(pub);
        if (!probes.settled() && pub.packed.empty()) {
          probes.stop();
          return false;
        }
        gr.setProbeGi(true, 1.f, &pub, 0.2f);
      }

      tool::LightRig rig;
      rig.configure(ls);
      (void)rig.build({sun}, amb, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
      dev->beginFrame();
      gr.begin(cam, {0.02f, 0.02f, 0.02f});
      gr.setLighting(rig, vm, pm, false);
      for (const Box& b : scene) {
        tool::Material m;
        m.castShadow = true;
        m.albedo = b.color;
        m.roughness = 1.f;
        gr.draw(cube, tool::Mat4::translation(b.c) * tool::Mat4::scale(b.s), m);
      }
      gr.end();
      const double cpuMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - cpuT0).count();
      giRanAny = giRanAny || gr.ddgi2Active() || gr.probeGiActive();

      px.clear();
      const bool okReadFrame = gr.readback(px, rw, rh);
      dev->endFrame();

      if (collectCost) {
        cpuMsSum += cpuMs;
        ++cpuSamples;
        if (dev->gpuTimersEnabled()) {
          const double gMs = dev->gpuZoneMs("probe_gi");
          if (gMs > 0.0) { gpuMsSum += gMs; ++gpuSamples; }
        }
      }
      return okReadFrame && rw > 0u && rh > 0u && px.size() >= static_cast<std::size_t>(rw) * static_cast<std::size_t>(rh) * 4u;
    };

    // Luminancia media (0..1) de uma regiao 5x5 em torno de um ponto estatico do mundo. O ponto fica na sombra do toldo, de frente para a parede vermelha ao sol:
    // sob sol direto a parte indireta some no brilho, e girar o sol em Y nao muda a incidencia no chao (media sempre 0).
    double lumaMin = 1.0, lumaMax = 0.0;
    const tool::Vec3 staticPt{0.f, 0.f, -1.0f};
    auto staticLuma = [&]() -> double {
      const tool::Vec4 c = vpm.mul(tool::Vec4{staticPt.x, staticPt.y, staticPt.z, 1.f});
      const int cx = static_cast<int>((c.x / c.w * 0.5f + 0.5f) * static_cast<float>(rw));
      const int cy = static_cast<int>((0.5f - c.y / c.w * 0.5f) * static_cast<float>(rh));
      double sum = 0.0;
      for (int y = cy - 2; y <= cy + 2; ++y) {
        for (int x = cx - 2; x <= cx + 2; ++x) {
          const std::size_t sx = static_cast<std::size_t>(std::clamp(x, 0, static_cast<int>(rw) - 1));
          const std::size_t sy = static_cast<std::size_t>(std::clamp(y, 0, static_cast<int>(rh) - 1));
          const std::size_t idx = (sy * rw + sx) * 4u;
          const double r = static_cast<double>(px[idx + 0u]) / 255.0;
          const double g = static_cast<double>(px[idx + 1u]) / 255.0;
          const double b = static_cast<double>(px[idx + 2u]) / 255.0;
          sum += 0.2126 * r + 0.7152 * g + 0.0722 * b;
        }
      }
      lumaMin = std::min(lumaMin, sum / 25.0);
      lumaMax = std::max(lumaMax, sum / 25.0);
      return sum / 25.0;
    };

    // Aquecimento inicial para estabilizar sondas e timers de GPU antes de medir.
    cam.eye = {-2.25f, 2.5f, 5.5f};
    cam.target = {0.f, 0.5f, 0.f};
    bool okRead = true;
    for (int w = 0; w < 16; ++w) {
      if (!renderFrame(false)) { okRead = false; break; }
    }
    if (!okRead) {
      std::printf("  skip: GI measure (%s readback)\n", tag.c_str());
      continue;
    }

    // 1) Move a camera 3 * spacing em 30 quadros mantendo o ponto estatico visivel.
    constexpr int kCamFrames = 30;
    double camMaxLumaDelta = 0.0;
    double prevLuma = 0.0;
    for (int f = 0; f < kCamFrames; ++f) {
      const float t = static_cast<float>(f) / static_cast<float>(kCamFrames - 1);
      cam.eye = {-2.25f + t * (3.f * kSpacing), 2.5f, 5.5f};
      cam.target = {0.f, 0.5f, 0.f};
      if (!renderFrame(true)) { okRead = false; break; }
      const double cur = staticLuma();
      if (f > 0) camMaxLumaDelta = std::max(camMaxLumaDelta, std::fabs(cur - prevLuma));
      prevLuma = cur;
    }

    // 2) Camera fixa e luz principal girando alguns graus por quadro.
    cam.eye = {0.f, 2.5f, 5.5f};
    cam.target = {0.f, 0.5f, 0.f};
    for (int s = 0; s < 8 && okRead; ++s) {
      if (!renderFrame(false)) { okRead = false; break; }
    }
    constexpr int kLightFrames = 48;
    constexpr float kDegStep = 0.9f * 3.14159265f / 180.f;
    double lightMaxLumaDelta = 0.0;
    const tool::Vec3 baseDir = sun.direction;
    for (int f = 0; f < kLightFrames && okRead; ++f) {
      const float a = static_cast<float>(f) * kDegStep;
      const float cs = std::cos(a), sn = std::sin(a);
      sun.direction = tool::normalize(tool::Vec3{baseDir.x * cs - baseDir.z * sn, baseDir.y, baseDir.x * sn + baseDir.z * cs});
      if (!renderFrame(true)) { okRead = false; break; }
      const double cur = staticLuma();
      if (f > 0) lightMaxLumaDelta = std::max(lightMaxLumaDelta, std::fabs(cur - prevLuma));
      prevLuma = cur;
    }

    if (!okRead) {
      std::printf("  skip: GI measure (%s readback)\n", tag.c_str());
      continue;
    }

    const bool hasGpuTimer = gpuSamples > 0;
    const double costMs = hasGpuTimer ? (gpuMsSum / static_cast<double>(gpuSamples))
                                      : (cpuSamples > 0 ? cpuMsSum / static_cast<double>(cpuSamples) : 0.0);
    std::printf("  GI measure (%s): cam maxLumaDelta=%.4f light maxLumaDelta=%.4f luma=%.4f..%.4f %s probe ms=%.2f\n",
                tag.c_str(), camMaxLumaDelta, lightMaxLumaDelta, lumaMin, lumaMax, hasGpuTimer ? "gpu" : "cpu", costMs);

    check(giRanAny, ("GI measure (" + tag + "): Probe GI pass ran").c_str());
    check(std::isfinite(camMaxLumaDelta) && std::isfinite(lightMaxLumaDelta) && std::isfinite(costMs) && costMs >= 0.0,
          ("GI measure (" + tag + "): metrics are finite").c_str());
    check(lumaMin > 0.005 && lumaMax < 0.98 && lumaMax > lumaMin,
          ("GI measure (" + tag + "): measured point is neither black, saturated nor frozen").c_str());
  }
#else
  (void)check;
#endif
}

} // namespace editor
