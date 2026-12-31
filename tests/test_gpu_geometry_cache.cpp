// Testes unitarios sem GPU para GpuGeometryCache (processo 018, passo 2).
#include <cmath>
#include <limits>
#include <vector>

#include "test.hpp"
#include "tool/render/gpu_geometry_cache.hpp"

using namespace tool;
using namespace tool::render;

namespace {

class MockGeoDevice final : public rhi::IDevice {
public:
  bool rtSupported = false;
  u32 nextHandle = 1;
  int buffersCreated = 0;
  int buffersDestroyed = 0;
  int bufferUpdates = 0;
  int blasBuilt = 0;
  int blasDestroyed = 0;
  rhi::BufferDesc lastBufferDesc{};

  rhi::Backend backend() const override { return rhi::Backend::Null; }
  rhi::BufferId createBuffer(const rhi::BufferDesc& d, const void*) override {
    ++buffersCreated;
    lastBufferDesc = d;
    return rhi::BufferId{nextHandle++, 1};
  }
  rhi::TextureId createTexture(const rhi::TextureDesc&, const void*) override { return kNullHandle; }
  rhi::ShaderId createShader(const rhi::ShaderDesc&) override { return kNullHandle; }
  rhi::PipelineId createPipeline(const rhi::PipelineDesc&) override { return kNullHandle; }
  void destroy(Handle h) override {
    if (!h.isNull()) ++buffersDestroyed;
  }
  void updateBuffer(rhi::BufferId b, const void*, size_t) override {
    if (!b.isNull()) ++bufferUpdates;
  }
  void updateBufferRange(rhi::BufferId, size_t, const void*, size_t) override {}
  std::unique_ptr<rhi::ICommandList> beginCommands() override { return nullptr; }
  void submit(rhi::ICommandList&) override {}
  void present() override {}
  rhi::DrawStats frameStats() const override { return {}; }
  bool supportsRayTracing() const override { return rtSupported; }
  rhi::AccelId buildBlas(const rhi::AccelGeometry&) override {
    if (!rtSupported) return kNullHandle;
    ++blasBuilt;
    return rhi::AccelId{nextHandle++, 1};
  }
  void destroyAccel(rhi::AccelId a) override {
    if (!a.isNull()) ++blasDestroyed;
  }
};

Mesh makeTriangle(u32 rev = 0) {
  Mesh m;
  m.pos = {{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}};
  m.normal = {{0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}};
  m.idx = {0, 1, 2};
  m.uv = {0.f, 0.f, 1.f, 0.f, 0.f, 1.f};
  m.revision = rev;
  return m;
}

Mesh makeLargeMesh(size_t verts) {
  Mesh m;
  m.pos.resize(verts, {1.f, 2.f, 3.f});
  m.normal.resize(verts, {0.f, 1.f, 0.f});
  m.idx = {0, 1, 2};
  return m;
}

} // namespace

TEST(gpu_geometry_cache_hit_and_small_mesh_in_place) {
  MockGeoDevice dev;
  GpuGeometryCache cache;
  Mesh m = makeTriangle(1);

  GpuMesh& g1 = cache.upload(dev, m, 10);
  CHECK(cache.cachedMeshes() == 1);
  CHECK(dev.buffersCreated == 2);
  CHECK(dev.bufferUpdates == 2);
  CHECK(g1.rewritable);
  CHECK(g1.count == 3);

  // Cache hit no quadro seguinte: nenhum buffer criado nem atualizado.
  GpuMesh& g2 = cache.upload(dev, m, 11);
  CHECK(&g1 == &g2);
  CHECK(dev.buffersCreated == 2);
  CHECK(dev.bufferUpdates == 2);
  CHECK(g2.lastUse == 11);

  // Sobe revisao com tamanho dentro da folga: atualiza in-place sem recriar buffers.
  m.revision = 2;
  cache.upload(dev, m, 12);
  CHECK(dev.buffersCreated == 2);
  CHECK(dev.buffersDestroyed == 0);
  CHECK(dev.bufferUpdates == 4);

  cache.release(dev);
  CHECK(cache.cachedMeshes() == 0);
  CHECK(dev.buffersDestroyed == 2);
}

TEST(gpu_geometry_cache_large_mesh_and_blas_lifecycle) {
  MockGeoDevice dev;
  dev.rtSupported = true;
  GpuGeometryCache cache;
  Mesh large = makeLargeMesh(GpuGeometryCache::kSmallMeshVerts + 10);

  const GpuMesh& g = cache.upload(dev, large, 1);
  CHECK(!g.rewritable);
  CHECK(dev.buffersCreated == 2);
  CHECK(dev.lastBufferDesc.rayTracing);

  // BLAS construido uma vez e reaproveitado.
  rhi::AccelId b1 = cache.ensureBlas(dev, g);
  rhi::AccelId b2 = cache.ensureBlas(dev, g);
  CHECK(!b1.isNull());
  CHECK(b1.index == b2.index);
  CHECK(dev.blasBuilt == 1);

  // forget libera VB, IB e BLAS.
  CHECK(cache.forget(dev, large));
  CHECK(!cache.forget(dev, large));
  CHECK(cache.cachedMeshes() == 0);
  CHECK(dev.buffersDestroyed == 2);
  CHECK(dev.blasDestroyed == 1);
}

TEST(gpu_geometry_cache_dynamic_slot_and_eviction) {
  MockGeoDevice dev;
  dev.rtSupported = true;
  GpuGeometryCache cache;

  Mesh dynMesh = makeTriangle(1);
  GpuMesh& d = cache.dynamicSlot(dev, 7, dynMesh, 10);
  CHECK(d.dynamic);
  CHECK(cache.dynamicSlots() == 1);
  CHECK(cache.ensureBlas(dev, d).isNull());
  CHECK(dev.blasBuilt == 0);

  Mesh statMesh = makeTriangle(1);
  cache.upload(dev, statMesh, 10);
  CHECK(cache.cachedMeshes() == 1);

  // Frame fora do passo 64 nao despeja mesmo apos 1800 quadros.
  cache.evictUnused(dev, 1900);
  CHECK(cache.cachedMeshes() == 1);

  // Frame multiplo de 64 com idade > 1800 despeja apenas estatica ociosa.
  const u64 evictFrame = 64u * 30u;   // 1920, 1920 - 10 = 1910 > 1800
  cache.evictUnused(dev, evictFrame);
  CHECK(cache.cachedMeshes() == 0);
  CHECK(cache.dynamicSlots() == 1);

  cache.release(dev);
  CHECK(cache.dynamicSlots() == 0);
}

TEST(gpu_geometry_cache_pack_and_bounds) {
  Mesh m = makeTriangle();
  std::vector<f32> packed;
  GpuGeometryCache::packVertices(m, packed);
  CHECK(packed.size() == 24);
  CHECK(packed[6] == 0.f && packed[7] == 0.f);
  CHECK(packed[14] == 1.f && packed[15] == 0.f);

  Vec3 halfExtents{};
  SphereBounds s = GpuGeometryCache::meshSphere(m, &halfExtents);
  CHECK(s.valid);
  CHECK(std::fabs(halfExtents.x - 0.5f) < 1e-4f);
  CHECK(std::fabs(halfExtents.y - 0.5f) < 1e-4f);

  m.pos[0].x = std::numeric_limits<f32>::quiet_NaN();
  CHECK(!GpuGeometryCache::meshSphere(m).valid);
}

// As normais do ray tracing nascem com a malha, e so quando a GPU tem ray tracing.
TEST(gpu_geometry_cache_keeps_triangle_normals_for_ray_tracing) {
  MockGeoDevice dev;
  GpuGeometryCache cache;
  const Mesh m = makeTriangle(1), n = makeTriangle(1);
  CHECK(cache.upload(dev, m, 1).triNormals.empty());
  dev.rtSupported = true;
  CHECK(cache.upload(dev, n, 1).triNormals.size() == n.idx.size() / 3);
}

TEST(gpu_geometry_cache_aba_same_address_reuploads) {
  MockGeoDevice dev;
  GpuGeometryCache cache;
  alignas(Mesh) std::byte buf[sizeof(Mesh)];
  Mesh* a = new (buf) Mesh(makeTriangle(1));
  const GpuMesh& g1 = cache.upload(dev, *a, 1);
  const u64 uid1 = g1.meshUid;
  const u32 updatesBefore = dev.bufferUpdates;
  a->~Mesh();

  Mesh* b = new (buf) Mesh(makeTriangle(1));   // mesmo endereco, mesma revisao, uniqueId novo
  const GpuMesh& g2 = cache.upload(dev, *b, 2);
  CHECK(g2.meshUid != uid1);
  CHECK(dev.bufferUpdates > updatesBefore);
  b->~Mesh();
}
