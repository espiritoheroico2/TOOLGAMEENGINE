// Entity Manager (EM1, docs/planos/40): handles estaveis, swap-remove, grupos, registro de malhas com LOD e rastreio de sujos.
// Tudo na CPU, sem GPU.
#include "test.hpp"
#include "tool/render/entity_manager.hpp"
#include "tool/scene/anim_state.hpp"
#include "tool/scene/sim_lod.hpp"

#include <cmath>

using namespace tool;
using namespace tool::render;

namespace {
EntityManager::ProxyDesc descAt(EmMeshId mesh, EmMaterialId mat, float x, u64 owner) {
  EntityManager::ProxyDesc d;
  d.mesh = mesh; d.material = mat; d.owner = owner;
  d.world = Mat4::translation({x, 0.f, 0.f});
  return d;
}
}  // namespace

TEST(em_proxy_handles_stable_after_swap_remove) {
  EntityManager em;
  const Mesh cube = Mesh::cube();
  const EmMeshId mesh = em.registerMesh(cube);
  const EmMaterialId mat = em.registerMaterial({});
  ProxyHandle h[5];
  for (int i = 0; i < 5; ++i) h[i] = em.add(descAt(mesh, mat, static_cast<float>(i), 100u + static_cast<u64>(i)));
  CHECK(em.size() == 5);
  CHECK(em.remove(h[1]));                      // o ultimo (4) vem para o indice 1
  CHECK(em.size() == 4);
  CHECK(!em.alive(h[1]));
  CHECK(em.alive(h[4]));
  CHECK(em.ownerAt(em.denseIndex(h[4])) == 104u);   // o handle antigo segue achando o mesmo dono
  CHECK(em.denseIndex(h[4]) == 1u);
  CHECK(em.worldAt(em.denseIndex(h[4])).c[3][0] == 4.f);
  CHECK(!em.remove(h[1]));                     // remocao dupla e recusada
  const ProxyHandle n = em.add(descAt(mesh, mat, 9.f, 200u));   // reaproveita o slot com geracao nova
  CHECK(n.index == h[1].index && n.generation != h[1].generation);
  CHECK(!em.alive(h[1]) && em.alive(n));
}

TEST(em_groups_by_mesh_and_material) {
  EntityManager em;
  const Mesh cube = Mesh::cube(), sphere = Mesh::sphere();
  const EmMeshId mc = em.registerMesh(cube), ms = em.registerMesh(sphere);
  EmMaterialKey plain; EmMaterialKey ds; ds.doubleSided = true;
  const int tex = 1;
  EmMaterialKey textured; textured.albedo = &tex;
  const EmMaterialId a = em.registerMaterial(plain), b = em.registerMaterial(ds), c = em.registerMaterial(textured);
  CHECK(a != b && b != c && a != c);
  CHECK(em.registerMaterial(plain) == a);       // mesma chave = mesmo id
  for (int i = 0; i < 10; ++i) em.add(descAt(mc, a, 0.f, 1));
  for (int i = 0; i < 5; ++i) em.add(descAt(mc, b, 0.f, 2));
  for (int i = 0; i < 3; ++i) em.add(descAt(ms, a, 0.f, 3));
  for (int i = 0; i < 2; ++i) em.add(descAt(mc, c, 0.f, 4));
  CHECK(em.groupCount() == 4);
  u32 total = 0;
  for (const EmGroup& g : em.groups()) { total += g.count; CHECK(g.cap >= g.count); }
  CHECK(total == 20);
  // As faixas de indices visiveis nao se sobrepoem e cobrem cap * lodCount de cada grupo.
  em.layout();
  u32 expectStart = 0;
  for (const EmGroup& g : em.groups()) {
    CHECK(g.rangeStart == expectStart);
    expectStart += g.cap * em.mesh(g.mesh).lodCount;
  }
  CHECK(em.visibleCapacity() == expectStart);
}

TEST(em_dirty_tracking_and_update_packet) {
  EntityManager em;
  const Mesh cube = Mesh::cube();
  const EmMeshId mesh = em.registerMesh(cube);
  const EmMaterialId mat = em.registerMaterial({});
  ProxyHandle h[3];
  for (int i = 0; i < 3; ++i) h[i] = em.add(descAt(mesh, mat, static_cast<float>(i), static_cast<u64>(i)));
  EmUpdates up;
  em.takeUpdates(up);
  CHECK(up.full.size() == 3 && up.xform.empty() && up.layoutChanged && up.instanceCount == 3);
  em.takeUpdates(up);                           // parado: nada
  CHECK(up.empty());
  CHECK(!em.setWorld(h[0], Mat4::translation({0.f, 0.f, 0.f})));   // mesma matriz: nao suja
  em.takeUpdates(up);
  CHECK(up.empty());
  CHECK(em.setWorld(h[1], Mat4::translation({5.f, 0.f, 0.f})));
  em.takeUpdates(up);
  CHECK(up.xform.size() == 1 && up.full.empty() && up.xform[0] == em.denseIndex(h[1]));
  ProxyParams p = em.paramsAt(0); p.color[0] = 0.1f;
  CHECK(em.setParams(h[2], p, kProxyVisible));
  CHECK(em.setWorld(h[2], Mat4::translation({7.f, 0.f, 0.f})));    // matriz e parametros: vira "inteiro" (cobre a matriz)
  em.takeUpdates(up);
  CHECK(up.full.size() == 1 && up.xform.empty());
  CHECK(!em.setFlags(h[2], kProxyVisible));      // mesma flag: nao suja
  // Remover o do meio: o ultimo muda de indice e precisa ser reenviado inteiro.
  em.remove(h[0]);
  em.takeUpdates(up);
  CHECK(up.full.size() == 1 && up.full[0] == 0u && up.instanceCount == 2);
  // Remover o ultimo: nada para reenviar (so a contagem muda).
  em.remove(h[1]);
  em.takeUpdates(up);
  CHECK(up.full.empty() && up.xform.empty() && up.instanceCount == 1);
}

TEST(em_rebuild_when_most_is_dirty) {
  EntityManager em;
  const Mesh cube = Mesh::cube();
  const EmMeshId mesh = em.registerMesh(cube);
  const EmMaterialId mat = em.registerMaterial({});
  for (int i = 0; i < 10000; ++i) em.add(descAt(mesh, mat, static_cast<float>(i), static_cast<u64>(i)));
  EmUpdates up;
  em.takeUpdates(up);
  CHECK(up.rebuild && up.full.empty());          // criacao em lote: reenvia tudo, sem lista
  em.takeUpdates(up);
  CHECK(up.empty());
  const ProxyHandle h = em.handleAt(10);
  em.setWorld(h, Mat4::translation({1.f, 2.f, 3.f}));
  em.takeUpdates(up);
  CHECK(!up.rebuild && up.xform.size() == 1);
  em.markAllDirty();
  em.takeUpdates(up);
  CHECK(up.rebuild);
}

// LODs em segundo plano: a malha entra so com o LOD0; a cadeia chega depois e muda o layout dos grupos.
TEST(em_async_lods_arrive_later) {
  EntityManager em;
  em.setAsyncLods(true);
  const Mesh sphere = Mesh::sphere(0.5f, 24, 12);
  const EmMeshId id = em.registerMesh(sphere);
  CHECK(em.mesh(id).lodCount == 1 && em.mesh(id).lod[0].indexCount == sphere.idx.size());
  CHECK(em.pendingLods() == 1);
  const u32 v0 = em.mesh(id).version;
  em.finishLods(true);
  CHECK(em.pendingLods() == 0);
  CHECK(em.mesh(id).lodCount >= 3 && em.mesh(id).version > v0);
  for (u32 l = 1; l < em.mesh(id).lodCount; ++l) CHECK(em.mesh(id).lod[l].indexCount < em.mesh(id).lod[l - 1].indexCount);
  EmUpdates up;
  em.takeUpdates(up);
  CHECK(up.meshesChanged);
}

TEST(em_mesh_registry_builds_lod_chain_once) {
  EntityManager em;
  const Mesh sphere = Mesh::sphere(0.5f, 24, 12);
  const EmMeshId id = em.registerMesh(sphere);
  const EmMeshRecord& r = em.mesh(id);
  CHECK(r.lodCount >= 3 && r.lodCount <= kEmMaxLods);
  CHECK(r.lod[0].indexCount == sphere.idx.size());
  for (u32 l = 1; l < r.lodCount; ++l) CHECK(r.lod[l].indexCount < r.lod[l - 1].indexCount && r.lod[l].indexCount > 0);
  // Cada nivel fica numa faixa propria da malha combinada: os indices locais cabem nos vertices do nivel (baseVertex os desloca).
  for (u32 l = 0; l < r.lodCount; ++l) {
    const u32 verts = (l + 1 < r.lodCount ? static_cast<u32>(r.lod[l + 1].baseVertex) : static_cast<u32>(r.combined.pos.size())) - static_cast<u32>(r.lod[l].baseVertex);
    for (u32 k = 0; k < r.lod[l].indexCount; ++k) { CHECK(r.combined.idx[r.lod[l].firstIndex + k] < verts); if (r.combined.idx[r.lod[l].firstIndex + k] >= verts) break; }
  }
  CHECK(r.combined.uv.size() == r.combined.pos.size() * 2);
  CHECK(r.bounds.valid && std::abs(r.bounds.radius - 0.5f) < 1e-3f);
  CHECK(em.registerMesh(sphere) == id);          // cache: mesmo ponteiro e revisao = mesmo registro, sem refazer
  CHECK(em.mesh(id).version == r.version);
  const Mesh cube = Mesh::cube();
  CHECK(em.mesh(em.registerMesh(cube)).lodCount == 1);   // 12 triangulos: abaixo do minimo, um nivel so
  CHECK(em.registerMesh(Mesh{}) == kEmNone);     // malha vazia e recusada
}

TEST(em_mesh_registry_rebuilds_on_revision_change) {
  EntityManager em;
  Mesh sphere = Mesh::sphere(0.5f, 16, 8);
  const EmMeshId id = em.registerMesh(sphere);
  const u32 v0 = em.mesh(id).version;
  sphere.pos[0] = sphere.pos[0] * 1.1f; ++sphere.revision;   // edicao in-place
  CHECK(em.registerMesh(sphere) == id);
  CHECK(em.mesh(id).version > v0);
  EmUpdates up;
  em.takeUpdates(up);
  CHECK(up.meshesChanged);
}

TEST(em_world_sphere_matches_cull_math) {
  EntityManager em;
  const Mesh cube = Mesh::cube(0.5f);
  const EmMeshId mesh = em.registerMesh(cube);
  const EmMaterialId mat = em.registerMaterial({});
  EntityManager::ProxyDesc d = descAt(mesh, mat, 10.f, 1);
  d.world = Mat4::translation({10.f, 2.f, 3.f}) * Mat4::scale({2.f, 2.f, 2.f});
  const ProxyHandle h = em.add(d);
  const SphereBounds s = em.sphereAt(em.denseIndex(h));
  CHECK(s.valid);
  CHECK(std::abs(s.center[0] - 10.f) < 1e-4f && std::abs(s.center[1] - 2.f) < 1e-4f && std::abs(s.center[2] - 3.f) < 1e-4f);
  CHECK(std::abs(s.radius - 0.8660254f * 2.f) < 1e-3f);
  em.setWorld(h, Mat4::translation({0.f, 0.f, 0.f}));
  CHECK(std::abs(em.sphereAt(em.denseIndex(h)).center[0]) < 1e-5f);   // a esfera acompanha o mundo
}

TEST(em_instance_layout_matches_gpu_struct) {
  EntityManager em;
  const Mesh cube = Mesh::cube();
  EntityManager::ProxyDesc d = descAt(em.registerMesh(cube), em.registerMaterial({}), 3.f, 1);
  d.params.color[0] = 0.25f; d.params.metallic = 0.5f; d.params.roughness = 0.75f; d.params.fogParams[3] = 9.f;
  const ProxyHandle h = em.add(d);
  InstanceGPU inst{};
  em.fillInstance(em.denseIndex(h), inst);
  CHECK(inst.world[12] == 3.f && inst.world[15] == 1.f && inst.world[3] == 0.f);   // translacao na coluna 3, ultima linha 0,0,0,1
  CHECK(inst.color[0] == 0.25f && inst.metallic == 0.5f && inst.roughness == 0.75f && inst.fogParams[3] == 9.f);
}

TEST(em_rejects_invalid_proxy) {
  EntityManager em;
  EntityManager::ProxyDesc d;                    // malha e material nao registrados
  CHECK(em.add(d).isNull());
  CHECK(em.size() == 0);
  CHECK(!isAffineFinite(Mat4::perspective(1.f, 1.f, 0.1f, 10.f)));
  CHECK(isAffineFinite(Mat4::translation({1.f, 2.f, 3.f})));
}

TEST(em_release_mesh_recycles_slot_and_skips_lods_when_requested) {
  EntityManager em;
  const Mesh sphere = Mesh::sphere(0.5f, 24, 12);
  const EmMeshId id = em.registerMesh(sphere, /*generateLods=*/false);
  CHECK(id != kEmNone);
  CHECK(em.mesh(id).lodCount == 1);
  CHECK(em.mesh(id).lod[0].indexCount == sphere.idx.size());

  const EmMaterialId mat = em.registerMaterial({});
  const ProxyHandle h = em.add(descAt(id, mat, 0.f, 1));
  CHECK(!h.isNull() && em.mesh(id).refs == 1);
  CHECK(!em.releaseMesh(id));                   // recusado enquanto houver proxy usando a malha

  CHECK(em.remove(h));
  CHECK(em.mesh(id).refs == 0);
  const u32 countBefore = em.meshCount();
  const u32 verBefore = em.mesh(id).version;
  CHECK(em.releaseMesh(id));
  CHECK(em.mesh(id).combined.pos.empty() && em.mesh(id).combined.idx.empty() && em.mesh(id).lodCount == 0);
  CHECK(!em.releaseMesh(id));                   // liberacao dupla nao duplica em freeMeshes_
  CHECK(em.add(descAt(id, mat, 0.f, 2)).isNull());

  const Mesh cube = Mesh::cube();
  const EmMeshId recycled = em.registerMesh(cube);
  CHECK(recycled == id);                        // recicla o slot liberado
  CHECK(em.meshCount() == countBefore);         // sem crescer meshCount()
  CHECK(em.mesh(recycled).version > verBefore);
  CHECK(em.mesh(recycled).lodCount == 1);
}

TEST(em_compact_groups_and_active_groups_skip_empty) {
  EntityManager em;
  const Mesh cube = Mesh::cube(), sphere = Mesh::sphere(), plane = Mesh::plane();
  const EmMeshId mc = em.registerMesh(cube, false);
  const EmMeshId ms = em.registerMesh(sphere, false);
  const EmMeshId mp = em.registerMesh(plane, false);
  const EmMaterialId mat = em.registerMaterial({});

  const ProxyHandle hc = em.add(descAt(mc, mat, 0.f, 1));
  const ProxyHandle hs = em.add(descAt(ms, mat, 5.f, 2));
  const ProxyHandle hp = em.add(descAt(mp, mat, 9.f, 3));
  CHECK(em.groupCount() == 3 && em.activeGroups().size() == 3);
  CHECK(em.meshOf(hc) == mc && em.meshOf(ProxyHandle{}) == kEmNone);

  // Remove o primeiro e o terceiro proxy e libera suas malhas: activeGroups() pula os vazios sem compactar ainda.
  CHECK(em.remove(hc) && em.releaseMesh(mc));
  CHECK(em.remove(hp) && em.releaseMesh(mp));
  CHECK(em.groupCount() == 3);
  CHECK(em.activeGroups().size() == 1);
  CHECK(em.groups()[em.activeGroups()[0]].mesh == ms);

  // compactGroups() elimina grupos vazios, remapeia indices densos e dispara rebuild/layout.
  const u64 verBefore = em.layoutVersion();
  em.compactGroups();
  CHECK(em.groupCount() == 1 && em.activeGroups().size() == 1);
  CHECK(em.activeGroups()[0] == 0);
  const u32 d = em.denseIndex(hs);
  CHECK(d == 0 && em.groupAt(d) == 0 && em.groups()[0].count == 1 && em.groups()[0].singleDense == 0);
  CHECK(em.layoutVersion() > verBefore);
  SphereBounds sb{};
  CHECK(em.singleGroupSphere(0, sb) && std::abs(sb.center[0] - 5.f) < 1e-4f);

  EmUpdates up;
  em.takeUpdates(up);
  CHECK(up.rebuild && up.layoutChanged);

  // setMeshMaterial atualiza activeGroups_ e novo add() apos compactGroups() continua consistente.
  const EmMeshId mc2 = em.registerMesh(cube, false);
  CHECK(em.setMeshMaterial(hs, mc2, mat));
  CHECK(em.groupCount() == 2 && em.activeGroups().size() == 1);
  CHECK(em.groups()[em.activeGroups()[0]].mesh == mc2);
  em.compactGroups();
  CHECK(em.groupCount() == 1 && em.activeGroups().size() == 1 && em.groupAt(em.denseIndex(hs)) == 0);
}

TEST(em_reserve_covers_dirty_and_motion_and_add_is_consistent) {
  EntityManager em;
  em.setMotionTracking(true);
  em.reserve(64);
  const Mesh cube = Mesh::cube();
  const EmMeshId mesh = em.registerMesh(cube, false);
  const EmMaterialId mat = em.registerMaterial({});

  std::vector<ProxyHandle> handles;
  handles.reserve(32);
  for (int i = 0; i < 32; ++i) {
    const ProxyHandle h = em.add(descAt(mesh, mat, static_cast<float>(i), static_cast<u64>(i + 1)));
    CHECK(!h.isNull() && em.alive(h));
    handles.push_back(h);
  }
  CHECK(em.size() == 32);

  EmUpdates up;
  em.takeUpdates(up);
  CHECK(up.full.size() == 32 && up.xform.empty() && up.instanceCount == 32);

  em.advanceMotion();
  CHECK(em.setWorld(handles[3], Mat4::translation({42.f, 0.f, 0.f})));
  CHECK(em.movedThisFrame(em.denseIndex(handles[3])));
  CHECK(em.movedList().size() == 1);
  CHECK(em.remove(handles[0]));
  CHECK(!em.alive(handles[0]) && em.alive(handles[3]) && em.size() == 31);

  em.takeUpdates(up);
  CHECK(up.instanceCount == 31 && !up.full.empty());
  CHECK(em.movedThisFrame(em.denseIndex(handles[3])));

  // Insercao em lote sem reserve() previo e com varios grupos cresce de forma limpa.
  EntityManager fresh;
  const EmMeshId fMesh = fresh.registerMesh(cube, false);
  int texTags[64] = {};
  EmMaterialId mats[64]{};
  for (int m = 0; m < 64; ++m) {
    EmMaterialKey k;
    k.albedo = &texTags[m];
    mats[m] = fresh.registerMaterial(k);
  }
  for (int i = 0; i < 1000; ++i) {
    const ProxyHandle h = fresh.add(descAt(fMesh, mats[i % 64], static_cast<float>(i), static_cast<u64>(i + 1)));
    CHECK(!h.isNull() && fresh.alive(h));
  }
  const EmStats fs = fresh.stats();
  CHECK(fresh.size() == 1000 && fs.proxies == 1000 && fs.groups == 64);
}

TEST(sim_lod_and_anim_state_contracts) {
  using namespace tool::scene;
  static_assert(classifySimLod(0.f) == SimLodTier::Near60Hz);
  static_assert(classifySimLod(900.f) == SimLodTier::Near60Hz);
  static_assert(classifySimLod(900.1f) == SimLodTier::Mid15Hz);
  static_assert(classifySimLod(22500.f) == SimLodTier::Mid15Hz);
  static_assert(classifySimLod(22500.1f) == SimLodTier::Far2Hz);
  CHECK(classifySimLod(10.f) == SimLodTier::Near60Hz);
  CHECK(classifySimLod(5000.f) == SimLodTier::Mid15Hz);
  CHECK(classifySimLod(50000.f) == SimLodTier::Far2Hz);

  int nearTicks = 0, midTicks = 0, farTicks = 0;
  for (std::uint64_t f = 0; f < 60; ++f) {
    if (shouldTickSimLod(SimLodTier::Near60Hz, f, 7)) ++nearTicks;
    if (shouldTickSimLod(SimLodTier::Mid15Hz, f, 7)) ++midTicks;
    if (shouldTickSimLod(SimLodTier::Far2Hz, f, 7)) ++farTicks;
  }
  CHECK(nearTicks == 60 && midTicks == 15 && farTicks == 2);

  AnimStateComp a;
  advanceAnim(a, 0.4f, 1.0f, true);
  CHECK(std::abs(a.time - 0.4f) < 1e-5f && a.playing);
  advanceAnim(a, 0.8f, 1.0f, true);
  CHECK(std::abs(a.time - 0.2f) < 1e-5f && a.playing);

  advanceAnim(a, 1.5f, 1.0f, false);
  CHECK(std::abs(a.time - 1.0f) < 1e-5f && !a.playing);
  advanceAnim(a, 0.5f, 1.0f, false);   // parado depois de terminar: nao avanca
  CHECK(std::abs(a.time - 1.0f) < 1e-5f && !a.playing);

  // Entradas degeneradas nao corrompem o tempo.
  a.playing = true;
  a.time = 0.25f;
  advanceAnim(a, 0.1f, 0.0f, true);
  CHECK(std::abs(a.time - 0.25f) < 1e-5f);
}

// Opcoes do material num float: com o bit 23 (alfa da textura) o valor passa de 2^23, onde somar 0,5 antes de converter
// muda o inteiro. Trocar so os bits de reflexo nao pode apagar a textura nem o modo de sombreamento.
TEST(proxy_reflection_bits_keep_sprite_options) {
  tool::render::ProxyParams p;
  p.texInfo[2] = tool::render::packShaderInfo(true, 1, 0.f, 0.f, 3u, false, false, true);
  tool::render::setProxyReflectionBits(p, 0u);
  const auto v = static_cast<tool::u32>(p.texInfo[2]);
  CHECK((v & 1u) == 1u);
  CHECK(((v >> 1u) & 15u) == 1u);
  CHECK(((v >> tool::render::kProxyReflShift) & 3u) == 0u);
  CHECK((v & tool::render::kProxyTexAlphaBit) != 0u);
}

TEST(em_rejects_singular_matrix_and_cleans_moved_list) {
  Mat4 zeroScale = Mat4::identity();
  zeroScale.m[0][0] = 0.f;
  CHECK(!tool::render::isAffineFinite(zeroScale));
  CHECK(tool::render::isAffineFinite(Mat4::identity()));

  EntityManager em;
  em.setMotionTracking(true);
  const Mesh cube = Mesh::cube();
  const EmMeshId mesh = em.registerMesh(cube, false);
  int tex = 1;
  EmMaterialKey mk; mk.albedo = &tex;
  const EmMaterialId mat = em.registerMaterial(mk);
  const ProxyHandle a = em.add(descAt(mesh, mat, 0.f, 1u));
  const ProxyHandle b = em.add(descAt(mesh, mat, 2.f, 2u));
  em.advanceMotion();
  CHECK(em.setWorld(a, Mat4::translation({5.f, 0.f, 0.f})));
  CHECK(em.movedList().size() == 1);
  CHECK(em.remove(a));
  CHECK(em.alive(b) && em.movedList().empty());
  CHECK(!em.movedThisFrame(em.denseIndex(b)));
}
