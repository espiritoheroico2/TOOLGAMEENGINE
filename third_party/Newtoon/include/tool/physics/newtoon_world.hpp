// Newtoon Physics - PhysicsWorld 3D: configuracao, estado e a lista das etapas.
// O codigo de cada etapa fica em newtoon_world_<etapa>.hpp, incluido no fim deste arquivo.
// - Estruturas compactas (Rigidbody 120 B, Collider 88 B, Transform 40 B, Shape 96 B, AABB 24 B, SymMat3 24 B)
// - PhysicsBodyStorage SoA hot/cold para o solver + ContactSimdBatch4 AoSoA 4-wide SSE2 em registradores
// - Hash incremental de 64 bits (8 B/corpo no lugar de ShapeInput 160 B/corpo) + flags compactas (1 B/corpo)
// - Contratos explicitos de tamanho/dt, sanitizacao NaN/Inf e suporte a Collider::enabled sem corromper Morton codes.
#pragma once
#include "newtoon_bvh.hpp"
#include "newtoon_convex.hpp"
#include "newtoon_jobs.hpp"
#include "newtoon_joints.hpp"
#include "newtoon_vehicle.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <iterator>
#include <limits>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace Newtoon {

namespace cast_detail {
struct Volume;
}

class PhysicsWorld {
 public:
  Vec3 gravity{0.f, -9.81f, 0.f};
  Vec3 wind{0.f, 0.f, 0.f};                         // m/s; so veiculos com windInfluence sentem
  float fixedDt = 1.f / 60.f;
  int maxStepsPerFrame = 5;
  size_t maxBroadphasePairs = 2u << 20;   // teto global de pares da broad-phase (evita OOM em sobreposicao quadratica)
  bool broadphaseCapped = false;          // true se o ultimo passo atingiu maxBroadphasePairs
  int solverIterations = 10;
  float baumgarte = 0.2f, slop = 0.005f, restitutionThreshold = 1.f;
  bool enableWarmStarting = true;
  float warmStartFactor = 0.85f;
  bool enableIslands = true;
  bool enableInterpolation = true;
  float stepBudgetMs = 0.f;
  // Com orcamento: se os passos pedidos nao cabem, simula o mesmo tempo com passos maiores (ate maxStepStretch x fixedDt)
  // em vez de descartar o atraso; sem isso o mundo pesado roda em camera lenta.
  bool keepRealTime = true;
  int maxStepStretch = 3;
  bool enableAdaptiveStep = false;
  float slowSpeed = 0.25f;
  float slowAngular = 1.5f;
  int slowHoldSteps = 30;
  bool emitStayEvents = true;
  bool enableSoftConstraints = true;
  // Em Debug (ou testes de integridade) mantem varredura de verificacao kVerifyStride; em Release usa o PhysicsActivityRegistry O(A+K+D).
#ifndef NDEBUG
  bool enableExternalVerifyProbe = true;
#else
  bool enableExternalVerifyProbe = false;
#endif
  // O jogo pode mexer num corpo parado (AddImpulse, AddForce, WakeUp) sem avisar: o passo procura quem ficou fora da
  // lista de acordados. Custa uma leitura por corpo; quem sempre chama NotifyBodyAwake pode desligar.
  bool autoWakeBodies = true;
  // Chamado antes de cada passo fixo com o tamanho dele. Forca continua vai aqui: pedida por quadro, ela muda com o
  // FPS. Nao mude o tamanho dos vetores dentro dele.
  std::function<void(float)> onFixedStep;
  float contactHertz = 30.f;
  float contactDampingRatio = 1.f;
  std::vector<PhysicsMaterial> materials{PhysicsMaterial{}};

  struct Stats {
    int bodies = 0, awake = 0, pairs = 0, contacts = 0, steps = 0, idleSteps = 0, broadphaseBuilds = 0, broadphaseRefits = 0;
    int islands = 0, warmStartedContacts = 0;
    // Escopo B (doc 51): corpos dinamicos acordados, abaixo do limiar de velocidade, com timer de sono correndo.
    int restingBodies = 0;
    int sanitizedBodies = 0;
    int joints = 0, brokenJoints = 0;   // juntas resolvidas e juntas que quebraram neste Simulate
    size_t droppedEvents = 0;
    bool hitStepLimit = false;
    bool slowStepping = false;
    float simulatedSec = 0.f;   // tempo de mundo avancado no ultimo Simulate
    int stepStretch = 1;        // fator do passo esticado por keepRealTime (1 = normal)
    bool contractError = false;
    bool dtClamped = false;      // o dt passou de 0,25 s e foi cortado (milissegundos por engano?)
    int colorsUsed = 0, largestColorBucket = 0, fallbackContacts = 0;
    float integrateMs = 0.f, prepareMs = 0.f, broadphaseMs = 0.f, narrowphaseMs = 0.f, solverMs = 0.f, ccdMs = 0.f, finishMs = 0.f;
    // Sub-fases do solver (so medicao, doc 51 secao 9): somam dentro de solverMs.
    float solverBuildMs = 0.f, solverPreMs = 0.f, solverWarmMs = 0.f, solverIterMs = 0.f, solverPostMs = 0.f;
    // Overhead dentro de SolveIslandsHybrid (so medicao, doc 51 secao 9.3).
    float hybridSetupMs = 0.f, hybridSmallMs = 0.f, hybridColorMs = 0.f, hybridBatchMs = 0.f, hybridAoSoAMs = 0.f, hybridFlushMs = 0.f;
  } stats;

  // O ultimo problema. O de Simulate/Rebuild some quando a chamada volta a dar certo; o de juntas, veiculos e
  // ragdoll fica ate outro erro ou ClearLastError().
  const std::string& LastError() const noexcept { return simError_.empty() ? lastError_ : simError_; }
  void ClearLastError() noexcept { lastError_.clear(); simError_.clear(); }
  void ReportError(std::string why) { lastError_ = std::move(why); }   // para os modulos de fora (ragdoll)

  // Memoria interna retida pelos buffers do PhysicsWorld (auditoria WS-01/WS-02/WS-03).
  size_t AllocatedBytes() const noexcept {
    size_t b = materials.capacity() * sizeof(PhysicsMaterial);
    b += solverStorage_.AllocatedBytes();
    b += colorGraph_.AllocatedBytes();
    b += activity_.AllocatedBytes();
    b += regMask_.capacity() * sizeof(uint8_t);
    b += prepStamp_.capacity() * sizeof(uint32_t);
    b += (activeIndices_.capacity() + strays_.capacity()) * sizeof(Entity);
    b += prepList_.capacity() * sizeof(Entity);
    b += prepChanged_.capacity() * sizeof(Entity);
    b += scanActOff_.capacity() * sizeof(size_t) + scanPrepOff_.capacity() * sizeof(size_t) + prepOff_.capacity() * sizeof(size_t);
    b += broadOff_.capacity() * sizeof(size_t) + broadCount_.capacity() * sizeof(size_t);
    b += bodyFlags_.capacity() * sizeof(uint8_t) + wasActive_.capacity() * sizeof(uint8_t);
    b += shapeHashes_.capacity() * sizeof(uint64_t);
    b += cache_.capacity() * sizeof(Shape);
    b += boxes_.capacity() * sizeof(AABB);
    b += valid_.capacity() * sizeof(char);
    b += staticBvh_.AllocatedBytes() + dynamicBvh_.AllocatedBytes() + kinematicBvh_.AllocatedBytes();
    b += (staticEntities_.capacity() + dynamicEntities_.capacity() + kinematicEntities_.capacity() +
          staticChanged_.capacity() + dynamicChanged_.capacity() + kinematicChanged_.capacity()) *
         sizeof(Entity);
    b += pairs_.capacity() * sizeof(std::pair<Entity, Entity>);
    b += broadLinear_.capacity() * sizeof(std::pair<Entity, Entity>);
    b += broadOverflow_.capacity() * sizeof(BroadOverflowEntry);
    b += narrowResults_.capacity() * sizeof(NarrowResult);
    b += contacts_.capacity() * sizeof(Contact);
    for (const auto& cb : colorBatches_) b += cb.capacity() * sizeof(ContactSimdBatch4);
    b += (curPairs_.capacity() + prevPairs_.capacity() + restPairs_.capacity()) * sizeof(PairEntry);
    b += hasRestPair_.capacity() + tested_.capacity();
    b += warmCache_.capacity() * sizeof(WarmEntry) + nextWarmCache_.capacity() * sizeof(WarmEntry);
    b += warmPts_.capacity() * sizeof(WarmPoint) + nextWarmPts_.capacity() * sizeof(WarmPoint);
    b += consPairs_.capacity() * sizeof(size_t) + consContacts_.capacity() * sizeof(size_t);
    b += solverSlot_.capacity() * sizeof(uint32_t) + solverStamp_.capacity() * sizeof(uint32_t);
    b += entityToActive_.capacity() * sizeof(uint32_t) + activeMapStamp_.capacity() * sizeof(uint32_t);
    b += sleepSets_.AllocatedBytes() + solverSets_.AllocatedBytes();
    b += islandAwake_.capacity() + islandSeen_.capacity() + islandKeep_.capacity();
    b += prevPoses_.capacity() * sizeof(Pose);
    b += events_.AllocatedBytes();
    b += vehicles_.AllocatedBytes() + vehicleWheels_.capacity() * sizeof(VehicleSolver::Wheel) + wheelImpulses_.capacity() * sizeof(WheelImpulse) + surfacePush_.capacity() * sizeof(Vec3);
    b += joints_.AllocatedBytes() + jointSets_.AllocatedBytes() + activeJoints_.capacity() * sizeof(JointSolve);
    b += jointPairs_.capacity() * sizeof(uint64_t) + jointGroupDist2_.capacity() * sizeof(float) + jointGroupAwake_.capacity();
    b += (jointWake_.capacity() + jointBodies_.capacity() + jointBodyIndex_.capacity() + jointIslId_.capacity() +
          islandJointOrder_.capacity() + largeIslandJoints_.capacity()) * sizeof(uint32_t);
    return b;
  }

  // Passos fixos executados no ultimo Simulate (para o profiler/console).
  int lastStepCount() const noexcept { return stats.steps; }

  float Alpha() const noexcept {
    const float d = fixedDt * static_cast<float>(stepScale_);
    return d > 0.f ? std::clamp(acc_ / d, 0.f, 1.f) : 0.f;
  }

  void GetInterpolatedTransforms(const std::vector<Transform>& current, std::vector<Transform>& out) const {
    const size_t n = current.size();
    out.resize(n);
    const float a = Alpha();
    if (prevPoses_.size() != n || a >= 1.f - 1e-5f) {
      out = current;
      return;
    }
    JobSystem::Get().ParallelFor(n, 4096, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) {
        const Pose& p = prevPoses_[i];
        const Transform& c = current[i];
        if (SameVec(p.position, c.position) && p.rotation.x == c.rotation.x && p.rotation.y == c.rotation.y &&
            p.rotation.z == c.rotation.z && p.rotation.w == c.rotation.w) {
          out[i] = c;
          continue;
        }
        out[i].position = Lerp(p.position, c.position, a);
        out[i].rotation = Quat::Nlerp(p.rotation, c.rotation, a);
        out[i].scale = c.scale;
      }
    });
  }

  ColliderLodConfig collisionLod;
  SimulationLodConfig simLod;
  const std::vector<PhysicsIsland>& SolverIslands() const noexcept { return solverIslands_; }
  void setCollisionFocus(const Vec3& pos) { setCollisionFocus(&pos, 1); }
  // Varios pontos (tela dividida): vale o mais perto de cada corpo. Ponto com NaN e ignorado.
  void setCollisionFocus(const Vec3* points, size_t count) {
    collisionFocus_.clear();
    for (size_t i = 0; i < count; ++i)
      if (points[i].IsFinite()) collisionFocus_.push_back(points[i]);
  }
  void clearCollisionFocus() { collisionFocus_.clear(); }
  bool hasCollisionFocus() const { return !collisionFocus_.empty(); }
  size_t ActiveHullPoints(Entity e) const { return e < cache_.size() && cache_[e].hull ? cache_[e].hull->points.size() : 0; }

  const EventRingBuffer& GetCollisionEvents() const noexcept { return events_; }
  void ClearEvents() noexcept { events_.Clear(); }
  void SetEventCapacity(size_t cap) { events_.SetCapacity(cap); }

  // API explicita do PhysicsActivityRegistry (WS-03): notifica mutacoes externas em O(1) sem varredura O(N).
  void NotifyBodyDirty(Entity e) {
    if (e == kNoEntity) return;
    if (e >= regMask_.size()) regMask_.resize(static_cast<size_t>(e) + 1, 0);
    if ((regMask_[e] & kRegDirty) == 0) {
      regMask_[e] |= kRegDirty;
      activity_.dirtyBodies.push_back(e);
    }
  }
  void NotifyBodyAwake(Entity e) {
    if (e == kNoEntity) return;
    if (e >= regMask_.size()) regMask_.resize(static_cast<size_t>(e) + 1, 0);
    if ((regMask_[e] & kRegNewlyActive) == 0) {
      regMask_[e] |= kRegNewlyActive;
      activity_.newlyActivated.push_back(e);
    }
    NotifyBodyDirty(e);
  }
  void NotifyBodyKinematic(Entity e) { NotifyBodyAwake(e); }
  void NotifyBodyChanged(Entity e) { NotifyBodyAwake(e); }
  const PhysicsActivityRegistry& ActivityRegistry() const noexcept { return activity_; }

  // Falso quando os vetores tem tamanhos diferentes ou o dt e invalido: o motivo fica em LastError().
  bool Simulate(std::vector<Transform>& tf, std::vector<Rigidbody>& rb, const std::vector<Collider>& col, float dt);

  // Chame antes de Simulate(dt) para cada corpo cinematico que o jogo move.
  void MoveKinematic(std::vector<Transform>& tf, std::vector<Rigidbody>& rb, Entity e, const Vec3& position, const Quat& rotation,
                     float dt, float teleportSpeed = 100.f);

  bool Rebuild(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb, const std::vector<Collider>& col) {
    if (tf.size() != rb.size() || tf.size() != col.size()) {
      stats.contractError = true;
      simError_ = "PhysicsWorld::Rebuild: tamanhos divergentes entre Transform, Rigidbody e Collider";
      return false;
    }
    simError_.clear();
    Prepare(tf, rb, col, tf.size(), true);
    return true;
  }

  bool queryTriggersByDefault = true;

  RaycastHit Raycast(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter) const;
  RaycastHit Raycast(const Vec3& origin, const Vec3& dir, float maxDistance, Entity ignore = kNoEntity) const;
  size_t RaycastAll(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter,
                    std::vector<RaycastHit>& out) const;
  size_t RaycastNonAlloc(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter,
                         RaycastHit* buffer, size_t capacity) const;
  void RaycastBatch(const Vec3* origins, const Vec3* directions, size_t count, float maxDistance, const RaycastFilter& filter,
                    RaycastHit* out, size_t grain = 64) const;
  // Volume que anda em linha reta ate o primeiro corpo. `distance` e o quanto o centro andou; `normal` sai do corpo atingido.
  // Ja dentro de um corpo: distancia 0 e normal contra a direcao; com filter.ignoreBackface esse corpo e pulado.
  RaycastHit SphereCast(const Vec3& origin, float radius, const Vec3& dir, float maxDistance, const RaycastFilter& filter = {}) const;
  RaycastHit BoxCast(const Vec3& center, const Vec3& halfExtents, const Quat& rotation, const Vec3& dir, float maxDistance,
                     const RaycastFilter& filter = {}) const;
  // Dinamicos dormindo encostados em `e`. Quem tira um corpo do mundo precisa acorda-los: dormindo, ficariam no ar.
  void SleepersTouching(const std::vector<Rigidbody>& rb, Entity e, std::vector<Entity>& out) const;
  // Tira o corpo do mundo sem mudar o indice dos outros: desliga, solta as juntas e acorda quem dormia apoiado
  // nele (devolvidos em `woken`). Mesmo nome e contrato do 2D.
  void DisableBody(std::vector<Rigidbody>& rb, std::vector<Collider>& col, Entity e, std::vector<Entity>* woken = nullptr);
  // Desliga ou religa um corpo que continua existindo: massa, velocidade e juntas ficam guardadas. Os corpos acordados
  // (quem dormia apoiado nele, quem esta ligado por junta e ele mesmo ao voltar) saem em `woken`.
  void SetBodyEnabled(std::vector<Rigidbody>& rb, std::vector<Collider>& col, Entity e, bool on, std::vector<Entity>* woken = nullptr);
  RaycastHit RaycastBruteForce(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter) const;

  // Juntas. Os ids valem ate RemoveJoint; dado invalido devolve kNoJoint (ou false) e o motivo fica em LastError().
  // Junta cujo corpo ainda nao existe, esta desligado ou nao tem lado dinamico fica guardada e so nao e resolvida.
  JointId AddJoint(const Joint& joint);
  bool SetJoint(JointId id, const Joint& joint);   // troca limites, motor ou ancoras e acorda os corpos
  bool RemoveJoint(JointId id);
  size_t RemoveJointsOf(Entity body);
  void ClearJoints();
  const Joint* GetJoint(JointId id) const noexcept;
  JointState GetJointState(JointId id) const noexcept;

  // Veiculos. GetVehicle da acesso aos comandos (throttle, steer, brake) e ao estado das rodas.
  VehicleId AddVehicle(const Vehicle& vehicle);
  bool RemoveVehicle(VehicleId id) { return vehicles_.Remove(id); }
  void ClearVehicles() { vehicles_.Clear(); }
  Vehicle* GetVehicle(VehicleId id) noexcept { return vehicles_.Get(id); }
  const Vehicle* GetVehicle(VehicleId id) const noexcept { return vehicles_.Get(id); }

  size_t BodyCount() const noexcept { return cache_.size(); }
  const PhysicsBodyStorage& SolverStorage() const noexcept { return solverStorage_; }

 private:
  enum ShapeFlags : uint8_t {
    kShapeValid = 1u << 0,
    kShapeSphere = 1u << 1,
    kShapeCyl = 1u << 2,
    kShapeTrigger = 1u << 3,
  };

  // Shape compacta (96 B vs. 160 B anteriores): sem duplicar AABB box (ja guardada em boxes_[i]).
  struct Shape {
    Mat3 R;
    Vec3 c;
    Vec3 e;
    const ConvexHull* hull = nullptr;
    float hs[3] = {1.f, 1.f, 1.f};
    float r = 0.f;
    float hh = 0.f;
    uint32_t layer = 0;
    uint8_t flags = 0;

    bool IsValid() const noexcept { return (flags & kShapeValid) != 0; }
    bool IsSphere() const noexcept { return (flags & kShapeSphere) != 0; }
    bool IsCyl() const noexcept { return (flags & kShapeCyl) != 0; }
    bool IsTrigger() const noexcept { return (flags & kShapeTrigger) != 0; }
  };

  static cast_detail::Volume VolumeOf(const Shape& s);
  RaycastHit Cast(const cast_detail::Volume& volume, const Vec3& reach, const Vec3& dir, float maxDistance,
                  const RaycastFilter& filter) const;
  bool PassesFilter(Entity e, const RaycastFilter& f) const;   // vivo, camada, gatilho e corpo ignorado

  struct Pose {
    Vec3 position;
    Quat rotation;
  };

  static float CylHalfHeight(const Collider& c) noexcept { return c.halfHeight >= 0.f ? c.halfHeight : c.extents.y; }

  struct Contact {
    Entity a = kNoEntity, b = kNoEntity;
    uint32_t sa = 0, sb = 0;  // slots densos em solverStorage_
    Vec3 p, n;
    float depth = 0.f;
    float e = 0.f, mu = 0.f;
    Vec3 t1, t2;
    Vec3 jwaN, jwbN, wwaN, wwbN;
    Vec3 jwaT1, jwbT1, wwaT1, wwbT1;
    Vec3 jwaT2, jwbT2, wwaT2, wwbT2;
    float invMassA = 0.f, invMassB = 0.f;
    float normalMass = 0.f, tangentMass = 0.f, tangentMass2 = 0.f;
    float bias = 0.f, impulseSoftScale = 0.f;
    float jn = 0.f, jt1 = 0.f, jt2 = 0.f;
    float strikeShare = 0.f;
    uint32_t pair = 0;
  };

  struct PairInfo {
    Entity a = kNoEntity, b = kNoEntity;
    Vec3 p, n;
    float depth = 0.f, impulse = 0.f;
    bool trigger = false;
  };

  struct Pt {
    Vec3 p, n;
    float depth;
  };

  static constexpr size_t kMaxManifoldPoints = 8;

  // Hash incremental de 64 bits (SplitMix64) substituindo ShapeInput de 160 B por 8 B/corpo (-152 MB em 1M corpos).
  static uint64_t Mix64(uint64_t h, uint64_t v) noexcept {
    v += 0x9e3779b97f4a7c15ULL;
    v = (v ^ (v >> 30)) * 0xbf58476d1ce4e5b9ULL;
    v = (v ^ (v >> 27)) * 0x94d049bb133111ebULL;
    v = v ^ (v >> 31);
    return (h ^ v) * 0x100000001b3ULL;
  }
  static uint64_t FloatBits(float f) noexcept {
    if (f == 0.f) return 0u;  // unifica +0.0f e -0.0f
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof(u));
    return u;
  }
  static uint64_t PairFloatBits(float a, float b) noexcept { return (FloatBits(a) << 32) | FloatBits(b); }

  struct NarrowResult {
    Pt pts[8];
    uint8_t count = 0;
    uint8_t trig = 0;
    uint8_t solve = 0;   // vai ao solver: nao e gatilho e pelo menos um lado e dinamico
  };

  struct PairEntry {
    uint64_t key = 0;
    PairInfo info;
  };

  struct WarmPoint {
    Vec3 p, n;
    float jn = 0.f, jt1 = 0.f, jt2 = 0.f;
  };

  struct WarmEntry {
    uint64_t key = 0;
    uint32_t first = 0;
    uint8_t count = 0;
  };

  enum RegFlags : uint8_t {
    kRegAwake = 1u << 0,
    kRegDirty = 1u << 1,
    kRegKin = 1u << 2,
    kRegLod = 1u << 3,
    kRegNewlyActive = 1u << 4,
  };
  struct BroadOverflowEntry {
    uint32_t chunk = 0;
    std::pair<Entity, Entity> pair{};
  };

  // Arrays do chamador e o tamanho do passo: o que toda etapa de Step recebe.
  struct StepIO {
    std::vector<Transform>& tf;
    std::vector<Rigidbody>& rb;
    const std::vector<Collider>& col;
    size_t n;
    float dt;
  };

  // Soma em `acc` os milissegundos desde a ultima chamada.
  struct StepTimer {
    std::chrono::steady_clock::time_point mark = std::chrono::steady_clock::now();
    void Lap(float& acc) {
      const auto now = std::chrono::steady_clock::now();
      acc += std::chrono::duration<float, std::milli>(now - mark).count();
      mark = now;
    }
  };

  // Correcao de uma restricao macia: velocidade por metro de erro, escala da massa e folga do impulso.
  struct Softness {
    float biasRate, massScale, impulseScale;
  };

  // Quais BVHs precisam ser refeitas porque um corpo entrou ou saiu do grupo.
  struct MobilityChange {
    bool statics, dynamics, kinematics;
  };
  struct MobilityFlags {
    std::atomic<bool> statics{false}, dynamics{false}, kinematics{false};
    std::atomic<bool> resting{false};   // mudou um corpo que tem contato em repouso guardado
    std::atomic<int> badColDelta{0};    // variacao no numero de colisores com medida invalida
  };

  struct BroadShared {
    size_t budget = 0;
    std::atomic<size_t> emitted{0};
    std::atomic<bool> hitCap{false};
    std::mutex overflowMtx;
  };
  struct BoxAxes;

  static constexpr size_t kPrepGrain = 512;
  static constexpr size_t kBroadGrain = 128;
  static constexpr uint32_t kLargeIslandContacts = 128;   // acima disso a ilha usa cores + SSE2

  static bool SameVec(const Vec3& a, const Vec3& b) noexcept { return a.x == b.x && a.y == b.y && a.z == b.z; }
  static bool SameBox(const AABB& a, const AABB& b) noexcept { return SameVec(a.min, b.min) && SameVec(a.max, b.max); }
  static uint64_t Key(Entity a, Entity b) noexcept {
    if (a > b) std::swap(a, b);
    return (static_cast<uint64_t>(a) << 32) | b;
  }
  const PhysicsMaterial& Mat(uint16_t id) const noexcept { return materials[id < materials.size() ? id : 0]; }
  void PushEvent(const CollisionEvent& ev) {
    if (events_.Push(ev)) ++stats.droppedEvents;
  }
  static SymMat3 InvInertiaWorldSym(const Rigidbody& r, const Mat3& R) noexcept {
    SymMat3 out{};
    if (!r.IsDynamic() || r.freezeRotation || (r.lockedAxes & kLockRotation) == kLockRotation) return out;
    const float dx = r.inverseInertiaLocal.x, dy = r.inverseInertiaLocal.y, dz = r.inverseInertiaLocal.z;
    const Vec3& r0 = R.r[0];
    const Vec3& r1 = R.r[1];
    const Vec3& r2 = R.r[2];
    out.m00 = r0.x * dx * r0.x + r0.y * dy * r0.y + r0.z * dz * r0.z;
    out.m01 = r0.x * dx * r1.x + r0.y * dy * r1.y + r0.z * dz * r1.z;
    out.m02 = r0.x * dx * r2.x + r0.y * dy * r2.y + r0.z * dz * r2.z;
    out.m11 = r1.x * dx * r1.x + r1.y * dy * r1.y + r1.z * dz * r1.z;
    out.m12 = r1.x * dx * r2.x + r1.y * dy * r2.y + r1.z * dz * r2.z;
    out.m22 = r2.x * dx * r2.x + r2.y * dy * r2.y + r2.z * dz * r2.z;
    if (r.lockedAxes & kLockRotation)
      for (int k = 0; k < 3; ++k) if (r.RotationLocked(k)) out.LockAxis(k);
    return out;
  }

  // newtoon_world_step.hpp
  static bool KinematicMoves(const Rigidbody& r) noexcept;
  bool LodStepsSkipped(float dist2, uint32_t lodStep) const noexcept;
  static bool IsBodyActive(const StepIO& io, size_t i) noexcept;
  void Step(const StepIO& io);
  void AddPrep(Entity e, size_t n);
  void CollectActiveFromRegistry(const StepIO& io);
  void PromoteNotifiedBodies(const StepIO& io);
  void PromoteStrayBodies(const StepIO& io);
  void CompactAwakeBodies(const StepIO& io);
  void CompactMovingKinematics(const StepIO& io);
  void DrainDirtyAndLodBodies(const StepIO& io);
  static bool ScanVerifies(size_t i, uint32_t phase) noexcept;
  bool ScanSkips(size_t i, uint32_t phase) const noexcept;
  bool ScanNeedsPrep(const StepIO& io, size_t i, bool active, uint32_t phase) const noexcept;
  void CollectActiveByScan(const StepIO& io, bool incremental);
  void SavePreviousPoses(const StepIO& io, bool incremental);
  void FinishIdleStep(const StepIO& io, bool usedRegistry);
  bool FilterActiveByLod(const StepIO& io);
  float EffectiveDt(const StepIO& io, Entity i) const noexcept;
  void IntegrateVelocities(const StepIO& io);
  static void Rotate(Quat& q, const Vec3& turn) noexcept;
  void IntegratePositions(const StepIO& io);
  void ApplyCcd(const StepIO& io);
  bool BroadPhase(const StepIO& io);
  static bool IdleAnimatedPair(const StepIO& io, Entity a, Entity b) noexcept;
  void QueryBroadChunk(const StepIO& io, size_t c, BroadShared& shared);
  void CompactBroadPairs(size_t numChunks);
  void SleepBodiesAlone(const StepIO& io);
  void UpdateSlowHold(const StepIO& io);

  // newtoon_world_events.hpp
  void EmitCollisionEvents(const StepIO& io);
  void RecheckRestingPairs(const StepIO& io);
  bool StillTouching(const StepIO& io, Entity a, Entity b) const noexcept;
  bool WorldStillSlow(const std::vector<Rigidbody>& rb);
  static bool SanitizeVelocityAndForces(Rigidbody& r) noexcept;
  static bool SanitizePose(Transform& t) noexcept;

  // newtoon_world_query.hpp
  bool RayBody(Entity e, const Vec3& o, const Vec3& d, float maxT, const RaycastFilter& f, float& tOut, Vec3& nOut) const;
  static bool RayShape(const Shape& S, const Vec3& o, const Vec3& d, float maxT, float& tOut, Vec3& nOut,
                       bool* startsInside = nullptr);

  // newtoon_world_prepare.hpp
  static uint64_t HashShapeInput(const Transform& t, const Rigidbody& r, const Collider& c) noexcept;
  static uint8_t ComputeBodyFlags(const Rigidbody& r, const Collider& c) noexcept;
  const ConvexHull* PickHull(const Transform& t, const Collider& c) const;
  static Shape MakeShape(const Transform& t, const Collider& c, const Rigidbody& r, bool active, const ConvexHull* hull,
                         AABB& outBox);
  bool ShapeInputsChanged(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb,
                          const std::vector<Collider>& col, size_t n) const;
  void RebuildActivityRegistry(const std::vector<Rigidbody>& rb, const std::vector<Collider>& col, size_t n);
  bool Prepare(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb, const std::vector<Collider>& col,
               size_t n, bool forceFull = false);
  bool PrepareBodies(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb, const std::vector<Collider>& col,
                     size_t n, const std::vector<Entity>* list, bool forceFull = false);
  void RebuildAllBodies(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb, const std::vector<Collider>& col,
                        size_t n);
  bool RefreshBody(size_t i, const Transform& t, const Rigidbody& r, const Collider& c, MobilityFlags& mob);
  MobilityChange RefreshBodies(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb,
                               const std::vector<Collider>& col, const std::vector<Entity>* list);
  void RefreshBadColliders(const std::vector<Collider>& col) noexcept;
  bool UpdateStaticBvh(bool topologyChanged);
  bool UpdateMovingBvh(BVH4& bvh, std::vector<Entity>& entities, const std::vector<Entity>& changed, size_t& refitSteps,
                       uint8_t mask, bool topologyChanged);

  // newtoon_world_contacts.hpp
  static void ViewOf(const Shape& s, ConvexView& v);
  static bool CollideHull(const Shape& A, const Shape& B, std::vector<Pt>& out);
  bool Collide(const Shape& A, const Shape& B, std::vector<Pt>& out) const;
  static bool SphereSphere(const Shape& A, const Shape& B, std::vector<Pt>& out);
  static bool SphereBox(const Shape& S, const Shape& X, std::vector<Pt>& out);
  static bool BoxBox(const Shape& A, const Shape& B, std::vector<Pt>& out);
  static void BoxVertexContacts(const Shape& A, const Shape& B, const BoxAxes& ax, std::vector<Pt>& out);
  static Vec3 BoxMiddlePoint(const Shape& A, const Shape& B, const BoxAxes& ax);
  void NarrowPhase(const StepIO& io);
  void CompactContacts(const StepIO& io);
  size_t AppendContacts(const StepIO& io, const std::pair<Entity, Entity>& pair, const NarrowResult& res, size_t pairIndex,
                        size_t cOut);
  void WakeAndGroundTouching(const StepIO& io);

  // newtoon_world_solver.hpp
  void SolveConstraints(const StepIO& io);
  void StoreWarmCache();
  uint32_t PushSolverBody(Entity e, const Vec3& v, const Vec3& w);
  void AssignFixedSlot(const std::vector<Rigidbody>& rb, Entity e);
  uint32_t AssignDynamicSlot(Entity e);
  void BuildSolverStorage(const std::vector<Rigidbody>& rb, size_t n);
  static Softness MakeSoft(float hertz, float dampingRatio, float dt) noexcept;
  void PreSolveDense(const std::vector<Transform>& tf, float dt);
  void PreSolveContact(Contact& c, const Vec3& ra, const Vec3& rbRel, const Softness& soft) const;
  void LoadWarmImpulse(Contact& c) const;
  void ApplyWarmStartDense();
  void SolveSingleContactDense(Contact& c);
  void LoadBatchLane(ContactSimdBatch4& batch, uint8_t l, uint32_t cIdx) const;
  static void ClearBatchLane(ContactSimdBatch4& batch, uint8_t l) noexcept;
  void BuildSimdBatches();
#ifdef NEWTOON_SIMD_SSE2
  static __m128 LoadVec3x4Component(const Vec3& v0, const Vec3& v1, const Vec3& v2, const Vec3& v3, __m128& outX,
                                    __m128& outY, __m128& outZ) noexcept;
  static __m128 Dot3x4(__m128 x, __m128 y, __m128 z, const float* dx, const float* dy, const float* dz) noexcept;
  void StoreBatchBodies(const uint32_t* slots, uint8_t lanes, __m128 vx, __m128 vy, __m128 vz, __m128 wx, __m128 wy, __m128 wz);
  void SolveBatch4AoSoA(ContactSimdBatch4& b);
#endif
  void SolveBatchRange(std::vector<ContactSimdBatch4>& batches, size_t begin, size_t end);
  void SolveContactsColoredAoSoA();
  void FlushSimdImpulsesAndBodies(std::vector<Rigidbody>& rb, bool flushBatches = true);

  // newtoon_world_joints.hpp
  bool AcceptJoint(const Joint& in, Joint& out);
  void TouchJoint(const Joint& joint);
  static bool JointUsable(const StepIO& io, const JointSlot& s) noexcept;
  uint32_t JointBodyIndex(Entity e);
  void UpdateJointGroups(const StepIO& io);
  void WakeBody(const StepIO& io, Entity e);
  void RebuildJointPairs();
  bool JointBlocksPair(Entity a, Entity b) const noexcept;
  float LodDistance2(const StepIO& io, Entity e) const noexcept;
  void CollectActiveJoints(const StepIO& io);
  void PreSolveJoints(const StepIO& io);
  void PreSolveJoint(const StepIO& io, JointSolve& s);
  static const Transform& JointPose(const StepIO& io, Entity e) noexcept;
  static Vec3 AnchorCurve(const StepIO& io, Entity e, const Vec3& arm, float dt) noexcept;
  static void LockGeometry(const Joint& j, const Transform& ta, const Transform& tb, JointLock& l) noexcept;
  static void BuildLockMatrix(JointLock& l, float invMass, const SymMat3& IA, const SymMat3& IB) noexcept;
  static void InvertSymmetric(float (&k)[6][6], float (&inv)[6][6], int n) noexcept;
  JointRow& AddJointRow(JointSolve& s, uint8_t kind, const Vec3& axis, float lo, float hi) const;
  void AddLimitRow(JointSolve& s, uint8_t kind, const Vec3& axis, float room, float dt) const;
  static float TwistAngle(const Quat& rest, const Quat& qb, const Vec3& axisB) noexcept;
  void AddAngleRows(JointSolve& s, const Quat& qa, const Quat& qb, float dt) const;
  void ApplyJointTorque(const JointSolve& s, const Vec3& l) noexcept;
  void ApplyJointImpulse(const JointSolve& s, const Vec3& p) noexcept;
  void ApplyLockImpulse(const JointSolve& s, const float* p) noexcept;
  void SolveJoint(JointSolve& s) noexcept;
  void StoreJointImpulses(const StepIO& io);
  void CorrectJointPositions(const StepIO& io);
  bool CorrectJoint(const StepIO& io, JointSolve& s) const;

  // newtoon_world_vehicles.hpp
  static bool VehicleUsable(const StepIO& io, const Vehicle& v) noexcept;
  void WakeVehicles(const StepIO& io);
  void StepVehicles(const StepIO& io);
  void StepVehicle(const StepIO& io, Vehicle& v, float dt);
  void CastWheel(const StepIO& io, const Vehicle& v, WheelCollider& w, float dt);
  void PrepareWheels(const StepIO& io, const Vehicle& v, float torque, float dt);
  static float WheelMass(const StepIO& io, Entity chassis, const WheelCollider& w, const Vec3& point, const Vec3& dir) noexcept;
  static Vec3 PointVelocity(const StepIO& io, Entity e, const Vec3& point) noexcept;
  static void PushBody(const StepIO& io, Entity e, const Vec3& point, const Vec3& impulse) noexcept;

  // newtoon_world_drive.hpp
  static float BodyMass(const StepIO& io, Entity e, const Vec3& point, const Vec3& dir) noexcept;
  float DriveVehicle(const StepIO& io, Vehicle& v, float dt);
  void PushPropeller(const StepIO& io, Vehicle& v, float throttle, float speed, float dt);
  void FloatHull(const StepIO& io, Vehicle& v, float dt);
  void PushSurfaces(const StepIO& io, const Vehicle& v, float dt);
  Vec3 SurfaceImpulse(const StepIO& io, const Vehicle& v, const AeroSurface& s, float dt) const noexcept;
  void BalanceVehicle(const StepIO& io, const Vehicle& v, float dt);
  Vec3 WorldUp() const noexcept;

  // newtoon_world_handling.hpp
  static void ReadCommands(Vehicle& v, float speed, float dt) noexcept;
  Vec3 AirVelocity(const StepIO& io, const Vehicle& v, const Vec3& point) const noexcept;
  float WantedTurn(const Vehicle& v, float speed) const noexcept;
  void HelpTurn(const StepIO& io, const Vehicle& v, float speed, float dt);
  void ReadRotor(const StepIO& io, Vehicle& v, float dt);
  void PushRotor(const StepIO& io, Vehicle& v, float dt);
  float HoldRotor(const StepIO& io, Vehicle& v, float most, float dt);
  float FlyRotor(const StepIO& io, Vehicle& v, float most, float dt);
  static float AntiRoll(const Vehicle& v, const WheelCollider& w) noexcept;
  static float Turbo(Vehicle& v, float dt) noexcept;
  void TuneWheels(const StepIO& io, const Vehicle& v, float torque, float dt);

  // newtoon_world_islands.hpp
  void SolveIslandsHybrid(std::vector<Rigidbody>& rb);
  void BuildSolverIslands(size_t dynCount);
  uint32_t IslandOf(uint32_t sa, uint32_t sb) noexcept;
  void SortContactsByIsland();
  void SortJointsByIsland();
  void SolveSmallIslands();
  void SolveLargeIslands(size_t solverCount, StepTimer& timer);
  void UpdateIslandsAndSleep(const StepIO& io);
  void UniteForSleep(const StepIO& io, Entity a, Entity b);
  void KeepAwake(Entity e) noexcept;
  void UpdateSleepTimers(const StepIO& io);
  void ApplyIslandSleep(const StepIO& io);

  PhysicsBodyStorage solverStorage_;
  uint32_t firstDynamicSlot_ = 1;
  ConstraintColorGraph colorGraph_;
  std::vector<ContactSimdBatch4> colorBatches_[ConstraintColorGraph::kMaxColors - 1];

  PhysicsActivityRegistry activity_;
  std::vector<uint8_t> regMask_;
  std::vector<uint32_t> prepStamp_;
  uint32_t prepEpoch_ = 0;
  bool registryReady_ = false;

  std::vector<Entity> activeIndices_, prepList_, prepChanged_, strays_;
  std::vector<size_t> scanActOff_, scanPrepOff_, prepOff_, broadOff_, broadCount_;
  std::vector<uint8_t> prepChangedFlags_;
  std::vector<uint8_t> bodyFlags_, wasActive_;
  std::vector<uint64_t> shapeHashes_;
  uint32_t stepCounter_ = 0;
  int stepScale_ = 1;
  int slowHold_ = 0;
  float stepCostMs_ = 0.f;   // media movel do custo de um Step (ms), para keepRealTime
  size_t kinematicCount_ = 0;

  std::vector<uint32_t> solverSlot_, solverStamp_;
  std::vector<uint32_t> entityToActive_, activeMapStamp_;
  uint32_t frameStamp_ = 0;

  std::vector<Shape> cache_;
  std::vector<AABB> boxes_;
  std::vector<char> valid_;
  BVH4 staticBvh_, dynamicBvh_, kinematicBvh_;
  std::vector<Entity> staticEntities_, dynamicEntities_, kinematicEntities_;
  std::vector<Entity> staticChanged_, dynamicChanged_, kinematicChanged_;
  size_t bvhBodyCount_ = 0, dynRefitSteps_ = 0, kinRefitSteps_ = 0;
  bool staticBuilt_ = false;

  std::vector<std::pair<Entity, Entity>> broadLinear_;
  std::vector<BroadOverflowEntry> broadOverflow_;
  size_t broadChunkCap_ = 256;
  std::vector<std::pair<Entity, Entity>> pairs_;
  std::vector<NarrowResult> narrowResults_;
  std::vector<Contact> contacts_;
  std::vector<PairEntry> curPairs_, prevPairs_;
  // Contatos entre corpos parados: ninguem os testa, entao ficam aqui (sem Exit) ate um deles acordar ou mudar.
  std::vector<PairEntry> restPairs_;
  std::vector<uint8_t> hasRestPair_, tested_;
  bool recheckRest_ = false;
  std::vector<WarmEntry> warmCache_, nextWarmCache_;
  std::vector<WarmPoint> warmPts_, nextWarmPts_;
  std::vector<size_t> consPairs_, consContacts_;

  DisjointSet sleepSets_, solverSets_;
  std::vector<uint8_t> islandAwake_, islandSeen_, islandKeep_;

  std::vector<PhysicsIsland> solverIslands_;
  std::vector<uint32_t> solverIslId_, solverIslCursor_, contactIslId_, islandContactOrder_;
  std::vector<uint32_t> smallIslands_, largeIslandContacts_;
  std::vector<Entity> lodFilteredActive_;
  uint32_t lodTick_ = 0, lodStep_ = 0;

  SlotPool<Vehicle> vehicles_;
  std::vector<VehicleSolver::Wheel> vehicleWheels_;   // rodas do veiculo em conta
  struct WheelImpulse { Vec3 contact, side; };   // o lateral age mais alto que o contato (Vehicle::rollInfluence)
  std::vector<WheelImpulse> wheelImpulses_;
  std::vector<Vec3> surfacePush_;                // impulso de cada asa do veiculo em conta

  SlotPool<JointSlot> joints_;
  std::vector<Entity> jointWake_, jointBodies_;   // corpos a acordar; corpos com junta neste passo
  std::vector<uint32_t> jointBodyIndex_;          // por corpo: posicao em jointBodies_ + 1 (0 = sem junta)
  DisjointSet jointSets_;
  std::vector<uint8_t> jointGroupAwake_;
  std::vector<float> jointGroupDist2_;
  std::vector<uint64_t> jointPairs_;              // pares ligados que nao colidem, em ordem
  bool jointPairsDirty_ = false;
  std::vector<JointSolve> activeJoints_;
  std::vector<uint32_t> jointIslId_, islandJointOrder_, largeIslandJoints_;

  std::vector<Pose> prevPoses_;
  EventRingBuffer events_;
  std::string lastError_, simError_;
  float acc_ = 0.f;
  std::vector<Vec3> collisionFocus_;
  size_t badColliders_ = 0;                          // medida com NaN ou infinito, contado quando as BVHs sao refeitas
};

}  // namespace Newtoon

#include "newtoon_world_query.hpp"
#include "newtoon_world_cast.hpp"
#include "newtoon_world_prepare.hpp"
#include "newtoon_world_contacts.hpp"
#include "newtoon_world_joints.hpp"
#include "newtoon_world_vehicles.hpp"
#include "newtoon_world_drive.hpp"
#include "newtoon_world_handling.hpp"
#include "newtoon_world_kinematic.hpp"
#include "newtoon_world_solver.hpp"
#include "newtoon_world_islands.hpp"
#include "newtoon_world_step.hpp"
#include "newtoon_world_events.hpp"
