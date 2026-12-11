// ToolEngine IA - AiWorld (recursos), sistemas em ordem fixa e hash de estado. Ver doc 81, secao 2.
// Regras: dt fixo 1/60; cada agente escreve so os proprios componentes e le dados congelados no inicio da fase
// (grade, ocupacao, poses do tick anterior), entao o resultado nao depende do numero de threads. Nada aloca depois do aquecimento.
#pragma once
#include "tool/ai/arbiter.hpp"
#include "tool/ai/components.hpp"
#include "tool/ai/idm.hpp"
#include "tool/ai/lane_graph.hpp"
#include "tool/ai/rng.hpp"
#include "tool/ai/spatial_grid.hpp"
#include "tool/core/parallel.hpp"
#include "tool/ecs/world.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

namespace tool::ai {

inline constexpr size_t kGrain = 128;             // grao fixo (R65): os blocos sao os mesmos em qualquer maquina
inline constexpr float kArriveGain = 4.0f;        // velocidade desejada = ganho * distancia restante (limitada a maxSpeed)
inline constexpr float kPedCell = 4.0f;
inline constexpr float kCorridor = 0.8f;          // desvio maximo do pedestre em relacao ao caminho

struct PedRow { u32 index; float x, z, r; };

struct AiWorld {
  LaneGraph graph;
  LaneOcc occ;
  std::vector<InterState> inter;
  SpatialGrid grid;
  PathPool paths;
  TrailPool trails;
  AiStats stats;
  AiClock clock;
  // reservas do tick (so crescem)
  std::vector<CarRef> cars;
  std::vector<u32> slotOf;
  ArbScratch arb;
  std::vector<PedRow> pedRows;
  std::vector<u32> pedIdx;
  std::vector<float> pedX, pedZ, pedR;

  // Depois de graph.build (ou sem grafo, so com pedestres). Caixa da cidade ja com a folga de 25 m.
  void bind(float x0, float z0, float x1, float z1, u32 maxCars, u32 maxPeds) {
    inter.assign(graph.nNodes, InterState{});
    occ.init(graph.nLanes());
    grid.init(x0, z0, x1, z1, kPedCell, maxPeds);
    cars.reserve(maxCars);
    slotOf.assign(static_cast<size_t>(maxCars) * 2 + 64, kInvalidIndex);
    arb.cnode.reserve(maxCars); arb.bitems.reserve(maxCars); arb.cand.reserve(maxCars);
    arb.bstart.reserve(static_cast<size_t>(graph.nNodes) + 1); arb.bcur.reserve(graph.nNodes);
    occ.ent.reserve(maxCars); occ.s.reserve(maxCars); occ.v.reserve(maxCars); occ.len.reserve(maxCars);
    pedRows.reserve(maxPeds); pedIdx.reserve(maxPeds); pedX.reserve(maxPeds); pedZ.reserve(maxPeds); pedR.reserve(maxPeds);
  }
};

namespace detail {

inline void bump(u32& counter) { std::atomic_ref<u32>(counter).fetch_add(1u, std::memory_order_relaxed); }

// Velocidade desejada em direcao ao ponto, freando na chegada (para a `stop` metros do alvo).
inline void arriveDv(AgentSteer& st, float dx, float dz, float stop) {
  const float d = std::sqrt(dx * dx + dz * dz);
  const float e = d - stop;
  if (e <= 0.0f || d < 1e-6f) { st.dvx = 0.0f; st.dvz = 0.0f; return; }
  const float sp = std::min(st.maxSpeed, kArriveGain * e);
  st.dvx = dx / d * sp;
  st.dvz = dz / d * sp;
}

inline void gatherCars(World& w, AiWorld& ai) {
  for (const CarRef& c : ai.cars)
    if (c.e.index < ai.slotOf.size()) ai.slotOf[c.e.index] = kInvalidIndex;
  ai.cars.clear();
  w.each<LaneFollower, IdmParams, TrafficToken, AgentPose>(
      [&](Entity e, LaneFollower& lf, IdmParams& ip, TrafficToken& tk, AgentPose& po) { ai.cars.push_back(CarRef{e, &lf, &ip, &tk, &po}); });
  const auto byIndex = [](const CarRef& a, const CarRef& b) { return a.e.index < b.e.index; };
  if (!std::is_sorted(ai.cars.begin(), ai.cars.end(), byIndex)) std::sort(ai.cars.begin(), ai.cars.end(), byIndex);
  if (!ai.cars.empty() && ai.slotOf.size() <= ai.cars.back().e.index) ai.slotOf.resize(static_cast<size_t>(ai.cars.back().e.index) + 1, kInvalidIndex);
  for (u32 i = 0; i < ai.cars.size(); ++i) ai.slotOf[ai.cars[i].e.index] = i;
  ai.stats.cars = static_cast<u32>(ai.cars.size());
}

// Grade de pedestres: percorre os agentes em ordem de Entity.index (ordem estavel mesmo apos destruir/reusar slots).
inline void buildGrid(World& w, AiWorld& ai) {
  ai.pedRows.clear();
  w.eachRead<AgentSteer, AgentPose>(
      [&](Entity e, const AgentSteer& st, const AgentPose& po) { ai.pedRows.push_back(PedRow{e.index, po.x, po.z, st.radius}); });
  const auto byIndex = [](const PedRow& a, const PedRow& b) { return a.index < b.index; };
  if (!std::is_sorted(ai.pedRows.begin(), ai.pedRows.end(), byIndex)) std::sort(ai.pedRows.begin(), ai.pedRows.end(), byIndex);
  const size_t n = ai.pedRows.size();
  if (ai.pedIdx.size() < n) { ai.pedIdx.resize(n); ai.pedX.resize(n); ai.pedZ.resize(n); ai.pedR.resize(n); }
  for (size_t i = 0; i < n; ++i) {
    ai.pedIdx[i] = ai.pedRows[i].index;
    ai.pedX[i] = ai.pedRows[i].x;
    ai.pedZ[i] = ai.pedRows[i].z;
    ai.pedR[i] = ai.pedRows[i].r;
  }
  ai.grid.build(static_cast<u32>(n), ai.pedX.data(), ai.pedZ.data());
  ai.stats.peds = static_cast<u32>(n);
}

// Patrulha: chegou no waypoint -> espera e escolhe o proximo (loop, vai-e-volta, uma vez).
inline void patrol(World& w, AiWorld& ai) {
  const float dt = ai.clock.dt;
  const F2* pool = ai.paths.pts.data();
  w.parallelEach<PatrolRoute, AgentPath, AgentSteer, AgentPose>(
      [&](Entity, PatrolRoute& pr, AgentPath& ap, AgentSteer&, AgentPose& po) {
        if (ap.count == 0) return;
        if (pr.waitT > 0.0f) { pr.waitT -= dt; return; }
        const F2 t = pool[ap.pathId + ap.wp];
        const float dx = t.x - po.x, dz = t.z - po.z, r = ap.arriveR > 0.0f ? ap.arriveR : 0.3f;
        if (dx * dx + dz * dz > r * r) return;
        pr.waitT = pr.waitAtWp;
        const int cnt = ap.count, wp = ap.wp;
        int nx = wp;
        if (pr.mode == 0) {
          nx = (wp + 1) % cnt;
        } else if (pr.mode == 1) {
          if (pr.dir == 0) pr.dir = 1;
          nx = wp + pr.dir;
          if (nx < 0 || nx >= cnt) { pr.dir = static_cast<std::int8_t>(-pr.dir); nx = std::clamp(wp + pr.dir, 0, cnt - 1); }
        } else if (wp + 1 < cnt) {
          nx = wp + 1;
        } else {
          pr.waitT = 3.0e38f;                                   // uma vez: fim da rota, espera para sempre
        }
        ap.wp = static_cast<u16>(nx);
      },
      kGrain);
}

// Desejo de velocidade em direcao ao waypoint atual. Sem PatrolRoute, o proprio PathFollow avanca (uma vez, para no ultimo).
inline void pathFollow(World& w, AiWorld& ai) {
  const World& cw = w;
  const F2* pool = ai.paths.pts.data();
  w.parallelEach<AgentPath, AgentSteer, AgentPose>(
      [&](Entity e, AgentPath& ap, AgentSteer& st, AgentPose& po) {
        if (ap.count == 0) return;
        const PatrolRoute* pr = cw.get<PatrolRoute>(e);
        if (pr && pr->waitT > 0.0f) { st.dvx = 0.0f; st.dvz = 0.0f; return; }
        F2 t = pool[ap.pathId + ap.wp];
        float dx = t.x - po.x, dz = t.z - po.z;
        if (!pr) {
          const float r = ap.arriveR > 0.0f ? ap.arriveR : 0.3f;
          if (dx * dx + dz * dz <= r * r) {
            if (ap.wp + 1 >= ap.count) { st.dvx = 0.0f; st.dvz = 0.0f; return; }
            ++ap.wp;
            t = pool[ap.pathId + ap.wp];
            dx = t.x - po.x;
            dz = t.z - po.z;
          }
        }
        const float d = std::sqrt(dx * dx + dz * dz);
        if (d < 1e-6f) { st.dvx = 0.0f; st.dvz = 0.0f; return; }
        st.dvx = dx / d * st.maxSpeed;
        st.dvz = dz / d * st.maxSpeed;
      },
      kGrain);
}

// Perseguicao: le a pose do alvo (tick anterior), para a stopDist, desiste alem de loseDist.
inline void chase(World& w) {
  const World& cw = w;
  w.parallelEach<ChaseTarget, AgentSteer, AgentPose>(
      [&](Entity, ChaseTarget& ct, AgentSteer& st, AgentPose& po) {
        const AgentPose* tp = cw.get<AgentPose>(ct.target);
        if (!tp) { st.dvx = 0.0f; st.dvz = 0.0f; return; }
        const float dx = tp->x - po.x, dz = tp->z - po.z;
        if (ct.loseDist > 0.0f && dx * dx + dz * dz > ct.loseDist * ct.loseDist) { st.dvx = 0.0f; st.dvz = 0.0f; return; }
        arriveDv(st, dx, dz, ct.stopDist);
      },
      kGrain);
}

// Seguir trilha: grava amostras do lider no anel proprio e anda ate o ponto `spacing` metros atras dele, medido sobre a trilha.
inline void followTrail(World& w, AiWorld& ai) {
  const World& cw = w;
  TrailPool& tp = ai.trails;
  w.parallelEach<FollowTrail, AgentSteer, AgentPose>(
      [&](Entity, FollowTrail& ft, AgentSteer& st, AgentPose& po) {
        const AgentPose* lp = cw.get<AgentPose>(ft.leader);
        if (!lp || ft.trailId >= tp.head.size()) { st.dvx = 0.0f; st.dvz = 0.0f; return; }
        constexpr u32 N = TrailPool::kN;
        F2* ring = tp.ring.data() + static_cast<size_t>(ft.trailId) * N;
        u8& head = tp.head[ft.trailId];
        u8& cnt = tp.cnt[ft.trailId];
        bool push = cnt == 0;
        if (!push) {
          const F2& last = ring[(head + N - 1u) % N];
          const float ddx = lp->x - last.x, ddz = lp->z - last.z;
          push = ddx * ddx + ddz * ddz >= TrailPool::kStep * TrailPool::kStep;
        }
        if (push) {
          ring[head] = F2{lp->x, lp->z};
          head = static_cast<u8>((head + 1u) % N);
          if (cnt < N) ++cnt;
        }
        float px = lp->x, pz = lp->z, remaining = std::min(ft.spacing, TrailPool::kStep * static_cast<float>(N - 2));
        for (u32 j = 0; j < cnt; ++j) {
          const F2& sm = ring[(head + N - 1u - j) % N];
          const float sx = sm.x - px, sz = sm.z - pz, seg = std::sqrt(sx * sx + sz * sz);
          if (seg >= remaining) {
            const float f = seg > 1e-9f ? remaining / seg : 0.0f;
            px += sx * f;
            pz += sz * f;
            remaining = 0.0f;
            break;
          }
          remaining -= seg;
          px = sm.x;
          pz = sm.z;
        }
        arriveDv(st, px - po.x, pz - po.z, 0.0f);
      },
      kGrain);
}

// Steer: separacao de Reynolds pela grade + aceleracao limitada. Escreve so vx/vz proprios.
inline void steer(World& w, AiWorld& ai) {
  const float dt = ai.clock.dt;
  const SpatialGrid& grid = ai.grid;
  const u32* idx = ai.pedIdx.data();
  const float *px = ai.pedX.data(), *pz = ai.pedZ.data(), *pr = ai.pedR.data();
  w.parallelEach<AgentSteer, AgentPose>(
      [&](Entity e, AgentSteer& st, AgentPose& po) {
        float ax = 0.0f, az = 0.0f;
        grid.forNeighbors(po.x, po.z, [&](u32 k) {
          if (idx[k] == e.index) return;
          const float dx = po.x - px[k], dz = po.z - pz[k];
          const float want = st.radius + pr[k] + 0.3f;           // separacao alvo 2r + 0,3 (R27 parcial)
          const float d2 = dx * dx + dz * dz;
          if (d2 >= want * want) return;
          if (d2 < 1e-8f) { ax += (e.index & 1u) ? 1.0f : -1.0f; return; }   // mesmo ponto: desempata pelo index
          const float d = std::sqrt(d2);
          const float push = (want - d) / want;
          ax += dx / d * push;
          az += dz / d * push;
        });
        float dvx = st.dvx + ax * st.maxSpeed, dvz = st.dvz + az * st.maxSpeed;
        const float dl = std::sqrt(dvx * dvx + dvz * dvz);
        if (dl > st.maxSpeed && dl > 1e-9f) { dvx *= st.maxSpeed / dl; dvz *= st.maxSpeed / dl; }
        float ex = dvx - st.vx, ez = dvz - st.vz;
        const float el = std::sqrt(ex * ex + ez * ez), em = st.maxAccel * dt;
        if (el > em && el > 1e-9f) { ex *= em / el; ez *= em / el; }
        st.vx += ex;
        st.vz += ez;
      },
      kGrain);
}

// Ponto mais proximo de (px, pz) no segmento a-b.
inline F2 closestOnSeg(F2 a, F2 b, float px, float pz) {
  const float abx = b.x - a.x, abz = b.z - a.z, l2 = abx * abx + abz * abz;
  const float t = l2 > 1e-12f ? std::clamp(((px - a.x) * abx + (pz - a.z) * abz) / l2, 0.0f, 1.0f) : 0.0f;
  return F2{a.x + abx * t, a.z + abz * t};
}

inline void integratePeds(World& w, AiWorld& ai) {
  const World& cw = w;
  const float dt = ai.clock.dt;
  const F2* pool = ai.paths.pts.data();
  AiStats& stats = ai.stats;
  w.parallelEach<AgentSteer, AgentPose>(
      [&](Entity e, AgentSteer& st, AgentPose& po) {
        float nx = po.x + st.vx * dt, nz = po.z + st.vz * dt;
        if (const AgentPath* ap = cw.get<AgentPath>(e); ap && ap->count >= 2) {   // corredor do caminho (desvio <= 0,8 m)
          const u32 cnt = ap->count, wp = ap->wp;
          const F2 cur = pool[ap->pathId + wp];
          const F2 prv = pool[ap->pathId + (wp + cnt - 1u) % cnt], nxt = pool[ap->pathId + (wp + 1u) % cnt];
          const F2 c1 = closestOnSeg(prv, cur, nx, nz), c2 = closestOnSeg(cur, nxt, nx, nz);
          const float d1 = (nx - c1.x) * (nx - c1.x) + (nz - c1.z) * (nz - c1.z);
          const float d2 = (nx - c2.x) * (nx - c2.x) + (nz - c2.z) * (nz - c2.z);
          const F2 c = d1 <= d2 ? c1 : c2;
          const float d = std::sqrt(std::min(d1, d2));
          if (d > kCorridor) { nx = c.x + (nx - c.x) * (kCorridor / d); nz = c.z + (nz - c.z) * (kCorridor / d); }
        }
        if (!(std::isfinite(nx) && std::isfinite(nz))) {         // R92: congela o agente
          st.vx = st.vz = st.dvx = st.dvz = 0.0f;
          bump(stats.nanFrozen);
          return;
        }
        po.x = nx;
        po.z = nz;
        if (st.vx * st.vx + st.vz * st.vz > 1e-4f) po.yaw = std::atan2(st.vx, st.vz);
      },
      kGrain);
}

// Sistema 7: IDM. Le so a ocupacao congelada (nunca o LaneFollower de outro carro).
inline void idmCar(const LaneGraph& g, const LaneOcc& occ, const CarRef& c, float dt) {
  LaneFollower& lf = *c.lf;
  const IdmParams& ip = *c.ip;
  const u32 lane = lf.lane;
  if (lane >= g.nLanes()) return;
  float gap = kIdmFreeGap, vLead = 0.0f;
  const u32 b = occ.start[lane], e = occ.start[lane + 1];
  u32 r = b;
  while (r < e && !(occ.ent[r] == c.e)) ++r;
  if (r > b && r < e) {
    gap = occ.s[r - 1] - occ.len[r - 1] - lf.s;
    vLead = occ.v[r - 1];
  } else if (lf.nextLane < g.nLanes() && occ.start[lf.nextLane] < occ.start[lf.nextLane + 1]) {
    const u32 k = occ.start[lf.nextLane + 1] - 1;               // o ultimo da pista seguinte (menor s)
    gap = (g.length[lane] - lf.s) + occ.s[k] - occ.len[k];
    vLead = occ.v[k];
  }
  const u8 stt = c.tk->state;
  if (g.kind[lane] == 0 && stt != St::Crossing && stt != St::AssertiveOverride) {   // linha de parada virtual
    const float sg = g.length[lane] - lf.s;
    if (sg < gap) { gap = sg; vLead = 0.0f; }
  }
  lf.a = idmAccel(ip.v0, ip.T, ip.s0, ip.aMax, ip.b, lf.v, gap, lf.v - vLead);
  idmStep(lf.a, dt, lf.s, lf.v);
}

// Sistema 10 (carro): troca de pista, nova saida, pose pela polilinha, guardas de NaN e de spline.
inline void integrateCar(const LaneGraph& g, const LaneOcc& occ, const CarRef& c, u32 seed, u64 tick, AiStats& stats) {
  LaneFollower& lf = *c.lf;
  TrafficToken& tk = *c.tk;
  const u32 nl = g.nLanes();
  if (lf.lane >= nl) return;
  if (!(std::isfinite(lf.s) && std::isfinite(lf.v) && std::isfinite(lf.a))) {   // R92
    lf.s = 0.0f; lf.v = 0.0f; lf.a = 0.0f;
    bump(stats.nanFrozen);
    return;
  }
  for (int guard = 0; guard < 4 && lf.s >= g.length[lf.lane]; ++guard) {
    const u32 lane = lf.lane, nxt = lf.nextLane;
    if (nxt >= nl) { lf.s = g.length[lane]; lf.v = 0.0f; lf.a = 0.0f; break; }   // fim de linha: para
    lf.s -= g.length[lane];
    lf.lane = nxt;
    if (g.kind[nxt] == 1) {                                      // entrou na caixa
      lf.nextLane = g.arcOut[nxt - g.nRoadLanes];
    } else {                                                     // saiu da caixa: nova pista de rua
      pickExit(g, occ, nxt, seed, c.e.index, tick, lf, tk);
      tk.state = St::Cruising;
      tk.holds = 0;
      tk.wait = 0.0f;
      tk.slowT = 0.0f;
    }
  }
  if (lf.s < 0.0f || lf.s > g.length[lf.lane] + 1e-3f || lf.latErr > 0.05f) {   // R60
    bump(stats.splineGuard);
    lf.s = std::clamp(lf.s, 0.0f, g.length[lf.lane]);
  }
  float x = 0, z = 0, yaw = 0;
  g.poseAt(lf.lane, lf.s, x, z, yaw);
  lf.latErr = 0.0f;                                              // o carro anda exatamente sobre a polilinha
  c.pose->x = x;
  c.pose->z = z;
  c.pose->yaw = yaw;
}

} // namespace detail

// Um tick de 1/60 s. Ordem fixa (doc 81, 2): grade e ocupacao, desejos, separacao, arbitro, IDM, integracao.
inline void tick(World& w, AiWorld& ai) {
  using namespace detail;
  const float dt = ai.clock.dt;
  const u32 nl = ai.graph.nLanes();

  gatherCars(w, ai);
  if (nl > 0) buildOcc(ai.graph, ai.occ, ai.cars);
  buildGrid(w, ai);

  patrol(w, ai);
  pathFollow(w, ai);
  chase(w);
  followTrail(w, ai);
  steer(w, ai);

  if (nl > 0) {
    arbitrate(ai.graph, ai.occ, ai.inter, ai.cars, ai.slotOf, ai.arb, ai.stats, dt, ai.clock.seed, ai.clock.tick);
    parallelFor(ai.cars.size(), kGrain, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) idmCar(ai.graph, ai.occ, ai.cars[i], dt);
    });
  }

  integratePeds(w, ai);
  if (nl > 0)
    parallelFor(ai.cars.size(), kGrain, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) integrateCar(ai.graph, ai.occ, ai.cars[i], ai.clock.seed, ai.clock.tick, ai.stats);
    });
  ++ai.clock.tick;
}

// Acumulador (D1): no maximo 3 ticks por quadro; o excesso e descartado e contado. Retorna quantos ticks rodou.
inline u32 advance(World& w, AiWorld& ai, double frameDt) {
  constexpr u32 kMaxTicks = 3;
  const double step = static_cast<double>(ai.clock.dt);
  ai.clock.acc += frameDt;
  u32 n = 0;
  while (ai.clock.acc + 1e-9 >= step && n < kMaxTicks) { tick(w, ai); ai.clock.acc -= step; ++n; }
  if (ai.clock.acc + 1e-9 >= step) {
    ai.stats.droppedTicks += static_cast<u32>(ai.clock.acc / step);
    ai.clock.acc = 0.0;
  }
  if (ai.clock.acc < 0.0) ai.clock.acc = 0.0;
  return n;
}

// D6: hash FNV-1a por linha (index + bytes), somado por componente (independe da ordem densa), mais InterState e o tick.
namespace detail {
inline u64 fnv(u64 h, const void* p, size_t n) {
  const unsigned char* b = static_cast<const unsigned char*>(p);
  for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ULL; }
  return h;
}
template <class T> u64 hashStore(const World& w) {
  const auto v = w.denseView<T>();
  u64 sum = 0;
  for (size_t i = 0; i < v.n; ++i) {
    u64 h = 1469598103934665603ULL;
    h = fnv(h, &v.idx[i], sizeof(u32));
    h = fnv(h, &v.data[i], sizeof(T));
    sum += h;
  }
  return sum;
}
} // namespace detail

inline u64 stateHash(const World& w, const AiWorld& ai) {
  using namespace detail;
  const u64 parts[9] = {hashStore<AgentPose>(w), hashStore<AgentSteer>(w), hashStore<AgentPath>(w), hashStore<PatrolRoute>(w),
                        hashStore<ChaseTarget>(w), hashStore<FollowTrail>(w), hashStore<LaneFollower>(w), hashStore<IdmParams>(w),
                        hashStore<TrafficToken>(w)};
  u64 h = 1469598103934665603ULL;
  h = fnv(h, parts, sizeof(parts));
  for (const InterState& s : ai.inter) {
    h = fnv(h, &s.holder.index, sizeof(u32));
    h = fnv(h, &s.holder.generation, sizeof(u32));
    h = fnv(h, &s.inBoxMask, sizeof(u16));
    h = fnv(h, &s.deadlocksResolved, sizeof(u32));
  }
  h = fnv(h, &ai.clock.tick, sizeof(u64));
  return h;
}

} // namespace tool::ai
