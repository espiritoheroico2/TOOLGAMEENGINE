// Tipos de Ray Tracing (BVH achatada e dois niveis BLAS/TLAS) extraidos de editor_state.hpp (Plano 29, E-E1).
#pragma once

#include "tool/ecs/world.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <vector>

namespace editor {

struct RtSigMesh { const tool::Mesh* m; unsigned revision; std::size_t pos, idx; };
// Objetos que emitem luz para o GI por DXR. A cena inteira so e varrida quando a chave muda (objeto, material, camada); quem apenas
// se move nao entra nela. Por quadro, confere-se so esta lista.
struct RtEmissiveSet { bool valid = false; std::array<std::uint64_t, 17> key{}; std::vector<tool::Entity> items; std::uint64_t scans = 0; };

struct RtBvhAsyncResult {
  std::unique_ptr<LightPrism::Rt::Bvh> bvh;
  LightPrism::Rt::FlatBvh flat;
  std::vector<tool::RtInstInfo> leafMats;
  std::vector<LightPrism::Rt::Triangle> tris;
  std::vector<tool::RtTriInfo> triInfo;
  std::uint64_t sig = 0, topo = 0;
  std::size_t builtTris = 0;
  float baseSah = 0.f;
  bool hasFlat = false;
  bool fromSahRefit = false;
  bool refit = false, rebuilt = false;   // job de Refit (arvore devolvida) e se o SAH degradado forcou Build dentro dele
  std::vector<float> verts4;             // vertices ja no formato da GPU (xyz0): o upload na thread principal so copia
};

// Coleta incremental da BVH de RT: triangulos locais e faixa de cada entidade da ultima coleta completa.
struct RtLocalTri { tool::Vec3 a, b, c; };
struct RtRec { std::uint32_t gen, first, count; };

// hash = amostra do conteudo da malha: um Mesh novo no mesmo endereco, com mesma revision e tamanhos, nao reaproveita a BLAS velha.
struct Rt2Blas {
  bool built = false;
  unsigned revision = 0;
  std::size_t pos = 0, idx = 0;
  std::uint64_t hash = 0;
  std::uint32_t id = LightPrism::Rt::BlasArena::kNone;
  std::uint64_t seen = 0;
};

struct Rt2Inst {
  Rt2Blas* blas = nullptr;
  float o2w[12]{};
  LightPrism::Rt::TlInst rec{};   // rec: w2o, material e flags (offsets da BLAS entram ao empacotar)
};

// Build assincrono de BLAS grande (dois niveis): a thread principal nao trava no join do Prepare da malha enorme.
struct Rt2Pending {
  const tool::Mesh* mesh = nullptr;
  unsigned revision = 0;
  std::size_t pos = 0, idx = 0;
  std::uint64_t hash = 0;
  std::future<LightPrism::Rt::BlasArena::Built> fut;
};

using RtPieceSink = std::function<void(const tool::Mesh&, const tool::Material&)>;
using RtPieceEmitter = std::function<void(tool::Entity, const MeshRenderer&, const RtPieceSink&)>;

inline std::vector<tool::RtInstInfo> makeRtLeafMats(const LightPrism::Rt::FlatBvh& flat, const std::vector<tool::RtTriInfo>& info) {
  std::vector<tool::RtInstInfo> leafMats(flat.triIndex.size());
  for (std::size_t k = 0; k < flat.triIndex.size(); ++k) {
    const auto& ti = info[flat.triIndex[k]];
    leafMats[k].albedoRough[0] = ti.albedo.x;
    leafMats[k].albedoRough[1] = ti.albedo.y;
    leafMats[k].albedoRough[2] = ti.albedo.z;
    leafMats[k].albedoRough[3] = 0.5f;
    leafMats[k].emissiveMetal[0] = ti.emit.x;
    leafMats[k].emissiveMetal[1] = ti.emit.y;
    leafMats[k].emissiveMetal[2] = ti.emit.z;
    leafMats[k].emissiveMetal[3] = 0.f;
    leafMats[k].layer[0] = ti.dbl;
  }
  return leafMats;
}

inline std::vector<float> makeRtVerts4(const LightPrism::Rt::FlatBvh& flat) {
  std::vector<float> v4(flat.verts.size() / 3 * 4, 0.f);
  for (std::size_t i = 0, n = flat.verts.size() / 3; i < n; ++i)
    for (int c = 0; c < 3; ++c) v4[i * 4 + c] = flat.verts[i * 3 + c];
  return v4;
}

} // namespace editor
