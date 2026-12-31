// Autoteste: o raio de hardware sombreia o ponto atingido com a normal da superficie, nao com a direcao do raio.
// Um bloco fica acima do quadro e so aparece no espelho do chao. O sol vem exatamente de lado: a face da frente e a de baixo do
// bloco e o proprio chao recebem zero. Ligar o sol nao pode mudar a imagem; com a normal trocada, metade do reflexo acende.
#pragma once
#include "selftest_rhi.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace editor {

struct RtNormalScene {
  const tool::Mesh& plane;
  const tool::Mesh& cube;
  bool viaEntityManager;
};

inline std::vector<tool::u8> renderRtNormalScene(tool::GpuRenderer& gr, const RtNormalScene& sc, tool::f32 sunIntensity) {
  using namespace tool;
  Material mirror; mirror.albedo = {0.9f, 0.9f, 0.9f}; mirror.roughness = 0.02f; mirror.metallic = 1.f;
  Material wall; wall.albedo = {0.8f, 0.8f, 0.8f}; wall.roughness = 0.9f; wall.doubleSided = false;
  const Mat4 floorM = Mat4::scale({20.f, 1.f, 20.f});
  const Mat4 wallM = Mat4::translation({0.f, 6.f, -1.5f}) * Mat4::scale({8.f, 4.f, 1.f});

  render::EntityManager em;
  if (sc.viaEntityManager) {
    const render::EmMaterialId matId = em.registerMaterial(render::EmMaterialKey{});
    const auto add = [&](const Mesh& m, const Mat4& w, const Material& mat) {
      render::EntityManager::ProxyDesc d;
      d.mesh = em.registerMesh(m); d.material = matId; d.world = w;
      d.params = render::makeProxyParams(mat); render::setProxyReflectionBits(d.params, 3u);
      d.flags = render::kProxyVisible | render::kProxyCastShadow;
      (void)em.add(d);
    };
    add(sc.plane, floorM, mirror); add(sc.cube, wallM, wall);
    gr.setEntityManager(&em);
  }

  LightingSettings ls;
  ls.rayTracing = true; ls.rtBackend = 2; ls.rtScale = 0; ls.rtDenoise = false; ls.rtTemporal = false;
  ls.rtReflections = true; ls.rtReflectionDistance = 60.f;
  LightRig rig; rig.configure(ls);
  Camera cam; cam.eye = {0.f, 3.f, 6.f}; cam.target = {0.f, 0.f, 1.f};
  const Mat4 view = Mat4::lookAt(cam.eye, cam.target, cam.up), proj = cam.projection(64.f, 64.f, false);
  Light sun; sun.type = LightType::Directional; sun.direction = {-1.f, 0.f, 0.f}; sun.intensity = sunIntensity;
  const std::vector<Light> lights{sun};
  (void)rig.build(lights, {0.1f, 0.1f, 0.1f}, cam.eye, view, proj.m[0][0], proj.m[1][1], cam.nearZ, cam.farZ);
  gr.begin(cam, {0.1f, 0.1f, 0.1f});
  gr.setLighting(rig, view, proj, false);
  if (!sc.viaEntityManager) { gr.draw(sc.plane, floorM, mirror); gr.draw(sc.cube, wallM, wall); }
  gr.end();
  std::vector<u8> px; u32 w = 0, h = 0;
  if (!gr.readback(px, w, h)) px.clear();
  gr.setEntityManager(nullptr);
  return px;
}

// Maior diferenca de um canal entre duas imagens; -1 quando elas nao podem ser comparadas.
inline int maxChannelDiff(const std::vector<tool::u8>& a, const std::vector<tool::u8>& b) {
  if (a.empty() || a.size() != b.size()) return -1;
  int worst = 0;
  for (size_t i = 0; i < a.size(); ++i) if (i % 4 != 3) worst = std::max(worst, std::abs(int(a[i]) - int(b[i])));
  return worst;
}

template <class Check>
void selfTestRtNormals(tool::GpuRenderer& gr, const tool::Mesh& plane, const tool::Mesh& cube, const char* tag, const Check& check) {
  for (const bool em : {false, true}) {
    const RtNormalScene sc{plane, cube, em};
    const std::vector<tool::u8> dim = renderRtNormalScene(gr, sc, 0.001f), lit = renderRtNormalScene(gr, sc, 12.f);
    const int diff = maxChannelDiff(dim, lit);
    std::printf("  normais do RT (%s, %s): maior diferenca com o sol de lado %d/255\n", tag, em ? "Entity Manager" : "objeto solto", diff);
    check(diff >= 0 && diff <= 3, (std::string("RT DXR (") + tag + (em ? ", Entity Manager" : ", objeto solto") + "): acerto usa a normal da superficie").c_str());
  }
}

// Regressao lpEmBuf_: reflexos DXR sem GI, sem sombras e sem BVH da Light Prism executam limpo.
template <class Check>
void selfTestReflectionsOnly(tool::GpuRenderer& gr, tool::LightRig& rig, const std::vector<tool::Light>& lights, const tool::Camera& cam,
                             const tool::Mesh& floor, const tool::Material& floorMat, const tool::Mesh& box, const tool::Material& boxMat,
                             const char* tag, const Check& check) {
  tool::LightingSettings ls;
  ls.rayTracing = true; ls.rtBackend = 0;
  ls.rtReflections = true; ls.rtReflectionDistance = 40.f;
  ls.rtGi = false; ls.rtShadows = false;
  rig.configure(ls);
  const tool::Mat4 view = tool::Mat4::lookAt(cam.eye, cam.target, cam.up), proj = cam.projection(64.f, 64.f, false);
  (void)rig.build(lights, {0.3f, 0.4f, 0.5f}, cam.eye, view, proj.m[0][0], proj.m[1][1], cam.nearZ, cam.farZ);
  gr.begin(cam, {0.2f, 0.3f, 0.4f});
  gr.setLighting(rig, view, proj, false);
  gr.draw(floor, tool::Mat4::identity(), floorMat);
  gr.draw(box, tool::Mat4::translation({0.f, 1.f, 0.f}), boxMat);
  gr.end();
  check(gr.rtReflectionsActive(), (std::string("GPU RT DXR sem GI (") + tag + "): rtReflections executa limpo sem lpEmBuf_ nulo").c_str());
}

} // namespace editor
