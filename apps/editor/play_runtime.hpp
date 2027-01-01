// ToolEngine Editor - dados de execucao do modo Play: mundo de fisica Newtoon + mapeamento entidade <-> corpo.
// Nada aqui e salvo: e criado em startPlay() e descartado em stopPlay() (a cena e restaurada do snapshot).
#pragma once
#include "components.hpp"
#include "object_factory.hpp"
#include "physics_links.hpp"
#include "play_detail.hpp"
#include "play_projectiles.hpp"
#include "play_snapshot.hpp"
#include "project.hpp"
#include "tool/core/native_script_api.hpp"
#include "tool/core/parallel.hpp"
#include "tool/ecs/world.hpp"
#include "tool/physics/newtoon.hpp"
#include "tool/physics/newtoon_2d.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace editor {

inline Newtoon::Quat eulerToQuat(const float r[3]) {
  constexpr float d = 3.14159265f / 180.f;
  using Newtoon::Quat;
  return (Quat::FromAxisAngle({0, 1, 0}, r[1] * d) * Quat::FromAxisAngle({1, 0, 0}, r[0] * d) * Quat::FromAxisAngle({0, 0, 1}, r[2] * d)).Normalized();
}

inline void quatToEuler(const Newtoon::Quat& q, float r[3]) {
  const Newtoon::Mat3 m = q.ToMat3();
  constexpr float d = 180.f / 3.14159265f;
  const float sx = std::fmax(-1.f, std::fmin(1.f, -m.r[1].z));
  r[0] = std::asin(sx) * d;
  if (std::fabs(sx) < 0.99999f) {
    r[1] = std::atan2(m.r[0].z, m.r[2].z) * d;
    r[2] = std::atan2(m.r[1].x, m.r[1].y) * d;
  } else {
    r[1] = std::atan2(-m.r[2].x, m.r[0].x) * d;
    r[2] = 0.f;
  }
}

// SLERP curto entre dois quaternions para interpolacao visual suave entre ticks fisicos.
inline Newtoon::Quat slerpQuat(const Newtoon::Quat& a, Newtoon::Quat b, float t) {
  float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
  if (dot < 0.f) {
    b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w;
    dot = -dot;
  }
  if (dot > 0.9995f) {
    return Newtoon::Quat{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t}.Normalized();
  }
  const float theta0 = std::acos(std::clamp(dot, -1.f, 1.f));
  const float theta = theta0 * t;
  const float sinTheta = std::sin(theta);
  const float sinTheta0 = std::sin(theta0);
  const float s0 = std::cos(theta) - dot * sinTheta / sinTheta0;
  const float s1 = sinTheta / sinTheta0;
  return Newtoon::Quat{a.x * s0 + b.x * s1, a.y * s0 + b.y * s1, a.z * s0 + b.z * s1, a.w * s0 + b.w * s1}.Normalized();
}

// Movimento que scripts deram aos corpos desde o ultimo passo fixo (play_body_sync.hpp). `ready` so vale depois do
// primeiro Simulate: antes dele a pose anterior ainda nem existe.
struct BodyShift {
  struct Item { size_t body = 0; float d[3] = {0.f, 0.f, 0.f}; bool turned = false; };
  std::vector<Item> items;
  std::unordered_map<size_t, size_t> at;   // corpo -> posicao em items
  bool ready = false;

  void add(size_t body, float x, float y, float z, bool turned) {
    if (!ready) return;
    const auto [it, fresh] = at.try_emplace(body, items.size());
    if (fresh) items.push_back({body, {0.f, 0.f, 0.f}, false});
    Item& s = items[it->second];
    s.d[0] += x; s.d[1] += y; s.d[2] += z; s.turned = s.turned || turned;
  }
  void clear() { items.clear(); at.clear(); }
};

// Mundo 2D do Play (corpos com RigidBody2DComp). Separado do mundo 3D: nao usa BVH 3D nem colisao com corpos 3D.
// Cada corpo i liga-se a entidade ents[i]; a pose 2D vai para Transform.pos[0..1] e a rotacao para rot[2] (graus).
// O mundo fica em unique_ptr: PhysicsWorld2D tem mutex/atomic (nao copiavel), e PlayRuntime precisa de atribuicao (clear()).
struct Physics2DRuntime {
  std::unique_ptr<Newtoon::PhysicsWorld2D> world;
  std::vector<Newtoon::Transform2D> tf;        // pose real de cada corpo (passo fixo)
  std::vector<Newtoon::Transform2D> renderTf;  // pose interpolada para desenhar; reutilizado a cada quadro
  std::vector<Newtoon::Rigidbody2D> rb;
  std::vector<Newtoon::Collider2D> col;
  std::vector<tool::Entity> ents;
  std::unordered_map<uint32_t, uint32_t> indexOf;   // entity.index -> indice do corpo
  BodyShift shift;                                  // aqui d[2] e o giro em radianos
  std::vector<char> settled;                        // corpo dormindo cuja pose final ja foi para o Transform
  bool built = false;
};

struct ConfigCanvasSnapshot {
  float renderScale = 1.f;
  bool shadows = true;
  float masterVolume = 1.f;
  int maxVoices = 256;
  float uiScale = 1.25f;
  float contrast = 1.f;
  bool bloom = false;
  float exposure = 0.f;
  bool postEnabled = false;
};

struct ConfigCanvasState {
  // Campos que o Canvas mexeu neste Play e o ultimo valor que ele deixou em cada um.
  struct FieldMask {
    bool renderScale = false;
    bool shadows = false;
    bool masterVolume = false;
    bool maxVoices = false;
    bool uiScale = false;
    bool contrast = false;
    bool bloom = false;
    bool exposure = false;
    bool postEnabled = false;
  };
  struct PlayTrack {
    FieldMask dirty{};
    ConfigCanvasSnapshot lastCanvas{};
  };

  PlayTrack track{};
  int activeTab = 0;   // 0=Graphics, 1=Audio, 2=Accessibility, 3=Effects
  bool hasSnapshot = false;
  ConfigCanvasSnapshot saved{};
  bool hasPrePlay = false;
  ConfigCanvasSnapshot prePlayProj{};
  bool profileSaved = false;
};

// Consulta de fisica pedida com .debug(), guardada para o desenho.
struct CastTrace { ToolCastQuery query{}; ToolCastHit hit{}; bool found = false; };

namespace scene_flow { struct Flow; }   // troca de cena em andamento (scene_flow.hpp)

struct PlayRuntime {
  Newtoon::PhysicsWorld world;
  Physics2DRuntime phys2d;                         // corpos 2D do Play (Escopo A do rigidbody 2D)
  std::vector<Newtoon::Transform> prevTf;          // pose no inicio do tick fixo anterior (para interpolacao visual)
  std::vector<Newtoon::Transform> tf;
  std::vector<Newtoon::Transform> renderTf;        // poses interpoladas de render (GetInterpolatedTransforms); reutilizado a cada quadro
  std::vector<Newtoon::Rigidbody> rb;
  std::vector<Newtoon::Collider> col;
  std::vector<tool::Entity> ents;                  // indice do corpo -> entidade
  std::unordered_map<uint32_t, uint32_t> indexOf;  // entity.index -> indice do corpo
  std::unordered_map<uint32_t, Newtoon::PhysicsBodyHandle> handleOf;  // entity.index -> PhysicsBodyHandle com geracao
  std::vector<uint32_t> generations;               // geracao por slot fisico
  std::vector<char> dead;                          // corpo desativado durante o Play
  std::vector<char> culled;                        // corpo em LOD Dormant pelo raio de simulacao
  std::vector<Newtoon::Vec3> savedVel, savedAngVel; // preserva velocidades ao entrar/sair do raio de simulacao (WS-05/4.1.E)
  std::vector<char> wasSleeping;                   // evita reescrever Transform de corpos ja dormindo
  std::unordered_set<uint32_t> voxelOwners;        // entity.index dos chunks de voxel com colunas em `ents`
  std::array<tool::u64, 6> bodySources{};          // versoes dos componentes de fisica na ultima syncPlayBodies
  std::string physicsError;                        // ultimo aviso da Newtoon ja mostrado
  BodyShift shift;                                 // movimento dado por scripts, ainda sem passo fixo
  std::vector<Newtoon::Vec3> com;                  // centro de massa visto da origem do objeto; vazio = todos no centro
  size_t culledCount = 0;
  PhysicsLinks links;                              // juntas, veiculos e ragdolls
  PlayProjectiles projectiles;                     // tiros do componente Projectile
  DetailRuntime detail;                            // nivel de detalhe de cada objeto
  GameTest test;                                   // partes desligadas e teclas apertadas pelo console
  std::vector<tool::Entity> destroyQueue;
  NameIndex names;                                 // nomes ja dados as copias deste Play
  std::vector<tool::VoiceId> soundShots;           // sons de arquivo pedidos por script ou Narrative (nao tem objeto)
  std::vector<CastTrace> castTraces;               // consultas com .debug() deste quadro, desenhadas na Scene
  std::string snapshot;
  PlayWorldSnapshot binSnapshot;
  int snapshotSel = -1;
  std::size_t snapshotObjects = 0;                 // quantos objetos ha em `snapshot`
  bool hasSnapshot = false;
  bool built = false;
  ConfigCanvasState configCanvas;                  // retrato pre-Play e estado da UI do Configuration Canvas (morre no Stop)

  std::shared_ptr<scene_flow::Flow> flow;          // nulo = nenhuma troca de cena pedida neste Play

  std::string snapshotJson() const { return !snapshot.empty() ? snapshot : serializePlaySnapshotJson(binSnapshot); }

  void clear() { *this = PlayRuntime{}; }

  Newtoon::PhysicsBodyHandle registerBodyHandle(tool::Entity ent, uint32_t bodyIndex) {
    if (generations.size() <= bodyIndex) generations.resize(static_cast<size_t>(bodyIndex) + 1, 1u);
    const Newtoon::PhysicsBodyHandle h{bodyIndex, generations[bodyIndex]};
    indexOf[ent.index] = bodyIndex;
    handleOf[ent.index] = h;
    return h;
  }

  int resolveBody(tool::Entity ent) const {
    const auto hit = handleOf.find(ent.index);
    if (hit != handleOf.end()) {
      const Newtoon::PhysicsBodyHandle h = hit->second;
      if (!h.IsValid() || h.index >= generations.size() || generations[h.index] != h.generation) return -1;
      if (h.index < dead.size() && dead[h.index]) return -1;
      return static_cast<int>(h.index);
    }
    const auto it = indexOf.find(ent.index);
    if (it == indexOf.end() || (it->second < dead.size() && dead[it->second])) return -1;
    return static_cast<int>(it->second);
  }

  // Desativa o corpo fisico limpamente via Collider::enabled = false + incremento de geracao do handle,
  // SEM teletransportar para {1e7f, 1e7f, 1e7f} (o que destruia os 10 bits de precisao do MortonCode3D da BVH4).
  void disableBody(tool::Entity ent, uint32_t bi) {
    std::vector<Newtoon::Entity> woken;
    world.DisableBody(rb, col, bi, &woken);
    keepCulledAsleep(woken);
    if (bi < rb.size()) rb[bi].isSleeping = true;
    if (bi < col.size()) col[bi].isTrigger = true;
    if (bi < dead.size()) dead[bi] = 1;
    if (bi < generations.size()) ++generations[bi];
    indexOf.erase(ent.index);
    handleOf.erase(ent.index);
  }

  // Objeto desativado sai da fisica e volta de onde parou, com a mesma massa, velocidade e juntas.
  void enableBody(size_t body, bool on) {
    if (dead[body] || col[body].enabled == on) return;
    std::vector<Newtoon::Entity> woken;
    world.SetBodyEnabled(rb, col, static_cast<Newtoon::Entity>(body), on, &woken);
    keepCulledAsleep(woken);
  }
  void keepCulledAsleep(const std::vector<Newtoon::Entity>& woken) {
    for (Newtoon::Entity i : woken) {
      if (i < culled.size() && culled[i]) rb[i].isSleeping = true;   // parado pelo raio de simulacao: quem religa e ele
      else if (i < wasSleeping.size()) wasSleeping[i] = 0;
    }
  }

  // Na Newtoon a posicao do corpo e o centro de massa. Muda o centro sem mover o objeto nem o colisor; `local` em metros,
  // nos eixos do objeto. A massa e a inercia continuam as que o corpo ja tem.
  void setCenterOfMass(size_t body, const Newtoon::Vec3& local) {
    if (com.size() != tf.size()) com.resize(tf.size());
    const Newtoon::Vec3 change = local - com[body];
    com[body] = local;
    tf[body].position += tf[body].rotation.Rotate(change);
    col[body].offset -= change;
    world.NotifyBodyChanged(static_cast<Newtoon::Entity>(body));
  }
  Newtoon::Vec3 centerOffset(size_t body, const Newtoon::Quat& q) const {   // do objeto ao centro de massa, no mundo
    return body < com.size() ? q.Rotate(com[body]) : Newtoon::Vec3{};
  }

  // Grava snapshot das poses atuais antes de avancar o tick de fisica.
  void capturePreviousTransforms() {
    if (prevTf.size() != tf.size()) prevTf.resize(tf.size());
    std::copy(tf.begin(), tf.end(), prevTf.begin());
  }

  // Avalia o culling por raio em paralelo para milhares de corpos dinamicos. Vale a camera mais perto (tela dividida).
  void updateSimulationRadiusParallel(tool::World& ecsWorld, float radius, const std::vector<Newtoon::Vec3>& eyes) {
    // Limita ao menor vetor: dead/culled/tf/rb sao indexados pelo mesmo i (evita leitura fora do limite).
    const size_t count = std::min({ents.size(), tf.size(), rb.size(), dead.size(), culled.size()});
    if (count == 0) return;

    if (radius > 0.f && !eyes.empty()) {
      if (savedVel.size() < count) {
        savedVel.resize(count);
        savedAngVel.resize(count);
      }
      const float outR2 = radius * radius;
      const float inR2 = (radius * 0.9f) * (radius * 0.9f);
      std::atomic<size_t> totalCulled{0};
      std::atomic<bool> anyWoke{false};

      tool::parallelFor(count, 512, [&](size_t b, size_t e) {
        size_t localCulled = 0;
        for (size_t i = b; i < e; ++i) {
          if (dead[i] || !rb[i].IsDynamic()) continue;
          const tool::Entity ent = ents[i];
          if (!ecsWorld.alive(ent)) continue;

          float d2 = (tf[i].position - eyes[0]).SqrMagnitude();
          for (size_t k = 1; k < eyes.size(); ++k) d2 = std::min(d2, (tf[i].position - eyes[k]).SqrMagnitude());

          if (!culled[i] && d2 > outR2) {
            culled[i] = 1;
            savedVel[i] = rb[i].velocity;
            savedAngVel[i] = rb[i].angularVelocity;
            rb[i].isSleeping = true;
            ecsWorld.setSimulating(ent, false);
          } else if (culled[i] && d2 < inR2) {
            culled[i] = 0;
            rb[i].velocity = savedVel[i];
            rb[i].angularVelocity = savedAngVel[i];
            rb[i].WakeUp();
            if (i < wasSleeping.size()) wasSleeping[i] = 0;
            ecsWorld.setSimulating(ent, true);
            anyWoke.store(true, std::memory_order_relaxed);
          }
          if (culled[i]) ++localCulled;
        }
        if (localCulled > 0) totalCulled.fetch_add(localCulled, std::memory_order_relaxed);
      });
      if (anyWoke.load(std::memory_order_relaxed)) {
        for (size_t i = 0; i < count; ++i) {
          if (!dead[i] && !culled[i] && rb[i].IsDynamic() && !rb[i].isSleeping) {
            world.NotifyBodyAwake(static_cast<Newtoon::Entity>(i));
          }
        }
      }
      culledCount = totalCulled.load(std::memory_order_relaxed);
    } else if (culledCount > 0) {
      for (size_t i = 0; i < count; ++i) {
        if (culled[i]) {
          culled[i] = 0;
          if (i < savedVel.size()) {
            rb[i].velocity = savedVel[i];
            rb[i].angularVelocity = savedAngVel[i];
          }
          rb[i].WakeUp();
          world.NotifyBodyAwake(static_cast<Newtoon::Entity>(i));
          if (i < wasSleeping.size()) wasSleeping[i] = 0;
          const tool::Entity ent = ents[i];
          if (ecsWorld.alive(ent)) ecsWorld.setSimulating(ent, true);
        }
      }
      culledCount = 0;
    }
  }

  // Sincroniza e interpola poses fisicas -> Transform ECS em paralelo (alpha em [0, 1]).
  // Ignora estaticos, culled e corpos que ja estavam adormecidos no quadro anterior.
  // `render` (opcional): poses ja interpoladas pelo mundo Newtoon; usadas no lugar do slerp manual para corpos acordados.
  // Corpos dormindo recebem sempre a pose final (tf), senao o ultimo valor gravado ficaria parado numa pose intermediaria.
  void syncPhysicsToEcsParallel(tool::World& ecsWorld, float alpha = 1.f, const std::vector<Newtoon::Transform>* render = nullptr) {
    const size_t count = tf.size();
    if (count == 0) return;
    if (wasSleeping.size() != count) wasSleeping.assign(count, 0);

    const bool hasPrev = prevTf.size() == count && alpha < 0.9999f;
    const float t = std::clamp(alpha, 0.f, 1.f);
    const bool useRender = render && render->size() == count;
    const auto& cw = std::as_const(ecsWorld);

    tool::parallelFor(count, 256, [&](size_t b, size_t e) {
      constexpr float kPoseEps = 1e-6f;
      for (size_t i = b; i < e; ++i) {
        if ((i < dead.size() && dead[i]) || (i < culled.size() && culled[i])) continue;
        if (i >= rb.size() || i >= col.size() || !col[i].enabled || !rb[i].IsDynamic()) continue;

        const bool sleepingNow = rb[i].isSleeping;
        if (sleepingNow && wasSleeping[i]) continue; // ja estava parado e o Transform ja esta atualizado
        wasSleeping[i] = sleepingNow ? 1 : 0;

        const tool::Entity ent = ents[i];
        if (!ecsWorld.alive(ent) || ecsWorld.isDormant(ent)) continue;
        const Transform* curTr = cw.getByIndex<Transform>(ent.index);
        if (!curTr) continue;

        float nx = 0.f, ny = 0.f, nz = 0.f;
        float nrot[3] = {};
        const Newtoon::Transform& cur = tf[i];
        if (useRender && !sleepingNow) {
          const Newtoon::Transform& rt = (*render)[i];
          const Newtoon::Vec3 p = rt.position - centerOffset(i, rt.rotation);
          nx = p.x; ny = p.y; nz = p.z;
          quatToEuler(rt.rotation, nrot);
        } else if (hasPrev && !sleepingNow) {
          const Newtoon::Transform& prv = prevTf[i];
          const Newtoon::Quat q = slerpQuat(prv.rotation, cur.rotation, t);
          const Newtoon::Vec3 p = prv.position + (cur.position - prv.position) * t - centerOffset(i, q);
          nx = p.x; ny = p.y; nz = p.z;
          quatToEuler(q, nrot);
        } else {
          const Newtoon::Vec3 p = cur.position - centerOffset(i, cur.rotation);
          nx = p.x; ny = p.y; nz = p.z;
          quatToEuler(cur.rotation, nrot);
        }

        // So dispara escrita mutavel (epoch + ChangeTracker) se a pose mudou de fato.
        const bool changed =
            std::fabs(curTr->pos[0] - nx) > kPoseEps ||
            std::fabs(curTr->pos[1] - ny) > kPoseEps ||
            std::fabs(curTr->pos[2] - nz) > kPoseEps ||
            std::fabs(curTr->rot[0] - nrot[0]) > kPoseEps ||
            std::fabs(curTr->rot[1] - nrot[1]) > kPoseEps ||
            std::fabs(curTr->rot[2] - nrot[2]) > kPoseEps;
        if (!changed) continue;

        if (auto* tr = ecsWorld.getByIndex<Transform>(ent.index)) {
          tr->pos[0] = nx; tr->pos[1] = ny; tr->pos[2] = nz;
          tr->rot[0] = nrot[0]; tr->rot[1] = nrot[1]; tr->rot[2] = nrot[2];
        }
      }
    });
  }
};

} // namespace editor