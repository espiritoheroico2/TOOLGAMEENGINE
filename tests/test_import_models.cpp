// Testes de importacao com ARQUIVOS REAIS (assets/samples, gerados por tools/gen_samples.py):
// glb, gltf com base64, fbx binario comprimido, arquivos corrompidos, limites de seguranca e decodificacao de audio.
#include "test.hpp"
#include "tool/assets/import.hpp"
#include "tool/assets/model_cache.hpp"
#include "tool/audio/audio.hpp"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

using namespace tool;
using namespace tool::assets;

namespace {
struct Quiet2 { Quiet2() { Logger::get().setSink([](LogLevel, std::string_view) {}); debug().reset(); } ~Quiet2() { Logger::get().setSink(nullptr); } };
std::string sample(const char* f) { return std::string(TOOL_SAMPLES_DIR) + "/" + f; }

// Toda face deve ter a normal geometrica (sentido anti-horario) do mesmo lado da normal do vertice.
bool windingConsistent(const Mesh& m) {
  for (size_t t = 0; t + 2 < m.idx.size(); t += 3) {
    const Vec3 a = m.pos[m.idx[t]], b = m.pos[m.idx[t + 1]], c = m.pos[m.idx[t + 2]];
    if (dot(cross(b - a, c - a), m.normal[m.idx[t]]) <= 0.f) return false;
  }
  return true;
}
bool unitNormals(const Mesh& m) { for (auto& n : m.normal) if (std::fabs(length(n) - 1.f) > 1e-3f) return false; return true; }
bool near(f32 a, f32 b, f32 e = 1e-3f) { return std::fabs(a - b) <= e; }
} // namespace

TEST(import_glb_cube_bakes_node_transform) {
  Quiet2 q;
  ImportResult r = importModelFile(sample("cubo.glb"));
  CHECK(r.ok);
  CHECK(r.model.parts.size() == 1);
  CHECK(r.model.vertexCount() == 24 && r.model.triangleCount() == 12);
  Vec3 mn, mx; CHECK(r.model.bounds(mn, mx));
  CHECK(near(mn.x, -0.5f) && near(mx.x, 0.5f)); // translacao (0,0.5,0) + escala Y 1.5 assadas nos vertices
  CHECK(near(mn.y, -0.25f) && near(mx.y, 1.25f));
  CHECK(windingConsistent(r.model.parts[0].meshRef()) && unitNormals(r.model.parts[0].meshRef()));
  CHECK(r.model.parts[0].material.albedo.z > r.model.parts[0].material.albedo.x); // cor azulada do material
}

TEST(import_gltf_pyramid_base64_buffer) {
  Quiet2 q;
  ImportResult r = importModelFile(sample("piramide.gltf"));
  CHECK(r.ok);
  CHECK(r.model.triangleCount() == 6 && r.model.vertexCount() == 18);
  CHECK(windingConsistent(r.model.parts[0].meshRef()));
}

TEST(import_fbx_box_units_and_translation) {
  Quiet2 q;
  ImportResult r = importModelFile(sample("caixa.fbx"));
  CHECK(r.ok);
  CHECK(r.model.triangleCount() == 12); // 6 quadrilateros -> 12 triangulos
  Vec3 mn, mx; CHECK(r.model.bounds(mn, mx));
  CHECK(near(mn.x, 1.5f, 1e-2f) && near(mx.x, 2.5f, 1e-2f)); // 200 cm de translacao e caixa de 100 cm -> metros
  CHECK(near(mx.y - mn.y, 1.f, 1e-2f));
  CHECK(windingConsistent(r.model.parts[0].meshRef()));
  ImportOptions raw; raw.applyUnitScale = false;
  ImportResult r2 = importModelFile(sample("caixa.fbx"), raw);
  Vec3 a, b; CHECK(r2.ok && r2.model.bounds(a, b) && near(b.x - a.x, 100.f, 0.1f)); // sem escala: numeros crus (cm)
}

// glTF em memoria: "Pai" (x+10) com dois filhos. "Filho" tem 2 primitivas com materiais diferentes; "Neto" fica sob
// um no vazio e tem escala -2 em X (espelhada: o normalizador deve assar isso sem mudar a posicao no mundo).
namespace {
const char* kHierarchyGltf = R"({
 "asset":{"version":"2.0"}, "scene":0, "scenes":[{"nodes":[0]}],
 "nodes":[
  {"name":"Pai","translation":[10,0,0],"children":[1,2]},
  {"name":"Filho","mesh":0,"translation":[0,5,0]},
  {"name":"Vazio","children":[3]},
  {"name":"Neto","mesh":1,"scale":[-2,2,2]}],
 "meshes":[
  {"primitives":[{"attributes":{"POSITION":0},"indices":1,"material":0},{"attributes":{"POSITION":0},"indices":1,"material":1}]},
  {"primitives":[{"attributes":{"POSITION":0},"indices":1,"material":0}]}],
 "materials":[{"pbrMetallicRoughness":{"baseColorFactor":[1,0,0,1]}},{"pbrMetallicRoughness":{"baseColorFactor":[0,0,1,1]}}],
 "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}],
 "bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":6}],
 "buffers":[{"byteLength":44,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAABAAIAAAA="}]
})";
}

TEST(import_gltf_keeps_node_hierarchy_and_per_part_materials) {
  Quiet2 q;
  std::vector<u8> bytes(kHierarchyGltf, kHierarchyGltf + std::strlen(kHierarchyGltf));
  ImportResult r = importGltf(bytes, ".");
  CHECK(r.ok);
  const ModelData& md = r.model;
  CHECK(md.nodes.size() == 4);
  CHECK(md.nodes[0].parent == -1 && md.nodes[1].parent == 0 && md.nodes[2].parent == 0 && md.nodes[3].parent == 2);
  CHECK(md.parts.size() == 3);                                   // 2 primitivas no Filho + 1 no Neto
  CHECK(md.nodes[1].parts.size() == 2 && md.nodes[3].parts.size() == 1);
  CHECK(md.parts[0].material.albedo.x > 0.9f && md.parts[1].material.albedo.z > 0.9f); // materiais distintos por parte
  auto W = md.worldMatrices();
  Vec3 w1 = W[1].transformPoint({0, 0, 0});
  CHECK(near(w1.x, 10.f) && near(w1.y, 5.f));                    // translacao herdada do Pai + local do Filho
  Vec3 mn, mx; CHECK(md.bounds(mn, mx));
  CHECK(near(mn.x, 8.f) && near(mx.x, 11.f) && near(mn.y, 0.f) && near(mx.y, 6.f)); // Neto espelhado (x -2) fica em x = 8..10
  // Neto teve a escala negativa assada na malha: a matriz dele e TRS puro e a posicao no mundo nao mudou.
  CHECK(isPlainTRS(md.nodes[3].local));
  Vec3 p0 = W[3].transformPoint(md.parts[2].meshRef().pos[1]); // vertice (1,0,0) local -> (-2,0,0) assado -> x = 8 no mundo
  CHECK(near(p0.x, 8.f) && near(p0.y, 0.f));
  CHECK(windingConsistent(md.parts[0].meshRef()));
}

TEST(import_rejects_corrupt_and_oversized) {
  Quiet2 q;
  for (const char* f : {"cubo.glb", "piramide.gltf", "caixa.fbx"}) {
    std::vector<u8> bytes; std::string err;
    CHECK(readFileBytes(sample(f), 1u << 20, bytes, err));
    // truncar em varios pontos e corromper bytes: nunca pode travar/crashar (resultado ok ou erro, tanto faz)
    for (size_t cut : {size_t(0), size_t(10), bytes.size() / 3, bytes.size() / 2, bytes.size() - 1}) {
      std::vector<u8> t(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(cut)); (void)importModelMemory(t, ".");
    }
    for (size_t i = 20; i < bytes.size(); i += 7) { std::vector<u8> c = bytes; c[i] ^= 0xFF; (void)importModelMemory(c, "."); }
    ImportOptions tiny; tiny.limits.maxVertices = 5; // limite de seguranca
    CHECK(!importModelMemory(bytes, ".", tiny).ok);
  }
}

TEST(audit_gltf_base64_and_budget) {
  std::vector<u8> out;
  CHECK(base64Decode("YWJj", out, 16) && out.size() == 3);
  CHECK(!base64Decode("YW=j", out, 16));       // GLTF-04: padding no meio recusado
  CHECK(!base64Decode("YW===", out, 16));      // GLTF-04: >2 '=' recusado
  CHECK(!base64Decode("A", out, 16));          // GLTF-04: 1 sexteto isolado recusado
}

TEST(import_obj_multi_material_blender) {
  Quiet2 q;
  CHECK(isModelExtension("casa.obj") && isModelExtension("CASA.OBJ"));
  const std::string objText =
      "o BlenderHouse\n"
      "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
      "v 0 1 0\nv 1 1 0\nv 0.5 2 0\n"
      "usemtl WallMat\n"
      "f 1 2 3 4\n"
      "usemtl RoofMat\n"
      "f 5 6 7\n";
  std::vector<u8> bytes(objText.begin(), objText.end());
  ImportResult r = importModelMemory(bytes, "");
  CHECK(r.ok && r.model.format == "OBJ");
  CHECK(r.model.parts.size() == 2);
  CHECK(r.model.nodes.size() == 1 && r.model.nodes[0].parts.size() == 2);
  CHECK(r.model.parts[0].name == "WallMat" && r.model.parts[0].meshRef().idx.size() == 6); // quad -> 2 tris
  CHECK(r.model.parts[1].name == "RoofMat" && r.model.parts[1].meshRef().idx.size() == 3); // 1 tri
}

TEST(gltf_shared_mesh_instancing_and_cow_normalize) {
  Quiet2 q;
  const char* kSharedGltf = R"({
   "asset":{"version":"2.0"}, "scene":0, "scenes":[{"nodes":[0,1,2]}],
   "nodes":[
    {"name":"InstA","mesh":0,"translation":[0,0,0]},
    {"name":"InstB","mesh":0,"translation":[5,0,0]},
    {"name":"Mirrored","mesh":0,"translation":[10,0,0],"scale":[-1,1,1]}],
   "meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],
   "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}],
   "bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":6}],
   "buffers":[{"byteLength":44,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAABAAIAAAA="}]
  })";
  std::vector<u8> bytes(kSharedGltf, kSharedGltf + std::strlen(kSharedGltf));
  ImportResult r = importGltf(bytes, ".");
  CHECK(r.ok);
  const ModelData& md = r.model;
  CHECK(md.parts.size() == 3);
  // Nos TRS puros compartilham exatamente a mesma malha imutavel.
  CHECK(&md.parts[0].meshRef() == &md.parts[1].meshRef());
  // No espelhado (nao-TRS) faz copy-on-write no normalizeNodes sem corromper as instancias compartilhadas.
  CHECK(&md.parts[2].meshRef() != &md.parts[0].meshRef());
  CHECK(near(md.parts[0].meshRef().pos[1].x, 1.f));
  CHECK(md.parts[0].meshRef().idx[1] == 1 && md.parts[0].meshRef().idx[2] == 2);
  CHECK(isPlainTRS(md.nodes[2].local));
  CHECK(near(md.parts[2].meshRef().pos[1].x, 9.f));
  CHECK(md.parts[2].meshRef().idx[1] == 2 && md.parts[2].meshRef().idx[2] == 1);
  CHECK(md.vertexCount() == 6 && md.triangleCount() == 3);
}

namespace {
struct FbxBin {
  std::vector<u8> buf;
  FbxBin() {
    const char hdr[] = "Kaydara FBX Binary  \0\x1a\0";
    buf.insert(buf.end(), hdr, hdr + 23);
    u32b(7400);
  }
  void u8b(u8 v) { buf.push_back(v); }
  void u32b(u32 v) { const size_t p = buf.size(); buf.resize(p + 4); std::memcpy(&buf[p], &v, 4); }
  void i32b(i32 v) { u32 u; std::memcpy(&u, &v, 4); u32b(u); }
  void i64b(i64 v) { const size_t p = buf.size(); buf.resize(p + 8); std::memcpy(&buf[p], &v, 8); }
  void f64b(f64 v) { const size_t p = buf.size(); buf.resize(p + 8); std::memcpy(&buf[p], &v, 8); }
  void str(const std::string& s) { buf.insert(buf.end(), s.begin(), s.end()); }
  void propL(i64 v) { u8b('L'); i64b(v); }
  void propS(const std::string& s) { u8b('S'); u32b(static_cast<u32>(s.size())); str(s); }
  void propR(size_t n, u8 fill) { u8b('R'); u32b(static_cast<u32>(n)); buf.resize(buf.size() + n, fill); }
  void propD(f64 v) { u8b('D'); f64b(v); }
  void propArrD(std::initializer_list<f64> a) {
    u8b('d'); u32b(static_cast<u32>(a.size())); u32b(0); u32b(static_cast<u32>(a.size() * 8));
    for (f64 v : a) f64b(v);
  }
  void propArrI(std::initializer_list<i32> a) {
    u8b('i'); u32b(static_cast<u32>(a.size())); u32b(0); u32b(static_cast<u32>(a.size() * 4));
    for (i32 v : a) i32b(v);
  }
  void nullRec() { buf.resize(buf.size() + 13, 0); }
  template <class PropFn>
  void leaf(const std::string& name, u32 nProps, PropFn&& props) {
    const size_t hdr = buf.size();
    buf.resize(hdr + 13, 0);
    buf[hdr + 12] = static_cast<u8>(name.size());
    str(name);
    const size_t ps = buf.size();
    props();
    const u32 endOff = static_cast<u32>(buf.size()), plen = static_cast<u32>(buf.size() - ps);
    std::memcpy(&buf[hdr], &endOff, 4);
    std::memcpy(&buf[hdr + 4], &nProps, 4);
    std::memcpy(&buf[hdr + 8], &plen, 4);
  }
  template <class PropFn, class KidsFn>
  void branch(const std::string& name, u32 nProps, PropFn&& props, KidsFn&& kids) {
    const size_t hdr = buf.size();
    buf.resize(hdr + 13, 0);
    buf[hdr + 12] = static_cast<u8>(name.size());
    str(name);
    const size_t ps = buf.size();
    props();
    const u32 plen = static_cast<u32>(buf.size() - ps);
    kids();
    nullRec();
    const u32 endOff = static_cast<u32>(buf.size());
    std::memcpy(&buf[hdr], &endOff, 4);
    std::memcpy(&buf[hdr + 4], &nProps, 4);
    std::memcpy(&buf[hdr + 8], &plen, 4);
  }
};
} // namespace

TEST(import_fbx_op_textures_material_and_aggregated_warnings) {
  Quiet2 q;
  FbxBin f;
  auto prop3d = [&](const char* pname, f64 x, f64 y, f64 z) {
    f.leaf("P", 7, [&] { f.propS(pname); f.propS("Color"); f.propS(""); f.propS("A"); f.propD(x); f.propD(y); f.propD(z); });
  };
  auto prop1d = [&](const char* pname, f64 v) {
    f.leaf("P", 5, [&] { f.propS(pname); f.propS("Number"); f.propS(""); f.propS("A"); f.propD(v); });
  };
  f.branch("Objects", 0, [] {}, [&] {
    f.leaf("Model", 3, [&] { f.propL(10); f.propS(std::string("BoxA\0\x01Model", 11)); f.propS("Mesh"); });
    f.leaf("Model", 3, [&] { f.propL(11); f.propS(std::string("BoxB\0\x01Model", 11)); f.propS("Mesh"); });
    for (i64 gid : {i64(20), i64(21)}) {
      f.branch("Geometry", 3, [&] { f.propL(gid); f.propS("Geo"); f.propS("Mesh"); }, [&] {
        f.leaf("Vertices", 1, [&] { f.propArrD({0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0}); });
        f.leaf("PolygonVertexIndex", 1, [&] { f.propArrI({0, 1, -3}); });
      });
    }
    f.branch("Material", 3, [&] { f.propL(30); f.propS("MatA"); f.propS(""); }, [&] {
      f.branch("Properties70", 0, [] {}, [&] {
        prop3d("DiffuseColor", 0.5, 0.25, 0.125);
        prop1d("ShininessExponent", 14.0);
        prop3d("EmissiveColor", 0.0, 0.0, 0.0);
      });
    });
    f.branch("Texture", 3, [&] { f.propL(40); f.propS("TexAlb"); f.propS(""); }, [&] {
      f.leaf("RelativeFilename", 1, [&] { f.propS("textures\\albedo.dds"); });
    });
    f.leaf("Texture", 3, [&] { f.propL(41); f.propS("TexNrm"); f.propS(""); });
    f.branch("Video", 3, [&] { f.propL(50); f.propS("VidNrm"); f.propS("Clip"); }, [&] {
      f.leaf("RelativeFilename", 1, [&] { f.propS("textures\\normal.dds"); });
      f.leaf("Content", 1, [&] { f.propR(8192, 0xAB); }); // blob > 4096 bytes nao deve estourar orcamento
    });
  });
  f.branch("Connections", 0, [] {}, [&] {
    f.leaf("C", 3, [&] { f.propS("OO"); f.propL(20); f.propL(10); });
    f.leaf("C", 3, [&] { f.propS("OO"); f.propL(21); f.propL(11); });
    f.leaf("C", 3, [&] { f.propS("OO"); f.propL(30); f.propL(10); });
    f.leaf("C", 4, [&] { f.propS("OP"); f.propL(40); f.propL(30); f.propS("DiffuseColor"); });
    f.leaf("C", 4, [&] { f.propS("OP"); f.propL(41); f.propL(30); f.propS("NormalMap"); });
    f.leaf("C", 3, [&] { f.propS("OO"); f.propL(50); f.propL(41); });
  });
  f.nullRec();

  ImportOptions opt;
  opt.limits.maxTotalBytes = 4096;
  ImportResult r = importFbx(f.buf, opt);
  CHECK(r.ok);
  CHECK(r.model.parts.size() == 2);
  const ModelPart* boxA = nullptr;
  const ModelPart* boxB = nullptr;
  for (const auto& p : r.model.parts) {
    if (p.name == "BoxA") boxA = &p;
    else if (p.name == "BoxB") boxB = &p;
  }
  CHECK(boxA && boxB);
  CHECK(boxA->albedoTex == "textures/albedo.dds");
  CHECK(boxA->normalTex == "textures/normal.dds");
  CHECK(near(boxA->material.albedo.x, 0.5f) && near(boxA->material.roughness, std::sqrt(2.f / 16.f)));
  CHECK(boxA->material.emissive.x == 0.f && boxA->material.emissive.y == 0.f && boxA->material.emissive.z == 0.f);
  CHECK(near(boxB->material.roughness, 0.6f));
  CHECK(r.model.warnings.size() == 1); // 2 malhas sem normais agregadas em 1 linha, sem aviso de texturas ignoradas
}


// ---- Q-197: cache binario de modelos ----------------------------------------------------------------------------
namespace {
namespace fs = std::filesystem;
bool sameMesh(const Mesh& a, const Mesh& b) {
  return a.pos.size() == b.pos.size() && a.normal.size() == b.normal.size() && a.uv == b.uv && a.idx == b.idx && a.revision == b.revision &&
         (a.pos.empty() || std::memcmp(a.pos.data(), b.pos.data(), a.pos.size() * sizeof(Vec3)) == 0) &&
         (a.normal.empty() || std::memcmp(a.normal.data(), b.normal.data(), a.normal.size() * sizeof(Vec3)) == 0);
}
bool sameModel(const ModelData& a, const ModelData& b) {
  if (a.format != b.format || a.parts.size() != b.parts.size() || a.nodes.size() != b.nodes.size() || a.warnings != b.warnings) return false;
  for (size_t i = 0; i < a.parts.size(); ++i) {
    const ModelPart &p = a.parts[i], &q = b.parts[i];
    if (p.name != q.name || p.node != q.node || p.albedoTex != q.albedoTex || p.normalTex != q.normalTex || p.specularTex != q.specularTex || p.emissiveTex != q.emissiveTex) return false;
    if (!sameMesh(p.meshRef(), q.meshRef()) || (p.sharedMesh != nullptr) != (q.sharedMesh != nullptr)) return false;
    const Material &m = p.material, &n = q.material;
    if (m.albedo.x != n.albedo.x || m.albedo.y != n.albedo.y || m.albedo.z != n.albedo.z || m.roughness != n.roughness || m.metallic != n.metallic ||
        m.emissive.x != n.emissive.x || m.emissive.y != n.emissive.y || m.emissive.z != n.emissive.z || m.opacity != n.opacity ||
        m.doubleSided != n.doubleSided || m.shaderMode != n.shaderMode || m.alphaCutoff != n.alphaCutoff) return false;
  }
  for (size_t i = 0; i < a.nodes.size(); ++i) {
    const ModelNode &p = a.nodes[i], &q = b.nodes[i];
    if (p.name != q.name || p.parent != q.parent || p.parts != q.parts || std::memcmp(p.local.m, q.local.m, sizeof p.local.m) != 0) return false;
  }
  return true;
}
// Pasta temporaria propria com copias dos modelos de exemplo (o cache nasce em <pasta>/.cache).
struct CacheDir {
  fs::path dir;
  CacheDir() {
    dir = fs::temp_directory_path() / "toolengine_q197_cache_test";
    std::error_code ec; fs::remove_all(dir, ec); fs::create_directories(dir, ec);
    fs::copy_file(sample("caixa.fbx"), dir / "caixa.fbx", fs::copy_options::overwrite_existing, ec);
    fs::copy_file(sample("cubo.glb"), dir / "cubo.glb", fs::copy_options::overwrite_existing, ec);
  }
  ~CacheDir() { std::error_code ec; fs::remove_all(dir, ec); }
};
} // namespace

TEST(model_cache_roundtrip_equals_import) {
  Quiet2 q;
  CacheDir cd;
  for (const char* f : {"caixa.fbx", "cubo.glb"}) {
    const std::string path = (cd.dir / f).string();
    const ImportResult fresh = importModelFile(path);
    CHECK(fresh.ok);
    bool fromCache = true;
    ImportResult first = modelcache::importModelFileCached(path, {}, &fromCache);   // sem cache: importa e grava
    CHECK(first.ok && !fromCache && fs::exists(modelcache::cachePathFor(path)));
    ImportResult second = modelcache::importModelFileCached(path, {}, &fromCache);  // com cache
    CHECK(second.ok && fromCache);
    CHECK(sameModel(fresh.model, first.model));
    CHECK(sameModel(fresh.model, second.model));   // malhas, materiais, hierarquia, caminhos de textura e avisos iguais
  }
}

TEST(model_cache_stale_or_corrupt_falls_back_to_import) {
  Quiet2 q;
  CacheDir cd;
  const std::string path = (cd.dir / "caixa.fbx").string();
  const std::string cp = modelcache::cachePathFor(path);
  const ImportResult fresh = importModelFile(path);
  bool fromCache = false;
  CHECK(modelcache::importModelFileCached(path, {}, &fromCache).ok && !fromCache);
  CHECK(modelcache::importModelFileCached(path, {}, &fromCache).ok && fromCache);
  auto readAll = [&] { std::ifstream f(cp, std::ios::binary); return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); };
  auto writeAll = [&](const std::string& b) { std::ofstream f(cp, std::ios::binary | std::ios::trunc); f.write(b.data(), static_cast<std::streamsize>(b.size())); };
  auto expectFallback = [&](const char* what) {
    ImportResult r = modelcache::importModelFileCached(path, {}, &fromCache);
    const bool ok = r.ok && !fromCache && sameModel(fresh.model, r.model);   // import normal, mesmo resultado
    if (!ok) std::fprintf(stderr, "cache nao caiu no import: %s\n", what);
    CHECK(ok);
    CHECK(modelcache::importModelFileCached(path, {}, &fromCache).ok && fromCache);   // e o cache foi refeito
  };
  const std::string good = readAll();
  { std::string b = good; b[b.size() / 2] ^= 0x5A; writeAll(b); expectFallback("byte alterado"); }
  { writeAll(good.substr(0, good.size() / 2)); expectFallback("arquivo curto"); }
  { writeAll(good.substr(0, 10)); expectFallback("so o inicio"); }
  { writeAll(std::string(200, 'x')); expectFallback("lixo"); }
  { writeAll(std::string()); expectFallback("vazio"); }
  { std::string b = good; b[8] ^= 0x01; writeAll(b); expectFallback("versao do importador"); }
  // Origem mudou (data de modificacao): cache velho.
  { std::error_code ec; fs::last_write_time(path, fs::last_write_time(path, ec) + std::chrono::hours(2), ec); expectFallback("data da origem mudou"); }
  // Opcoes de import diferentes: outra chave.
  { ImportOptions raw; raw.applyUnitScale = false; ImportResult r = modelcache::importModelFileCached(path, raw, &fromCache); CHECK(r.ok && !fromCache); }
}

TEST(audio_decode_wav_and_mp3) {
  Quiet2 q;
  std::string err;
  AudioClipPtr w = loadAudioClip(sample("bip.wav"), &err);
  CHECK(w && w->sound && w->sound->frames() > 8000 && w->sound->sampleRate() == 22050 && w->sound->channels() == 1);
  AudioClipPtr m = loadAudioClip(sample("tom.mp3"), &err);
  CHECK(m && m->sound && m->sound->frames() > 15000 && m->sound->channels() == 2);
  if (!m || !m->sound) return;
  float peak = 0; for (std::size_t i = 0; i < m->sound->frames() * 2; ++i) peak = std::max(peak, std::fabs(m->sound->i16()[i] / 32768.f));
  CHECK(peak > 0.05f && peak <= 1.01f);
  CHECK(!loadAudioClip(sample("nao_existe.mp3"), &err) && !err.empty());
  CHECK(!loadAudioClip(sample("cubo.glb"), &err)); // nao e audio
  AudioSystem audio; audio.play(m);
  std::vector<float> out(2 * 640); audio.mixer().render(out.data(), 640);   // 128 quadros sao o atraso do limitador
  float mx = 0; for (float s : out) mx = std::max(mx, std::fabs(s)); CHECK(mx > 0.01f); // o mixer toca o som decodificado
}
