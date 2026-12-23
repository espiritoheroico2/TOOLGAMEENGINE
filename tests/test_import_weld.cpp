// Testes do bloco D: solda de vertices no FBX, texturas de glTF/OBJ/MTL e codigo de limite (TOOL-E241).
#include "test.hpp"
#include "tool/assets/import.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>

using namespace tool;
using namespace tool::assets;

namespace {
namespace fs = std::filesystem;
struct WeldQuiet { WeldQuiet() { Logger::get().setSink([](LogLevel, std::string_view) {}); debug().reset(); } ~WeldQuiet() { Logger::get().setSink(nullptr); } };

// FBX binario 7400 minimo, montado em memoria.
struct WeldFbx {
  std::vector<u8> buf;
  WeldFbx() { const char h[] = "Kaydara FBX Binary  \0\x1a\0"; buf.assign(h, h + 23); put<u32>(7400); }
  template <class T> void put(T v) { const size_t p = buf.size(); buf.resize(p + sizeof v); std::memcpy(&buf[p], &v, sizeof v); }
  void propL(i64 v) { buf.push_back('L'); put(v); }
  void propS(const std::string& s) { buf.push_back('S'); put(static_cast<u32>(s.size())); buf.insert(buf.end(), s.begin(), s.end()); }
  template <class T> void arr(char type, const std::vector<T>& a) {
    buf.push_back(static_cast<u8>(type)); put(static_cast<u32>(a.size())); put<u32>(0); put(static_cast<u32>(a.size() * sizeof(T)));
    for (T v : a) put(v);
  }
  template <class P, class K> void node(const std::string& name, u32 n, P&& props, K&& kids, bool hasKids = true) {
    const size_t h = buf.size();
    buf.resize(h + 13, 0);
    buf[h + 12] = static_cast<u8>(name.size());
    buf.insert(buf.end(), name.begin(), name.end());
    const size_t ps = buf.size();
    props();
    const u32 len = static_cast<u32>(buf.size() - ps);
    if (hasKids) { kids(); buf.resize(buf.size() + 13, 0); }
    const u32 end = static_cast<u32>(buf.size());
    std::memcpy(&buf[h], &end, 4); std::memcpy(&buf[h + 4], &n, 4); std::memcpy(&buf[h + 8], &len, 4);
  }
  template <class P> void leaf(const std::string& name, u32 n, P&& props) { node(name, n, props, [] {}, false); }
};

struct WeldGeo {
  std::vector<f64> v, n, uv;  // n e uv sao ByPolygonVertex / Direct
  std::vector<i32> poly, mat; // mat = slot por poligono (vazio = sem LayerElementMaterial)
};

std::vector<u8> weldFbx(const WeldGeo& g) {
  WeldFbx f;
  auto layer = [&](const char* name, const char* data, const std::vector<f64>& a) {
    if (a.empty()) return;
    f.node(name, 0, [] {}, [&] {
      f.leaf("MappingInformationType", 1, [&] { f.propS("ByPolygonVertex"); });
      f.leaf("ReferenceInformationType", 1, [&] { f.propS("Direct"); });
      f.leaf(data, 1, [&] { f.arr('d', a); });
    });
  };
  f.node("Objects", 0, [] {}, [&] {
    f.leaf("Model", 3, [&] { f.propL(10); f.propS("M"); f.propS("Mesh"); });
    f.node("Geometry", 3, [&] { f.propL(20); f.propS("G"); f.propS("Mesh"); }, [&] {
      f.leaf("Vertices", 1, [&] { f.arr('d', g.v); });
      f.leaf("PolygonVertexIndex", 1, [&] { f.arr('i', g.poly); });
      layer("LayerElementNormal", "Normals", g.n);
      layer("LayerElementUV", "UV", g.uv);
      if (!g.mat.empty())
        f.node("LayerElementMaterial", 0, [] {}, [&] {
          f.leaf("MappingInformationType", 1, [&] { f.propS("ByPolygon"); });
          f.leaf("Materials", 1, [&] { f.arr('i', g.mat); });
        });
    });
  });
  f.node("Connections", 0, [] {}, [&] { f.leaf("C", 3, [&] { f.propS("OO"); f.propL(20); f.propL(10); }); });
  f.buf.resize(f.buf.size() + 13, 0);
  return f.buf;
}

// Dois triangulos (0,1,2) e (0,2,3) de um quadrado: 6 cantos, 4 vertices distintos.
WeldGeo quad() {
  WeldGeo g;
  g.v = {0, 0, 0, 100, 0, 0, 100, 100, 0, 0, 100, 0};
  g.poly = {0, 1, -3, 0, 2, -4};
  for (int i = 0; i < 6; ++i) g.n.insert(g.n.end(), {0.0, 0.0, 1.0});
  g.uv = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
  return g;
}

ModelData weldImport(const WeldGeo& g) {
  ImportResult r = importModelMemory(weldFbx(g), ".");
  CHECK(r.ok);
  return std::move(r.model);
}

void writeFile(const fs::path& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }
struct WeldDir {
  fs::path root = fs::temp_directory_path() / "toolengine_weld_test", dir = root / "model";
  WeldDir() { std::error_code ec; fs::remove_all(root, ec); fs::create_directories(dir, ec); }
  ~WeldDir() { std::error_code ec; fs::remove_all(root, ec); }
};

std::string triGltf(const std::string& bufferUri, const std::string& extra) {
  return R"({"asset":{"version":"2.0"},"nodes":[{"mesh":0}],
   "meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0}]}],
   "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],
   "bufferViews":[{"buffer":0,"byteLength":36}],
   "buffers":[{"byteLength":36,"uri":")" + bufferUri + R"("}])" + extra + "}";
}
const char* kTriData = "data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAA";
ImportResult gltfText(const std::string& s, const std::string& dir = ".", const ImportOptions& o = {}) {
  return importModelMemory(std::vector<u8>(s.begin(), s.end()), dir, o);
}
ImportResult objText(const std::string& s, const std::string& dir) { return importObj(std::vector<u8>(s.begin(), s.end()), dir); }
} // namespace

TEST(weld_fbx_merges_identical_corners_keeping_triangle_order) {
  WeldQuiet q;
  const ModelData md = weldImport(quad());
  CHECK(md.parts.size() == 1);
  const Mesh& m = md.parts[0].meshRef();
  CHECK(m.pos.size() == 4 && m.normal.size() == 4 && m.uv.size() == 8);
  CHECK((m.idx == std::vector<u32>{0, 1, 2, 0, 2, 3}));
}

TEST(weld_fbx_keeps_vertices_that_differ_in_normal_or_uv) {
  WeldQuiet q;
  WeldGeo g = quad();
  g.n[3 * 3 + 1] = 1.0; // canto 3 (ponto 0): normal diferente
  CHECK(weldImport(g).parts[0].meshRef().pos.size() == 5);
  g = quad();
  g.uv[2 * 4] = 0.5; // canto 4 (ponto 2): uv diferente
  CHECK(weldImport(g).parts[0].meshRef().pos.size() == 5);
}

TEST(weld_fbx_without_normals_keeps_flat_shading) {
  WeldQuiet q;
  WeldGeo g = quad();
  g.n.clear();
  g.uv.clear();
  g.v[11] = 100; // dobra o quadrado: cada triangulo tem sua normal
  const Mesh m = weldImport(g).parts[0].meshRef();
  CHECK(m.pos.size() == 6); // cantos 0 e 2 tem normal diferente em cada face
  for (size_t t = 0; t + 2 < m.idx.size(); t += 3) {
    const Vec3 n = normalize(cross(m.pos[m.idx[t + 1]] - m.pos[m.idx[t]], m.pos[m.idx[t + 2]] - m.pos[m.idx[t]]));
    for (size_t k = 0; k < 3; ++k) CHECK(std::memcmp(&m.normal[m.idx[t + k]], &n, sizeof n) == 0);
  }
}

TEST(weld_fbx_multi_material_splits_and_welds) {
  WeldQuiet q;
  WeldGeo g = quad();
  g.poly = {0, 1, -3, 0, 2, -4, 0, 1, -3};
  g.mat = {0, 1, 0};
  g.n.insert(g.n.end(), {0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0});
  g.uv.insert(g.uv.end(), {0, 0, 1, 0, 1, 1});
  const ModelData md = weldImport(g);
  CHECK(md.parts.size() == 2);
  CHECK(md.parts[0].meshRef().pos.size() == 3 && md.parts[0].meshRef().idx.size() == 6);
  CHECK(md.parts[1].meshRef().pos.size() == 3 && md.parts[1].meshRef().idx.size() == 3);
}

TEST(weld_fbx_limit_counts_unique_vertices) {
  WeldQuiet q;
  ImportOptions o;
  o.limits.maxVertices = 4; // 6 cantos, 4 unicos
  CHECK(importModelMemory(weldFbx(quad()), ".", o).ok);
  o.limits.maxVertices = 3;
  debug().reset();
  CHECK(!importModelMemory(weldFbx(quad()), ".", o).ok);
  CHECK(debug().hasCode(code::kImportLimit) && !debug().hasCode(code::kImportFail));
}

TEST(weld_corrupt_files_stay_e240) {
  WeldQuiet q;
  std::vector<u8> b = weldFbx(quad());
  b.resize(b.size() / 2);
  CHECK(!importModelMemory(b, ".").ok);
  CHECK(debug().hasCode(code::kImportFail) && !debug().hasCode(code::kImportLimit));
  debug().reset();
  CHECK(!gltfText("{\"asset\":").ok);
  CHECK(debug().hasCode(code::kImportFail) && !debug().hasCode(code::kImportLimit));
}

TEST(weld_limits_report_e241_in_every_importer) {
  WeldQuiet q;
  auto expectLimit = [&](const char* what, auto&& run) {
    debug().reset();
    const bool failed = !run().ok;
    const bool ok = failed && debug().hasCode(code::kImportLimit) && !debug().hasCode(code::kImportFail);
    if (!ok) std::printf("    sem E241: %s\n", what);
    CHECK(ok);
  };
  ImportOptions o;
  o.limits.maxVertices = 2;
  expectLimit("gltf vertices", [&] { return gltfText(triGltf(kTriData, ""), ".", o); });
  o = {}; o.limits.maxTotalBytes = 20;
  expectLimit("gltf orcamento", [&] { return gltfText(triGltf(kTriData, ""), ".", o); });
  o = {}; o.limits.maxNodes = 0;
  expectLimit("gltf nos", [&] { return gltfText(triGltf(kTriData, ""), ".", o); });
  o = {}; o.limits.maxTotalBytes = 4;
  expectLimit("fbx orcamento", [&] { return importModelMemory(weldFbx(quad()), ".", o); });
  o = {}; o.limits.maxDepth = 1;
  expectLimit("fbx profundidade", [&] { return importModelMemory(weldFbx(quad()), ".", o); });
  WeldDir d;
  writeFile(d.dir / "a.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
  o = {}; o.limits.maxFileBytes = 8;
  expectLimit("arquivo grande", [&] { return importModelFile((d.dir / "a.obj").string(), o); });
}

TEST(weld_gltf_reads_external_texture_uris) {
  WeldQuiet q;
  const std::string extra = R"(,
   "materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}},"normalTexture":{"index":1},"emissiveTexture":{"index":2}}],
   "textures":[{"source":0},{"source":1},{"source":2}],
   "images":[{"uri":"tex/cor%20base.png"},{"uri":"n.png"},{"uri":"data:image/png;base64,AAAA"}])";
  const ImportResult r = gltfText(triGltf(kTriData, extra));
  CHECK(r.ok);
  CHECK(r.model.parts[0].albedoTex == "tex/cor base.png");
  CHECK(r.model.parts[0].normalTex == "n.png");
  CHECK(r.model.parts[0].emissiveTex.empty()); // embutida: continua sem suporte, com aviso
  CHECK(r.model.warnings.size() == 2);         // sem normais + textura embutida ignorada
}

TEST(weld_gltf_percent_encoded_buffer_uri) {
  WeldQuiet q;
  WeldDir d;
  const float tri[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
  writeFile(d.dir / "minha malha.bin", std::string(reinterpret_cast<const char*>(tri), sizeof tri));
  writeFile(d.root / "fora.bin", std::string(reinterpret_cast<const char*>(tri), sizeof tri));
  CHECK(gltfText(triGltf("minha%20malha.bin", ""), d.dir.string()).ok);
  CHECK(!gltfText(triGltf("%2e%2e/fora.bin", ""), d.dir.string()).ok); // o ".." codificado nao escapa
}

TEST(weld_obj_mtl_texture_maps) {
  WeldQuiet q;
  WeldDir d;
  fs::create_directories(d.dir / "mats");
  writeFile(d.dir / "mats/a.mtl", "newmtl m\nKd 1 1 1\nmap_Kd -s 1 1 1 cor base.png\nmap_Bump -bm 0.5 n.png\nmap_Ks s.png\nmap_Ke ..\\tex\\e.png\n");
  const ImportResult r = objText("mtllib mats/a.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl m\nf 1 2 3\n", d.dir.string());
  CHECK(r.ok);
  const ModelPart& p = r.model.parts[0];
  CHECK(p.albedoTex == "mats/cor base.png");
  CHECK(p.normalTex == "mats/n.png");
  CHECK(p.specularTex == "mats/s.png");
  CHECK(p.emissiveTex == "tex/e.png");
}

TEST(weld_obj_mtllib_cannot_escape_model_folder) {
  WeldQuiet q;
  WeldDir d;
  writeFile(d.root / "fora.mtl", "newmtl m\nKd 1 0 0\n");
  const ImportResult r = objText("mtllib ../fora.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl m\nf 1 2 3\n", d.dir.string());
  CHECK(r.ok);
  CHECK(r.model.parts[0].material.albedo.y > 0.5f); // o .mtl de fora nao foi lido
  CHECK(r.model.warnings.size() == 1);
}
