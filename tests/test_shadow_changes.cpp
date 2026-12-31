// Diario de mudancas de sombra (render/shadow_changes.hpp) e quem o alimenta (EntityManager). Tudo na CPU.
#include "test.hpp"
#include "tool/render/entity_manager.hpp"
#include "tool/render/shadow_changes.hpp"

using namespace tool;
using namespace tool::render;

namespace {
SphereBounds ball(float x, float r = 0.5f) { SphereBounds s; s.center[0] = x; s.center[1] = 0.f; s.center[2] = 0.f; s.radius = r; s.valid = true; return s; }

// Caixa de -1 a 1 em x e y; z de -1 a 1.
render::Frustum unitBox() {
  float m[4][4]{};
  for (int i = 0; i < 4; ++i) m[i][i] = 1.f;
  return frustumFromViewProj(m, false);
}

struct Rig {
  EntityManager em;
  Mesh cube = Mesh::cube();
  EmMeshId mesh = em.registerMesh(cube, false);
  EmMaterialId mat = em.registerMaterial({});
  render::Frustum box = unitBox();
  ProxyHandle add(float x, u32 flags = kProxyVisible | kProxyCastShadow) {
    EntityManager::ProxyDesc d; d.mesh = mesh; d.material = mat; d.flags = flags; d.world = Mat4::translation({x, 0.f, 0.f});
    return em.add(d);
  }
  // Pergunta como o renderizador faz: le ate agora e fecha o quadro.
  bool changed(u64& seen) { const bool c = em.shadowChanges().touched(seen, box, false); seen = em.shadowChanges().head(); em.shadowChanges().endFrame(); return c; }
  void move(ProxyHandle h, float x) { (void)em.setWorld(h, Mat4::translation({x, 0.f, 0.f})); }
};
}  // namespace

TEST(shadow_changes_only_inside_volume) {
  ShadowChanges log; const render::Frustum box = unitBox();
  CHECK(log.touched(0, box, false));            // nunca perguntou: tem de desenhar
  u64 seen = log.head();
  CHECK(!log.touched(seen, box, false));
  log.record(ball(50.f)); CHECK(!log.touched(seen, box, false));
  log.record(ball(0.f));  CHECK(log.touched(seen, box, false));
  seen = log.head();
  CHECK(!log.touched(seen, box, false));
}

TEST(shadow_changes_overflow_and_unknown_bounds_mean_everything) {
  const render::Frustum box = unitBox();
  ShadowChanges log; u64 seen = log.head();
  for (std::size_t i = 0; i <= ShadowChanges::kMax; ++i) log.record(ball(50.f));
  CHECK(log.full() && log.touched(seen, box, false));
  seen = log.head(); log.endFrame();
  CHECK(!log.full() && !log.touched(seen, box, false));   // o quadro seguinte volta ao normal
  log.record(SphereBounds{});
  CHECK(log.touched(seen, box, false));
}

TEST(shadow_changes_reader_that_missed_a_frame_redraws) {
  const render::Frustum box = unitBox();
  ShadowChanges log; const u64 seen = log.head();
  log.record(ball(50.f)); log.endFrame();
  CHECK(log.touched(seen, box, false));
}

TEST(shadow_changes_sun_keeps_casters_behind_near_plane) {
  ShadowChanges log; const render::Frustum box = unitBox(); const u64 seen = log.head();
  SphereBounds behind = ball(0.f); behind.center[2] = -30.f;
  log.record(behind);
  CHECK(log.touched(seen, box, true) && !log.touched(seen, box, false));
}

TEST(entity_manager_reports_shadow_changes) {
  Rig r; u64 seen = 0;
  const ProxyHandle h = r.add(0.f), noCast = r.add(0.f, kProxyVisible);
  CHECK(r.changed(seen)); CHECK(!r.changed(seen));
  r.move(noCast, 0.5f); CHECK(!r.changed(seen));   // sem castShadow nao conta
  r.move(h, 0.f);       CHECK(!r.changed(seen));   // matriz igual nao conta
  r.move(h, 40.f);      CHECK(r.changed(seen));    // saiu: a sombra antiga precisa sumir
  r.move(h, 45.f);      CHECK(!r.changed(seen));   // andou fora do volume
  r.move(h, 0.f);       CHECK(r.changed(seen));    // voltou
  (void)r.em.setFlags(h, kProxyVisible); CHECK(r.changed(seen));
  (void)r.em.setFlags(h, kProxyVisible | kProxyCastShadow); CHECK(r.changed(seen));
  ProxyParams p = r.em.paramsAt(r.em.denseIndex(h)); p.color[0] = 0.25f;
  (void)r.em.setParams(h, p, kProxyVisible | kProxyCastShadow); CHECK(!r.changed(seen));   // so a cor mudou
  CHECK(r.em.remove(h) && r.changed(seen));
  const ProxyHandle again = r.add(0.f); CHECK(r.em.alive(again) && r.changed(seen));
}

TEST(entity_manager_mesh_edit_redraws_every_shadow) {
  Rig r; u64 seen = 0; (void)r.add(50.f); (void)r.changed(seen);
  ++r.cube.revision; (void)r.em.registerMesh(r.cube, false);
  CHECK(r.changed(seen));
}
