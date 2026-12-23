// Texturas de um modelo so sobem para a RAM pelo no que as usa. Antes, um cubo que apontava para um no do Bistro
// externo carregava as centenas de texturas do arquivo inteiro (1,5 GB).
#include "../project.hpp"
#ifndef TESTE_SEM_RELEVO
#include "../normal_map_gen.hpp"
#endif

#include <cstdio>
#include <cstring>
#include <fstream>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { ++fails; std::printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

namespace fs = std::filesystem;

static void writeTga(const fs::path& p, unsigned char r) {   // TGA 2x2 sem compressao
  unsigned char b[18 + 12] = {0, 0, 2}; b[12] = 2; b[14] = 2; b[16] = 24;
  for (int i = 0; i < 4; ++i) b[18 + i * 3 + 2] = r;
  std::ofstream(p, std::ios::binary).write(reinterpret_cast<char*>(b), sizeof b);
}

int main() {
  const fs::path root = fs::temp_directory_path() / "toolengine_model_textures";
  std::error_code ec; fs::remove_all(root, ec); fs::create_directories(root / "Assets");
  writeTga(root / "Assets/a.tga", 200); writeTga(root / "Assets/b.tga", 90);
  const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0}, uv[6] = {0, 0, 1, 0, 0, 1};
  { std::ofstream o(root / "Assets/m.bin", std::ios::binary); o.write(reinterpret_cast<const char*>(pos), 36); o.write(reinterpret_cast<const char*>(uv), 24); }
  std::ofstream(root / "Assets/m.gltf") << R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1]}],
    "nodes":[{"name":"A","mesh":0},{"name":"B","mesh":1}],
    "meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"material":0}]},{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"material":1}]}],
    "materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}},{"pbrMetallicRoughness":{"baseColorTexture":{"index":1}}}],
    "textures":[{"source":0},{"source":1}],"images":[{"uri":"a.tga"},{"uri":"b.tga"}],
    "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":1,"componentType":5126,"count":3,"type":"VEC2"}],
    "bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":24}],
    "buffers":[{"uri":"m.bin","byteLength":60}]})";

  editor::Project proj; proj.root = root;
  editor::AssetLib lib(&proj);
  int freed = 0; lib.onTextureForget = [&](tool::u64) { ++freed; };   // clear() avisa cada textura que estava na RAM
  const std::string rel = "Assets/m.gltf";

  const auto* lm = lib.model(rel);
  CHECK(lm && lm->data.nodes.size() >= 2 && lm->data.parts.size() == 2);
  lib.clear();
  CHECK(freed == 0);   // abrir o modelo nao decodifica textura
#ifndef TESTE_ANTES
  int a = -1, b = -1;
  auto nodes = [&](const auto* m) { for (std::size_t n = 0; n < m->data.nodes.size(); ++n) { if (m->data.nodes[n].name == "A") a = int(n); if (m->data.nodes[n].name == "B") b = int(n); } };
  auto albedo = [&](const auto* m, int n) { return m->data.parts[std::size_t(m->data.nodes[std::size_t(n)].parts[0])].material.albedoMap; };
  lm = lib.model(rel); nodes(lm);
  CHECK(a >= 0 && b >= 0);
  lm = lib.modelForNode(rel, a);
  CHECK(albedo(lm, a) && !albedo(lm, b));       // so a do no pedido
  freed = 0; lib.clear(); CHECK(freed == 1);
  lib.loadNodeTextures(rel, {a, b, 99, -1});    // em lote (abertura da cena); no inexistente e ignorado
  lm = lib.model(rel); CHECK(albedo(lm, a) && albedo(lm, b));
  CHECK(albedo(lm, a) == lib.texture("Assets/a.tga"));

  // Textura editada ou descartada: a parte nao pode ficar com o ponteiro antigo.
  lib.reloadTexture("Assets/a.tga"); CHECK(!albedo(lib.model(rel), a));
  lm = lib.modelForNode(rel, a); CHECK(albedo(lm, a) && albedo(lm, a) == lib.texture("Assets/a.tga"));
  lib.invalidate("Assets/b.tga"); CHECK(!albedo(lib.model(rel), b));
  lm = lib.modelForNode(rel, b); CHECK(albedo(lm, b) && albedo(lm, b) == lib.texture("Assets/b.tga"));

  // Imagem estragada ao abrir e consertada depois: o no tem de voltar a carrega-la, pelos dois caminhos do editor.
  for (int way = 0; way < 2; ++way) {
    lib.clear(); std::ofstream(root / "Assets/a.tga", std::ios::binary) << "x";
    lm = lib.modelForNode(rel, a); CHECK(lm && !albedo(lm, a));
    writeTga(root / "Assets/a.tga", 120);
    const auto before = lib.serial();   // o Entity Manager e a GI so refazem o material quando o serial sobe
    if (way == 0) lib.reloadTexture("Assets/a.tga"); else lib.clearFailedTexture("Assets/a.tga");
    CHECK(lib.serial() > before);
    lm = lib.modelForNode(rel, a); CHECK(albedo(lm, a));
  }
  {   // recarga com a decodificacao ainda na fila: quem esperava a textura tem de pedir de novo
    lib.clear(); lib.setAsyncTextures(true); (void)lib.textureAsync("Assets/a.tga");
    const auto before = lib.serial(); lib.reloadTexture("Assets/a.tga"); CHECK(lib.serial() > before);
    lib.setAsyncTextures(false);
  }
  // Depois de clear() (troca de API), o primeiro pedido traz de volta, juntos, os nos que estavam em uso.
  lib.clear(); lib.loadNodeTextures(rel, {}); lib.loadNodeTextures(rel, {a, b});
  lib.clear(); lm = lib.modelForNode(rel, a); CHECK(albedo(lm, a) && albedo(lm, b));
  lib.clear(); lib.loadNodeTextures(rel, {a}); CHECK(!albedo(lib.model(rel), b));   // abrir cena diz o que usa: esquece o resto

  // DDS com mips: o mip 0 fica na RAM uma vez so, e a leitura na CPU (relevo, GI, Software) continua igual.
  {
    std::string d(128 + 32 + 8, '\0');   // BC1 8x8 + mip 4x4
    auto put = [&](std::size_t o, unsigned v) { std::memcpy(&d[o], &v, 4); };
    std::memcpy(&d[0], "DDS ", 4); put(4, 124); put(8, 0x20000); put(12, 8); put(16, 8); put(28, 2); put(76, 32); std::memcpy(&d[84], "DXT1", 4);
    for (std::size_t o = 128; o < d.size(); o += 8) { d[o] = 0; d[o + 1] = static_cast<char>(0xF8); }   // vermelho puro
    std::ofstream(root / "Assets/d.dds", std::ios::binary).write(d.data(), static_cast<std::streamsize>(d.size()));
    const tool::Texture* t = lib.texture("Assets/d.dds");
    CHECK(t && t->hasBc1Mips() && t->bc1Mips.size() == 2 && t->bc1.empty());
    unsigned char c[4] = {}; if (t) t->texel(0.5f, 0.5f, c);
    CHECK(c[0] == 255 && c[1] == 0 && c[2] == 0 && c[3] == 255);
#ifndef TESTE_SEM_RELEVO
    const auto h = t ? editor::heightFromTexture(*t) : std::vector<float>{};   // antes indexava rgba vazio
    CHECK(h.size() == 64 && h[0] > 0.298f && h[0] < 0.300f && h[63] == h[0]);
#endif
  }
#endif
  lib.clear(); fs::remove_all(root, ec);
  std::printf("%s (%d falha(s))\n", fails ? "FALHOU" : "TODOS OS TESTES PASSARAM", fails);
  return fails ? 1 : 0;
}
