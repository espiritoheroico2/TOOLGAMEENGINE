// Teste unitario de shader_bake.hpp e compatibilidade de material_asset.hpp com shaderGraph. Sem janela e sem GPU.
#include "material_asset.hpp"
#include "shader_bake.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {
int run = 0, failed = 0;
void Check(bool ok, const char* expr, int line) {
  ++run;
  if (!ok) {
    ++failed;
    std::fprintf(stderr, "[FAIL] line %d: %s\n", line, expr);
  }
}
#define CHECK(expr) Check((expr), #expr, __LINE__)

namespace sg = editor::shader_graph;
namespace sb = editor::shader_bake;
namespace ma = editor::material_asset;

bool approx(float a, float b, float eps = 1e-3f) { return std::abs(a - b) <= eps; }
bool nearByte(tool::u8 a, int b) { return std::abs(static_cast<int>(a) - b) <= 1; }
}  // namespace

int main() {
  // 1. Grafo simples cor solida (0.2, 0.6, 0.8) -> todos os pixels da textura assada 16x16 tem a cor esperada.
  {
    sg::Graph g;
    const int c = g.add(sg::Op::Constant, "Color");
    g.nodes[static_cast<std::size_t>(c)].value = {0.2f, 0.6f, 0.8f};
    const int o = g.add(sg::Op::Output, "Material Output");
    g.nodes[static_cast<std::size_t>(o)].in[sg::kOutAlbedo] = c;

    sb::BakedMaterial baked;
    CHECK(sb::bakeGraph(g, 16, {}, baked));
    CHECK(!baked.hasNormal);
    CHECK(baked.albedoOpacity.w == 16u && baked.albedoOpacity.h == 16u && baked.albedoOpacity.hasRgba());

    bool allMatch = true;
    for (std::size_t i = 0; i < 16u * 16u; ++i) {
      const tool::u8* px = &baked.albedoOpacity.rgba[i * 4u];
      if (!nearByte(px[0], 51) || !nearByte(px[1], 153) || !nearByte(px[2], 204) || px[3] != 255u) {
        allMatch = false;
        break;
      }
    }
    CHECK(allMatch);
    CHECK(approx(baked.avgRoughness, sg::kDefRoughness));
    CHECK(approx(baked.avgMetallic, sg::kDefMetallic));
    CHECK(approx(baked.avgOpacity, sg::kDefOpacity));
  }

  // 2. Medias escalares de roughness, metallic, emissive e opacidade na textura.
  {
    sg::Graph g;
    const int c = g.add(sg::Op::Constant, "Color");
    g.nodes[static_cast<std::size_t>(c)].value = {1.f, 0.f, 0.f};
    const int o = g.add(sg::Op::Output, "Material Output");
    auto& on = g.nodes[static_cast<std::size_t>(o)];
    on.in[sg::kOutAlbedo] = c;
    on.inl[sg::kOutRoughness] = sg::F4(0.25f);
    on.inl[sg::kOutMetallic] = sg::F4(0.8f);
    on.inl[sg::kOutOpacity] = sg::F4(0.5f);
    on.inl[sg::kOutEmissive] = sg::F4(0.4f, 0.2f, 0.1f, 0.f);

    sb::BakedMaterial baked;
    CHECK(sb::bakeGraph(g, 8, {}, baked));
    CHECK(approx(baked.avgRoughness, 0.25f));
    CHECK(approx(baked.avgMetallic, 0.8f));
    CHECK(approx(baked.avgOpacity, 0.5f));
    CHECK(approx(baked.avgEmissive.x, 0.4f) && approx(baked.avgEmissive.y, 0.2f) && approx(baked.avgEmissive.z, 0.1f));
    CHECK(nearByte(baked.albedoOpacity.rgba[3], 128));
  }

  // 3. Normal ligada na saida gera hasNormal == true e textura normal RGBA8 empacotada.
  {
    sg::Graph g;
    const int nm = g.add(sg::Op::NormalMap, "Normal");
    g.nodes[static_cast<std::size_t>(nm)].tex = "Textures/flat_n.png";
    const int o = g.add(sg::Op::Output, "Material Output");
    g.nodes[static_cast<std::size_t>(o)].in[sg::kOutNormal] = nm;

    sb::BakedMaterial baked;
    auto flatSampler = [](const std::string&, float, float) { return sg::V4{0.5f, 0.5f, 1.f, 1.f}; };
    CHECK(sb::bakeGraph(g, 16, flatSampler, baked));
    CHECK(baked.hasNormal);
    CHECK(baked.normal.w == 16u && baked.normal.h == 16u && baked.normal.hasRgba());
    CHECK(nearByte(baked.normal.rgba[0], 128) && nearByte(baked.normal.rgba[1], 128) &&
          nearByte(baked.normal.rgba[2], 255) && baked.normal.rgba[3] == 255u);
  }

  // 4. BakeCache: reutiliza cache, invalida ao mudar grafo/resolucao e esquece IDs antigos.
  {
    const std::filesystem::path tmpDir = std::filesystem::temp_directory_path() / "toolengine_test_shader_bake";
    std::error_code ec;
    std::filesystem::remove_all(tmpDir, ec);
    std::filesystem::create_directories(tmpDir, ec);
    const std::filesystem::path gp = tmpDir / "solid.shadernodes.json";

    auto writeGraph = [&](float r, float g, float b) {
      sg::Graph gr;
      const int c = gr.add(sg::Op::Constant, "Color");
      gr.nodes[static_cast<std::size_t>(c)].value = {r, g, b};
      const int o = gr.add(sg::Op::Output, "Material Output");
      gr.nodes[static_cast<std::size_t>(o)].in[sg::kOutAlbedo] = c;
      std::ofstream f(gp, std::ios::binary | std::ios::trunc);
      f << sg::toJson(gr).dump();
    };

    writeGraph(0.2f, 0.6f, 0.8f);
    sb::BakeCache cache;
    std::vector<tool::u64> forgotten;
    auto onForget = [&](tool::u64 id) { forgotten.push_back(id); };

    const sb::BakedMaterial* b1 = cache.get(gp.string(), 16, 10.0, {}, onForget);
    CHECK(b1 != nullptr && b1->albedoOpacity.id != 0 && nearByte(b1->albedoOpacity.rgba[0], 51));
    const tool::u64 id1 = b1->albedoOpacity.id;
    const std::uint64_t ser1 = cache.serial();

    // Segunda chamada no mesmo segundo: reaproveita sem rebake.
    const sb::BakedMaterial* b2 = cache.get(gp.string(), 16, 10.2, {}, onForget);
    CHECK(b2 == b1 && cache.serial() == ser1 && forgotten.empty());

    // Invalida explicitamente (como ao salvar no ShaderGraphPanel): esquece textura antiga e rebakeia.
    writeGraph(0.8f, 0.2f, 0.2f);
    cache.invalidate(gp.string(), onForget);
    CHECK(forgotten.size() == 1u && forgotten[0] == id1);

    const sb::BakedMaterial* b3 = cache.get(gp.string(), 16, 10.5, {}, onForget);
    CHECK(b3 != nullptr && b3->albedoOpacity.id != id1 && nearByte(b3->albedoOpacity.rgba[0], 204));
    CHECK(cache.serial() > ser1);

    // Segunda resolucao convive no cache sem esquecer a primeira; invalidate limpa ambas.
    const tool::u64 id2 = b3->albedoOpacity.id;
    const sb::BakedMaterial* b4 = cache.get(gp.string(), 32, 10.6, {}, onForget);
    CHECK(b4 != nullptr && b4 != b3 && b4->albedoOpacity.w == 32u && b4->albedoOpacity.id != id2);
    CHECK(forgotten.size() == 1u);
    CHECK(cache.get(gp.string(), 16, 10.7, {}, onForget) == b3);
    const tool::u64 id3 = b4->albedoOpacity.id;
    cache.invalidate(gp.string(), onForget);
    const bool bothForgotten = forgotten.size() == 3u &&
                               ((forgotten[1] == id2 && forgotten[2] == id3) ||
                                (forgotten[1] == id3 && forgotten[2] == id2));
    CHECK(bothForgotten);

    // Pre-carregamento na thread principal chama lookup uma vez por caminho unico.
    sg::Graph tg;
    const int t1 = tg.add(sg::Op::TextureSample, "Tex1");
    tg.nodes[static_cast<std::size_t>(t1)].tex = "Textures/a.png";
    const int t2 = tg.add(sg::Op::TextureSample, "Tex2");
    tg.nodes[static_cast<std::size_t>(t2)].tex = "Textures/a.png";
    const int out = tg.add(sg::Op::Output, "Material Output");
    tg.nodes[static_cast<std::size_t>(out)].in[sg::kOutAlbedo] = t1;
    tg.nodes[static_cast<std::size_t>(out)].in[sg::kOutEmissive] = t2;

    tool::Texture dummyTex;
    dummyTex.w = 1;
    dummyTex.h = 1;
    dummyTex.rgba = {64, 128, 192, 255};
    int lookupCalls = 0;
    sb::BakedMaterial preloaded;
    CHECK(sb::bakeGraphPreloaded(tg, 8, [&](const std::string& p) -> const tool::Texture* {
      ++lookupCalls;
      return p == "Textures/a.png" ? &dummyTex : nullptr;
    }, preloaded));
    CHECK(lookupCalls == 1);
    CHECK(nearByte(preloaded.albedoOpacity.rgba[0], 64) && nearByte(preloaded.albedoOpacity.rgba[1], 128) &&
          nearByte(preloaded.albedoOpacity.rgba[2], 192));

    std::filesystem::remove_all(tmpDir, ec);
  }

  // 5. MaterialAsset: round-trip de shaderGraph/bakeRes, compatibilidade com "shader" contendo .json e material antigo.
  {
    ma::MaterialAsset m;
    m.name = "GraphMat";
    m.shader = "pbr";
    m.shaderGraph = "Materials/test.shadernodes.json";
    m.bakeRes = 256;

    ma::MaterialAsset parsed;
    std::string err;
    CHECK(ma::fromJson(ma::toJson(m), parsed, err) && err.empty());
    CHECK(parsed.shader == "pbr" && parsed.shaderGraph == "Materials/test.shadernodes.json" && parsed.bakeRes == 256);

    // Compatibilidade: campo "shader" apontando para .json vira shaderGraph e mantem shader = "pbr".
    ma::MaterialAsset compat;
    CHECK(ma::fromJson(R"({"name":"Legacy","shader":"Materials/x.shadergraph.json"})", compat, err) && err.empty());
    CHECK(compat.shader == "pbr" && compat.shaderGraph == "Materials/x.shadergraph.json" && compat.bakeRes == 512);

    // Material antigo sem shaderGraph/bakeRes mantem padroes.
    ma::MaterialAsset oldMat;
    CHECK(ma::fromJson(R"({"name":"Old","shader":"unlit"})", oldMat, err) && err.empty());
    CHECK(oldMat.shader == "unlit" && oldMat.shaderGraph.empty() && oldMat.bakeRes == 512);
  }

  // 6. CB-B06: falha transitoria no mesmo segundo nao deve travar BakeCache como nullptr.
  {
    std::error_code ec;
    const auto tmpDir = std::filesystem::temp_directory_path() / "tool_shader_bake_retry_test";
    std::filesystem::remove_all(tmpDir, ec);
    std::filesystem::create_directories(tmpDir, ec);
    const auto file = tmpDir / "retry.shadernodes.json";
    { std::ofstream f(file); f << "{invalid"; }
    sb::BakeCache cache;
    CHECK(cache.get(file.string(), 16, 10.0, {}) == nullptr);
    sg::Graph okGraph;
    okGraph.add(sg::Op::Output, "Material Output");
    { std::ofstream f(file); f << sg::toJson(okGraph).dump(); }
    // Mesmo timestamp (10.1s < 11.0s): deve recuperar sem esperar 1 s nem ficar preso em failed.
    CHECK(cache.get(file.string(), 16, 10.1, {}) != nullptr);
    std::filesystem::remove_all(tmpDir, ec);
  }

  std::printf("%d checks, %d failed\n", run, failed);
  return failed == 0 ? 0 : 1;
}
