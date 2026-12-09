// Thread das sondas de GI (tool/render/gi_probes.hpp): ciclo de vida, convergencia, pedidos, teto de triangulos e parada no meio do trabalho.
#include "test.hpp"
#include "tool/render/gi_probes.hpp"

#include <chrono>
#include <thread>

using namespace tool;
using Lp3 = LightPrism::Vec3;

namespace {
std::shared_ptr<const GiMesh> boxMesh() {   // cubo de lado 1, faces para fora
  auto m = std::make_shared<GiMesh>();
  for (int i = 0; i < 8; ++i) m->pos.push_back({(i & 1) ? .5f : -.5f, (i & 2) ? .5f : -.5f, (i & 4) ? .5f : -.5f});
  m->idx = {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5, 0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3};
  m->computeBox();
  return m;
}
GiInstance box(const std::shared_ptr<const GiMesh>& m, Lp3 c, Lp3 s) {
  GiInstance i; i.mesh = m; i.mat = {s.x, 0, 0, c.x, 0, s.y, 0, c.y, 0, 0, s.z, c.z};
  return i;
}
GiLightState sky(float v) { GiLightState l; l.sky = {v, v, v}; return l; }
GiProbesDesc small() { GiProbesDesc d; d.nx = d.nz = 6; d.ny = 4; d.maxSamples = 12; return d; }
// Espera a resposta ao ultimo pedido, como o editor faz a cada quadro.
bool waitSettled(GiProbes& g, GiPublished& out, int ms = 20000) {
  const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
  while (std::chrono::steady_clock::now() < end) {
    g.tryTake(out);
    if (g.settled()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return false;
}
}  // namespace

TEST(gi_probes_converge_and_then_stay_quiet) {
  GiProbes g; GiPublished out;
  CHECK(!g.running() && g.settled() && !g.tryTake(out));
  g.start(small());
  g.setView({0, 1, 0}); g.submitLight(sky(0.5f));
  const auto m = boxMesh();
  g.submitGeometry({box(m, {0, -0.5f, 0}, {20, 1, 20})});
  CHECK(!g.settled());
  CHECK(waitSettled(g, out));
  CHECK(out.converged && out.triangles == 12 && !out.truncated);
  CHECK(out.packed.size() == size_t(6 * 4 * 6) * LightPrism::Rt::kProbeGpuUints);
  // Cena parada: a thread dorme e nao publica de novo, mesmo com setView todo quadro.
  const auto gen = out.generation;
  for (int i = 0; i < 50; ++i) { g.setView({0.01f * float(i), 1, 0}); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
  CHECK(g.settled() && !g.tryTake(out) && out.generation == gen);
  // Andar muda a origem da grade em celulas inteiras; a luz nova tambem e atendida.
  const Lp3 before = out.origin;
  g.setView({9, 1, 0});
  CHECK(!g.settled() && waitSettled(g, out));
  CHECK(std::fabs(out.origin.x - before.x - 8.f) < 2.1f && std::fabs(std::remainder(out.origin.x - before.x, out.spacing)) < 1e-4f);
  g.submitLight(sky(1.f));
  CHECK(!g.settled() && waitSettled(g, out) && out.generation > gen);
  g.stop();
  CHECK(!g.running());
}

TEST(gi_probes_keep_the_nearest_objects_under_the_triangle_cap) {
  GiProbesDesc d = small(); d.maxTriangles = 30;   // cabem dois cubos
  GiProbes g; GiPublished out; g.start(d);
  g.setView({0, 1, 0}); g.submitLight(sky(0.5f));
  const auto m = boxMesh();
  g.submitGeometry({box(m, {50, 0, 0}, {1, 1, 1}), box(m, {2, 0, 0}, {1, 1, 1}), box(m, {0, -1, 0}, {9, 1, 9}), GiInstance{}});
  CHECK(waitSettled(g, out));
  CHECK(out.truncated && out.triangles == 24);
}

TEST(gi_rest_tracker_keeps_moving_objects_out) {
  RestTracker t;
  CHECK(t.step(1, 64));                                  // objeto novo entra na hora
  CHECK(!t.step(2, 64) && !t.step(3, 64) && !t.step(3, 64) && t.step(3, 64));   // moveu: volta com 2 checagens iguais
  CHECK(!t.step(4, 64));
  int wait = 1; while (!t.step(4, 64)) ++wait;
  CHECK(wait == 4);                                      // a segunda parada espera o dobro
  for (int i = 0; i < 400; ++i) t.step(4, 64);
  CHECK(!t.step(5, 64) && !t.step(5, 64) && t.step(5, 64));   // muito tempo parado zera a espera
  for (int i = 0; i < 40; ++i) { t.step(std::uint64_t(100 + i), 2); CHECK(!t.resting()); }   // movimento continuo: nunca entra
  CHECK(!t.step(139, 2) && t.step(139, 2));              // teto da espera no editor
}

TEST(gi_light_change_ignores_what_nobody_sees) {
  GiLightState a = sky(0.5f); a.sunIrradiance = {3, 3, 3}; a.lights.push_back({{0, 2, 0}, 8, {10, 10, 10}, 0, {0, -1, 0}, 0});
  GiLightState b = a;
  CHECK(!giLightChanged(a, b));
  b.lights[0].position.x = 0.005f; b.sunIrradiance.x = 3.03f;
  CHECK(!giLightChanged(a, b));
  b.lights[0].position.x = 0.1f;
  CHECK(giLightChanged(a, b));
  b = a; b.sky = {0.6f, 0.5f, 0.5f};
  CHECK(giLightChanged(a, b));
  b = a; b.lights.clear();
  CHECK(giLightChanged(a, b) && giLightChanged(b, a));
}

TEST(gi_probes_stop_and_restart_while_working) {
  auto big = std::make_shared<GiMesh>();   // ~80 mil triangulos: a BVH ainda esta sendo montada quando a parada chega
  const auto b = boxMesh();
  for (std::uint32_t k = 0; k < 6600; ++k) {
    const Lp3 o{float(k % 80), float((k / 80) % 9), float(k / 720)};
    for (const Lp3& p : b->pos) big->pos.push_back(p * 0.5f + o);
    for (std::uint32_t i : b->idx) big->idx.push_back(i + k * 8);
  }
  big->computeBox();
  for (int round = 0; round < 4; ++round) {
    GiProbes g; GiPublished out; g.start(small());
    g.setView({0, 1, 0}); g.submitLight(sky(0.5f));
    g.submitGeometry({box(big, {0, 0, 0}, {1, 1, 1})});
    std::this_thread::sleep_for(std::chrono::milliseconds(round * 15));
    if (round == 3) {   // reinicia com outra grade: nada da anterior pode sobrar
      GiProbesDesc d = small(); d.spacing = 3.f; g.start(d);
      CHECK(!g.tryTake(out));
      g.setView({0, 1, 0}); g.submitLight(sky(0.5f)); g.submitGeometry({box(b, {0, 0, 0}, {1, 1, 1})});
      CHECK(waitSettled(g, out) && out.spacing == 3.f && out.triangles == 12);
    }
  }   // o destrutor para a thread no meio do trabalho
  CHECK(true);
}

TEST(gi_scroll_steps_one_cell_and_jumps_when_far) {
  const Lp3 cur{0.8f, 0.6f, 0.8f};
  const Lp3 a = giStepOrigin(cur, {cur.x + 6.f, cur.y, cur.z - 4.f}, 2.f);   // 3 e 2 celulas: anda 1 por eixo
  CHECK(std::fabs(a.x - (cur.x + 2.f)) < 1e-5f && std::fabs(a.y - cur.y) < 1e-5f && std::fabs(a.z - (cur.z - 2.f)) < 1e-5f);
  const Lp3 far = {cur.x + 40.f, cur.y, cur.z};   // teleporte: vai direto
  CHECK(giStepOrigin(cur, far, 2.f).x == far.x);
  CHECK(giStepOrigin(cur, cur, 2.f).x == cur.x);
}

TEST(gi_changed_bounds_cover_only_what_differs) {
  const auto m = boxMesh();
  const GiInstance still = box(m, {0, 0, 0}, {1, 1, 1}), moved0 = box(m, {10, 0, 0}, {1, 1, 1}), moved1 = box(m, {10, 0, 6}, {1, 1, 1});
  LightPrism::Rt::Aabb b;
  CHECK(!giChangedBounds({}, {still}, b));                        // sem cena anterior: nada a invalidar por regiao
  CHECK(!giChangedBounds({still, moved0}, {moved0, still}, b));   // mesma cena, outra ordem
  CHECK(giChangedBounds({still, moved0}, {still, moved1}, b));
  CHECK(b.lo.x < 10.f && b.hi.z > 6.f && b.lo.x > 8.f && b.lo.z < 0.f);   // cobre o lugar velho e o novo do objeto, e nao o que ficou parado
}
