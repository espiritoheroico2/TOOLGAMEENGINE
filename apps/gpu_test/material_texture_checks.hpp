#pragma once
// Verificacoes de textura de material com GPU, usadas pelo gpu_test (320 x 180, plano visto de cima, le o pixel do centro).
#include "tool/render/gpu_renderer.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace gpu_checks {

struct TopView {
  tool::GpuRenderer& gpu; tool::rhi::IDevice& dev; tool::LightRig& rig;
  tool::Camera cam{};

  TopView(tool::GpuRenderer& g, tool::rhi::IDevice& d, tool::LightRig& r) : gpu(g), dev(d), rig(r) {
    cam.eye = {0, 2.5f, 0}; cam.target = {0, 0, 0}; cam.up = {0, 0, -1};
  }
  // Desenha um quadro com `draw` e compara o centro com a cor esperada.
  template <class F> bool centerIs(const char* what, int r, int g, int b, F&& draw) {
    const tool::Mat4 v = tool::Mat4::lookAt(cam.eye, cam.target, cam.up), p = cam.projection(320, 180);
    gpu.begin(cam, {0, 0, 0});
    if (!gpu.setLighting(rig, v, p)) return false;
    draw();
    gpu.end(); dev.present();
    std::vector<tool::u8> img; tool::u32 w = 0, h = 0;
    if (!gpu.readback(img, w, h) || img.size() != 320u * 180u * 4u) return false;
    const tool::u8* c = &img[(90u * 320u + 160u) * 4u];
    const bool ok = std::abs(c[0] - r) <= 3 && std::abs(c[1] - g) <= 3 && std::abs(c[2] - b) <= 3;
    std::printf("%s: R=%d G=%d B=%d (esperado %d %d %d) %s\n", what, c[0], c[1], c[2], r, g, b, ok ? "ok" : "FALHA");
    return ok;
  }
};

inline tool::Texture solid(tool::u64 id, tool::u8 r, tool::u8 g, tool::u8 b, tool::u8 a = 255) {
  tool::Texture t; t.w = 1; t.h = 1; t.id = id; t.rgba = {r, g, b, a};
  return t;
}

// Sprite (sem luz + alfa da textura): a cor da imagem tem de sair exata. O bit do alfa (23) deixa as opcoes do material no
// limite do float, onde somar 0,5 muda o valor: a textura sumia e o objeto recebia luz.
inline bool spriteKeepsTexture(TopView& v) {
  const tool::Texture tex = solid(10010u, 220, 40, 30);
  const tool::Mesh plane = tool::Mesh::plane(1.f); v.gpu.forget(plane);
  tool::Material m{{1, 1, 1}, 1.f, 0.f, false, false};
  m.albedoMap = &tex; m.shaderMode = 1; m.alphaBlend = true; m.doubleSided = true;
  bool ok = v.centerIs("sprite com textura", 220, 40, 30, [&] { v.gpu.draw(plane, tool::Mat4{}, m); });
  const tool::Texture clear = solid(10013u, 220, 40, 30, 0);   // texel transparente: aparece o fundo
  m.albedoMap = &clear;
  ok = v.centerIs("sprite com texel transparente", 0, 0, 0, [&] { v.gpu.draw(plane, tool::Mat4{}, m); }) && ok;
  v.gpu.forget(plane); v.gpu.forgetTexture(tex.id); v.gpu.forgetTexture(clear.id);
  return ok;
}

// Textura que nao sobe para a GPU (aqui, um mip com tamanho errado): avisa UMA vez, nao a cada quadro nem em silencio.
inline bool brokenTextureWarnsOnce(TopView& v) {
  tool::Texture t; t.w = 8; t.h = 8; t.id = 10014u; t.bc1Mips = {std::vector<tool::u8>(32u), std::vector<tool::u8>(3u)};
  const tool::Mesh plane = tool::Mesh::plane(1.f); v.gpu.forget(plane);
  tool::Material m{{1, 1, 1}, 1.f, 0.f, false, false}; m.albedoMap = &t; m.shaderMode = 1;
  const size_t before = tool::debug().count(tool::Severity::Warning);
  for (int i = 0; i < 3; ++i) v.centerIs("textura quebrada", 255, 255, 255, [&] { v.gpu.draw(plane, tool::Mat4{}, m); });
  const size_t warned = tool::debug().count(tool::Severity::Warning) - before;
  std::printf("textura quebrada: %zu aviso(s) em 3 quadros (esperado 1)\n", warned);
  v.gpu.forget(plane); v.gpu.forgetTexture(t.id);
  return warned == 1u;
}

// Entity Manager trocado por outro com a mesma quantidade de grupos (troca de API, recarga de assets): vale a textura do novo.
inline bool newEntityManagerKeepsItsTexture(TopView& v) {
  if (!v.gpu.entityManagerSupported()) { std::printf("troca de Entity Manager: sem suporte neste backend, nao testado\n"); return true; }
  const tool::Texture a = solid(10011u, 220, 40, 30), b = solid(10012u, 30, 60, 200);
  const tool::Mesh plane = tool::Mesh::plane(1.f);
  bool ok = true;
  for (const auto& [tex, r, g, bl] : {std::tuple{&a, 220, 40, 30}, std::tuple{&b, 30, 60, 200}}) {
    tool::render::EntityManager em;
    tool::Material m{{1, 1, 1}, 1.f, 0.f, false, false}; m.albedoMap = tex; m.shaderMode = 1;
    tool::render::EntityManager::ProxyDesc d;
    d.mesh = em.registerMesh(plane); d.material = em.registerMaterial(tool::render::makeMaterialKey(m));
    d.params = tool::render::makeProxyParams(m); d.flags = tool::render::kProxyVisible;
    em.add(d);
    v.gpu.setEntityManager(&em);
    ok = v.centerIs("troca de Entity Manager", r, g, bl, [] {}) && v.gpu.entityManagerUsedLastFrame() && ok;
    v.gpu.setEntityManager(nullptr);
  }
  v.gpu.forgetTexture(a.id); v.gpu.forgetTexture(b.id);
  return ok;
}

} // namespace gpu_checks
