// Helpers puros de render (docs/planos/02_RENDER_DRAW_CALLS.md 14.1): cache de bind, argumentos indiretos e anel de timestamps de GPU.
#include <cmath>
#include <limits>

#include "test.hpp"
#include "../apps/editor/chunk_cull_radius.hpp"
#include "tool/render/bind_state_cache.hpp"
#include "tool/render/gpu_timing_ring.hpp"
#include "tool/render/indirect_plan.hpp"
#include "tool/render/motion_vectors.hpp"
#include "tool/render/size_lru.hpp"

using namespace tool::render;

// ---------- State cache ----------
TEST(bind_cache_same_state_does_not_rebind) {
  BindStateCache c(4);
  CHECK(c.needsBind(0, 7));    // primeiro bind
  CHECK(!c.needsBind(0, 7));   // mesmo estado: sem bind
  CHECK(!c.needsBind(0, 7));
  CHECK(c.binds() == 1);
  CHECK(c.skipped() == 2);
}

TEST(bind_cache_change_rebinds_and_slots_are_independent) {
  BindStateCache c(4);
  CHECK(c.needsBind(0, 1));
  CHECK(c.needsBind(0, 2));    // mudou: bind
  CHECK(c.needsBind(1, 2));    // outro slot: bind mesmo com o mesmo id
  CHECK(!c.needsBind(1, 2));
}

TEST(bind_cache_invalidate_forces_next_bind) {
  BindStateCache c(4);
  CHECK(c.needsBind(2, 9));
  c.invalidateSlot(2);
  CHECK(c.needsBind(2, 9));
  CHECK(c.needsBind(3, 5));
  c.invalidateAll();
  CHECK(c.needsBind(3, 5));
}

TEST(bind_cache_out_of_range_and_unknown_always_bind) {
  BindStateCache c(2);
  CHECK(c.needsBind(5, 1));
  CHECK(c.needsBind(5, 1));    // slot fora do cache nunca e pulado
  CHECK(c.needsBind(0, BindStateCache::kUnknown));
  CHECK(c.needsBind(0, BindStateCache::kUnknown));
}

// ---------- Argumentos indiretos ----------
namespace {
IndirectMeshRange rangeOf(std::uint64_t mesh) {
  return IndirectMeshRange{static_cast<std::uint32_t>(10 + mesh), static_cast<std::uint32_t>(100 * mesh), 3};
}
}  // namespace

TEST(indirect_one_arg_per_batch_with_logical_count) {
  std::vector<InstanceBatch> batches{{1, 0, 0, 4}, {2, 0, 4, 6}};
  const IndirectPlan p = planIndirectArgs(batches, rangeOf, 16);
  CHECK(p.ok);
  CHECK(p.args.size() == 2);
  CHECK(p.logicalDraws == 10);
  CHECK(p.args[0].indexCount == 11 && p.args[0].instanceCount == 4 && p.args[0].firstInstance == 0);
  CHECK(p.args[1].indexCount == 12 && p.args[1].instanceCount == 6 && p.args[1].firstInstance == 4);
  CHECK(p.args[1].firstIndex == 200 && p.args[1].baseVertex == 3);
}

TEST(indirect_args_layout_is_aligned_and_packed) {
  CHECK(sizeof(DrawIndexedIndirectArgs) == 20);
  CHECK(alignof(DrawIndexedIndirectArgs) == 4);
  const std::size_t stride = sizeof(DrawIndexedIndirectArgs);
  for (std::size_t i = 0; i < 8; ++i) CHECK((i * stride) % 4 == 0);
}

TEST(indirect_overflow_capacity_and_empty_fall_back_to_cpu) {
  // capacidade: mais lotes do que argumentos cabem
  std::vector<InstanceBatch> many{{1, 0, 0, 1}, {1, 0, 1, 1}, {1, 0, 2, 1}};
  CHECK(!planIndirectArgs(many, rangeOf, 2).ok);
  CHECK(planIndirectArgs(many, rangeOf, 3).ok);
  // overflow de 32 bits em first + count
  std::vector<InstanceBatch> big{{1, 0, 0xFFFFFFF0u, 0x20u}};
  CHECK(!planIndirectArgs(big, rangeOf, 4).ok);
  // lote vazio ou malha sem indices: falha
  std::vector<InstanceBatch> empty{{1, 0, 0, 0}};
  CHECK(!planIndirectArgs(empty, rangeOf, 4).ok);
  std::vector<InstanceBatch> noIdx{{0, 0, 0, 1}};   // rangeOf(0) tem indexCount = 10, troca o lookup
  auto zeroLookup = [](std::uint64_t) { return IndirectMeshRange{0, 0, 0}; };
  CHECK(!planIndirectArgs(noIdx, zeroLookup, 4).ok);
  // sem lotes: plano valido e vazio
  CHECK(planIndirectArgs({}, rangeOf, 0).ok);
}

// ---------- Tempos de GPU ----------
TEST(gpu_timing_ready_only_after_latency) {
  GpuTimingRing r(3);
  r.record(10, 2.5f);
  float ms = -1.f;
  CHECK(!r.query(10, 10, ms));   // mesmo quadro: ainda nao resolve
  CHECK(!r.query(10, 12, ms));   // 2 quadros depois: ainda nao
  CHECK(r.query(10, 13, ms));    // latencia de 3 quadros
  CHECK(ms == 2.5f);
}

TEST(gpu_timing_invalid_values_are_ignored) {
  GpuTimingRing r(2);
  r.record(4, std::numeric_limits<float>::quiet_NaN());
  r.record(4, std::numeric_limits<float>::infinity());
  r.record(4, -1.f);
  float ms = 0.f;
  CHECK(!r.query(4, 100, ms));
}

TEST(gpu_timing_slot_is_overwritten_by_newer_frame) {
  GpuTimingRing r(2);
  r.record(1, 1.f);
  r.record(3, 3.f);             // mesmo slot (1 % 2 == 3 % 2): sobrescreve o quadro 1
  float ms = 0.f;
  CHECK(!r.query(1, 100, ms));  // quadro 1 perdido
  CHECK(r.query(3, 100, ms));
  CHECK(ms == 3.f);
}

// ---- Corte de camera do MotionHistory: limite por velocidade angular (graus/s), nao por quadro ----
namespace {
tool::Vec3 turnFwd(float deg) {   // direcao girada `deg` graus em torno de Y, a partir de -Z
  const float r = deg * 3.14159265f / 180.f;
  return {std::sin(r), 0.f, -std::cos(r)};
}
bool cutsOnTurn(float deg, float dt) {   // 2 quadros: o segundo gira `deg`; true = historia descartada
  tool::render::MotionHistory h;
  tool::Mat4 m{};
  h.step(m, {0.f, 0.f, 0.f}, {0.f, 0.f, -1.f}, 25.f, dt);
  h.step(m, {0.f, 0.f, 0.f}, turnFwd(deg), 25.f, dt);
  return !h.hadPrev;
}
}  // namespace

TEST(motion_cut_mantem_comportamento_a_60fps_ou_mais) {
  CHECK(cutsOnTurn(70.f, 1.f / 60.f));    // 60 graus por quadro a 60 FPS continua cortando
  CHECK(!cutsOnTurn(50.f, 1.f / 60.f));
  CHECK(cutsOnTurn(70.f, 1.f / 144.f));   // acima de 60 FPS vale o piso de 60 graus
  CHECK(!cutsOnTurn(50.f, 1.f / 144.f));
}

TEST(motion_cut_nao_dispara_em_giro_normal_com_fps_baixo) {
  CHECK(!cutsOnTurn(70.f, 1.f / 15.f));   // 70 graus em 66 ms = ~1050 graus/s: giro normal de mouse
  CHECK(!cutsOnTurn(120.f, 1.f / 15.f));
  CHECK(cutsOnTurn(170.f, 1.f / 15.f));   // meia-volta quase total ainda e corte (teto de 150 graus)
}

TEST(motion_cut_limite_cresce_com_dt_e_tem_teto) {
  using tool::render::cameraTurnCutMinDot;
  CHECK(cameraTurnCutMinDot(1.f / 60.f) > cameraTurnCutMinDot(1.f / 15.f));   // dt maior = limite mais frouxo (dot menor)
  CHECK(std::fabs(cameraTurnCutMinDot(1.f / 60.f) - 0.5f) < 1e-3f);           // 60 graus
  CHECK(std::fabs(cameraTurnCutMinDot(10.f) - std::cos(150.f * 3.14159265f / 180.f)) < 1e-3f);   // teto
  CHECK(std::fabs(cameraTurnCutMinDot(0.f) - 0.5f) < 1e-3f);                  // dt invalido = piso
}

// ---- Ceu: direcao no infinito reprojetada so com a rotacao (translacao da camera nao conta) ----
namespace {
tool::Mat4 skyView(tool::Vec3 eye, float yawDeg) {
  const tool::Vec3 f = turnFwd(yawDeg);
  return tool::Mat4::lookAt(eye, {eye.x + f.x, eye.y + f.y, eye.z + f.z}, {0.f, 1.f, 0.f});
}
}  // namespace

TEST(motion_ceu_giro_puro_bate_com_o_valor_analitico) {
  using namespace tool::render;
  const tool::Mat4 proj = tool::Mat4::perspective(1.0471976f, 16.f / 9.f, 0.1f, 100.f);
  const float yaw = 10.f, a = yaw * 3.14159265f / 180.f;
  const tool::Mat4 vPrev = skyView({0.f, 0.f, 0.f}, 0.f), vCur = skyView({0.f, 0.f, 0.f}, yaw);
  // Pixel do centro: a direcao atual (yaw) estava, no quadro anterior, em x_ndc = P00 * tan(a) (girou para a direita: o ceu foi para a esquerda).
  const MotionUv v = cameraMotionSky(proj * vPrev, rigidInverse(vCur), proj.m[0][0], proj.m[1][1], 0.f, 0.f);
  CHECK(std::fabs(v.x - 0.5f * proj.m[0][0] * std::tan(a)) < 1e-4f && std::fabs(v.y) < 1e-5f);
  // Camera parada = zero; so translacao (sem giro) = zero (ceu no infinito).
  const MotionUv still = cameraMotionSky(proj * vCur, rigidInverse(vCur), proj.m[0][0], proj.m[1][1], 0.3f, -0.2f);
  CHECK(std::fabs(still.x) < 1e-6f && std::fabs(still.y) < 1e-6f);
  const MotionUv walk = cameraMotionSky(proj * skyView({0.f, 0.f, 0.f}, 0.f), rigidInverse(skyView({50.f, 3.f, -20.f}, 0.f)), proj.m[0][0], proj.m[1][1], 0.3f, -0.2f);
  CHECK(std::fabs(walk.x) < 1e-5f && std::fabs(walk.y) < 1e-5f);
}

// ---- Matriz anterior dos objetos da lista da CPU ----
TEST(motion_prev_cpu_objeto_novo_parado_e_movido) {
  using tool::render::MotionPrevWorlds;
  MotionPrevWorlds m;
  tool::Mat4 w0 = tool::Mat4::translation({1.f, 0.f, 0.f}), w1 = tool::Mat4::translation({2.f, 0.f, 0.f}), out{};
  CHECK(!m.track(7, w0, out)); m.endFrame();   // objeto novo: sem anterior
  CHECK(!m.track(7, w0, out)); m.endFrame();   // parado: sem movimento
  CHECK(m.track(7, w1, out) && out.m[3][0] == 1.f); m.endFrame();   // moveu: anterior = a do quadro de antes
  CHECK(!m.track(7, w1, out)); m.endFrame();   // parou
  CHECK(!m.track(8, w1, out));                 // outra chave nao herda nada
  m.endFrame(); m.clear();                      // teleporte/reset: a historia some
  CHECK(!m.track(7, w0, out) && m.empty() == false);
  m.clear();
  CHECK(m.empty());
}

TEST(motion_prev_cpu_objeto_que_some_e_esquecido) {
  using tool::render::MotionPrevWorlds;
  MotionPrevWorlds m;
  tool::Mat4 w0 = tool::Mat4::translation({1.f, 0.f, 0.f}), w1 = tool::Mat4::translation({9.f, 0.f, 0.f}), out{};
  m.track(1, w0, out); m.endFrame();
  m.endFrame();                                 // quadro sem o objeto
  CHECK(!m.track(1, w1, out));                  // voltou: conta como novo (sem rastro longo)
}

// ---------- Cache LRU de alvos por tamanho (Q-006) ----------
struct LruH { int id = 0; bool isNull() const { return id == 0; } };
TEST(size_lru_steady_state_cria_zero) {
  SizeLru<LruH, 3> c; int next = 0, creates = 0, drops = 0;
  auto mk = [&] { ++creates; return LruH{++next}; };
  auto rm = [&](LruH) { ++drops; };
  LruH a = c.get(100, 50, 0, mk, rm), b = c.get(200, 80, 0, mk, rm);
  CHECK(creates == 2 && a.id != b.id);
  for (int i = 0; i < 100; ++i) { CHECK(c.get(100, 50, 0, mk, rm).id == a.id); CHECK(c.get(200, 80, 0, mk, rm).id == b.id); }
  CHECK(creates == 2 && drops == 0 && c.creates() == 2);
}
TEST(size_lru_evicta_o_menos_recente_e_tag_distingue) {
  SizeLru<LruH, 2> c; int next = 0, drops = 0; int lastDrop = 0;
  auto mk = [&] { return LruH{++next}; };
  auto rm = [&](LruH h) { ++drops; lastDrop = h.id; };
  LruH a = c.get(1, 1, 0, mk, rm); LruH b = c.get(2, 2, 0, mk, rm);
  c.get(1, 1, 0, mk, rm);              // a mais recente
  c.get(3, 3, 0, mk, rm);              // evicta b
  CHECK(drops == 1 && lastDrop == b.id);
  CHECK(c.get(1, 1, 0, mk, rm).id == a.id);
  CHECK(c.get(1, 1, 1, mk, rm).id != a.id);   // mesma dimensao, outro formato = outra entrada
}
TEST(size_lru_falha_de_criacao_nao_guarda_e_clear_libera) {
  SizeLru<LruH, 2> c; int drops = 0; bool fail = true; int next = 0;
  auto mk = [&] { return fail ? LruH{} : LruH{++next}; };
  auto rm = [&](LruH) { ++drops; };
  CHECK(c.get(1, 1, 0, mk, rm).isNull()); fail = false;
  CHECK(!c.get(1, 1, 0, mk, rm).isNull());   // tenta de novo
  c.clear(rm); CHECK(drops == 1);
  c.clear(rm); CHECK(drops == 1);
}

// ---------- Raio envolvente no mundo para chunks voxel escalados (BUG-068) ----------
TEST(chunk_cull_radius_escala_1x_vs_3x_e_nao_uniforme) {
  const float r1 = editor::chunkWorldBoundingRadius(1.f, 16, tool::Mat4::identity());
  const float r3 = editor::chunkWorldBoundingRadius(1.f, 16, tool::Mat4::scale({3.f, 3.f, 3.f}));
  CHECK(std::fabs(r1 - 8.f * 1.73205081f) < 1e-4f);
  CHECK(std::fabs(r3 - 3.f * r1) < 1e-4f);
  const tool::Mat4 nonUni = tool::Mat4::rotationY(0.6f) * tool::Mat4::scale({1.f, 4.f, 2.f});
  const float rNonUni = editor::chunkWorldBoundingRadius(1.f, 16, nonUni);
  CHECK(std::fabs(rNonUni - 4.f * r1) < 1e-4f);
}
