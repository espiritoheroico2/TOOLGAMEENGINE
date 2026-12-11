// ToolEngine IA - componentes (POD, sem ponteiro, sem vector: snapshot por memcpy) e recursos do nucleo.
// Quente/frio: so estes 9 componentes sao lidos pelos sistemas; nome, hierarquia e malha do editor ficam de fora.
// Nenhum componente tem padding implicito (o hash de estado le os bytes).
#pragma once
#include "tool/core/handle.hpp"
#include "tool/core/types.hpp"

#include <cstdint>
#include <vector>

namespace tool::ai {

using Entity = ::tool::Handle;

struct AgentPose { float x = 0, y = 0, z = 0, yaw = 0; };                                   // 16 B, yaw em rad
struct AgentSteer {                                                                         // 32 B
  float vx = 0, vz = 0, dvx = 0, dvz = 0, maxSpeed = 1.4f, maxAccel = 3.0f, radius = 0.3f;
  u32 flags = 0;
};
struct AgentPath { u32 pathId = 0; u16 wp = 0, count = 0; u32 flowFieldId = 0; float arriveR = 0.5f; };   // 16 B; flowFieldId: Fase 3
struct PatrolRoute { u8 mode = 0; std::int8_t dir = 1; u16 pad = 0; float waitAtWp = 0, waitT = 0; };   // 12 B; mode 0 loop, 1 vai-e-volta, 2 uma vez
struct ChaseTarget { Entity target{}; float stopDist = 1.5f, loseDist = 0; };               // 16 B; loseDist <= 0: nunca desiste
struct FollowTrail { Entity leader{}; float spacing = 2.0f; u32 trailId = 0; };             // 16 B
struct LaneFollower { u32 lane = 0, nextLane = 0; float s = 0, v = 0, a = 0, latErr = 0; }; // 24 B
struct IdmParams { float v0 = 13.9f, T = 1.5f, s0 = 2.0f, aMax = 1.5f, b = 2.0f, len = 4.5f; };   // 24 B
struct TrafficToken {                                                                       // 24 B
  u32 inter = 0, exitLane = 0;
  float wait = 0, patience = 10.0f, slowT = 0;
  u8 state = 0, holds = 0;
  u16 pad = 0;
};

static_assert(sizeof(AgentPose) == 16 && sizeof(AgentSteer) == 32 && sizeof(AgentPath) == 16 && sizeof(PatrolRoute) == 12);
static_assert(sizeof(ChaseTarget) == 16 && sizeof(FollowTrail) == 16 && sizeof(LaneFollower) == 24);
static_assert(sizeof(IdmParams) == 24 && sizeof(TrafficToken) == 24);

// Estados de TrafficToken.state (spec 4.2)
namespace St {
inline constexpr u8 Cruising = 0, Approaching = 1, Yielding = 2, AssertiveOverride = 3, ForcedYield = 4, Crossing = 5, Count = 6;
}

// ---- recursos (dono: AiWorld) ----------------------------------------------------------------------------------

struct F2 { float x = 0, z = 0; };

// Caminhos de pedestre: float2 contiguos; AgentPath.pathId = deslocamento aqui.
struct PathPool {
  std::vector<F2> pts;
  u32 add(const F2* p, u32 n) {
    const u32 off = static_cast<u32>(pts.size());
    pts.insert(pts.end(), p, p + n);
    return off;
  }
};

// Aneis de 32 amostras (uma por seguidor). So o dono escreve no proprio anel.
struct TrailPool {
  static constexpr u32 kN = 32;
  static constexpr float kStep = 0.25f;          // metros entre amostras gravadas
  std::vector<F2> ring;
  std::vector<u8> head, cnt;                      // head = proxima posicao a escrever
  u32 add() {
    const u32 id = static_cast<u32>(head.size());
    ring.resize(ring.size() + kN);
    head.push_back(0);
    cnt.push_back(0);
    return id;
  }
};

struct InterState {
  Entity holder{};                                // dono do token (nulo = livre)
  u16 inBoxMask = 0;                              // arcos com carro na caixa
  u16 pad = 0;
  u32 deadlocksResolved = 0;
};

struct AiStats {                                  // so inteiros (D5)
  u32 nanFrozen = 0, splineGuard = 0, droppedTicks = 0, unaligned = 0;
  u32 gridlockTimeouts = 0, deadlocksResolved = 0, tokensActive = 0;
  u32 cars = 0, peds = 0;
  u32 stateCount[St::Count] = {};
};

struct AiClock {
  u64 tick = 0;
  float dt = 1.0f / 60.0f;
  u32 seed = 1;
  double acc = 0.0;
};

// Ocupacao por pista: copias congeladas no inicio do tick (o IDM so le isto), ordenadas por s decrescente (empate: menor index).
struct LaneOcc {
  std::vector<u32> start, cursor;                 // start: nLanes+1
  std::vector<Entity> ent;
  std::vector<float> s, v, len, fill;             // fill[lane] = soma dos comprimentos
  void init(u32 lanes) {
    start.assign(static_cast<size_t>(lanes) + 1, 0);
    cursor.assign(lanes, 0);
    fill.assign(lanes, 0.0f);
  }
};

// Ponteiros para os componentes de um carro, validos so durante o tick (nada muda a estrutura do World no meio).
struct CarRef {
  Entity e{};
  LaneFollower* lf = nullptr;
  IdmParams* ip = nullptr;
  TrafficToken* tk = nullptr;
  AgentPose* pose = nullptr;
};

} // namespace tool::ai
