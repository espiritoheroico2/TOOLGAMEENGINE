#pragma once
// World Builder (wb.*): adaptador do nucleo de IA (engine/ai) ao Editor (doc 81, 2b): dono do AiWorld, acumulador de passo fixo,
// snapshot/restore binario para o Play/Stop (R74) e TransformSync (AgentPose -> Transform). Sem janela, sem GPU.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <vector>

#include "components.hpp"
#include "tool/ai/systems.hpp"

namespace editor::wb {

// TransformSync: unica escrita de Transform dos agentes, numa so chamada de iteracao => epochOf<Transform> sobe 1 vez por chamada.
// pos.y = pose + meia altura (a pose fica no chao); rot.y = yaw em graus (yaw 0 = +z, igual ao nucleo).
inline void syncTransforms(tool::World& w) {
  constexpr float kRadToDeg = 57.29577951308232f;
  w.each<Transform, tool::ai::AgentPose>([](tool::Entity, Transform& t, tool::ai::AgentPose& p) {
    t.pos[0] = p.x;
    t.pos[1] = p.y + t.scale[1] * 0.5f;
    t.pos[2] = p.z;
    t.rot[1] = p.yaw * kRadToDeg;
  });
}

struct AiRuntime {
  tool::ai::AiWorld ai;
  bool bound = false;        // bind() ja rodou: sem isso a grade esta vazia e o tick nao pode rodar
  double lastMs = 0.0;       // custo do ultimo step (ticks + TransformSync), para wb.ai.stats
  std::uint32_t lastTicks = 0;

  // Zera tudo antes de destruir as entidades (clearCity): nenhum Entity velho sobra no AiWorld nem no snapshot.
  void reset() {
    ai = tool::ai::AiWorld{};
    snap = Snap{};
    bound = false;
    lastMs = 0.0;
    lastTicks = 0;
  }

  // Depois de ai.graph.build (ou sem grafo, so com pedestres). Caixa ja com a folga de 25 m.
  void bind(float x0, float z0, float x1, float z1, std::uint32_t maxCars, std::uint32_t maxPeds) {
    ai.bind(x0, z0, x1, z1, maxCars, maxPeds);
    bound = true;
  }

  bool hasAgents(const tool::World& w) const { return bound && w.storageCount<tool::ai::AgentPose>() > 0; }

  // Chamado por Editor::tick (so em Play e fora de pausa). Retorna quantos ticks de 1/60 s rodaram (0..3).
  std::uint32_t step(tool::World& w, double dt) {
    lastTicks = 0;
    if (!hasAgents(w)) return 0;
    const auto t0 = std::chrono::steady_clock::now();
    // dt de 1/60 s exato (Step, bench, selftest) = 1 tick: o passo do nucleo e float, e a diferenca de 5e-10 por quadro faria
    // o acumulador perder um tick logo no 3o quadro.
    if (std::fabs(dt - 1.0 / 60.0) < 1e-6) dt = static_cast<double>(ai.clock.dt);
    lastTicks = tool::ai::advance(w, ai, dt);
    if (lastTicks) syncTransforms(w);   // uma vez por chamada: 1 tick por quadro = 1 incremento de epoch por tick
    lastMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return lastTicks;
  }

  std::uint64_t hash(const tool::World& w) const { return tool::ai::stateHash(w, ai); }

  // ---- snapshot binario (doc 81, 4): vetor denso de cada componente de IA + indice + geracao, por Entity ----------------
  template <class T> struct Store {
    std::vector<std::uint32_t> idx, gen;
    std::vector<T> data;
    void take(const tool::World& w) {
      const auto v = w.denseView<T>();
      if (v.n == 0 || !v.idx || !v.data) { idx.clear(); data.clear(); gen.clear(); return; }
      idx.assign(v.idx, v.idx + v.n);
      data.assign(v.data, v.data + v.n);
      gen.resize(v.n);
      for (std::size_t i = 0; i < v.n; ++i) gen[i] = w.generationAt(v.idx[i]);
    }
    // Regrava por Entity (indice + geracao): entidade morta durante o Play e pulada (R76).
    void put(tool::World& w) const {
      for (std::size_t i = 0; i < idx.size(); ++i) {
        const tool::Entity e{idx[i], gen[i]};
        if (!w.alive(e)) continue;
        if (T* p = w.get<T>(e)) *p = data[i];
      }
    }
  };

  struct Snap {
    bool valid = false;
    Store<tool::ai::AgentPose> pose;
    Store<tool::ai::AgentSteer> steer;
    Store<tool::ai::AgentPath> path;
    Store<tool::ai::PatrolRoute> patrol;
    Store<tool::ai::ChaseTarget> chase;
    Store<tool::ai::FollowTrail> trail;
    Store<tool::ai::LaneFollower> lane;
    Store<tool::ai::IdmParams> idm;
    Store<tool::ai::TrafficToken> token;
    std::vector<tool::ai::InterState> inter;
    tool::ai::TrailPool trails;
    tool::ai::AiStats stats;
    tool::ai::AiClock clock;
  };
  Snap snap;

  // Antes do primeiro tick do Play. Sem agentes nao faz nada (restore tambem).
  void snapshot(const tool::World& w) {
    snap.valid = false;
    if (!hasAgents(w)) return;
    ai.clock.acc = 0.0;   // o Play sempre comeca com o acumulador zerado
    snap.pose.take(w); snap.steer.take(w); snap.path.take(w); snap.patrol.take(w); snap.chase.take(w);
    snap.trail.take(w); snap.lane.take(w); snap.idm.take(w); snap.token.take(w);
    snap.inter = ai.inter;
    snap.trails = ai.trails;
    snap.stats = ai.stats;
    snap.clock = ai.clock;
    snap.valid = true;
  }

  // Depois de restoreState no Stop: volta ao tick 0 e sincroniza Transform uma vez.
  void restore(tool::World& w) {
    if (!snap.valid) return;
    snap.pose.put(w); snap.steer.put(w); snap.path.put(w); snap.patrol.put(w); snap.chase.put(w);
    snap.trail.put(w); snap.lane.put(w); snap.idm.put(w); snap.token.put(w);
    ai.inter = snap.inter;
    ai.trails = snap.trails;
    ai.stats = snap.stats;
    ai.clock = snap.clock;
    syncTransforms(w);
  }
};

}  // namespace editor::wb
