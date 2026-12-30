#pragma once
// Verificacoes de textura de material com GPU, usadas pelo gpu_test (320 x 180, plano visto de cima, le o pixel do centro).
#include "tool/render/bc7.hpp"
#include "tool/render/bc_encode.hpp"
#include "tool/render/gpu_renderer.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace gpu_checks {

struct TopView {
  tool::GpuRenderer& gpu; tool::rhi::IDevice& dev; tool::LightRig& rig;
  tool::Camera cam{};
  bool quiet = false;   // lacos de muitos quadros: nao imprime cada um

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
    if (!quiet || !ok) std::printf("%s: R=%d G=%d B=%d (esperado %d %d %d) %s\n", what, c[0], c[1], c[2], r, g, b, ok ? "ok" : "FALHA");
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

// Borda do sprite: folha com `cells` celulas de `cw` x `ch` pixels, uma vermelha e as outras verdes. Devolve o maior verde lido no
// quadro (-1 = nao leu). A vermelha e a unica desenhada: qualquer verde veio da celula vizinha ou da repeticao da imagem.
inline int spriteEdgeGreen(TopView& v, int cells, int cw, int ch, float scale, bool clamp) {
  static tool::u64 id = 10100u;
  tool::Texture t; t.w = tool::u32(cells * cw); t.h = tool::u32(ch); t.id = ++id; t.rgba.resize(size_t(t.w) * t.h * 4u);
  for (tool::u32 y = 0; y < t.h; ++y) for (tool::u32 x = 0; x < t.w; ++x) {
    tool::u8* p = &t.rgba[(size_t(y) * t.w + x) * 4u];
    const bool red = x / tool::u32(cw) == 1u;
    p[0] = red ? 220 : 0; p[1] = red ? 0 : 220; p[2] = 0; p[3] = 255;
  }
  const tool::Mesh plane = tool::Mesh::plane(1.f); v.gpu.forget(plane);
  tool::Material m{{1, 1, 1}, 1.f, 0.f, false, false};
  m.albedoMap = &t; m.shaderMode = 1; m.alphaBlend = true; m.doubleSided = true; m.clampToRect = clamp;
  m.uvTiling[0] = m.uvOffset[0] = 1.f / float(cells);
  const tool::Mat4 view = tool::Mat4::lookAt(v.cam.eye, v.cam.target, v.cam.up), proj = v.cam.projection(320, 180);
  int green = -1;
  v.gpu.begin(v.cam, {0, 0, 0});
  if (v.gpu.setLighting(v.rig, view, proj)) {
    v.gpu.draw(plane, tool::Mat4::scale({scale, scale, scale}), m);
    v.gpu.end(); v.dev.present();
    std::vector<tool::u8> img; tool::u32 w = 0, h = 0;
    if (v.gpu.readback(img, w, h)) {
      int red = 0;
      for (size_t i = 0; i + 3 < img.size(); i += 4) { green = std::max(green, int(img[i + 1])); red = std::max(red, int(img[i])); }
      if (red < 200) green = -1;   // o sprite nem apareceu
    }
  }
  v.gpu.forget(plane); v.gpu.forgetTexture(t.id);
  return green;
}
inline bool spriteEdgeStaysClean(TopView& v) {
  struct Case { const char* what; int cells, cw, ch; float scale; int leak; };
  bool ok = true;
  for (const Case& c : {Case{"ampliado", 4, 8, 8, 1.f, 40}, Case{"reduzido", 4, 64, 64, 0.15f, 0}, Case{"reduzido, celula impar", 5, 37, 41, 0.12f, 40}}) {
    const int loose = spriteEdgeGreen(v, c.cells, c.cw, c.ch, c.scale, false), kept = spriteEdgeGreen(v, c.cells, c.cw, c.ch, c.scale, true);
    const bool good = loose >= c.leak && kept >= 0 && kept <= 3;   // controle: solto TEM de vazar. Celula par reduz sem misturar a vizinha (leak 0)
    std::printf("borda do sprite, %s: verde solto %d, preso %d (esperado >= %d e 0) %s\n", c.what, loose, kept, c.leak, good ? "ok" : "FALHA");
    ok = good && ok;
  }
  return ok;
}

// Espelho planar: uma caixa que so recebe luz ambiente. O reflexo usa a textura neutra de oclusao (1x1); lida fora do
// tamanho, ela valia 0 e a caixa refletida saia preta.
inline bool mirrorKeepsAmbient(TopView& v) {
  const tool::Mesh floor = tool::Mesh::plane(4.f), box = tool::Mesh::cube(2.f);
  v.gpu.forget(floor); v.gpu.forget(box);
  tool::Material m{{0.8f, 0.8f, 0.8f}, 1.f, 0.f, false, false}; m.doubleSided = true;
  tool::Material dark = m; dark.albedo = {0, 0, 0};
  tool::render::mirror::Settings s; s.on = true; s.resScale = 1.f;
  const tool::Camera saved = v.cam;
  v.cam.eye = {0, 1.f, 2.f}; v.cam.up = {0, 1, 0};
  const tool::Mat4 view = tool::Mat4::lookAt(v.cam.eye, v.cam.target, v.cam.up), proj = v.cam.projection(320, 180);
  auto center = [&](bool withBox) {   // soma dos canais no centro; -1 = nao leu
    std::vector<tool::u8> img; tool::u32 w = 0, h = 0;
    for (int i = 0; i < 2; ++i) {
      v.gpu.begin(v.cam, {0, 0, 0});
      if (!v.gpu.setLighting(v.rig, view, proj)) return -1;
      v.gpu.drawMirror(floor, tool::Mat4{}, dark, s);
      if (withBox) v.gpu.draw(box, tool::Mat4::translation({0, 1.f, -3.f}), m);
      v.gpu.end(); v.dev.present();
    }
    if (!v.gpu.readback(img, w, h) || img.size() != 320u * 180u * 4u) return -1;
    const tool::u8* c = &img[(90u * 320u + 160u) * 4u];
    return c[0] + c[1] + c[2];
  };
  const int empty = center(false), lit = center(true);
  v.cam = saved; v.gpu.forget(floor); v.gpu.forget(box);
  const bool ok = empty >= 0 && lit > empty + 60;
  std::printf("luz ambiente no espelho: sem caixa %d, com caixa %d (esperado: bem mais claro) %s\n", empty, lit, ok ? "ok" : "FALHA");
  return ok;
}

// Blocos do compressor nativo lidos pela GPU: BC7 com a cor certa e BC4 (1 canal) como cinza, nao como vermelho.
inline bool nativeBlocksKeepColor(TopView& v) {
  const tool::Mesh plane = tool::Mesh::plane(1.f); v.gpu.forget(plane);
  bool ok = true;
  auto test = [&](const char* what, tool::u64 id, int r, int g, int b, auto encode, std::vector<std::vector<tool::u8>> tool::Texture::*levels) {
    std::vector<tool::u8> px(64u); for (size_t i = 0; i < 64u; i += 4) { px[i] = tool::u8(r); px[i + 1] = tool::u8(g); px[i + 2] = tool::u8(b); px[i + 3] = 255; }
    tool::Texture t; t.w = t.h = 4; t.id = id; (t.*levels).resize(1); encode(px.data(), 4u, 4u, (t.*levels)[0]);
    tool::Material m{{1, 1, 1}, 1.f, 0.f, false, false}; m.albedoMap = &t; m.shaderMode = 1;
    ok = v.centerIs(what, r, g, b, [&] { v.gpu.draw(plane, tool::Mat4{}, m); }) && ok;
    v.gpu.forgetTexture(id);
  };
  test("textura BC7", 10016u, 220, 40, 30, tool::render::encodeBc7, &tool::Texture::bc7Mips);
  test("textura BC4 (cinza)", 10017u, 140, 140, 140, tool::render::bc::encodeBc4, &tool::Texture::bc4Mips);
  v.gpu.forget(plane);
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

// Um objeto entregue direto ao renderer: a memoria de GPU cresce exatamente o que a malha e a textura pedem, e volta ao soltar.
inline bool objectMemoryIsExact(TopView& v) {
  const tool::rhi::MemoryLedger* mem = v.dev.memory();
  if (!mem) { std::printf("memoria por objeto: este backend nao conta\n"); return false; }
  const tool::Mesh plane = tool::Mesh::plane(1.f); v.gpu.forget(plane);
  tool::Material m{{1, 1, 1}, 1.f, 0.f, false, false}; m.shaderMode = 1;
  auto draw = [&] { v.centerIs("memoria por objeto", 255, 255, 255, [&] { v.gpu.draw(plane, tool::Mat4{}, m); }); };
  v.quiet = true;   // deixa sair da memoria os alvos dos efeitos que os testes anteriores usaram (lazy_target.hpp)
  auto settle = [&] { for (tool::u64 i = 0; i < tool::render::LazyTarget::kKeepFrames + 2; ++i) draw(); };
  settle(); v.gpu.forget(plane);
  const tool::u64 base = mem->total();
  draw();
  const tool::u64 mesh = mem->total() - base;
  tool::Texture t; t.w = 1024; t.h = 1024; t.id = 10015u;   // BC1 branco: 512 KB no nivel 0, 699.064 bytes com os 11 mips
  tool::u64 want = 0;
  for (tool::u32 s = 1024;; s /= 2) {
    const size_t blocks = static_cast<size_t>((s + 3) / 4) * ((s + 3) / 4);
    std::vector<tool::u8> b(blocks * 8, 0); for (size_t i = 0; i < blocks; ++i) for (int k = 0; k < 4; ++k) b[i * 8 + k] = 255;
    want += b.size(); t.bc1Mips.push_back(std::move(b));
    if (s == 1) break;
  }
  m.albedoMap = &t;
  draw();
  const tool::u64 tex = mem->total() - base - mesh;
  for (int i = 0; i < 20; ++i) draw();
  const tool::u64 steady = mem->total() - base - mesh;
  v.gpu.forget(plane); v.gpu.forgetTexture(t.id);
  const tool::u64 after = mem->total() - base;
  // Bloom: com aliasing ativo, full-res (320*180*8) e reaproveitado e so half-res (160*90*16) aloca; sem aliasing, soma ambos.
  const char* aliasEnv = std::getenv("TOOL_RT_ALIAS");
  const bool aliasOff = aliasEnv && aliasEnv[0] == '0' && aliasEnv[1] == '\0';
  draw(); const tool::u64 idle = mem->total(), wantBloom = aliasOff ? (320u * 180u * 8u + 160u * 90u * 16u) : (160u * 90u * 16u);
  v.gpu.setBloom(true, 0.f); draw(); const tool::u64 bloom = mem->total() - idle;
  v.gpu.setBloom(false, 0.f); settle(); draw(); const tool::u64 left = mem->total() - idle; v.gpu.forget(plane); v.quiet = false;
  std::printf("alvos do bloom: %llu bytes ligado (esperado %llu), %llu depois de desligar\n", static_cast<unsigned long long>(bloom),
              static_cast<unsigned long long>(wantBloom), static_cast<unsigned long long>(left));
  std::printf("memoria por objeto: malha %llu, textura %llu (esperado %llu), 20 quadros depois %llu, ao soltar %llu\n",
              static_cast<unsigned long long>(mesh), static_cast<unsigned long long>(tex), static_cast<unsigned long long>(want),
              static_cast<unsigned long long>(steady), static_cast<unsigned long long>(after));
  return mesh > 0 && mesh < 4096 && tex == want && steady == want && after == 0 && bloom >= wantBloom && bloom < wantBloom + 4096 && left < 4096;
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
