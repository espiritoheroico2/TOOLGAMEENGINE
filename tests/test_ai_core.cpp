// Nucleo de IA (engine/ai, doc 81 lote 2a): headless, sem GPU, sem editor. Criterios de aceite 1-8.
#include "test.hpp"

#include "tool/ai/systems.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <new>
#include <vector>

// ---- contador global de alocacoes (criterio 8; vale so para este executavel de teste) ------------------------------------------
static std::atomic<unsigned long long> g_allocs{0};
void* operator new(std::size_t n) {
  g_allocs.fetch_add(1, std::memory_order_relaxed);
  if (void* p = std::malloc(n ? n : 1)) return p;
  throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

using namespace tool::ai;
using namespace tool;   // u8/u16/u32/u64/kInvalidIndex vem de tool/core/types.hpp

namespace {

constexpr float kDt = 1.0f / 60.0f;

// Grade 3x3 nos (2x2 quarteiroes), 12 segmentos retos, no id = j*3 + i. Centro = no 4.
struct City {
  double nodes[9][2];
  SegmentIn seg[12];
  u32 nSeg = 0;
  explicit City(double spacing) {
    for (u32 j = 0; j < 3; ++j)
      for (u32 i = 0; i < 3; ++i) { nodes[j * 3 + i][0] = i * spacing; nodes[j * 3 + i][1] = j * spacing; }
    for (u32 j = 0; j < 3; ++j)
      for (u32 i = 0; i < 3; ++i) {
        const u32 id = j * 3 + i;
        if (i < 2) add(id, id + 1);
        if (j < 2) add(id, id + 3);
      }
  }
  void add(u32 a, u32 b) {
    SegmentIn& s = seg[nSeg++];
    s.nodeA = a;
    s.nodeB = b;
    for (int k = 0; k < 4; ++k) {
      const double t = k / 3.0;
      s.p[k][0] = nodes[a][0] + (nodes[b][0] - nodes[a][0]) * t;
      s.p[k][1] = nodes[a][1] + (nodes[b][1] - nodes[a][1]) * t;
    }
  }
  bool build(LaneGraph& g) const { return g.build(seg, nSeg, nodes, 9, 3.5f, 6.0f); }
};

// pista de entrada de `node` -> arco reto (menor mudanca de rumo)
u32 straightArc(const LaneGraph& g, u32 lane) {
  u32 best = kInvalidIndex;
  float bestD = 1e9f;
  for (u32 a = g.firstOut[lane]; a < g.firstOut[lane] + g.nOut[lane]; ++a) {
    float x, z, y0, y1;
    g.poseAt(g.turnLane(a), 0.0f, x, z, y0);
    g.poseAt(g.turnLane(a), g.length[g.turnLane(a)], x, z, y1);
    const float d = std::fabs(y1 - y0);
    if (d < bestD) { bestD = d; best = a; }
  }
  return best;
}

std::vector<u32> entries(const LaneGraph& g, u32 node) {
  std::vector<u32> r;
  for (u32 l = 0; l < g.nRoadLanes; ++l)
    if (g.toNode[l] == node) r.push_back(l);
  return r;
}

// Carro isolado, sem World (testes do arbitro).
struct TCar {
  LaneFollower lf;
  IdmParams ip;
  TrafficToken tk;
  AgentPose po;
  u32 index = 0;
};

void placeOnArc(const LaneGraph& g, TCar& c, u32 index, u32 lane, u32 arc, float toLine) {
  c.index = index;
  c.lf.lane = lane;
  c.lf.s = g.length[lane] - toLine;
  c.lf.v = 0.0f;
  c.tk.inter = g.toNode[lane];
  c.tk.exitLane = g.arcOut[arc];
  c.lf.nextLane = g.turnLane(arc);
}

// Roda um tick do arbitro sobre `cars` (ordem de index crescente).
struct ArbRig {
  const LaneGraph& g;
  LaneOcc occ;
  std::vector<InterState> inter;
  std::vector<CarRef> refs;
  std::vector<u32> slotOf;
  ArbScratch sc;
  AiStats st;
  explicit ArbRig(const LaneGraph& graph) : g(graph) {
    occ.init(g.nLanes());
    inter.assign(g.nNodes, InterState{});
  }
  void run(std::vector<TCar*>& cars) {
    refs.clear();
    slotOf.assign(256, kInvalidIndex);
    for (u32 i = 0; i < cars.size(); ++i) {
      refs.push_back(CarRef{tool::Entity{cars[i]->index, 0}, &cars[i]->lf, &cars[i]->ip, &cars[i]->tk, &cars[i]->po});
      slotOf[cars[i]->index] = i;
    }
    buildOcc(g, occ, refs);
    arbitrate(g, occ, inter, refs, slotOf, sc, st, kDt, 1u, 0);
  }
};

// --- mini-simulacao compartilhada pelos criterios 7 e 8 ---------------------------------------------------------------------------

constexpr u32 kSeed = 1234;

tool::Entity spawnCar(tool::World& w, AiWorld& ai, u32 lane, float s, u32 ordinal) {
  const tool::Entity e = w.create();
  LaneFollower lf;
  lf.lane = lane;
  lf.s = s;
  TrafficToken tk;
  Pcg32 rng(kSeed, 5000 + ordinal);
  tk.patience = patienceDraw(rng);
  pickExit(ai.graph, ai.occ, lane, kSeed, e.index, 0, lf, tk);
  AgentPose po;
  ai.graph.poseAt(lane, s, po.x, po.z, po.yaw);
  w.add<LaneFollower>(e, lf);
  w.add<IdmParams>(e, IdmParams{});
  w.add<TrafficToken>(e, tk);
  w.add<AgentPose>(e, po);
  return e;
}

tool::Entity spawnPed(tool::World& w, float x, float z, float maxSpeed = 1.4f) {
  const tool::Entity e = w.create();
  AgentPose po;
  po.x = x;
  po.z = z;
  AgentSteer st;
  st.maxSpeed = maxSpeed;
  st.maxAccel = 6.0f;
  w.add<AgentPose>(e, po);
  w.add<AgentSteer>(e, st);
  return e;
}

void givePath(tool::World& w, AiWorld& ai, tool::Entity e, const F2* pts, u16 n, u16 wp, u8 mode, float wait) {
  AgentPath ap;
  ap.pathId = ai.paths.add(pts, n);
  ap.wp = wp;
  ap.count = n;
  PatrolRoute pr;
  pr.mode = mode;
  pr.waitAtWp = wait;
  w.add<AgentPath>(e, ap);
  w.add<PatrolRoute>(e, pr);
}

constexpr u32 kSimCars = 20, kSimPatrol = 40, kSimChase = 5, kSimFollow = 5;

void buildSim(tool::World& w, AiWorld& ai, const City& city) {
  CHECK(city.build(ai.graph));
  ai.clock.seed = kSeed;
  ai.bind(-25.0f, -25.0f, 145.0f, 145.0f, kSimCars, kSimPatrol + kSimChase + kSimFollow);
  for (u32 i = 0; i < kSimCars; ++i) spawnCar(w, ai, i, 0.5f * ai.graph.length[i], i);   // uma por pista: sem sobreposicao
  std::vector<tool::Entity> patrols;
  F2 ring[4][4];
  for (int b = 0; b < 4; ++b) {
    const float cx = 30.0f + 60.0f * static_cast<float>(b % 2), cz = 30.0f + 60.0f * static_cast<float>(b / 2);
    ring[b][0] = {cx - 20, cz - 20}; ring[b][1] = {cx + 20, cz - 20}; ring[b][2] = {cx + 20, cz + 20}; ring[b][3] = {cx - 20, cz + 20};
  }
  for (u32 k = 0; k < kSimPatrol; ++k) {
    const u32 b = k % 4, c = (k / 4) % 4;
    const F2 a = ring[b][c], n = ring[b][(c + 1) % 4];
    const float t = static_cast<float>((k / 16) % 5) * 0.2f;
    const tool::Entity e = spawnPed(w, a.x + (n.x - a.x) * t, a.z + (n.z - a.z) * t);
    givePath(w, ai, e, ring[b], 4, static_cast<u16>((c + 1) % 4), static_cast<u8>(k % 2), 0.5f);   // loop e vai-e-volta
    patrols.push_back(e);
  }
  for (u32 k = 0; k < kSimChase; ++k) {
    const tool::Entity e = spawnPed(w, 10.0f + static_cast<float>(k), 60.0f, 2.0f);
    ChaseTarget ct;
    ct.target = patrols[k];
    w.add<ChaseTarget>(e, ct);
  }
  for (u32 k = 0; k < kSimFollow; ++k) {
    const tool::Entity e = spawnPed(w, 100.0f, 60.0f + static_cast<float>(k), 2.0f);
    FollowTrail ft;
    ft.leader = patrols[10 + k];
    ft.spacing = 3.0f;
    ft.trailId = ai.trails.add();
    w.add<FollowTrail>(e, ft);
  }
}

} // namespace

// ---- criterio 1: LaneGraph ----------------------------------------------------------------------------------------------------------

TEST(ai_lane_graph_grid) {
  const City city(60.0);
  LaneGraph g;
  CHECK(city.build(g));
  CHECK(g.nRoadLanes == 2 * city.nSeg);                       // 2 pistas por segmento
  for (u32 n = 0; n < 9; ++n) {
    const u32 deg = static_cast<u32>(entries(g, n).size());
    CHECK(g.nodeNArcs[n] == deg * (deg - 1));                 // entradas x (saidas - 1)
  }
  CHECK(g.sccCount == 1);                                     // R16: uma unica componente fortemente conexa
  CHECK(g.nLanes() == g.nRoadLanes + g.nArcs());
  for (u32 l = 0; l < g.nRoadLanes; ++l) {
    CHECK(std::fabs(g.length[l] - 48.0f) < 1e-3f);            // 60 m - 2 * trim(6 m)
    double sum = 0.0;                                         // comprimento da polilinha = LUT s[]
    for (u32 i = 1; i < g.nPts[l]; ++i) {
      const u32 k = g.firstPt[l] + i;
      sum += std::hypot(static_cast<double>(g.x[k] - g.x[k - 1]), static_cast<double>(g.z[k] - g.z[k - 1]));
    }
    CHECK(std::fabs(sum - static_cast<double>(g.length[l])) < 1e-3);
    // R32: a pista fica a direita do sentido de marcha (R = (-tz, tx)), a laneW/2 do eixo; a ponta recuou `trim`
    const u32 f = g.firstPt[l], e = f + g.nPts[l] - 1;
    const double tx = static_cast<double>(g.x[e] - g.x[f]) / sum, tz = static_cast<double>(g.z[e] - g.z[f]) / sum;
    const double ox = static_cast<double>(g.x[f]) - city.nodes[g.fromNode[l]][0], oz = static_cast<double>(g.z[f]) - city.nodes[g.fromNode[l]][1];
    CHECK(std::fabs((-tz * ox + tx * oz) - 1.75) < 1e-3);
    CHECK(std::fabs((tx * ox + tz * oz) - 6.0) < 1e-3);
    // R60: desvio lateral <= 0,05 m em relacao a reta ideal
    for (float sv = 0.0f; sv <= g.length[l]; sv += 0.5f) {
      float x, z, yaw;
      g.poseAt(l, sv, x, z, yaw);
      const double dev = -tz * (static_cast<double>(x) - static_cast<double>(g.x[f])) + tx * (static_cast<double>(z) - static_cast<double>(g.z[f]));
      CHECK(std::fabs(dev) <= 0.05);
    }
  }
  for (u32 a = 0; a < g.nArcs(); ++a) {                       // a curva liga exatamente o fim da entrada ao inicio da saida
    const u32 t = g.turnLane(a), in = g.arcIn[a], out = g.arcOut[a];
    const u32 inEnd = g.firstPt[in] + g.nPts[in] - 1, tEnd = g.firstPt[t] + g.nPts[t] - 1;
    CHECK(std::fabs(g.x[g.firstPt[t]] - g.x[inEnd]) < 1e-4f && std::fabs(g.z[g.firstPt[t]] - g.z[inEnd]) < 1e-4f);
    CHECK(std::fabs(g.x[tEnd] - g.x[g.firstPt[out]]) < 1e-4f && std::fabs(g.z[tEnd] - g.z[g.firstPt[out]]) < 1e-4f);
  }
}

// ---- criterio 2: IDM ------------------------------------------------------------------------------------------------------------------

TEST(ai_idm_free_and_follow) {
  float s = 0.0f, v = 0.0f;
  bool neg = false;
  for (int i = 0; i < 20 * 60; ++i) {                         // estrada livre converge a v0
    const float a = idmAccel(13.9f, 1.5f, 2.0f, 2.0f, 2.0f, v, kIdmFreeGap, 0.0f);
    idmStep(a, kDt, s, v);
    if (v < 0.0f) neg = true;
  }
  CHECK(std::fabs(v - 13.9f) < 0.1f);
  CHECK(!neg);

  float x = 0.0f;                                             // lider parado 100 m a frente
  v = 14.0f;
  float minGap = 1e9f;
  neg = false;
  for (int i = 0; i < 90 * 60; ++i) {
    const float gap = 100.0f - x;
    minGap = std::min(minGap, gap);
    const float a = idmAccel(14.0f, 1.5f, 2.0f, 1.5f, 2.0f, v, gap, v);
    idmStep(a, kDt, x, v);
    if (v < 0.0f) neg = true;
  }
  const float finalGap = 100.0f - x;
  CHECK(finalGap >= 1.7f && finalGap <= 2.5f);
  CHECK(minGap >= 0.0f);                                      // R33
  CHECK(!neg);
}

// ---- criterio 3: paciencia ------------------------------------------------------------------------------------------------------------

TEST(ai_patience_draw) {
  Pcg32 r(42, 5000);
  double sum = 0.0, sum2 = 0.0;
  float lo = 1e9f, hi = -1e9f;
  constexpr int N = 10000;
  std::vector<float> first;
  for (int i = 0; i < N; ++i) {
    const float p = patienceDraw(r);
    sum += p;
    sum2 += static_cast<double>(p) * p;
    lo = std::min(lo, p);
    hi = std::max(hi, p);
    if (i < 100) first.push_back(p);
  }
  const double mean = sum / N, sd = std::sqrt(sum2 / N - mean * mean);
  CHECK(std::fabs(mean - 10.0) < 0.1);
  CHECK(sd >= 1.05 && sd <= 1.25);
  CHECK(lo >= 7.5f && hi <= 12.5f);
  Pcg32 r2(42, 5000);                                         // mesma seed, mesma sequencia
  bool same = true;
  for (int i = 0; i < 100; ++i) same = same && patienceDraw(r2) == first[static_cast<size_t>(i)];
  CHECK(same);
}

// ---- criterio 4: arbitro ----------------------------------------------------------------------------------------------------------

// Dois carros em arcos retos que se cruzam (entradas perpendiculares do no 4): quem cruza primeiro?
static bool lowIndexWinsTie(const LaneGraph& g, bool lowOnFirst, float waitLow, float waitHigh) {
  const std::vector<u32> en = entries(g, 4);
  const u32 e0 = en[0];
  u32 e1 = kInvalidIndex;
  for (u32 o : en) {
    if (o == e0) continue;
    if (g.arcMask[straightArc(g, e0)] & (1u << (straightArc(g, o) - g.nodeFirstArc[4]))) e1 = o;
  }
  CHECK(e1 != kInvalidIndex);                                 // retas perpendiculares conflitam
  if (e1 == kInvalidIndex) return false;
  TCar lo, hi;
  placeOnArc(g, lo, 3, lowOnFirst ? e0 : e1, straightArc(g, lowOnFirst ? e0 : e1), 6.0f);
  placeOnArc(g, hi, 5, lowOnFirst ? e1 : e0, straightArc(g, lowOnFirst ? e1 : e0), 6.0f);
  lo.tk.wait = waitLow;
  hi.tk.wait = waitHigh;
  ArbRig rig(g);
  std::vector<TCar*> cars{&lo, &hi};
  rig.run(cars);
  return lo.tk.state == St::Crossing && hi.tk.state == St::Yielding;
}

TEST(ai_arbiter_rules) {
  const City city(60.0);
  LaneGraph g;
  CHECK(city.build(g));
  // R56: empate de wait vai ao menor index, nas duas disposicoes; wait maior vence o index
  CHECK(lowIndexWinsTie(g, true, 0.0f, 0.0f));
  CHECK(lowIndexWinsTie(g, false, 0.0f, 0.0f));
  CHECK(!lowIndexWinsTie(g, true, 0.0f, 4.0f));

  const std::vector<u32> en = entries(g, 4);
  const u32 first = g.nodeFirstArc[4];
  const u32 eY = en[0];
  u32 eX = kInvalidIndex, eZ = kInvalidIndex;
  for (u32 o : en) {
    if (o == eY) continue;
    if (eX == kInvalidIndex && (g.arcMask[straightArc(g, eY)] & (1u << (straightArc(g, o) - first)))) eX = o;
    else if (eZ == kInvalidIndex) eZ = o;
  }
  CHECK(eX != kInvalidIndex && eZ != kInvalidIndex);

  // R36/R37: Y esgotou a paciencia, X (conflitante) ja foi admitido mas ainda nao entrou na caixa: Y ganha o token, todos os outros cedem
  {
    TCar y, x, z;
    placeOnArc(g, y, 1, eY, straightArc(g, eY), 6.0f);
    placeOnArc(g, x, 2, eX, straightArc(g, eX), 6.0f);
    placeOnArc(g, z, 3, eZ, straightArc(g, eZ), 6.0f);
    y.tk.state = St::Yielding; y.tk.wait = 11.0f; y.tk.patience = 10.0f;
    x.tk.state = St::Crossing;
    z.tk.state = St::Yielding; z.tk.wait = 5.0f;
    ArbRig rig(g);
    std::vector<TCar*> cars{&y, &x, &z};
    rig.run(cars);
    const tool::Entity yEnt{1u, 0u};
    CHECK(rig.inter[4].holder == yEnt);
    CHECK(y.tk.state == St::AssertiveOverride && y.tk.holds == 1);
    CHECK(x.tk.holds + z.tk.holds == 0);                      // <= 1 token por intersecao
    CHECK(x.tk.state == St::ForcedYield && z.tk.state == St::ForcedYield);
    CHECK(rig.st.tokensActive == 1);

    // R39: o detentor sai da intersecao -> libera, wait = 0, deadlocksResolved++
    const u32 outLane = y.tk.exitLane;
    y.lf.lane = outLane;
    y.lf.s = 1.0f;
    y.tk.inter = g.toNode[outLane];
    rig.run(cars);
    CHECK(rig.inter[4].holder.isNull());
    CHECK(rig.inter[4].deadlocksResolved == 1 && rig.st.deadlocksResolved == 1);
    CHECK(y.tk.holds == 0 && y.tk.wait == 0.0f);

    // detentor morto (nao esta na lista): libera tambem
    rig.inter[5].holder = tool::Entity{77u, 0u};
    rig.run(cars);
    CHECK(rig.inter[5].holder.isNull() && rig.inter[5].deadlocksResolved == 1);
  }

  // R38: saida cheia -> nao entra e nao ha token, mesmo com a paciencia esgotada
  {
    TCar y, blocker;
    placeOnArc(g, y, 1, eY, straightArc(g, eY), 6.0f);
    y.tk.state = St::Yielding; y.tk.wait = 11.0f;
    const u32 exitLane = y.tk.exitLane;
    blocker.index = 9;
    blocker.lf.lane = exitLane;
    blocker.lf.s = 3.0f;                                      // < len(4,5) + s0(2)
    blocker.tk.inter = g.toNode[exitLane];
    ArbRig rig(g);
    std::vector<TCar*> cars{&y, &blocker};
    rig.run(cars);
    CHECK(y.tk.state == St::Yielding);
    CHECK(rig.inter[4].holder.isNull() && y.tk.holds == 0);
    CHECK(y.tk.wait > 11.0f);
  }
}

TEST(ai_arbiter_four_cars_cross) {
  const City city(60.0);
  tool::World w;
  AiWorld ai;
  CHECK(city.build(ai.graph));
  ai.clock.seed = kSeed;
  ai.bind(-25.0f, -25.0f, 145.0f, 145.0f, 8, 0);
  const std::vector<u32> en = entries(ai.graph, 4);
  std::vector<tool::Entity> cars;
  for (u32 i = 0; i < 4; ++i) {
    const tool::Entity e = spawnCar(w, ai, en[i], ai.graph.length[en[i]] - 8.0f, i);
    const u32 arc = straightArc(ai.graph, en[i]);
    LaneFollower& lf = *w.get<LaneFollower>(e);
    TrafficToken& tk = *w.get<TrafficToken>(e);
    tk.exitLane = ai.graph.arcOut[arc];
    lf.nextLane = ai.graph.turnLane(arc);
    cars.push_back(e);
  }
  bool crossed[4] = {false, false, false, false};
  bool tokenOk = true;
  for (int t = 0; t < 60 * 60; ++t) {                         // 60 s simulados
    tick(w, ai);
    u32 holds[9] = {};
    for (u32 i = 0; i < 4; ++i) {
      const tool::World& cw = w;
      const LaneFollower* lf = cw.get<LaneFollower>(cars[i]);
      const TrafficToken* tk = cw.get<TrafficToken>(cars[i]);
      if (ai.graph.kind[lf->lane] == 1 && ai.graph.fromNode[lf->lane] == 4) crossed[i] = true;
      if (tk->holds && tk->inter < 9) ++holds[tk->inter];
    }
    for (u32 n = 0; n < 9; ++n) tokenOk = tokenOk && holds[n] <= 1;
  }
  CHECK(tokenOk);
  CHECK(crossed[0] && crossed[1] && crossed[2] && crossed[3]);
  CHECK(ai.stats.gridlockTimeouts == 0);                      // R93
}

// ---- criterio 5: grade espacial ---------------------------------------------------------------------------------------------------------

TEST(ai_spatial_grid_vs_brute_force) {
  constexpr u32 N = 2000;
  constexpr float R = 4.0f;                                   // raio <= celula: a vizinhanca 3x3 cobre tudo
  for (u32 seed = 1; seed <= 3; ++seed) {
    Pcg32 rng(seed, 7);
    std::vector<float> x(N), z(N);
    for (u32 i = 0; i < N; ++i) { x[i] = rng.uniform(0.0f, 200.0f); z[i] = rng.uniform(0.0f, 200.0f); }
    SpatialGrid grid;
    grid.init(0.0f, 0.0f, 200.0f, 200.0f, R, N);
    grid.build(N, x.data(), z.data());
    std::vector<u32> got, again, brute;
    for (u32 q = 0; q < 200; ++q) {
      const float qx = x[q * 10], qz = z[q * 10];
      got.clear(); again.clear(); brute.clear();
      grid.forNeighbors(qx, qz, [&](u32 k) {
        const float dx = x[k] - qx, dz = z[k] - qz;
        if (dx * dx + dz * dz <= R * R) got.push_back(k);
      });
      grid.forNeighbors(qx, qz, [&](u32 k) {
        const float dx = x[k] - qx, dz = z[k] - qz;
        if (dx * dx + dz * dz <= R * R) again.push_back(k);
      });
      for (u32 k = 0; k < N; ++k) {
        const float dx = x[k] - qx, dz = z[k] - qz;
        if (dx * dx + dz * dz <= R * R) brute.push_back(k);
      }
      CHECK(got == again);                                    // ordem deterministica
      std::sort(got.begin(), got.end());
      CHECK(got == brute);
    }
    for (size_t c = 0; c + 1 < grid.cellStart.size(); ++c)    // dentro da celula, itens crescentes
      for (u32 k = grid.cellStart[c] + 1; k < grid.cellStart[c + 1]; ++k) CHECK(grid.cellItems[k - 1] < grid.cellItems[k]);
  }
}

// ---- criterio 6: Chase / FollowTrail / Patrol -------------------------------------------------------------------------------------------

namespace {
struct PedRig {
  tool::World w;
  AiWorld ai;
  PedRig() { ai.bind(-50.0f, -50.0f, 150.0f, 150.0f, 0, 16); }
};
} // namespace

TEST(ai_chase_follow_patrol) {
  {
    PedRig r;
    const tool::Entity target = spawnPed(r.w, 20.0f, 0.0f);
    const tool::Entity chaser = spawnPed(r.w, 0.0f, 0.0f, 3.0f);
    ChaseTarget ct;
    ct.target = target;
    ct.stopDist = 2.0f;
    r.w.add<ChaseTarget>(chaser, ct);
    for (int i = 0; i < 20 * 60; ++i) tick(r.w, r.ai);
    const AgentPose* c = r.w.get<AgentPose>(chaser);
    const float d = std::hypot(20.0f - c->x, 0.0f - c->z);
    CHECK(std::fabs(d - 2.0f) <= 0.2f);
  }
  {
    PedRig r;
    const F2 line[2] = {{0, 0}, {40, 0}};
    const tool::Entity leader = spawnPed(r.w, 0.0f, 0.0f, 2.0f);
    givePath(r.w, r.ai, leader, line, 2, 1, 2, 0.0f);         // uma vez
    const tool::Entity fol = spawnPed(r.w, -3.0f, 0.0f, 5.0f);
    FollowTrail ft;
    ft.leader = leader;
    ft.spacing = 3.0f;
    ft.trailId = r.ai.trails.add();
    r.w.add<FollowTrail>(fol, ft);
    for (int i = 0; i < 40 * 60; ++i) tick(r.w, r.ai);
    const AgentPose* l = r.w.get<AgentPose>(leader);
    const AgentPose* f = r.w.get<AgentPose>(fol);
    CHECK(l->x > 38.0f);                                      // o lider chegou
    CHECK(std::fabs(std::hypot(l->x - f->x, l->z - f->z) - 3.0f) <= 0.5f);
  }
  {
    PedRig r;                                                 // quadrado em loop: o waypoint 0 volta
    const F2 sq[4] = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    const tool::Entity p = spawnPed(r.w, 0.0f, 0.0f, 3.0f);
    givePath(r.w, r.ai, p, sq, 4, 1, 0, 0.0f);
    bool saw3 = false, back0 = false;
    for (int i = 0; i < 25 * 60; ++i) {
      tick(r.w, r.ai);
      const u32 wp = r.w.get<AgentPath>(p)->wp;
      if (wp == 3) saw3 = true;
      if (saw3 && wp == 0) back0 = true;
    }
    CHECK(back0);
  }
  {
    PedRig r;                                                 // vai-e-volta: a direcao inverte nas duas pontas
    const F2 ln[3] = {{0, 0}, {10, 0}, {20, 0}};
    const tool::Entity p = spawnPed(r.w, 0.0f, 0.0f, 3.0f);
    givePath(r.w, r.ai, p, ln, 3, 1, 1, 0.0f);
    bool sawMinus = false, plusAgain = false;
    for (int i = 0; i < 40 * 60; ++i) {
      tick(r.w, r.ai);
      const int dir = r.w.get<PatrolRoute>(p)->dir;
      if (dir == -1) sawMinus = true;
      if (sawMinus && dir == 1) plusAgain = true;
    }
    CHECK(sawMinus && plusAgain);
  }
}

// ---- criterios 7 e 8: determinismo e zero alocacoes -------------------------------------------------------------------------------------

namespace {
struct SimResult { u64 hash = 0; u32 nan = 0, spline = 0; bool popOk = true; };

SimResult runSim(size_t threads) {
  tool::ParallelPool::get().setMaxActiveThreads(threads);
  const City city(60.0);
  tool::World w;
  AiWorld ai;
  buildSim(w, ai, city);
  SimResult r;
  for (int t = 0; t < 600; ++t) {
    tick(w, ai);
    if (w.count<LaneFollower>() != kSimCars || w.count<AgentSteer>() != kSimPatrol + kSimChase + kSimFollow) r.popOk = false;   // R91
  }
  r.hash = stateHash(w, ai);
  r.nan = ai.stats.nanFrozen;
  r.spline = ai.stats.splineGuard;
  tool::ParallelPool::get().setMaxActiveThreads(0);
  return r;
}
} // namespace

TEST(ai_determinism_600_ticks) {
  const SimResult a = runSim(0), b = runSim(0), c = runSim(1);
  CHECK(a.hash == b.hash);
  CHECK(a.hash == c.hash);                                    // independe do numero de threads (D2)
  CHECK(a.nan == 0 && a.spline == 0);
  CHECK(a.popOk);
}

TEST(ai_zero_allocations_per_tick) {
  const City city(60.0);
  tool::World w;
  AiWorld ai;
  buildSim(w, ai, city);
  for (int t = 0; t < 10; ++t) tick(w, ai);                   // aquecimento
  const unsigned long long before = g_allocs.load();
  for (int t = 0; t < 600; ++t) tick(w, ai);
  CHECK(g_allocs.load() == before);                           // R48
}
