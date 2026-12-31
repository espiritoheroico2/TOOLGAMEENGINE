// ToolEngine - GpuGeometryCache: cache de malhas na GPU (buffers VB/IB, BLAS sob demanda, slots dinamicos e eviction).
//
// Extraido de GpuRenderer (processo 018, passo 2) para isolar a responsabilidade de upload e ciclo de vida da geometria.
#pragma once
#include "tool/render/frustum_cull.hpp"
#include "tool/render/rt_triangle_normals.hpp"
#include "tool/render/soft_renderer.hpp"
#include "tool/rhi/rhi.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace tool::render {

// blas e mutavel: e construido sob demanda (ensureBlas) a partir de um Draw, que guarda a malha como const.
struct GpuMesh {
  rhi::BufferId vertex, index;
  mutable rhi::AccelId blas;
  u32 count = 0;
  const void* posKey = nullptr;
  size_t nVert = 0, nIdx = 0, vCap = 0, iCap = 0;
  u64 lastUse = 0;
  u64 meshUid = 0;
  u32 rev = 0;
  bool dynamic = false;
  bool rewritable = false;
  std::vector<u32> triNormals;   // normais por triangulo para o ray tracing (vazio sem RT)
  SphereBounds bounds;
  Vec3 halfExtents{};
};

class GpuGeometryCache {
public:
  // Malhas pequenas nascem regravaveis: criar buffer imutavel com dados iniciais custa 1-3 ms cada no D3D12.
  static constexpr size_t kSmallMeshVerts = 2048;
  static constexpr u64 kEvictAfterFrames = 1800;
  static constexpr u64 kEvictStrideMask = 63;

  GpuGeometryCache() = default;
  GpuGeometryCache(const GpuGeometryCache&) = delete;
  GpuGeometryCache& operator=(const GpuGeometryCache&) = delete;

  size_t cachedMeshes() const { return meshes_.size(); }
  size_t dynamicSlots() const { return dyn_.size(); }

  // Sobe ou reaproveita uma malha estatica. Cache hit por (posKey, nVert, nIdx, rev) nao aloca nem copia.
  GpuMesh& upload(rhi::IDevice& dev, const Mesh& m, u64 frame) {
    GpuMesh& g = meshes_[&m];
    g.lastUse = frame;
    if (!g.vertex.isNull() && g.meshUid == m.uniqueId && g.posKey == m.pos.data() && g.nVert == m.pos.size() &&
        g.nIdx == m.idx.size() && g.rev == m.revision) {
      return g;
    }
    if (!m.pos.empty() && !m.idx.empty() &&
        (!g.vertex.isNull() || (m.pos.size() <= kSmallMeshVerts && m.idx.size() <= kSmallMeshVerts * 3))) {
      return updateInPlace(dev, g, m);
    }
    freeMesh(dev, g);
    packVertices(m, packBuf_);
    // Buffers estaticos ja nascem com BIND_RAY_TRACING quando a GPU tem ray tracing: ensureBlas usa esses mesmos buffers.
    const bool rt = dev.supportsRayTracing();
    fillTriNormals(g, m, rt);
    g.vertex = dev.createBuffer({packBuf_.size() * sizeof(f32), rhi::BufferUsage::Vertex, false, 0u, false, rt},
                                packBuf_.data());
    g.index = dev.createBuffer({m.idx.size() * sizeof(u32), rhi::BufferUsage::Index, false, 0u, false, rt},
                               m.idx.data());
    g.count = static_cast<u32>(m.idx.size());
    g.posKey = m.pos.data();
    g.meshUid = m.uniqueId;
    g.nVert = m.pos.size();
    g.nIdx = m.idx.size();
    g.rev = m.revision;
    g.vCap = packBuf_.size() * sizeof(f32);
    g.iCap = m.idx.size() * sizeof(u32);
    g.bounds = meshSphere(m, &g.halfExtents);
    return g;
  }

  // Slot dinamico regravado a cada quadro (sem BLAS). Cresce em 1.5x para evitar realocacoes frequentes.
  GpuMesh& dynamicSlot(rhi::IDevice& dev, u32 slot, const Mesh& m, u64 frame) {
    GpuMesh& g = dyn_[slot];
    g.lastUse = frame;
    packVertices(m, packBuf_);
    const size_t vb = packBuf_.size() * sizeof(f32), ib = m.idx.size() * sizeof(u32);
    if (g.vertex.isNull() || vb > g.vCap) {
      if (!g.vertex.isNull()) dev.destroy(g.vertex);
      g.vCap = std::max<size_t>(vb, g.vCap + g.vCap / 2);
      g.vertex = dev.createBuffer({g.vCap, rhi::BufferUsage::Vertex, true}, nullptr);
    }
    if (g.index.isNull() || ib > g.iCap) {
      if (!g.index.isNull()) dev.destroy(g.index);
      g.iCap = std::max<size_t>(ib, g.iCap + g.iCap / 2);
      g.index = dev.createBuffer({g.iCap, rhi::BufferUsage::Index, true}, nullptr);
    }
    if (vb) dev.updateBuffer(g.vertex, packBuf_.data(), vb);
    if (ib) dev.updateBuffer(g.index, m.idx.data(), ib);
    g.count = static_cast<u32>(m.idx.size());
    g.posKey = m.pos.data();
    g.meshUid = m.uniqueId;
    g.nVert = m.pos.size();
    g.nIdx = m.idx.size();
    g.rev = m.revision;
    g.dynamic = true;
    g.bounds = meshSphere(m, &g.halfExtents);
    return g;
  }

  // BLAS da malha estatica para ray tracing. Constroi uma vez por upload e espera a GPU (uso pontual).
  rhi::AccelId ensureBlas(rhi::IDevice& dev, const GpuMesh& g) const {
    if (!g.blas.isNull() || g.dynamic || g.vertex.isNull() || g.index.isNull() || !dev.supportsRayTracing() ||
        g.nVert < 3) {
      return g.blas;
    }
    rhi::AccelGeometry geo;
    geo.vertices = g.vertex;
    geo.vertexStride = 32u;   // 8 floats por vertice: posicao no inicio
    geo.vertexCount = static_cast<u32>(g.nVert);
    geo.indices = g.index;
    geo.indexCount = static_cast<u32>(g.nIdx);
    geo.indices16 = false;
    g.blas = dev.buildBlas(geo);
    return g.blas;
  }

  // Remove a malha do cache e libera VB/IB/BLAS. Retorna true se a entrada existia.
  bool forget(rhi::IDevice& dev, const Mesh& m) {
    auto it = meshes_.find(&m);
    if (it == meshes_.end()) return false;
    freeMesh(dev, it->second);
    meshes_.erase(it);
    return true;
  }

  // Descarta malhas estaticas sem uso ha mais de kEvictAfterFrames (varredura a cada 64 quadros).
  void evictUnused(rhi::IDevice& dev, u64 frame) {
    if ((frame & kEvictStrideMask) != 0) return;
    for (auto it = meshes_.begin(); it != meshes_.end();) {
      if (frame - it->second.lastUse > kEvictAfterFrames) {
        freeMesh(dev, it->second);
        it = meshes_.erase(it);
      } else {
        ++it;
      }
    }
  }

  void release(rhi::IDevice& dev) {
    for (auto& [k, g] : meshes_) freeMesh(dev, g);
    meshes_.clear();
    for (auto& [k, g] : dyn_) freeMesh(dev, g);
    dyn_.clear();
    packBuf_.clear();
  }

  static void packVertices(const Mesh& m, std::vector<f32>& v) {
    const size_t n = m.pos.size();
    v.resize(n * 8);
    const bool hasUv = m.uv.size() == n * 2;
    f32* dst = v.data();
    for (size_t i = 0; i < n; ++i, dst += 8) {
      dst[0] = m.pos[i].x; dst[1] = m.pos[i].y; dst[2] = m.pos[i].z;
      dst[3] = m.normal[i].x; dst[4] = m.normal[i].y; dst[5] = m.normal[i].z;
      dst[6] = hasUv ? m.uv[2 * i] : 0.f;
      dst[7] = hasUv ? m.uv[2 * i + 1] : 0.f;
    }
  }

  static SphereBounds meshSphere(const Mesh& m, Vec3* outHalfExtents = nullptr) {
    if (outHalfExtents) *outHalfExtents = {};
    if (m.pos.empty()) return {};
    Vec3 lo = m.pos.front(), hi = m.pos.front();
    auto finite = [](Vec3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); };
    if (!finite(lo)) return {};
    for (Vec3 p : m.pos) {
      if (!finite(p)) return {};
      lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
      hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    const Vec3 center{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f};
    f32 radius2 = 0.f;
    for (Vec3 p : m.pos) {
      const Vec3 d = p - center;
      radius2 = std::max(radius2, dot(d, d));
    }
    const f32 radius = std::sqrt(radius2);
    if (!finite(center) || !std::isfinite(radius)) return {};
    if (outHalfExtents) *outHalfExtents = {(hi.x - lo.x) * 0.5f, (hi.y - lo.y) * 0.5f, (hi.z - lo.z) * 0.5f};
    return {{center.x, center.y, center.z}, radius, true};
  }

private:
  static void fillTriNormals(GpuMesh& g, const Mesh& m, bool rt) {
    g.triNormals.clear();
    if (rt) RtTriangleNormals::append(g.triNormals, m.pos, m.idx);
  }

  static void freeMesh(rhi::IDevice& dev, GpuMesh& g) {
    if (!g.vertex.isNull()) dev.destroy(g.vertex);
    if (!g.index.isNull()) dev.destroy(g.index);
    dev.destroyAccel(g.blas);
    const u64 lu = g.lastUse;
    g = GpuMesh{};
    g.lastUse = lu;
  }

  // Regrava a malha nos buffers dela (USAGE_DEFAULT). Continua "estatica" para RT: descarta BLAS para reconstruir sob demanda.
  GpuMesh& updateInPlace(rhi::IDevice& dev, GpuMesh& g, const Mesh& m) {
    packVertices(m, packBuf_);
    const size_t vb = packBuf_.size() * sizeof(f32), ib = m.idx.size() * sizeof(u32);
    const bool rt = dev.supportsRayTracing();
    dev.destroyAccel(g.blas);
    g.blas = {};
    fillTriNormals(g, m, rt);
    const auto ensure = [&](rhi::BufferId& b, size_t& cap, size_t need, rhi::BufferUsage usage) {
      if (g.rewritable && !b.isNull() && need <= cap) return;
      if (!b.isNull()) dev.destroy(b);
      const size_t newCap = (need + need / 2 + 3) & ~size_t{3};
      b = dev.createBuffer({newCap, usage, false, 0u, false, rt}, nullptr);
      cap = b.isNull() ? 0 : newCap;
    };
    ensure(g.vertex, g.vCap, vb, rhi::BufferUsage::Vertex);
    ensure(g.index, g.iCap, ib, rhi::BufferUsage::Index);
    g.rewritable = true;
    if (!g.vertex.isNull()) dev.updateBuffer(g.vertex, packBuf_.data(), vb);
    if (!g.index.isNull()) dev.updateBuffer(g.index, m.idx.data(), ib);
    g.count = g.vertex.isNull() || g.index.isNull() ? 0u : static_cast<u32>(m.idx.size());
    g.posKey = m.pos.data();
    g.meshUid = m.uniqueId;
    g.nVert = m.pos.size();
    g.nIdx = m.idx.size();
    g.rev = m.revision;
    g.bounds = meshSphere(m, &g.halfExtents);
    return g;
  }

  std::unordered_map<const Mesh*, GpuMesh> meshes_;
  std::unordered_map<u32, GpuMesh> dyn_;
  std::vector<f32> packBuf_;
};

} // namespace tool::render
