// Autoteste do editor (selftest.hpp), parte: ray tracing preguicoso, reflexos, iluminacao e particulas com luz.
#include "selftest_context.hpp"
#include "selftest_rhi.hpp"
#include "console_commands.hpp"
#include "fluid_mechanics.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "selftest_p1.hpp"
#include "tool/render/motion_vectors.hpp"
#include <algorithm>

namespace editor {

void selfTestRt(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;
  const fs::path& tmp = t.tmp;

  {
    // RT preguicoso (Q-023): com setLazyRt(true) o init NAO cria os pipelines de RT (DXC SM 6.5); ensureRtPipelines(true) os cria.
    for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
      const char* tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
      tool::rhi::DeviceInfo di; di.backend = bk; di.width = 64; di.height = 64;
      auto dev = editor::createSelftestGpuDevice(di);
      if (!dev || !dev->supportsRayTracing()) { std::printf("  skip: lazy RT (%s sem suporte a ray tracing)\n", tag); continue; }
      tool::GpuRenderer gr; gr.setLazyRt(true);
      const bool okInit = gr.init(*dev, editor::createSelftestLightPrismDevice(*dev), "assets/shaders", 64, 64);
      check(okInit && !gr.rtPipelinesBuilt() && !gr.rtReflectionsReady() && !gr.rtLightPrismReady(), (std::string("lazy RT (") + tag + "): init com RT desligado nao cria pipelines de RT").c_str());
      gr.ensureRtPipelines(true);
      check(gr.rtPipelinesBuilt() && gr.rtReflectionsReady(), (std::string("lazy RT (") + tag + "): ensureRtPipelines cria os pipelines de RT").c_str());
      gr.shutdown();
    }
    // GPU RT Reflections (D3D12 + Vulkan): compila rt_refl.hlsl + rt_refl_comp.hlsl e dispara 1 quadro com TLAS + RtInst.
    for (auto bk : {tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan}) {
      const char* tag = bk == tool::rhi::Backend::D3D12 ? "D3D12" : "Vulkan";
      tool::rhi::DeviceInfo di; di.backend = bk; di.width = 64; di.height = 64;
      auto dev = editor::createSelftestGpuDevice(di);
      if (!dev || !dev->supportsRayTracing()) {
        std::printf("  skip: GPU RT reflections (%s sem suporte a ray tracing)\n", tag);
        continue;
      }
      tool::GpuRenderer gr;
      const bool okInit = gr.init(*dev, editor::createSelftestLightPrismDevice(*dev), "assets/shaders", 64, 64);
      check(okInit && gr.rtReflectionsReady(), (std::string("GPU RT reflections (") + tag + "): rt_refl.hlsl + rt_refl_comp.hlsl compilam e criam pipeline").c_str());
      if (okInit && gr.rtReflectionsReady()) {
        // Sombra de luz de particula (ponto com castShadow): com posicao e alcance parados, o cache das faces segura a sombra
        // e nao redesenha as faces a cada quadro (causa dos +draw calls). Quando a luz se move, as faces voltam a ser desenhadas.
        {
          tool::LightingSettings pls; pls.shadows = true; pls.pointShadowLights = 1;
          tool::LightRig prig; prig.configure(pls);
          tool::Camera pc; pc.eye = {0.f, 2.f, 5.f}; pc.target = {0.f, 0.5f, 0.f};
          const tool::Mat4 pvm = tool::Mat4::lookAt(pc.eye, pc.target, pc.up);
          const tool::Mat4 ppm = pc.projection(64.f, 64.f, false);
          tool::Material fm; fm.albedo = {0.7f, 0.7f, 0.7f};
          // Um quadro com a luz na posicao dada; devolve quantos draws de sombra ponto ele gravou.
          auto pointShadowDraws = [&](tool::Vec3 pos) -> std::uint64_t {
            tool::Light pl; pl.type = tool::LightType::Point; pl.position = pos; pl.range = 6.f; pl.intensity = 3.f; pl.castShadow = true;
            const std::vector<tool::Light> pls2{pl};
            (void)prig.build(pls2, {0.3f, 0.4f, 0.5f}, pc.eye, pvm, ppm.m[0][0], ppm.m[1][1], pc.nearZ, pc.farZ);
            gr.begin(pc, {0.2f, 0.3f, 0.4f});
            gr.setLighting(prig, pvm, ppm, false);
            gr.draw(ed.plane, tool::Mat4::identity(), fm);
            gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), fm);
            gr.end();
            return gr.renderStats().passes[static_cast<std::size_t>(tool::render::RenderPassId::PointShadow)].drawCalls;
          };
          const std::uint64_t first = pointShadowDraws({1.f, 2.f, 1.f});
          const std::uint64_t still = pointShadowDraws({1.f, 2.f, 1.f});
          const std::uint64_t moved = pointShadowDraws({1.5f, 2.f, 1.f});
          check(first > 0u, "sombra ponto: primeiro quadro desenha as faces");
          check(still == 0u, "sombra ponto: luz parada nao redesenha as faces (cache)");
          check(moved > 0u, "sombra ponto: luz que se move redesenha as faces");
        }
        tool::LightingSettings rls;
        rls.rayTracing = true; rls.rtBackend = 0;
        rls.rtShadows = true; rls.rtShadowSoftness = 0.04f; rls.rtShadowSamples = 4;
        rls.rtReflections = true; rls.rtReflectionDistance = 40.f;
        rls.rtAo = true; rls.rtAoRays = 4; rls.rtAoRadius = 1.f;
        rls.rtGi = true; rls.rtGiRays = 2; rls.rtGiDistance = 10.f;
        rls.rtLocalShadows = true;
        tool::LightRig rig; rig.configure(rls);
        tool::Camera cam; cam.eye = {0.f, 2.f, 5.f}; cam.target = {0.f, 0.5f, 0.f};
        const tool::Mat4 vm = tool::Mat4::lookAt(cam.eye, cam.target, cam.up);
        const tool::Mat4 pm = cam.projection(64.f, 64.f, false);
        std::vector<tool::Light> lights;
        tool::Light sun; sun.type = tool::LightType::Directional; sun.direction = {0.3f, -1.f, 0.2f}; sun.intensity = 2.f;
        lights.push_back(sun);
        tool::Light pt; pt.type = tool::LightType::Point; pt.position = {2.f, 2.f, 1.f}; pt.range = 10.f; pt.intensity = 4.f; pt.color = {1.f, 0.8f, 0.5f};
        lights.push_back(pt);
        (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
        gr.begin(cam, {0.2f, 0.3f, 0.4f});
        gr.setLighting(rig, vm, pm, false);
        tool::Material floorMat; floorMat.albedo = {0.7f, 0.7f, 0.7f}; floorMat.roughness = 0.05f; floorMat.metallic = 0.8f;
        tool::Material boxMat; boxMat.albedo = {0.9f, 0.2f, 0.2f}; boxMat.roughness = 0.4f;
        gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
        gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
        gr.end();
        check(!gr.sunShadowPlan().cascades, (std::string("GPU RT completo (") + tag + "): cascades stay off while the sun shadow is ray-traced").c_str());
        check(gr.sunShadowActive() && gr.rtReflectionsActive(), (std::string("GPU RT completo (") + tag + "): SunSoft + Reflections + GI + AO + LocalShadows executam via RayQuery").c_str());

        { // Regressao lpEmBuf_: DXR Reflexos sem GI/Sombras (e sem BVH Light Prism) executa limpo
          tool::LightingSettings rlsReflOnly;
          rlsReflOnly.rayTracing = true; rlsReflOnly.rtBackend = 0;
          rlsReflOnly.rtReflections = true; rlsReflOnly.rtReflectionDistance = 40.f;
          rlsReflOnly.rtGi = false; rlsReflOnly.rtShadows = false;
          rig.configure(rlsReflOnly);
          (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
          gr.begin(cam, {0.2f, 0.3f, 0.4f});
          gr.setLighting(rig, vm, pm, false);
          gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
          gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
          gr.end();
          check(gr.rtReflectionsActive(), (std::string("GPU RT DXR sem GI (") + tag + "): rtReflections executa limpo sem lpEmBuf_ nulo").c_str());
        }

        { // Reflexos DXR com EntityManager: cubo sem bit "aparece no SSR" (reflBits=1) ainda reflete no DXR e obedece rtLayerMask.
          // Conta de espelho: camera em (0, 1.5, 4) olha para (0, 0, 0) no chao y = 0; o cubo esta em (0, 1, 0), logo acima do alvo
          // (fica na metade superior da imagem). A imagem espelhada do centro do cubo em y = 0 fica em (0, -1, 0); o raio da camera
          // ate (0, -1, 0) corta o chao em t = 1.5 / 2.5 = 0.6 -> (0, 0, 1.6), na metade inferior da tela (y >= rh/2), onde so ha chao.
          using namespace tool::render;
          EntityManager em;
          const EmMeshId mPlane = em.registerMesh(ed.plane);
          const EmMeshId mCube = em.registerMesh(ed.cube);
          const EmMaterialId matId = em.registerMaterial(EmMaterialKey{});
          tool::Material fMat; fMat.albedo = {0.15f, 0.15f, 0.15f}; fMat.roughness = 0.02f; fMat.metallic = 1.f;
          ProxyParams fParams = makeProxyParams(fMat);
          setProxyReflectionBits(fParams, 3u);
          EntityManager::ProxyDesc fDesc;
          fDesc.mesh = mPlane; fDesc.material = matId; fDesc.world = tool::Mat4::scale({20.f, 1.f, 20.f});
          fDesc.params = fParams; fDesc.flags = kProxyVisible;   // camada 0
          (void)em.add(fDesc);
          tool::Material cMat; cMat.albedo = {1.f, 0.f, 0.f}; cMat.emissive = {4.f, 0.f, 0.f}; cMat.roughness = 0.4f;
          ProxyParams cParams = makeProxyParams(cMat);
          setProxyReflectionBits(cParams, 1u);                 // so bit 0 (recebe); bit 1 (aparece no SSR) desligado
          EntityManager::ProxyDesc cDesc;
          cDesc.mesh = mCube; cDesc.material = matId; cDesc.world = tool::Mat4::translation({0.f, 1.f, 0.f});
          cDesc.params = cParams; cDesc.flags = kProxyVisible | (1u << 8);   // camada 1
          (void)em.add(cDesc);

          gr.setEntityManager(&em);
          tool::Camera rcam; rcam.eye = {0.f, 1.5f, 4.f}; rcam.target = {0.f, 0.f, 0.f};
          const tool::Mat4 rvm = tool::Mat4::lookAt(rcam.eye, rcam.target, rcam.up);
          const tool::Mat4 rpm = rcam.projection(64.f, 64.f, false);
          tool::LightingSettings rls2;
          rls2.rayTracing = true; rls2.rtBackend = 2; rls2.rtScale = 0; rls2.rtDenoise = false;
          rls2.rtReflections = true; rls2.rtReflectionDistance = 40.f;
          auto renderMask = [&](tool::u64 mask, std::vector<tool::u8>& px, tool::u32& rw, tool::u32& rh) -> bool {
            rls2.rtLayerMask = mask;
            rig.configure(rls2);
            (void)rig.build(lights, {0.1f, 0.1f, 0.15f}, rcam.eye, rvm, rpm.m[0][0], rpm.m[1][1], rcam.nearZ, rcam.farZ);
            gr.begin(rcam, {0.1f, 0.1f, 0.15f});
            gr.setLighting(rig, rvm, rpm, false);
            gr.end();
            return gr.readback(px, rw, rh);
          };
          auto bottomRedSum = [](const std::vector<tool::u8>& px, tool::u32 rw, tool::u32 rh) -> long long {
            long long s = 0;
            for (tool::u32 y = rh / 2; y < rh; ++y) {
              for (tool::u32 x = 0; x < rw; ++x) {
                const size_t idx = (static_cast<size_t>(y) * rw + x) * 4u;
                const int d = static_cast<int>(px[idx]) - static_cast<int>(px[idx + 1]);
                if (d > 0) s += d;
              }
            }
            return s;
          };
          std::vector<tool::u8> imgOn, imgOff;
          tool::u32 rwOn = 0, rhOn = 0, rwOff = 0, rhOff = 0;
          const bool okOn = renderMask(~0ull, imgOn, rwOn, rhOn);
          const bool okOff = renderMask(1ull, imgOff, rwOff, rhOff);
          gr.setEntityManager(nullptr);
          rig.configure(rls);
          const long long redOn = (okOn && rwOn > 0u && rhOn > 0u) ? bottomRedSum(imgOn, rwOn, rhOn) : 0;
          const long long redOff = (okOff && rwOff > 0u && rhOff > 0u) ? bottomRedSum(imgOff, rwOff, rhOff) : 0;
          check(okOn && okOff && redOn > redOff + 500 && redOn > redOff * 2,
                (std::string("GPU RT DXR (") + tag + "): cubo sem bit SSR reflete no chao e obedece rtLayerMask").c_str());
        }

        // Light Prism GPU BVH (rtBackend=1, Half res + Denoiser bilateral) + Modo Hibrido (rtBackend=3: DXR + Light Prism)
        if (gr.rtLightPrismReady()) {
          std::vector<LightPrism::Rt::Triangle> btris;
          btris.push_back({{-5.f, 0.f, -5.f}, {5.f, 0.f, 5.f}, {5.f, 0.f, -5.f}});
          btris.push_back({{-5.f, 0.f, -5.f}, {-5.f, 0.f, 5.f}, {5.f, 0.f, 5.f}});
          btris.push_back({{-0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {0.5f, 1.5f, -0.5f}});
          LightPrism::Rt::Bvh lbvh; lbvh.Build(btris);
          const LightPrism::Rt::FlatBvh lflat = LightPrism::Rt::ExportFlat(lbvh);
          std::vector<tool::RtInstInfo> lmats(lflat.triIndex.size());
          for (auto& m : lmats) { m.albedoRough[0] = 0.8f; m.albedoRough[1] = 0.3f; m.albedoRough[2] = 0.2f; m.albedoRough[3] = 0.4f; }
          gr.setLightPrismBvh(lflat, lmats, 12345ull);
          check(gr.lpEmitterCount() == 0u, "emissores LP: BVH sem emissao gera lista vazia");
          for (auto& m : lmats) m.emissiveMetal[0] = 2.f;   // todas as folhas emitem
          gr.setLightPrismBvh(lflat, lmats, 12346ull);
          check(gr.lpEmitterCount() == static_cast<tool::u32>(lflat.triIndex.size()), "emissores LP: cada triangulo emissor entra na lista");
          for (auto& m : lmats) m.emissiveMetal[0] = 0.f;

          // Estimador da amostragem direta (mesma formula e mesmo mapeamento de rt_lightprism.hlsl): a media das amostras
          // com o mapeamento do shader deve bater com a integral (1/pi) * Le*cosS*cosL/d^2 sobre o triangulo, calculada por grade.
          {
            const float A[3] = {-0.5f, 1.f, -0.5f}, e1[3] = {1.f, 0.f, 0.f}, e2[3] = {0.f, 0.f, 1.f};
            const float O[3] = {0.f, 0.f, 0.f}, Nn[3] = {0.f, 1.f, 0.f};
            const float cr[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
            const float area2 = std::sqrt(cr[0] * cr[0] + cr[1] * cr[1] + cr[2] * cr[2]);
            const float nL[3] = {cr[0] / area2, cr[1] / area2, cr[2] / area2};
            // Valor do integrando em um ponto P = A + e1*t1 + e2*t2 (Le = 1): cosS*cosL/(pi*d^2), 0 se o ponto nao ve a face.
            auto integrand = [&](float P[3]) {
              float L[3] = {P[0] - O[0], P[1] - O[1], P[2] - O[2]};
              const float d2 = L[0] * L[0] + L[1] * L[1] + L[2] * L[2];
              const float d = std::sqrt(d2);
              const float wi[3] = {L[0] / d, L[1] / d, L[2] / d};
              const float cosS = Nn[0] * wi[0] + Nn[1] * wi[1] + Nn[2] * wi[2];
              const float cosL = std::fabs(nL[0] * wi[0] + nL[1] * wi[1] + nL[2] * wi[2]);
              return cosS > 0.f ? cosS * cosL / (3.14159265f * d2) : 0.f;
            };
            const int G = 200;
            double sampled = 0.0, truth = 0.0;
            for (int i = 0; i < G; ++i) for (int j = 0; j < G; ++j) {
              // Amostra do shader: su = sqrt(r2), b1 = 1 - su, b2 = su * r3 (r2, r3 uniformes em [0,1)).
              const float r2 = (i + 0.5f) / G, r3 = (j + 0.5f) / G;
              const float su = std::sqrt(r2);
              float P[3]; for (int c = 0; c < 3; ++c) P[c] = A[c] + e1[c] * (1.f - su) + e2[c] * (su * r3);
              sampled += integrand(P);
              // Verdade: grade uniforme no triangulo (u, v com u + v <= 1, espelhada quando passa da diagonal).
              float u = (i + 0.5f) / G, v = (j + 0.5f) / G; if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
              for (int c = 0; c < 3; ++c) P[c] = A[c] + e1[c] * u + e2[c] * v;
              truth += integrand(P);
            }
            const double area = 0.5 * area2;
            const double estimate = area * sampled / (G * G);   // N = 1 emissor
            const double reference = area * truth / (G * G);
            check(reference > 0.0 && std::fabs(estimate - reference) <= 0.02 * reference, "amostragem direta: media do estimador bate com a integral do triangulo (2%)");
          }
          // Variancia: amostragem direta (1 amostra) x amostragem so por cosseno (1 e 4 amostras), no mesmo emissor.
          // O cosseno acerta o emissor com pouca chance (triangulo pequeno), entao a variancia dele e alta. A amostragem direta
          // escolhe o ponto no emissor, e por isso cai muito menos. Mesma geometria e mesma formula do bloco acima.
          {
            const float A2[3] = {-0.5f, 1.f, -0.5f}, f1[3] = {1.f, 0.f, 0.f}, f2[3] = {0.f, 0.f, 1.f};
            std::uint32_t rs = 0x9E3779B9u;
            auto rnd = [&]() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xFFFFFFu) / 16777216.f; };
            const float cr2[3] = {f1[1] * f2[2] - f1[2] * f2[1], f1[2] * f2[0] - f1[0] * f2[2], f1[0] * f2[1] - f1[1] * f2[0]};
            const float ar2 = std::sqrt(cr2[0] * cr2[0] + cr2[1] * cr2[1] + cr2[2] * cr2[2]);
            const float nl2[3] = {cr2[0] / ar2, cr2[1] / ar2, cr2[2] / ar2};
            // Estimador por luz (1 amostra): ponto uniforme no triangulo.
            auto neeSample = [&]() {
              const float r2 = rnd(), r3 = rnd(); const float su = std::sqrt(r2);
              float P[3]; for (int c = 0; c < 3; ++c) P[c] = A2[c] + f1[c] * (1.f - su) + f2[c] * (su * r3);
              const float d2 = P[0] * P[0] + P[1] * P[1] + P[2] * P[2], d = std::sqrt(d2);
              const float wi[3] = {P[0] / d, P[1] / d, P[2] / d};
              const float cosS = wi[1], cosL = std::fabs(nl2[0] * wi[0] + nl2[1] * wi[1] + nl2[2] * wi[2]);
              return cosS > 0.f ? (ar2 * 0.5f) * cosS * cosL / (3.14159265f * d2) : 0.f;
            };
            // Estimador so por cosseno: direcao cosseno sobre a normal (0,1,0); acerta o triangulo (plano y = 1) -> Le = 1.
            auto cosSample = [&]() {
              const float r1 = rnd(), r2 = rnd();
              const float rr = std::sqrt(r1), ph = 6.2831853f * r2;
              const float dx = rr * std::cos(ph), dz = rr * std::sin(ph), dy = std::sqrt(1.f - r1);
              const float t = 1.f / dy;   // plano y = 1
              const float px = dx * t, pz = dz * t;
              const float u = px - A2[0], v = pz - A2[2];   // coordenadas no triangulo (f1 = x, f2 = z)
              return (u >= 0.f && v >= 0.f && u + v <= 1.f) ? 1.f : 0.f;
            };
            const int T = 4000;
            auto varOf = [&](auto sampler, int k) {
              double m = 0.0, m2 = 0.0;
              for (int t2 = 0; t2 < T; ++t2) {
                double acc = 0.0; for (int j = 0; j < k; ++j) acc += sampler();
                const double x = acc / k; m += x; m2 += x * x;
              }
              m /= T; m2 /= T;
              return std::pair<double, double>{m, m2 - m * m};
            };
            const auto nee1 = varOf(neeSample, 1);
            const auto cos1 = varOf(cosSample, 1);
            const auto cos4 = varOf(cosSample, 4);
            check(nee1.second < cos1.second, "amostragem direta: variancia menor que so cosseno (1 amostra)");
            check(nee1.second < cos4.second, "amostragem direta: 1 amostra tem variancia menor que cosseno com 4 amostras");
            check(std::fabs(nee1.first - cos4.first) <= 0.05 * std::max(1e-6, cos4.first), "amostragem direta e cosseno: mesma media (5%)");
          }
          // Escolha de emissor por potencia (MIS passo 3): a CDF sorteia cada emissor com probabilidade proporcional a
          // lum(emissao) * area, e o estimador divide pela probabilidade p. A busca binaria segue o mesmo caminho do shader.
          {
            auto mkEm = [](float lum, float side) {
              tool::RtEmTri t{};
              t.v0[0] = 0.f; t.v0[1] = 0.f; t.v0[2] = 0.f;
              t.e1[0] = side; t.e2[2] = side;               // triangulo retangulo de lado "side" no plano XZ
              t.emis[0] = t.emis[1] = t.emis[2] = lum;
              return t;
            };
            std::vector<tool::RtEmTri> em{mkEm(3.f, 1.f), mkEm(1.f, 1.f)};   // mesma area, potencia 3:1
            tool::weightEmitters(em);
            check(std::fabs(em[0].e1[3] - 0.75f) < 1e-5f && std::fabs(em[1].e1[3] - 0.25f) < 1e-5f, "emissores por potencia: probabilidade proporcional a emissao (3:1 -> 75%/25%)");
            std::vector<tool::RtEmTri> ar{mkEm(1.f, 1.f), mkEm(1.f, 2.f)};   // mesma emissao, area 1:4
            tool::weightEmitters(ar);
            check(std::fabs(ar[0].e1[3] - 0.2f) < 1e-5f && std::fabs(ar[1].e1[3] - 0.8f) < 1e-5f, "emissores por potencia: probabilidade proporcional a area (1:4 -> 20%/80%)");
            // Sorteio por grade determinista com a mesma busca binaria do shader (menor k com CDF > r).
            auto pick = [&](const std::vector<tool::RtEmTri>& v, float r) {
              std::size_t lo = 0, hi = v.size() - 1;
              while (lo < hi) { const std::size_t mid = (lo + hi) / 2; if (v[mid].v0[3] > r) hi = mid; else lo = mid + 1; }
              return lo;
            };
            const int N = 20000;
            int hits0 = 0;
            double est = 0.0;
            const float f[2] = {1.f, 5.f};                  // valor arbitrario de cada emissor (independente da potencia)
            for (int i = 0; i < N; ++i) {
              const float r = (i + 0.5f) / N;
              const std::size_t k = pick(em, r);
              if (k == 0) ++hits0;
              est += f[k] / em[k].e1[3];                    // estimador: f / p
            }
            est /= N;
            check(std::fabs(hits0 / static_cast<double>(N) - 0.75) < 0.01, "emissores por potencia: a CDF sorteia o emissor forte 75% das vezes (1%)");
            check(std::fabs(est - (f[0] + f[1])) <= 0.01 * (f[0] + f[1]), "emissores por potencia: estimador f/p continua sem vies (soma 6, 1%)");
          }
          // DXR (RayQuery) com amostragem direta: o passe DXR recebe a lista de emissores e liga a amostragem direta no GI.
          for (auto& m : lmats) m.emissiveMetal[0] = 2.f;
          gr.setLightPrismBvh(lflat, lmats, 12347ull);
          rls.rtBackend = 0; rls.rtGi = true;
          rig.configure(rls);
          (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
          gr.begin(cam, {0.2f, 0.3f, 0.4f});
          gr.setLighting(rig, vm, pm, false);
          gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
          gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
          gr.end();
          check(gr.rtReflectionsActive() && gr.rtDxrDirectEmitters(), (std::string("GI DXR com amostragem direta de emissor (") + tag + ")").c_str());
          for (auto& m : lmats) m.emissiveMetal[0] = 0.f;
          // Vetores de movimento da camera (docs/planos/motion_vectors.md, passo 1): so matematica e memoria do quadro anterior.
          {
            using tool::render::MotionHistory;
            using tool::render::cameraMotionNdc;
            const tool::Mat4 proj = tool::Mat4::perspective(1.0471976f, 16.f / 9.f, 0.1f, 100.f);   // 60 graus, 16:9
            auto viewFrom = [](tool::Vec3 eye) { return tool::Mat4::translation({-eye.x, -eye.y, -eye.z}); };   // camera sem rotacao, olha para -Z
            const tool::Mat4 vpStill = proj * viewFrom({0.f, 0.f, 0.f});
            const tool::Vec3 farPoint{0.f, 0.f, -10.f};
            const auto still = cameraMotionNdc(vpStill, vpStill, farPoint);
            check(std::fabs(still.x) < 1e-6f && std::fabs(still.y) < 1e-6f, "movimento: camera e objeto parados dao velocidade zero");
            // Camera anda 1 m para a direita: o ponto a 10 m desliza para a esquerda na tela (o quadro anterior fica a direita do atual).
            const tool::Mat4 vpMoved = proj * viewFrom({1.f, 0.f, 0.f});
            const auto moved = cameraMotionNdc(vpStill, vpMoved, farPoint);
            const float f = 1.f / std::tan(1.0471976f * 0.5f);
            const float expectX = (f / (16.f / 9.f)) / 10.f;   // ponto a 10 m, deslocamento lateral de 1 m
            check(std::fabs(moved.x - expectX) < 1e-4f && std::fabs(moved.y) < 1e-6f, "movimento: 1 m de camera a 10 m da o deslocamento esperado em NDC (sentido e valor)");
            MotionHistory hist;
            const tool::Mat4 q1 = proj * viewFrom({0.f, 0.f, 0.f}), q2 = proj * viewFrom({1.f, 0.f, 0.f}), q3 = proj * viewFrom({2.f, 0.f, 0.f});
            auto same = [](const tool::Mat4& a, const tool::Mat4& b) { return std::memcmp(&a, &b, sizeof(tool::Mat4)) == 0; };
            check(!hist.valid && same(hist.step(q1), q1), "movimento: primeiro quadro usa o proprio viewProj (velocidade zero)");
            check(same(hist.step(q2), q1), "movimento: o quadro seguinte recebe o viewProj do anterior");
            check(same(hist.step(q3), q2), "movimento: o historico acompanha quadro a quadro, sem atraso extra");
            hist.reset();
            check(same(hist.step(q3), q3), "movimento: corte de camera (reset) zera a velocidade no quadro seguinte");
            // Acumulacao temporal do RT (rt_accum.hpp): reprojecao, rejeicao e blend.
            {
              using namespace tool::render;
              float ox = 0.f, oy = 0.f;
              rtAccumPrevPos(10, 20, 64, 64, {0.f, 0.f}, ox, oy);
              check(std::fabs(ox - 10.f) < 1e-4f && std::fabs(oy - 20.f) < 1e-4f, "acumulacao: velocidade zero reprojeta para o proprio pixel");
              rtAccumPrevPos(10, 20, 64, 64, {2.f / 64.f, -3.f / 64.f}, ox, oy);
              check(std::fabs(ox - 12.f) < 1e-3f && std::fabs(oy - 17.f) < 1e-3f, "acumulacao: velocidade em UV soma ao pixel (anterior = atual + velocidade)");
              check(rtAccumAccept(10.f, 10.5f, 0.99f), "acumulacao: profundidade e normal parecidas aceitam a historia");
              check(!rtAccumAccept(10.f, 12.f, 0.99f) && !rtAccumAccept(10.f, 10.f, 0.5f) && !rtAccumAccept(10.f, 0.f, 1.f),
                    "acumulacao: profundidade distante, normal diferente ou sem geometria anterior rejeitam");
              // Sem historia (contagem 0) o atual vale 1; com a regra 1/(n+1) a media dos 4 primeiros valores 1..4 e a media simples (2.5).
              float h = 0.f, cnt = 0.f;
              for (int i = 1; i <= 4; ++i) { h = h + (static_cast<float>(i) - h) * rtAccumAlpha(cnt, 0.1f); cnt = rtAccumNextCount(cnt); }
              check(std::fabs(h - 2.5f) < 1e-5f && std::fabs(rtAccumAlpha(0.f, 0.1f) - 1.f) < 1e-6f, "acumulacao: contagem de amostras da a media simples nos primeiros quadros");
              check(std::fabs(rtAccumAlpha(50.f, 0.1f) - 0.1f) < 1e-6f && rtAccumNextCount(100.f) == kRtAccumMaxCount, "acumulacao: piso de alfa e teto da contagem");
            }
          }
          rls.rtBackend = 1; rls.rtScale = 1; rls.rtDenoise = true; rls.rtDenoiseStrength = 0.9f;
          rig.configure(rls);
          (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
          gr.begin(cam, {0.2f, 0.3f, 0.4f});
          gr.setLighting(rig, vm, pm, false);
          gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
          gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
          gr.end();
          check(gr.rtLightPrismActive(), (std::string("Light Prism GPU BVH (") + tag + "): Half-res + Denoiser bilateral executa na GPU").c_str());

          // Acumulacao temporal do RT (passo 6a): camera e cena paradas, GI/AO do Light Prism em meia resolucao com 1 raio, emissores fortes
          // para o ruido aparecer em 8 bits. A semente por quadro so existe com a acumulacao ligada; alfa 1 = semente variando sem blend (ruido bruto).
          {
            for (auto& m : lmats) { m.emissiveMetal[0] = 6.f; m.emissiveMetal[1] = 6.f; m.emissiveMetal[2] = 6.f; }
            gr.setLightPrismBvh(lflat, lmats, 12347ull);
            tool::LightingSettings ts = rls;
            ts.rtBackend = 1; ts.rtScale = 1; ts.rtGiRays = 1; ts.rtAoRays = 1; ts.rtDenoise = false;
            ts.rtReflections = false; ts.rtShadows = false; ts.rtLocalShadows = false;
            using Img = std::vector<tool::u8>;
            auto run = [&](bool temporal, float alpha, int n, const tool::Camera& c, std::vector<Img>& imgs, std::vector<int>& used, bool resetHist = true) {
              ts.rtTemporal = temporal; rig.configure(ts); gr.setRtTemporalAlpha(alpha);
              if (resetHist) gr.resetMotionHistory();   // cada rodada comeca sem historia (o salto de camera abaixo nao reseta: so o corte detectado)
              const tool::Mat4 cvm = tool::Mat4::lookAt(c.eye, c.target, c.up), cpm = c.projection(64.f, 64.f, false);
              for (int i = 0; i < n; ++i) {
                (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, c.eye, cvm, cpm.m[0][0], cpm.m[1][1], c.nearZ, c.farZ);
                gr.begin(c, {0.2f, 0.3f, 0.4f});
                gr.setLighting(rig, cvm, cpm, false);
                gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
                gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
                gr.end();
                Img px; tool::u32 rw = 0, rh = 0;
                if (gr.readback(px, rw, rh)) imgs.push_back(std::move(px));
                used.push_back(gr.rtAccumHistoryUsed() ? 1 : 0);
              }
            };
            // Variacao temporal: diferenca media absoluta (bytes RGB) entre quadros consecutivos, a partir do quadro 4 (a historia ja existe).
            auto flicker = [](const std::vector<Img>& v) {
              double sum = 0.0; size_t cnt = 0;
              for (size_t i = 4; i < v.size(); ++i)
                for (size_t k = 0; k + 3 < v[i].size(); k += 4) for (int ch = 0; ch < 3; ++ch) { sum += std::abs(int(v[i][k + ch]) - int(v[i - 1][k + ch])); ++cnt; }
              return cnt ? sum / double(cnt) : 0.0;
            };
            auto meanOf = [](const Img& im) { double s = 0.0; size_t c = 0; for (size_t k = 0; k + 3 < im.size(); k += 4) for (int ch = 0; ch < 3; ++ch) { s += im[k + ch]; ++c; } return c ? s / double(c) : 0.0; };
            const int N = 16;
            std::vector<Img> offI, rawI, accI; std::vector<int> offU, rawU, accU;
            run(false, 0.1f, N, cam, offI, offU);
            run(true, 1.f, N, cam, rawI, rawU);
            run(true, 0.1f, N, cam, accI, accU);
            const double fOff = flicker(offI), fRaw = flicker(rawI), fAcc = flicker(accI);
            double rawMean = 0.0; for (size_t i = 4; i < rawI.size(); ++i) rawMean += meanOf(rawI[i]); rawMean /= double(rawI.size() - 4);
            const double accMean = accI.empty() ? 0.0 : meanOf(accI.back());
            std::printf("  acumulacao RT (%s): variacao desligada %.4f, semente sem blend %.4f, acumulado %.4f; media bruta %.2f, acumulada %.2f\n", tag, fOff, fRaw, fAcc, rawMean, accMean);
            check(offI.size() == size_t(N) && rawI.size() == size_t(N) && accI.size() == size_t(N), (std::string("acumulacao RT (") + tag + "): readback dos 16 quadros").c_str());
            check(fOff < 0.01, (std::string("acumulacao RT (") + tag + "): desligada, o ruido e fixo (sem cintilacao)").c_str());
            check(fRaw > 0.05, (std::string("acumulacao RT (") + tag + "): a semente por quadro faz o ruido variar (sem isso acumular nao ajuda)").c_str());
            check(fAcc < 0.5 * fRaw, (std::string("acumulacao RT (") + tag + "): variacao temporal com acumulacao bem menor que o ruido bruto").c_str());
            check(rawMean > 1.0 && std::fabs(accMean - rawMean) <= 0.03 * rawMean, (std::string("acumulacao RT (") + tag + "): media da imagem dentro de 3% da media sem acumulacao (sem vies)").c_str());
            check(!accU.empty() && accU[0] == 0 && accU.back() == 1 && offU.back() == 0, (std::string("acumulacao RT (") + tag + "): primeiro quadro sem historia, depois usa; desligada nunca usa").c_str());
            // Reset: salto de camera maior que 25 m zera a historia no primeiro quadro do novo lugar; o seguinte volta a usar.
            std::vector<Img> jI; std::vector<int> jU;
            tool::Camera farCam = cam; farCam.eye = {40.f, 2.f, 5.f}; farCam.target = {40.f, 0.5f, 0.f};
            std::vector<Img> wI; std::vector<int> wU;
            run(true, 0.1f, 4, cam, wI, wU);   // aquece a historia no lugar original
            run(true, 0.1f, 1, farCam, jI, jU, false);
            run(true, 0.1f, 1, farCam, jI, jU, false);
            check(jU.size() == 2u && jU[0] == 0 && jU[1] == 1, (std::string("acumulacao RT (") + tag + "): apos salto de camera o primeiro quadro nao usa historia").c_str());
            for (auto& m : lmats) { m.emissiveMetal[0] = 0.f; m.emissiveMetal[1] = 0.f; m.emissiveMetal[2] = 0.f; }
            gr.setLightPrismBvh(lflat, lmats, 12348ull);
          }

          // Q-081 + backface + vista unica (docs/estudos/RAYTRACING.md): GI-only do Light Prism, cena parada, emissores fortes.
          {
            for (auto& m : lmats) { m.emissiveMetal[0] = 6.f; m.emissiveMetal[1] = 6.f; m.emissiveMetal[2] = 6.f; }
            tool::LightingSettings qs = rls;
            qs.rtBackend = 1; qs.rtGi = true; qs.rtGiRays = 4; qs.rtGiDistance = 10.f; qs.rtAo = false; qs.rtReflections = false;
            qs.rtShadows = false; qs.rtLocalShadows = false; qs.rtDenoise = false;
            using Img = std::vector<tool::u8>;
            // n quadros iguais; devolve o ultimo (com temporal, a imagem ja acumulada) e quantos dispatches de RT rodaram.
            auto shoot = [&](const LightPrism::Rt::FlatBvh& fb, float dbl, int scale, bool temporal, int n, bool viewActive, Img& out, tool::u32& dispatches) {
              for (auto& m : lmats) m.layer[0] = dbl;
              static unsigned long long sig = 12400ull;
              gr.setLightPrismBvh(fb, lmats, ++sig);
              qs.rtScale = scale; qs.rtTemporal = temporal; rig.configure(qs); gr.setRtTemporalAlpha(0.1f); gr.resetMotionHistory();
              gr.setRtViewActive(viewActive);
              const tool::u32 d0 = gr.rtDispatchCount();
              for (int i = 0; i < n; ++i) {
                (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
                gr.begin(cam, {0.2f, 0.3f, 0.4f});
                gr.setLighting(rig, vm, pm, false);
                gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
                gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
                gr.end();
                tool::u32 rw = 0, rh = 0;
                if (i == n - 1) (void)gr.readback(out, rw, rh);
              }
              dispatches = gr.rtDispatchCount() - d0;
              gr.setRtViewActive(true);
            };
            auto sumOf = [](const Img& im) { long long s = 0; for (size_t k = 0; k + 3 < im.size(); k += 4) s += im[k] + im[k + 1] + im[k + 2]; return s; };
            tool::u32 dn = 0;

            // 1) Meia resolucao + temporal fica perto da resolucao cheia (cena parada, 24 quadros para a historia convergir).
            Img full, half;
            shoot(lflat, 1.f, 0, true, 24, true, full, dn);
            shoot(lflat, 1.f, 1, true, 24, true, half, dn);
            double absDiff = 0.0; size_t cnt = 0;
            for (size_t k = 0; k + 3 < full.size() && k + 3 < half.size(); k += 4) for (int ch = 0; ch < 3; ++ch) { absDiff += std::abs(int(full[k + ch]) - int(half[k + ch])); ++cnt; }
            absDiff = cnt ? absDiff / double(cnt) : 1e9;
            const double fs = double(sumOf(full)), hs = double(sumOf(half));
            std::printf("  RT meia res + temporal (%s): diferenca media absoluta %.3f bytes, soma cheia %.0f, meia %.0f\n", tag, absDiff, fs, hs);
            check(!full.empty() && full.size() == half.size() && absDiff < 10.0 && std::fabs(hs - fs) <= 0.08 * fs,
                  (std::string("RT meia resolucao + temporal (") + tag + "): imagem proxima da resolucao cheia em cena parada").c_str());

            // 2) Acerto por tras de malha de face unica e preto; com dupla face (layer.x = 1) volta a ser iluminado.
            LightPrism::Rt::FlatBvh flipped = lflat;
            for (size_t t = 0; t + 8 < flipped.verts.size(); t += 9) for (int c = 0; c < 3; ++c) std::swap(flipped.verts[t + 3 + c], flipped.verts[t + 6 + c]);
            Img front, back, backDbl;
            shoot(lflat, 0.f, 0, false, 1, true, front, dn);
            shoot(flipped, 0.f, 0, false, 1, true, back, dn);
            shoot(flipped, 1.f, 0, false, 1, true, backDbl, dn);
            const long long sf = sumOf(front), sb = sumOf(back), sd = sumOf(backDbl);
            std::printf("  RT GI backface (%s): frente %lld, costas face unica %lld, costas dupla face %lld\n", tag, sf, sb, sd);
            check(sf > sb + 200, (std::string("RT GI backface (") + tag + "): acerto por tras de face unica conta como oclusor preto (nao ilumina)").c_str());
            check(std::llabs(sd - sf) <= sf / 100, (std::string("RT GI backface (") + tag + "): material de dupla face continua iluminado pelas costas").c_str());

            // 3) Uma vista so traca: vista inativa = 0 dispatches; ativa = 1 por quadro. A decisao do editor segue o foco das duas vistas.
            Img tmp; tool::u32 dOff = 0, dOn = 0;
            shoot(lflat, 0.f, 1, false, 3, false, tmp, dOff);
            shoot(lflat, 0.f, 1, false, 3, true, tmp, dOn);
            check(dOff == 0u && dOn == 3u, (std::string("RT vista unica (") + tag + "): vista sem foco nao despacha RT, a focada despacha 1 por quadro").c_str());
            ed.rtFocusView = 0; ed.rtViewSeen_[0] = {}; ed.rtViewSeen_[1] = {};
            const bool aloneTraces = ed.rtViewShouldTrace(1);              // a outra vista nao aparece: traca mesmo sem foco
            const bool sceneFocused = ed.rtViewShouldTrace(0);             // agora as duas aparecem; foco = Scene
            const bool gameBlocked = !ed.rtViewShouldTrace(1);
            ed.rtFocusView = 1;
            const bool gameFocused = ed.rtViewShouldTrace(1) && !ed.rtViewShouldTrace(0);
            check(aloneTraces && sceneFocused && gameBlocked && gameFocused, (std::string("RT vista unica (") + tag + "): com Scene e Game visiveis so a vista em foco traca").c_str());
            ed.rtFocusView = 0; ed.rtViewSeen_[0] = {}; ed.rtViewSeen_[1] = {};

            // 4) Q-187: o mesmo GI na BVH de DOIS niveis. Uma BLAS "lastro" de 1 milhao de triangulos longe da cena vem primeiro na arena: os
            // triangulos reais ficam com indice global > 1 milhao. `BvhBackHit` lia BvhTriMat[tri] (1 entrada em dois niveis): fora do buffer = GPU travava.
            {
              namespace LPR = LightPrism::Rt;
              std::vector<LPR::Triangle> pad;
              pad.reserve(1000000u);
              for (int k = 0; k < 1000000; ++k) { const float x = static_cast<float>(k % 1000) * 0.02f, z = static_cast<float>(k / 1000) * 0.02f; pad.push_back({{x, -3000.f, z}, {x + 0.01f, -3000.f, z}, {x, -3000.f, z + 0.01f}}); }
              LPR::BlasArena arena;
              const std::uint32_t idPad = arena.Commit(LPR::BlasArena::Prepare(pad, LPR::BvhBuild::Lbvh)), idReal = arena.Commit(LPR::BlasArena::Prepare(btris));
              const float ident[12] = {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f};
              std::vector<LPR::TlInst> recs(2);
              std::vector<LPR::Aabb> boxes(2);
              const std::uint32_t ids[2] = {idPad, idReal};
              for (int k = 0; k < 2; ++k) {
                LPR::TlInst& t = recs[k];
                bool mirrored = false; LPR::TlInvertAffine(ident, t.w2o, mirrored);
                t.albedoRough[0] = 0.8f; t.albedoRough[1] = 0.3f; t.albedoRough[2] = 0.2f; t.albedoRough[3] = 0.4f;
                if (k == 1) t.emissiveMetal[0] = t.emissiveMetal[1] = t.emissiveMetal[2] = 6.f;
                t.blasNode = arena.Get(ids[k]).nodeOff; t.triOffset = arena.Get(ids[k]).triOff; t.flags = 0u;
                boxes[k] = LPR::TlWorldBox(ident, arena.Get(ids[k]).bounds);
              }
              LPR::Tlas tlas; tlas.Build(boxes);
              std::vector<LPR::TlInst> gpuInst(2);
              for (std::size_t pos = 0; pos < 2; ++pos) gpuInst[pos] = recs[tlas.Order()[pos]];
              tool::GpuRenderer::LpTwoLevelUpload up;
              up.blasNodes = arena.Nodes().data(); up.blasNodeCount = arena.Nodes().size();
              up.blasVerts4 = arena.Verts4().data(); up.blasTriCount = arena.TriCount();
              up.blasGen = arena.Gen(); up.blasDirtyNode = arena.DirtyNodeFrom(); up.blasDirtyTri = arena.DirtyTriFrom();
              up.tlasNodes = tlas.Nodes().data(); up.tlasNodeCount = tlas.Nodes().size();
              up.inst = gpuInst.data(); up.instCount = gpuInst.size();
              const bool upOk = gr.setLightPrismTwoLevel(up, 12500ull);
              gr.setLightPrismEmitters({}, 12500ull);   // sem lista de emissores: a emissao entra por acerto, como no plano
              qs.rtScale = 0; qs.rtTemporal = false; rig.configure(qs); gr.resetMotionHistory(); gr.setRtViewActive(true);
              const std::size_t err0 = tool::debug().count(tool::Severity::Error);
              Img two;
              for (int i = 0; i < 3; ++i) {
                (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
                gr.begin(cam, {0.2f, 0.3f, 0.4f});
                gr.setLighting(rig, vm, pm, false);
                gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
                gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
                gr.end();
                tool::u32 rw = 0, rh = 0;
                if (i == 2) (void)gr.readback(two, rw, rh);
              }
              const long long s2 = sumOf(two);
              std::printf("  RT GI dois niveis (%s): soma %lld (plano %lld), arena %zu tris, erros novos %zu\n", tag, s2, sf, arena.TriCount(), tool::debug().count(tool::Severity::Error) - err0);
              check(upOk && gr.lightPrismTwoLevel() && tool::debug().count(tool::Severity::Error) == err0 && s2 > 0 && std::llabs(s2 - sf) <= sf / 5,
                    (std::string("RT GI dois niveis (") + tag + "): com triangulos de indice global alto o quadro fecha e o GI se parece com o do caminho plano").c_str());
            }

            for (auto& m : lmats) { m.emissiveMetal[0] = 0.f; m.emissiveMetal[1] = 0.f; m.emissiveMetal[2] = 0.f; m.layer[0] = 0.f; }
            gr.setLightPrismBvh(lflat, lmats, 12399ull);
          }

          rls.rtBackend = 3; rls.rtScale = 0;
          rig.configure(rls);
          (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, vm, pm.m[0][0], pm.m[1][1], cam.nearZ, cam.farZ);
          gr.begin(cam, {0.2f, 0.3f, 0.4f});
          gr.setLighting(rig, vm, pm, false);
          gr.draw(ed.plane, tool::Mat4::identity(), floorMat);
          gr.draw(ed.cube, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
          gr.end();
          check(gr.sunShadowActive() && gr.rtReflectionsActive() && gr.rtLightPrismActive(),
                (std::string("GPU RT Hibrido (") + tag + "): DXR (Sol+Reflexo) e Light Prism (GI+AO+Local) rodam juntos").c_str());
        }
      }
      { // 3 quadros seguidos com 3000 draws sem batching (alternando 2 texturas): regressao do heap de samplers no D3D12.
        const std::size_t errBefore = tool::debug().count(tool::Severity::Error);
        tool::Texture texA; texA.w = 1; texA.h = 1; texA.id = 20000u; texA.rgba = {255, 0, 0, 255};
        tool::Texture texB; texB.w = 1; texB.h = 1; texB.id = 20001u; texB.rgba = {254, 0, 0, 255};
        tool::Camera top; top.eye = {0.f, 2.5f, 0.f}; top.target = {0.f, 0.f, 0.f}; top.up = {0.f, 0.f, -1.f};
        const tool::Mat4 tv = tool::Mat4::lookAt(top.eye, top.target, top.up), tp = top.projection(64.f, 64.f, false);
        tool::LightingSettings ls;
        tool::LightRig mrig; mrig.configure(ls);
        (void)mrig.build({}, {0.2f, 0.2f, 0.2f}, top.eye, tv, tp.m[0][0], tp.m[1][1], top.nearZ, top.farZ);
        bool ran = true;
        for (int fr = 0; fr < 3 && ran; ++fr) {
          gr.begin(top, {0.f, 0.f, 0.f});
          if (!gr.setLighting(mrig, tv, tp, false)) { ran = false; break; }
          for (tool::u32 i = 0; i < 3000; ++i) {
            tool::Material dm{{1.f, 1.f, 1.f}, 0.9f, 0.f, false, false};
            dm.albedoMap = (i & 1u) ? &texB : &texA; dm.shaderMode = 1; dm.opacity = 0.99f;
            gr.draw(ed.plane, tool::Mat4::identity(), dm);
          }
          gr.end(); dev->present();
        }
        std::vector<tool::u8> img; tool::u32 mw = 0, mh = 0;
        const bool rd = ran && gr.readback(img, mw, mh) && img.size() == 64u * 64u * 4u;
        const std::size_t c = (32u * 64u + 32u) * 4u;
        const bool manyOk = rd && dev->frameStats().draws >= 3000u && img[c] > 150 && img[c + 1] < 50 && img[c + 2] < 50 &&
                            tool::debug().count(tool::Severity::Error) == errBefore;
        check(manyOk, (std::string("3000 draws x 3 quadros sem batching (") + tag + ")").c_str());
        gr.forgetTexture(texA.id);
        gr.forgetTexture(texB.id);
      }
      gr.shutdown();
    }
    // Particle Light (flicker/noise) round-trip + collectLights
    {
      tool::Entity pe = ed.scene.world().create();
      ed.scene.world().add<Name>(pe, Name{"FireLightTest"});
      ed.scene.world().add<Transform>(pe, Transform{{1.f, 2.f, 3.f}});
      ParticleFxComp pf;
      pf.emitLight = true; pf.lightIntensity = 5.f; pf.lightRange = 12.f; pf.lightNoise = 0.4f; pf.lightNoiseSpeed = 9.f; pf.lightJitter = 0.2f;
      ed.scene.world().add<ParticleFxComp>(pe, pf);
      const tool::Json pj = saveEntity(ed.scene, pe);
      tool::Entity pe2 = loadEntity(ed.scene, pj);
      const auto* pf2 = ed.scene.world().get<ParticleFxComp>(pe2);
      check(pf2 && pf2->emitLight && std::abs(pf2->lightIntensity - 5.f) < 1e-3f && std::abs(pf2->lightNoise - 0.4f) < 1e-3f && std::abs(pf2->lightJitter - 0.2f) < 1e-3f,
            "ParticleFxComp: emitLight + flicker noise JSON round-trip");
      std::vector<tool::Light> colL; tool::Vec3 amb{};
      ed.collectLights(colL, amb);
      bool foundPt = false;
      for (const auto& l : colL) if (l.type == tool::LightType::Point && l.range > 8.f) foundPt = true;
      check(foundPt, "ParticleFxComp: collectLights emite luz dinamica com ruido de flicker");
      ed.scene.world().destroy(pe2);
      ed.scene.world().destroy(pe);
    }
    // Console interativo (etapas B-D): leitura, controle, fila com adiamento, camera do Game em Play e perf
    {
      editor::ConsoleHost& host = editor::consoleHostOf(ed);
      auto run = [&](const std::string& line) { return host.runNow(line); };
      const bool prevFreeFly = ed.view.freeFly;
      const auto prevShadows = ed.sceneInfo.render.lighting.shadows;
      const auto prevBackend = ed.sceneInfo.render.lighting.rtBackend;
      tool::Entity madeCam{};
      if (ed.principalCameras().empty()) madeCam = ed.makeCamera(true);

      // B: leitura
      const auto sl = run("scene.list");
      check(sl.ok && sl.dataJson.find("\"total\":0") == std::string::npos && sl.dataJson.find("\"entities\":[{") != std::string::npos, "console: scene.list devolve entidades");
      const tool::Entity camEnt = ed.principalCameras()[0];
      const std::string camName = ed.scene.world().get<Name>(camEnt) ? ed.scene.world().get<Name>(camEnt)->text : "";
      const auto oi = run("obj.info \"" + camName + "\"");
      check(oi.ok && oi.dataJson.find("\"Camera\"") != std::string::npos && oi.dataJson.find("\"pos\":[") != std::string::npos, "console: obj.info de um objeto conhecido (camera Principal)");
      check(run("obj.info nome_que_nao_existe_xyz").code == "not_found", "console: obj.info de nome inexistente = not_found");
      check(run("settings.get").ok && run("settings.get").text.find("rayTracing") != std::string::npos, "console: settings.get sem chave lista as chaves");
      check(run("settings.get shadows").ok && run("settings.get shadows").dataJson.find("\"value\":") != std::string::npos, "console: settings.get shadows");
      check(run("settings.get chave_xyz").code == "bad_arg", "console: settings.get de chave desconhecida = bad_arg");
      check(run("profiler.stats").ok && run("profiler.stats").dataJson.find("\"fps\":") != std::string::npos, "console: profiler.stats");
      check(run("sys.info").ok && run("sys.info").dataJson.find("\"logicalCores\":") != std::string::npos, "console: sys.info");

      // C: settings.set ida e volta, faixa e tipo
      check(run("settings.set shadows false").ok && !ed.sceneInfo.render.lighting.shadows && run("settings.get shadows").text.find("false") != std::string::npos, "console: settings.set shadows false e settings.get volta false");
      check(run("settings.set shadows true").ok && ed.sceneInfo.render.lighting.shadows, "console: settings.set shadows true");
      ed.settingsDirty = false;
      check(run("settings.set rtBackend 2").ok && ed.sceneInfo.render.lighting.rtBackend == 2 && ed.settingsDirty, "console: settings.set rtBackend 2 marca a cena como alterada");
      check(run("settings.set rtBackend 9").code == "bad_arg" && ed.sceneInfo.render.lighting.rtBackend == 2, "console: settings.set fora da faixa = bad_arg e nao altera");
      check(run("settings.set shadows talvez").code == "bad_arg", "console: settings.set de tipo errado = bad_arg");
      const auto prevAoMethod = ed.sceneInfo.render.lighting.aoMethod;
      // (a) aoMethod: ida e volta no JSON e chave ausente = GTAO (0)
      {
        tool::LightingSettings ls; ls.aoMethod = 1;
        const tool::Json saved = saveLightingSettings(ls);
        const tool::LightingSettings loaded = loadLightingSettings(saved);
        const tool::LightingSettings missing = loadLightingSettings(tool::Json::object());
        check(loaded.aoMethod == 1 && missing.aoMethod == 0, "aoMethod: JSON round-trip and missing key defaults to GTAO (0)");
      }
      // (b) console: settings.set aoMethod aceita ssao e gtao
      check(run("settings.set aoMethod ssao").ok && ed.sceneInfo.render.lighting.aoMethod == 1 && run("settings.get aoMethod").text.find("ssao") != std::string::npos,
            "console: settings.set aoMethod ssao");
      check(run("settings.set aoMethod gtao").ok && ed.sceneInfo.render.lighting.aoMethod == 0 && run("settings.get aoMethod").text.find("gtao") != std::string::npos,
            "console: settings.set aoMethod gtao");
      check(run("settings.set aoMethod hbao").code == "bad_arg" && ed.sceneInfo.render.lighting.aoMethod == 0,
            "console: settings.set aoMethod invalido = bad_arg");
      ed.sceneInfo.render.lighting.aoMethod = prevAoMethod;
      // volDustSpeed: ida e volta no JSON, ausente = 1 e console aceita/limita (0..10).
      const float prevDustSpeed = ed.sceneInfo.render.lighting.volDustSpeed;
      {
        tool::LightingSettings ls; ls.volDustSpeed = 3.5f;
        const tool::Json saved = saveLightingSettings(ls);
        const tool::LightingSettings loaded = loadLightingSettings(saved);
        const tool::LightingSettings missing = loadLightingSettings(tool::Json::object());
        check(std::fabs(loaded.volDustSpeed - 3.5f) < 1e-4f && std::fabs(missing.volDustSpeed - 1.f) < 1e-4f,
              "volDustSpeed: JSON round-trip and missing key defaults to 1");
      }
      check(run("settings.set volDustSpeed 2.5").ok && std::fabs(ed.sceneInfo.render.lighting.volDustSpeed - 2.5f) < 1e-4f &&
                run("settings.get volDustSpeed").text.find("2.5") != std::string::npos,
            "console: settings.set volDustSpeed 2.5");
      check(run("settings.set volDustSpeed -1").code == "bad_arg" && run("settings.set volDustSpeed 11").code == "bad_arg" &&
                std::fabs(ed.sceneInfo.render.lighting.volDustSpeed - 2.5f) < 1e-4f,
            "console: settings.set volDustSpeed out of range = bad_arg");
      ed.sceneInfo.render.lighting.volDustSpeed = prevDustSpeed;
      // textureFilter: ida e volta no JSON, ausente = 5, console e presets de qualidade.
      const int prevTexFilter = ed.sceneInfo.render.textureFilter;
      {
        RenderSettings rs; rs.textureFilter = 6;
        const tool::Json saved = saveRenderSettings(rs);
        const RenderSettings loaded = loadRenderSettings(saved);
        const RenderSettings missing = loadRenderSettings(tool::Json::object());
        tool::Json bad = tool::Json::object(); bad.set("textureFilter", 99);
        const RenderSettings clampedBad = loadRenderSettings(bad);
        check(loaded.textureFilter == 6 && missing.textureFilter == 5 && clampedBad.textureFilter == 6,
              "textureFilter: JSON round-trip, missing defaults to 5, out-of-range clamped");
      }
      check(run("settings.set textureFilter aniso16").ok && ed.sceneInfo.render.textureFilter == 6 &&
                run("settings.get textureFilter").text.find("aniso16") != std::string::npos,
            "console: settings.set textureFilter aniso16");
      check(run("settings.set textureFilter nearest").ok && ed.sceneInfo.render.textureFilter == 0,
            "console: settings.set textureFilter nearest");
      check(run("settings.set textureFilter aniso32").code == "bad_arg" && ed.sceneInfo.render.textureFilter == 0,
            "console: settings.set textureFilter invalid = bad_arg");
      {
        const int wantPreset[6] = {1, 2, 4, 5, 5, 6};
        bool presetsOk = true;
        for (int p = 0; p < 6; ++p) {
          RenderSettings pr; float rs = 1.f; bool rss = false; int aa = 0;
          applyGraphicsPreset(p, pr, rs, rss, aa);
          if (pr.textureFilter != wantPreset[p]) presetsOk = false;
        }
        check(presetsOk, "graphicsPreset: sets textureFilter (0 bilinear, 1 trilinear, 2 aniso4, 3/4 aniso8, 5 aniso16)");
      }
      ed.sceneInfo.render.textureFilter = prevTexFilter;
      ed.sceneInfo.render.lighting.shadows = prevShadows;
      ed.sceneInfo.render.lighting.rtBackend = prevBackend;

      // C: play/stop e camera.move (a camera do Game em Play muda de posicao)
      const Transform camBefore = *ed.scene.world().get<Transform>(camEnt);
      check(run("play").ok && ed.playing, "console: play inicia o Play");
      const tool::Camera gameBefore = ed.cameraFor(camEnt);
      check(run("camera.move 11 12 13 30 -10").ok, "console: camera.move em Play");
      const tool::Camera gameAfter = ed.cameraFor(ed.principalCameras()[0]);
      check(std::fabs(gameAfter.eye.x - 11.f) < 1e-3f && std::fabs(gameAfter.eye.y - 12.f) < 1e-3f && std::fabs(gameAfter.eye.z - 13.f) < 1e-3f &&
                (std::fabs(gameAfter.eye.x - gameBefore.eye.x) > 1e-3f || std::fabs(gameAfter.eye.y - gameBefore.eye.y) > 1e-3f),
            "console: em Play, camera.move muda a posicao da camera que a vista Game usa");
      check(run("camera.move 1 2 abc").code == "bad_arg", "console: camera.move com numero invalido = bad_arg");
      check(run("stop").ok && !ed.playing, "console: stop encerra o Play");
      host.tick();   // restaura o Transform da camera movida pelo console (Play sem snapshot)
      const auto camsAfterStop = ed.principalCameras();   // o Stop com snapshot recria as entidades: busca de novo
      const Transform* camRestoredPtr = camsAfterStop.empty() ? nullptr : ed.scene.world().get<Transform>(camsAfterStop[0]);
      const Transform camRestored = camRestoredPtr ? *camRestoredPtr : Transform{};
      check(camRestoredPtr != nullptr && std::fabs(camRestored.pos[0] - camBefore.pos[0]) < 1e-4f && std::fabs(camRestored.pos[1] - camBefore.pos[1]) < 1e-4f &&
                std::fabs(camRestored.rot[1] - camBefore.rot[1]) < 1e-4f, "console: ao parar o Play a camera volta onde estava");
      check(run("camera.move 3 4 5").ok && ed.view.freeFly && std::fabs(ed.view.flyPos.x - 3.f) < 1e-4f && std::fabs(ed.view.flyPos.z - 5.f) < 1e-4f, "console: fora do Play, camera.move posiciona a camera da Scene");

      // fila: wait segura so a origem do painel; orbit gira um passo por quadro
      ed.view.freeFly = false;
      host.submitPanel("wait 2");
      host.submitPanel("echo selftest_pos_wait_9");
      host.tick();
      check(!host.deliveredText("selftest_pos_wait_9"), "console: wait segura o proximo comando da fila");
      host.tick(); host.tick(); host.tick();
      check(host.deliveredText("selftest_pos_wait_9"), "console: depois de N quadros a fila segue");
      const float yaw0 = ed.view.yaw;
      host.submitPanel("camera.orbit 5 10");
      for (int i = 0; i < 4; ++i) host.tick();
      check(std::fabs(ed.view.yaw - yaw0) > 0.05f, "console: camera.orbit gira a camera a cada quadro");
      for (int i = 0; i < 14; ++i) host.tick();
      check(!host.busy(), "console: orbit termina depois dos quadros pedidos");
      check(run("camera.orbit 1 0").code == "bad_arg" && run("camera.orbit 1 3601").code == "bad_arg" && run("wait 0").code == "bad_arg", "console: quadros fora de 1..3600 = bad_arg");
      check(run("perf.bench 5").code == "bad_arg", "console: perf.bench com menos de 10 quadros = bad_arg");

      // perf.bench: roda 20 quadros pela fila e responde com data
      host.submitPanel("perf.bench 20 0");
      for (int i = 0; i < 80 && host.busy(); ++i) { ed.prof.beginFrame(); host.tick(); }
      check(host.deliveredStartsWith("bench: 20 quadros"), "console: perf.bench termina e responde com as estatisticas");

      { // features de render, presets, perf.snapshot/perf.sweep, cull.stats e roteiro (console_features.hpp)
        auto& L = ed.sceneInfo.render.lighting;
        check(run("feature.list").ok && run("feature.list").text.find("rt.gi") != std::string::npos && run("feature.list").dataJson.find("\"name\":\"gtao\"") != std::string::npos, "console: feature.list lista as features com estado");
        L.rtGi = false;
        const auto on = run("feature.on rt.gi");
        check(on.ok && L.rtGi && on.text == "rt.gi = on", "console: feature.on liga e responde o novo estado");
        check(run("feature.off rt.gi").ok && !L.rtGi && run("feature.toggle rt.gi").ok && L.rtGi && run("feature.toggle rt.gi").ok && !L.rtGi, "console: feature.off e feature.toggle de ida e volta");
        check(run("feature.on nao.existe").code == "bad_arg" && run("feature.on rt.backend").code == "bad_arg" && run("feature.on").code == "missing_arg", "console: feature.on valida nome e tipo");
        check(run("feature.set rt.backend dxr").ok && L.rtBackend == 2 && run("feature.set rt.backend vulkan").code == "bad_arg" && L.rtBackend == 2, "console: feature.set de valor valida e nao altera no erro");
        check(run("feature.set occlusion cpu").ok && ed.sceneInfo.render.occlusionMode == "cpu", "console: feature.set occlusion cpu");
        check(run("preset.perf turbo").code == "bad_arg" && run("preset.perf minimal").ok && !L.rayTracing && !L.probeGi && !L.ssao && !L.bloom && !L.volumetric, "console: preset.perf minimal desliga o pesado e recusa nome invalido");
        check(run("preset.perf raster").ok && !L.rayTracing && L.probeGi && L.ssao && L.aoMethod == 0, "console: preset.perf raster = sondas + GTAO sem RT");
        check(run("perf.snapshot 5").code == "bad_arg" && run("perf.snapshot 20 warmup=900").code == "bad_arg", "console: perf.snapshot valida os argumentos");
        check(run("cull.stats").ok && run("cull.stats").dataJson.find("\"drawCalls\":") != std::string::npos, "console: cull.stats responde as contagens");

        host.submitPanel("perf.snapshot 10 warmup=1");
        for (int i = 0; i < 400 && host.busy(); ++i) { ed.prof.beginFrame(); host.tick(); }
        check(host.deliveredStartsWith("snapshot: 10 quadros"), "console: perf.snapshot termina e responde");

        const tool::LightingSettings Lbefore = L;
        const std::string occBefore = ed.sceneInfo.render.occlusionMode;
        const bool skyBefore = ed.sceneInfo.sky.enabled, sssBefore = ed.sssCurve.enabled, dirtyBefore = ed.settingsDirty;
        host.submitPanel("perf.sweep 10 warmup=1");
        for (int i = 0; i < 3000 && host.busy(); ++i) { ed.prof.beginFrame(); host.tick(); }
        check(host.deliveredStartsWith("perf.sweep: 10 quadros") && host.deliveredStartsWith("perf.sweep: 10 quadros por passo"), "console: perf.sweep termina e responde a tabela");
        check(L.rayTracing == Lbefore.rayTracing && L.rtGi == Lbefore.rtGi && L.rtAo == Lbefore.rtAo && L.probeGi == Lbefore.probeGi && L.ssao == Lbefore.ssao && L.aoMethod == Lbefore.aoMethod &&
              L.volumetric == Lbefore.volumetric && L.shadows == Lbefore.shadows && L.bloom == Lbefore.bloom && L.rtBackend == Lbefore.rtBackend && L.pointShadowLights == Lbefore.pointShadowLights &&
              ed.sceneInfo.render.occlusionMode == occBefore && ed.sceneInfo.sky.enabled == skyBefore && ed.sssCurve.enabled == sssBefore && ed.settingsDirty == dirtyBefore,
              "console: perf.sweep restaura as configuracoes ao terminar");

        const auto sp = std::filesystem::temp_directory_path() / "selftest_console_script.txt";
        { std::ofstream sf(sp); sf << "# roteiro\necho selftest_script_1\nwait 2\n\necho selftest_script_2\n"; }
        std::string serr;
        check(host.startScript(sp.string(), serr), "console: startScript le o arquivo");
        for (int i = 0; i < 60 && !host.scriptDone(); ++i) { ed.prof.beginFrame(); host.tick(); }
        check(host.scriptDone() && host.deliveredText("selftest_script_2"), "console: roteiro roda as linhas em ordem com wait e termina");
        std::error_code sec; std::filesystem::remove(sp, sec);
      }

      if (ed.playing) ed.stopPlay();
      if (ed.scene.world().alive(madeCam)) ed.scene.world().destroy(madeCam);
      ed.view.freeFly = prevFreeFly;
    }
  }
}

} // namespace editor
