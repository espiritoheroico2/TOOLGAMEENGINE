// Newtoon Physics - Modulo 2D dedicado (sem custo de eixo Z, quaternion ou tensor 3x3).
// - Broad-phase 2D por Sweep-and-Prune no eixo X (O(N log N), sem alocacoes por quadro)
// - Narrow-phase 2D (Circulo-Circulo, Circulo-OBB, OBB-OBB SAT com apenas 4 eixos)
// - Solver de impulsos sequenciais 2D com Warm Starting, sono, eventos e Render Interpolation.
#pragma once
#include "newtoon_jobs.hpp"
#include "newtoon_types.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace Newtoon {

enum class ShapeType2D : uint8_t { Box, Circle };

struct Transform2D {
  Vec2 position{0.f, 0.f};
  float rotation = 0.f; // radianos
  Vec2 scale{1.f, 1.f};
};

struct AABB2D {
  Vec2 min{0.f, 0.f};
  Vec2 max{0.f, 0.f};
};

struct RaycastHit2D {
  bool hit = false;
  Vec2 point{0.f, 0.f};
  Vec2 normal{0.f, 0.f};
  float distance = 0.f;
  Entity entity = kNoEntity;
  bool inside = false;   // CircleCast e BoxCast: ja comecou dentro do corpo
};

struct CollisionEvent2D {
  Entity entityA = kNoEntity, entityB = kNoEntity;
  Vec2 contactPoint{0.f, 0.f};
  Vec2 contactNormal{0.f, 0.f};
  float impactForce = 0.f;
  CollisionType type = CollisionType::Enter;
  bool trigger = false;
};

struct alignas(64) Rigidbody2D {
  float mass = 1.f;
  float inverseMass = 1.f;
  float inverseInertia = 1.f; // escalar em 2D (substitui o tensor 3x3)
  Vec2 velocity{0.f, 0.f};
  float angularVelocity = 0.f;
  Vec2 forceAccumulator{0.f, 0.f};
  float torqueAccumulator = 0.f;

  float linearDamping = 0.02f;
  float angularDamping = 0.05f;
  float gravityScale = 1.f;
  Vec2 gravity{0.f, -9.81f};

  float sleepThreshold = 0.05f;
  float sleepTimer = 0.f;
  Vec2 groundNormal{0.f, 1.f};

  bool isKinematic = false;
  bool useGravity = true;
  bool overrideGravity = false;
  bool freezeRotation = false;
  bool isSleeping = false;
  bool grounded = false;
  uint8_t lockedAxes = 0;   // kLockPositionX, kLockPositionY e kLockRotationZ; os outros bits nao tem efeito no 2D

  bool RotationLocked() const noexcept { return freezeRotation || (lockedAxes & kLockRotationZ) != 0; }
  bool IsStatic() const noexcept { return !isKinematic && inverseMass <= 0.f; }
  bool IsDynamic() const noexcept { return !isKinematic && inverseMass > 0.f; }
  // Inercia inversa que os contatos usam: corpo parado, plataforma movel e rotacao travada nao recebem giro (como
  // InvInertiaWorldSym no mundo 3D).
  float SolverInverseInertia() const noexcept { return !IsDynamic() || RotationLocked() ? 0.f : inverseInertia; }
  // Como Rigidbody::Restrain: tira a velocidade dos eixos travados antes de mover o corpo.
  void Restrain() noexcept {
    if (!IsDynamic()) return;
    if (lockedAxes & kLockPositionX) velocity.x = 0.f;
    if (lockedAxes & kLockPositionY) velocity.y = 0.f;
    if (RotationLocked()) angularVelocity = 0.f;
  }

  void SetMass(float m) noexcept {
    if (!(m > 0.f) || !std::isfinite(m)) m = 0.f;   // como no 3D: massa NaN ou infinita vira corpo estatico
    mass = m;
    inverseMass = (m <= 0.f || isKinematic) ? 0.f : 1.f / m;
  }

  void WakeUp() noexcept { isSleeping = false; sleepTimer = 0.f; }

  void AddForce(const Vec2& f) noexcept {
    if (!IsDynamic() || !f.IsFinite()) return;
    forceAccumulator += f;
    WakeUp();
  }

  void AddTorque(float t) noexcept {
    if (!IsDynamic() || !std::isfinite(t)) return;
    torqueAccumulator += t;
    WakeUp();
  }

  void AddImpulse(const Vec2& j) noexcept {
    if (!IsDynamic() || !j.IsFinite()) return;
    velocity += j * inverseMass;
    WakeUp();
  }
};

struct Collider2D {
  ShapeType2D type = ShapeType2D::Box;
  uint16_t materialId = 0;
  Vec2 halfExtents{0.5f, 0.5f};
  float radius = 0.5f;
  Vec2 offset{0.f, 0.f};
  bool isTrigger = false;
  uint32_t layer = 0;      // camada (0..31) para o layerMask do raycast
  bool enabled = true;     // false = nao colide nem aparece nos raios
};

inline void SetMassFromShape2D(Rigidbody2D& rb, const Collider2D& c, float mass) {
  rb.SetMass(mass);
  if (rb.mass <= 0.f) { rb.inverseInertia = 0.f; return; }
  if (c.type == ShapeType2D::Circle) {
    const float r = std::max(c.radius, 1e-4f);
    const float inertia = 0.5f * mass * r * r;
    rb.inverseInertia = 1.f / inertia;
    return;
  }
  const float w = std::max(c.halfExtents.x * 2.f, 1e-4f);
  const float h = std::max(c.halfExtents.y * 2.f, 1e-4f);
  const float inertia = (mass / 12.f) * (w * w + h * h);
  rb.inverseInertia = 1.f / inertia;
}

class PhysicsWorld2D {
 public:
  Vec2 gravity{0.f, -9.81f};
  float fixedDt = 1.f / 60.f;
  int maxStepsPerFrame = 5;
  int solverIterations = 8;
  int relaxIterations = 4;   // passadas sem o empurrao, depois de mover os corpos (RelaxContacts)
  float baumgarte = 0.2f, slop = 0.005f, restitutionThreshold = 1.f;
  bool enableWarmStarting = true;
  float warmStartFactor = 0.85f;
  bool enableInterpolation = true; // desative para economizar banda de memoria com 1M+ corpos
  bool enableSoftConstraints = true; // Soft Step (Box2D v3 / TGS Soft)
  // Chamado antes de cada passo fixo com o tamanho dele. Forca continua vai aqui: pedida por quadro, ela muda com o
  // FPS. Nao mude o tamanho dos vetores dentro dele.
  std::function<void(float)> onFixedStep;
  float contactHertz = 30.f;
  float contactDampingRatio = 1.f;
  std::vector<PhysicsMaterial> materials{PhysicsMaterial{}};

  struct Stats {
    int bodies = 0, awake = 0, pairs = 0, contacts = 0, steps = 0, idleSteps = 0;
    int warmStartedContacts = 0;
    bool hitStepLimit = false;
    bool contractError = false;
    float stepMs = 0.f;
  } stats;

  const std::vector<CollisionEvent2D>& GetCollisionEvents() const { return events_; }
  void ClearEvents() { events_.clear(); }

  float Alpha() const noexcept { return fixedDt > 0.f ? std::clamp(acc_ / fixedDt, 0.f, 1.f) : 0.f; }

  void GetInterpolatedTransforms(const std::vector<Transform2D>& current, std::vector<Transform2D>& out) const {
    const size_t n = current.size();
    out.resize(n);
    const float a = Alpha();
    if (prevTransforms_.size() != n || a >= 1.f - 1e-5f) {
      out = current;
      return;
    }
    for (size_t i = 0; i < n; ++i) {
      out[i].position = Lerp(prevTransforms_[i].position, current[i].position, a);
      out[i].rotation = Rot2::LerpAngle(prevTransforms_[i].rotation, current[i].rotation, a);
      out[i].scale = current[i].scale;
    }
  }

  const std::string& LastError() const noexcept { return lastError_; }

  // Refaz as formas agora. Chame depois de mover ou desligar corpos com o mundo parado, antes de lancar raios.
  bool Rebuild(const std::vector<Transform2D>& tf, const std::vector<Rigidbody2D>& rb, const std::vector<Collider2D>& col) {
    const bool match = SizesMatch(tf.size(), rb.size(), col.size());
    Prepare(tf, col, std::min({tf.size(), rb.size(), col.size()}));
    return match;
  }

  // Avisa que algum corpo mudou de pose por fora da simulacao: os raios veem a pose nova no proximo passo,
  // mesmo com o mundo parado.
  void MarkMoved() noexcept { shapesStale_ = true; }

  // Falso quando os vetores tem tamanhos diferentes (simula o menor) ou o dt e NaN (nao simula); ver LastError().
  bool Simulate(std::vector<Transform2D>& tf, std::vector<Rigidbody2D>& rb, const std::vector<Collider2D>& col, float dt) {
    const size_t n = std::min({tf.size(), rb.size(), col.size()});
    stats = Stats{};
    stats.bodies = static_cast<int>(n);
    const bool match = SizesMatch(tf.size(), rb.size(), col.size());
    if (std::isnan(dt)) {   // ficaria no acumulador e o mundo nunca mais andaria
      stats.contractError = true;
      lastError_ = "PhysicsWorld2D::Simulate: dt invalido";
      return false;
    }
    if (enableInterpolation && prevTransforms_.size() != tf.size()) prevTransforms_ = tf;
    acc_ += std::clamp(dt, 0.f, 0.25f);
    int steps = 0;
    while (acc_ >= fixedDt && steps < maxStepsPerFrame) {
      if (enableInterpolation) prevTransforms_.assign(tf.begin(), tf.end());
      if (onFixedStep) onFixedStep(fixedDt);
      Step(tf, rb, col, n, fixedDt);
      acc_ -= fixedDt;
      ++steps;
    }
    if (steps == maxStepsPerFrame) { stats.hitStepLimit = acc_ >= fixedDt; acc_ = 0.f; }
    stats.steps = steps;
    if (steps == 0 && (shapesStale_ || cache_.size() != n)) Prepare(tf, col, n);
    return match;
  }

  // Tira o corpo do mundo sem mudar o indice dos outros. Quem dormia apoiado nele acorda.
  void DisableBody(std::vector<Rigidbody2D>& rb, std::vector<Collider2D>& col, Entity e) {
    if (e >= rb.size() || e >= col.size()) return;
    rb[e] = Rigidbody2D{};
    rb[e].SetMass(0.f);
    col[e].enabled = false;
    if (e < cache_.size()) cache_[e].enabled = false;   // os raios deixam de acertar antes do proximo passo
    for (Rigidbody2D& r : rb) if (r.IsDynamic()) r.WakeUp();
  }

  // Valor de QueryTriggerInteraction::UseGlobal: true = raios acertam gatilhos.
  bool queryTriggersByDefault = true;

  // RAYCAST 2D com BVH: a arvore de caixas e (re)construida de forma PREGUICOSA na primeira consulta depois de cada
  // passo (nao custa nada em quem nao usa raycast). Resultado igual ao da varredura O(N) (RaycastBruteForce); em
  // empate exato de distancia vence a maior entidade, como na varredura. Seguro para varias threads consultando.
  RaycastHit2D Raycast(const Vec2& origin, const Vec2& dirIn, float maxDistance, const RaycastFilter& filter) const {
    RaycastHit2D best;
    const Vec2 d = Normalized(dirIn);
    if (d.SqrMagnitude() < 0.5f) return best;
    EnsureRayBVH();
    if (rayNodes_.empty()) return best;
    float maxT = maxDistance;
    const Vec2 inv{std::fabs(d.x) > 1e-12f ? 1.f / d.x : 1e12f, std::fabs(d.y) > 1e-12f ? 1.f / d.y : 1e12f};
    int stack[64]; int sp = 0; stack[sp++] = 0;
    while (sp > 0) {
      const RayNode2D& n = rayNodes_[static_cast<size_t>(stack[--sp])];
      if (n.left >= 0) {
        // No interno: caixa x raio (slab). Descarta a subarvore se o raio nao a toca antes de maxT. A margem de
        // 1e-4 evita descartar por erro de arredondamento (a multiplicacao por 1/d difere da divisao em ~1 ulp).
        float t0 = 0.f, t1 = maxT;
        { const float a = (n.box.min.x - origin.x) * inv.x, b = (n.box.max.x - origin.x) * inv.x; t0 = std::max(t0, std::min(a, b)); t1 = std::min(t1, std::max(a, b)); }
        { const float a = (n.box.min.y - origin.y) * inv.y, b = (n.box.max.y - origin.y) * inv.y; t0 = std::max(t0, std::min(a, b)); t1 = std::min(t1, std::max(a, b)); }
        if (t0 > t1 + 1e-4f) continue;
        if (sp < 62) { stack[sp++] = n.left; stack[sp++] = n.right; }
        continue;
      }
      // Folha: vai direto ao teste exato da forma (sem repetir o teste de caixa).
      const Entity e = n.entity;
      float t = 0.f; Vec2 nrm{};
      if (!RayBody2D(e, origin, d, maxT, filter, t, nrm)) continue;
      if (best.hit && t == best.distance && e < best.entity) continue;   // empate: maior entidade (igual a varredura)
      maxT = t; best.hit = true; best.distance = t; best.entity = e; best.normal = nrm; best.point = origin + d * t;
    }
    return best;
  }
  RaycastHit2D Raycast(const Vec2& origin, const Vec2& dir, float maxDistance, Entity ignore = kNoEntity) const {
    RaycastFilter f; f.ignore = ignore;
    return Raycast(origin, dir, maxDistance, f);
  }

  // Volume que anda em linha reta ate o primeiro corpo. `distance` e o quanto o centro andou; `angle` em radianos.
  // Ja dentro de um corpo: distancia 0 e normal contra a direcao; com filter.ignoreBackface esse corpo e pulado.
  RaycastHit2D CircleCast(const Vec2& origin, float radius, const Vec2& dir, float maxDistance, const RaycastFilter& filter = {}) const;
  RaycastHit2D BoxCast(const Vec2& center, const Vec2& halfExtents, float angle, const Vec2& dir, float maxDistance,
                       const RaycastFilter& filter = {}) const;

  // Referencia O(N) (a varredura original), com o mesmo filtro. Usada nos testes para validar a BVH e medir o ganho.
  RaycastHit2D RaycastBruteForce(const Vec2& origin, const Vec2& dirIn, float maxDistance, const RaycastFilter& filter) const {
    RaycastHit2D best;
    const Vec2 d = Normalized(dirIn);
    if (d.SqrMagnitude() < 0.5f) return best;
    float maxT = maxDistance;
    for (size_t i = 0; i < cache_.size(); ++i) {
      if (!BodyPassesFilter2D(static_cast<Entity>(i), filter)) continue;
      const AABB2D& box = boxes_[i];
      // Teste rapido contra AABB 2D
      float tmin = 0.f, tmax = maxT;
      if (std::fabs(d.x) < 1e-9f) {
        if (origin.x < box.min.x || origin.x > box.max.x) continue;
      } else {
        float t1 = (box.min.x - origin.x) / d.x, t2 = (box.max.x - origin.x) / d.x;
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1); tmax = std::min(tmax, t2);
        if (tmin > tmax) continue;
      }
      if (std::fabs(d.y) < 1e-9f) {
        if (origin.y < box.min.y || origin.y > box.max.y) continue;
      } else {
        float t1 = (box.min.y - origin.y) / d.y, t2 = (box.max.y - origin.y) / d.y;
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1); tmax = std::min(tmax, t2);
        if (tmin > tmax) continue;
      }

      float t = 0.f;
      Vec2 nrm{};
      if (RayShape2D(cache_[i], origin, d, maxT, t, nrm)) {
        maxT = t;
        best.hit = true;
        best.distance = t;
        best.entity = static_cast<Entity>(i);
        best.normal = nrm;
        best.point = origin + d * t;
      }
    }
    return best;
  }

 private:
  struct Shape2D {
    Vec2 c{0.f, 0.f};
    Rot2 rot{};
    Vec2 e{0.5f, 0.5f};
    float r = 0.5f;
    bool circle = false;
    uint32_t layer = 0;      // camada do collider (layerMask das consultas)
    bool trigger = false;    // collider gatilho (QueryTriggerInteraction)
    bool enabled = true;
  };

  // Percorre a arvore pela caixa do trajeto; `test(forma, direcao, maxT)` devolve o acerto de um corpo.
  template <class Test>
  RaycastHit2D Cast2D(const Vec2& origin, const Vec2& reach, const Vec2& dir, float maxDistance, const RaycastFilter& filter,
                      Test&& test) const;

  // No da BVH 2D de raycast: folha quando left < 0 (usa `entity`); senao filhos left/right.
  struct RayNode2D { AABB2D box; int left = -1, right = -1; Entity entity = kNoEntity; };

  // Filtro por corpo: entidade ignorada, camada e gatilho.
  bool BodyPassesFilter2D(Entity e, const RaycastFilter& f) const {
    if (e >= cache_.size() || e == f.ignore) return false;
    const Shape2D& S = cache_[e];
    if (!S.enabled) return false;
    if (((f.layerMask >> (S.layer & 31u)) & 1u) == 0u) return false;
    if (S.trigger && (f.triggers == QueryTriggerInteraction::Ignore ||
                      (f.triggers == QueryTriggerInteraction::UseGlobal && !queryTriggersByDefault))) return false;
    return true;
  }
  bool RayBody2D(Entity e, const Vec2& o, const Vec2& d, float maxT, const RaycastFilter& f, float& t, Vec2& n) const {
    return BodyPassesFilter2D(e, f) && RayShape2D(cache_[e], o, d, maxT, t, n);
  }

  // Constroi (se estiver desatualizada) a BVH 2D de caixas: divisao pela mediana no eixo maior (nth_element).
  void EnsureRayBVH() const {
    if (!rayDirty_.load(std::memory_order_acquire)) return;
    std::lock_guard<std::mutex> lock(rayMutex_);
    if (!rayDirty_.load(std::memory_order_relaxed)) return;
    rayNodes_.clear();
    rayIds_.resize(boxes_.size());
    for (size_t i = 0; i < rayIds_.size(); ++i) rayIds_[i] = static_cast<Entity>(i);
    if (!rayIds_.empty()) BuildRayRange(0, rayIds_.size());
    rayDirty_.store(false, std::memory_order_release);
  }
  int BuildRayRange(size_t b, size_t e) const {
    const int idx = static_cast<int>(rayNodes_.size()); rayNodes_.emplace_back();
    AABB2D bb = boxes_[rayIds_[b]];
    for (size_t i = b + 1; i < e; ++i) {
      const AABB2D& x = boxes_[rayIds_[i]];
      bb.min = {std::min(bb.min.x, x.min.x), std::min(bb.min.y, x.min.y)};
      bb.max = {std::max(bb.max.x, x.max.x), std::max(bb.max.y, x.max.y)};
    }
    rayNodes_[static_cast<size_t>(idx)].box = bb;
    if (e - b == 1) { rayNodes_[static_cast<size_t>(idx)].entity = rayIds_[b]; return idx; }
    const bool axisX = (bb.max.x - bb.min.x) >= (bb.max.y - bb.min.y);
    const size_t mid = (b + e) / 2;
    std::nth_element(rayIds_.begin() + static_cast<long>(b), rayIds_.begin() + static_cast<long>(mid), rayIds_.begin() + static_cast<long>(e), [&](Entity p, Entity q) {
      const AABB2D &u = boxes_[p], &v = boxes_[q];
      return axisX ? (u.min.x + u.max.x < v.min.x + v.max.x) : (u.min.y + u.max.y < v.min.y + v.max.y);
    });
    const int l = BuildRayRange(b, mid), r = BuildRayRange(mid, e);
    rayNodes_[static_cast<size_t>(idx)].left = l; rayNodes_[static_cast<size_t>(idx)].right = r;
    return idx;
  }

  struct Pt2D { Vec2 p, n; float depth = 0.f; };

  struct Contact2D {
    Entity a = 0, b = 0;
    Vec2 p, n, t;
    Vec2 ra, rb;
    float depth = 0.f, e = 0.f, mu = 0.f;
    float normalMass = 0.f, tangentMass = 0.f, impulseSoftScale = 0.f;
    float hardMass = 0.f;   // massa sem a parte macia, usada em RelaxContacts
    float bias = 0.f;       // velocidade que tira a sobreposicao: sai em RelaxContacts
    float bounce = 0.f;     // quique do material: fica
    float jn = 0.f, jt = 0.f;
  };

  struct PairInfo2D {
    Entity a = 0, b = 0;
    Vec2 p, n;
    float impulse = 0.f;
    bool trigger = false;
  };

  struct WarmPoint2D { Vec2 p, n; float jn = 0.f, jt = 0.f; };
  struct WarmManifold2D { WarmPoint2D pts[2]; uint8_t count = 0; };
  struct PairEntry2D { uint64_t key = 0; PairInfo2D info; };
  struct WarmEntry2D { uint64_t key = 0; WarmManifold2D manifold; };

  bool SizesMatch(size_t tf, size_t rb, size_t col) {
    lastError_.clear();
    if (tf == rb && tf == col) return true;
    stats.contractError = true;
    lastError_ = "PhysicsWorld2D: tamanhos divergentes entre Transform2D, Rigidbody2D e Collider2D";
    return false;
  }

  void Prepare(const std::vector<Transform2D>& tf, const std::vector<Collider2D>& col, size_t n) {
    cache_.resize(n);
    boxes_.resize(n);
    shapesStale_ = false;
    rayDirty_.store(true, std::memory_order_release);   // as caixas mudam: a BVH de raycast sera refeita na proxima consulta
    for (size_t i = 0; i < n; ++i) {
      Shape2D& s = cache_[i];
      s.layer = col[i].layer; s.trigger = col[i].isTrigger; s.enabled = col[i].enabled;
      s.rot = Rot2::FromAngle(tf[i].rotation);
      const Vec2 off{col[i].offset.x * tf[i].scale.x, col[i].offset.y * tf[i].scale.y};
      s.c = tf[i].position + s.rot.Rotate(off);
      s.circle = (col[i].type == ShapeType2D::Circle);
      if (s.circle) {
        s.r = col[i].radius * std::max(std::fabs(tf[i].scale.x), std::fabs(tf[i].scale.y));
        boxes_[i] = {{s.c.x - s.r, s.c.y - s.r}, {s.c.x + s.r, s.c.y + s.r}};
      } else {
        s.e = {std::fabs(col[i].halfExtents.x * tf[i].scale.x), std::fabs(col[i].halfExtents.y * tf[i].scale.y)};
        const float ex = std::fabs(s.rot.c) * s.e.x + std::fabs(s.rot.s) * s.e.y;
        const float ey = std::fabs(s.rot.s) * s.e.x + std::fabs(s.rot.c) * s.e.y;
        boxes_[i] = {{s.c.x - ex, s.c.y - ey}, {s.c.x + ex, s.c.y + ey}};
      }
    }
  }

  // Um passo. A ordem e fixa: velocidades, formas, pares, contatos, solver, posicoes, sono e eventos.
  void Step(std::vector<Transform2D>& tf, std::vector<Rigidbody2D>& rb, const std::vector<Collider2D>& col, size_t n, float dt) {
    auto t0 = std::chrono::steady_clock::now();
    activeIndices_.clear();
    for (size_t i = 0; i < n; ++i) {
      if (IsActive(rb[i])) activeIndices_.push_back(static_cast<Entity>(i));
    }
    if (activeIndices_.empty()) {
      if (shapesStale_ || cache_.size() != n) Prepare(tf, col, n);   // sem isto os raios nao veem um mundo so de paredes
      curPairs_.clear();
      EmitPairEvents(col, n);   // nada testado: so sai quem deixou de existir
      prevPairs_.swap(curPairs_);
      ++stats.idleSteps;
      TrimEvents();
      return;
    }
    IntegrateVelocities(rb, dt);
    Prepare(tf, col, n);
    FindPairs(rb, n);
    CollectContacts(rb, col);
    if (contacts_.empty()) {
      warmCache_.clear();
    } else {
      for (Contact2D& c : contacts_) {
        PrepareContact(c, tf, rb, dt);
        if (enableWarmStarting && !warmCache_.empty()) WarmStart(c, rb);
      }
      SolveContacts(rb);
    }
    IntegratePositions(tf, rb, dt);
    if (!contacts_.empty()) {
      RelaxContacts(rb);
      StoreImpulses();
    }
    UpdateSleep(rb, dt);
    EmitPairEvents(col, n);
    prevPairs_.swap(curPairs_);
    TrimEvents();
    stats.stepMs += std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
  }

  static bool IsActive(const Rigidbody2D& r) { return r.isKinematic || (r.IsDynamic() && !r.isSleeping); }

  void IntegrateVelocities(std::vector<Rigidbody2D>& rb, float dt) {
    JobSystem::Get().ParallelFor(activeIndices_.size(), 512, [&](size_t b, size_t e) {
      for (size_t idx = b; idx < e; ++idx) {
        const Entity i = activeIndices_[idx];
        Rigidbody2D& r = rb[i];
        r.grounded = false;
        if (!r.IsDynamic()) { r.forceAccumulator = {}; r.torqueAccumulator = 0.f; continue; }
        const Vec2 g = r.overrideGravity ? r.gravity : gravity;
        if (r.useGravity) r.velocity += g * (r.gravityScale * dt);
        r.velocity += r.forceAccumulator * (r.inverseMass * dt);
        r.angularVelocity += r.torqueAccumulator * (r.SolverInverseInertia() * dt);
        r.forceAccumulator = {}; r.torqueAccumulator = 0.f;
        r.velocity *= 1.f / (1.f + r.linearDamping * dt);
        r.angularVelocity *= 1.f / (1.f + r.angularDamping * dt);
        r.Restrain();
      }
    });
  }

  // Pares proximos: Sweep-and-Prune no eixo X.
  void FindPairs(const std::vector<Rigidbody2D>& rb, size_t n) {
    sorted_.resize(n);
    for (size_t i = 0; i < n; ++i) sorted_[i] = static_cast<Entity>(i);
    std::sort(sorted_.begin(), sorted_.end(), [&](Entity a, Entity b) { return boxes_[a].min.x < boxes_[b].min.x; });

    // Maior largura em X entre todos os corpos: limita a varredura para tras (corpos a esquerda).
    float maxWidthX = 0.f;
    for (size_t i = 0; i < n; ++i) maxWidthX = std::max(maxWidthX, boxes_[i].max.x - boxes_[i].min.x);

    // So corpos ativos sao origem da varredura. Corpos parados entram apenas como alvo. Cada par e achado
    // uma unica vez: ativo x ativo sai da varredura do que esta mais a esquerda; ativo x parado sai da
    // varredura do ativo (para frente ou para tras). Isso evita comparar parado com parado (O(N x coluna)).
    pairs_.clear();
    for (size_t i = 0; i < n; ++i) {
      const Entity a = sorted_[i];
      if (!IsActive(rb[a]) || !cache_[a].enabled) continue;
      const AABB2D& ba = boxes_[a];
      // Para frente: corpos a direita que se sobrepoem em X (ativos e parados).
      for (size_t j = i + 1; j < n; ++j) {
        const Entity b = sorted_[j];
        const AABB2D& bb = boxes_[b];
        if (bb.min.x > ba.max.x) break; // Sweep-and-Prune early-out!
        if (ba.max.y < bb.min.y || bb.max.y < ba.min.y || !cache_[b].enabled) continue;
        pairs_.push_back(a < b ? std::make_pair(a, b) : std::make_pair(b, a));
      }
      // Para tras: so corpos parados (os ativos a esquerda ja foram achados pela varredura deles).
      for (size_t j = i; j-- > 0;) {
        const Entity b = sorted_[j];
        const AABB2D& bb = boxes_[b];
        if (bb.min.x < ba.min.x - maxWidthX) break; // nenhum corpo mais a esquerda alcanca ba
        if (IsActive(rb[b]) || bb.max.x < ba.min.x || !cache_[b].enabled) continue;
        if (ba.max.y < bb.min.y || bb.max.y < ba.min.y) continue;
        pairs_.push_back(a < b ? std::make_pair(a, b) : std::make_pair(b, a));
      }
    }
    stats.pairs += static_cast<int>(pairs_.size());
  }

  // Colisao exata de cada par; acorda quem foi tocado por um corpo ativo.
  void CollectContacts(std::vector<Rigidbody2D>& rb, const std::vector<Collider2D>& col) {
    contacts_.clear();
    curPairs_.clear();
    curPairs_.reserve(pairs_.size());
    std::vector<Pt2D> pts;
    pts.reserve(4);
    for (const auto& pr : pairs_) {
      pts.clear();
      if (!Collide2D(cache_[pr.first], cache_[pr.second], pts) || pts.empty()) continue;
      const Entity a = pr.first, b = pr.second;
      const bool trig = col[a].isTrigger || col[b].isTrigger;
      PairInfo2D info{a, b, pts[0].p, pts[0].n, 0.f, trig};
      if (!trig) {
        const PhysicsMaterial& ma = Mat(col[a].materialId);
        const PhysicsMaterial& mb = Mat(col[b].materialId);
        const float mu = Combine(ma.frictionCombine, ma.friction, mb.friction);
        const float bounce = Combine(ma.bounceCombine, ma.bounciness, mb.bounciness);
        for (const auto& pt : pts) {
          Contact2D c{};
          c.a = a; c.b = b; c.p = pt.p; c.n = pt.n; c.depth = pt.depth; c.e = bounce; c.mu = mu;
          contacts_.push_back(c);
        }
        if (rb[a].isSleeping && IsActive(rb[b])) rb[a].WakeUp();
        if (rb[b].isSleeping && IsActive(rb[a])) rb[b].WakeUp();
        if (pts[0].n.y > 0.7f) { rb[b].grounded = true; rb[b].groundNormal = pts[0].n; }
        if (pts[0].n.y < -0.7f) { rb[a].grounded = true; rb[a].groundNormal = -pts[0].n; }
      }
      curPairs_.push_back({Key(a, b), info});
    }
    std::sort(curPairs_.begin(), curPairs_.end(), [](const PairEntry2D& x, const PairEntry2D& y) { return x.key < y.key; });
    stats.contacts += static_cast<int>(contacts_.size());
  }

  void PrepareContact(Contact2D& c, const std::vector<Transform2D>& tf, const std::vector<Rigidbody2D>& rb, float dt) const {
    const Rigidbody2D& A = rb[c.a];
    const Rigidbody2D& B = rb[c.b];
    c.ra = c.p - tf[c.a].position;
    c.rb = c.p - tf[c.b].position;
    const float rna = Cross(c.ra, c.n);
    const float rnb = Cross(c.rb, c.n);
    const float kn = A.inverseMass + B.inverseMass + rna * rna * A.SolverInverseInertia() + rnb * rnb * B.SolverInverseInertia();
    c.normalMass = c.hardMass = kn > 1e-9f ? 1.f / kn : 0.f;
    c.t = Perp(c.n);
    const float rta = Cross(c.ra, c.t);
    const float rtb = Cross(c.rb, c.t);
    const float kt = A.inverseMass + B.inverseMass + rta * rta * A.SolverInverseInertia() + rtb * rtb * B.SolverInverseInertia();
    c.tangentMass = kt > 1e-9f ? 1.f / kt : 0.f;

    const Vec2 vrel = (B.velocity + Cross(B.angularVelocity, c.rb)) - (A.velocity + Cross(A.angularVelocity, c.ra));
    const float vn = Dot(vrel, c.n);
    const float pen = std::max(c.depth - slop, 0.f);
    if (enableSoftConstraints) {
      const float omega = 2.f * 3.14159265f * contactHertz;
      const float a1 = 2.f * contactDampingRatio + omega * dt;
      const float a2 = dt * omega * a1;
      c.normalMass *= a2 / (1.f + a2);
      c.impulseSoftScale = 1.f / (1.f + a2);
      c.bias = std::min(4.f, (omega / a1) * pen);
    } else {
      c.impulseSoftScale = 0.f;
      c.bias = std::min(4.f, baumgarte / dt * pen);
    }
    if (vn < -restitutionThreshold) c.bounce = -c.e * vn;
  }

  // Reaplica o impulso do passo anterior do mesmo ponto (busca binaria no cache ordenado).
  void WarmStart(Contact2D& c, std::vector<Rigidbody2D>& rb) {
    const uint64_t k = Key(c.a, c.b);
    const auto it = std::lower_bound(warmCache_.begin(), warmCache_.end(), k, [](const WarmEntry2D& e, uint64_t key) { return e.key < key; });
    if (it != warmCache_.end() && it->key == k) {
      const WarmManifold2D& wm = it->manifold;
      for (uint8_t m = 0; m < wm.count; ++m) {
        if ((c.p - wm.pts[m].p).SqrMagnitude() < 0.04f && Dot(c.n, wm.pts[m].n) > 0.9f) {
          c.jn = wm.pts[m].jn * warmStartFactor;
          c.jt = wm.pts[m].jt * warmStartFactor;
          const Vec2 P = c.n * c.jn + c.t * c.jt;
          if (rb[c.a].IsDynamic()) { rb[c.a].velocity -= P * rb[c.a].inverseMass; rb[c.a].angularVelocity -= Cross(c.ra, P) * rb[c.a].SolverInverseInertia(); }
          if (rb[c.b].IsDynamic()) { rb[c.b].velocity += P * rb[c.b].inverseMass; rb[c.b].angularVelocity += Cross(c.rb, P) * rb[c.b].SolverInverseInertia(); }
          ++stats.warmStartedContacts;
          break;
        }
      }
    }
  }

  void SolveContacts(std::vector<Rigidbody2D>& rb) { IterateContacts(rb, solverIterations, true); }
  // Depois de mover os corpos: tira da velocidade o empurrao que desfez a sobreposicao (o "relax" do Soft Step).
  // Sem isto quem pousa ganha ate alguns m/s para cima, quica e perde o chao por varios passos.
  void RelaxContacts(std::vector<Rigidbody2D>& rb) { IterateContacts(rb, relaxIterations, false); }

  void IterateContacts(std::vector<Rigidbody2D>& rb, int iterations, bool push) {
    for (int it = 0; it < iterations; ++it) {
      for (auto& c : contacts_) {
        Rigidbody2D& A = rb[c.a];
        Rigidbody2D& B = rb[c.b];
        const bool dynA = A.IsDynamic(), dynB = B.IsDynamic();
        auto apply = [&](const Vec2& P) {
          if (dynA) { A.velocity -= P * A.inverseMass; A.angularVelocity -= Cross(c.ra, P) * A.SolverInverseInertia(); }
          if (dynB) { B.velocity += P * B.inverseMass; B.angularVelocity += Cross(c.rb, P) * B.SolverInverseInertia(); }
        };
        {
          const Vec2 vrel = (B.velocity + Cross(B.angularVelocity, c.rb)) - (A.velocity + Cross(A.angularVelocity, c.ra));
          const float vn = Dot(vrel, c.n);
          const float dj = push ? c.normalMass * (c.bounce + c.bias - vn) - c.impulseSoftScale * c.jn : c.hardMass * (c.bounce - vn);
          const float old = c.jn;
          c.jn = std::max(0.f, old + dj);
          apply(c.n * (c.jn - old));
        }
        {
          const Vec2 vrel = (B.velocity + Cross(B.angularVelocity, c.rb)) - (A.velocity + Cross(A.angularVelocity, c.ra));
          float dj = -c.tangentMass * Dot(vrel, c.t);
          const float maxF = c.mu * c.jn;
          const float old = c.jt;
          c.jt = std::clamp(old + dj, -maxF, maxF);
          apply(c.t * (c.jt - old));
        }
      }
    }
  }

  // Guarda os impulsos para os eventos e para o proximo passo.
  void StoreImpulses() {
    nextWarmCache_.clear();
    nextWarmCache_.reserve(curPairs_.size());
    size_t pCursor = 0;
    for (const auto& c : contacts_) {
      const uint64_t k = Key(c.a, c.b);
      while (pCursor < curPairs_.size() && curPairs_[pCursor].key < k) ++pCursor;
      if (pCursor < curPairs_.size() && curPairs_[pCursor].key == k) curPairs_[pCursor].info.impulse += c.jn;
      else {
        auto it = std::lower_bound(curPairs_.begin(), curPairs_.end(), k, [](const PairEntry2D& e, uint64_t key) { return e.key < key; });
        if (it != curPairs_.end() && it->key == k) it->info.impulse += c.jn;
      }
      if (enableWarmStarting && c.jn > 1e-6f) {
        if (nextWarmCache_.empty() || nextWarmCache_.back().key != k) {
          nextWarmCache_.push_back({k, {}});
        }
        auto& wm = nextWarmCache_.back().manifold;
        if (wm.count < 2) wm.pts[wm.count++] = {c.p, c.n, c.jn, c.jt};
      }
    }
    std::sort(nextWarmCache_.begin(), nextWarmCache_.end(), [](const WarmEntry2D& x, const WarmEntry2D& y) { return x.key < y.key; });
    warmCache_.swap(nextWarmCache_);
  }

  void IntegratePositions(std::vector<Transform2D>& tf, std::vector<Rigidbody2D>& rb, float dt) const {
    JobSystem::Get().ParallelFor(activeIndices_.size(), 512, [&](size_t b, size_t e) {
      for (size_t idx = b; idx < e; ++idx) {
        const Entity i = activeIndices_[idx];
        Rigidbody2D& r = rb[i];
        if (r.IsStatic() || (r.isSleeping && !r.isKinematic)) continue;
        r.Restrain();   // o contato usa a massa inteira do corpo
        tf[i].position += r.velocity * dt;
        tf[i].rotation += r.angularVelocity * dt;
      }
    });
  }

  void UpdateSleep(std::vector<Rigidbody2D>& rb, float dt) {
    for (size_t idx = 0; idx < activeIndices_.size(); ++idx) {
      const Entity i = activeIndices_[idx];
      Rigidbody2D& r = rb[i];
      if (!r.IsDynamic() || r.isSleeping) { if (!r.isSleeping) ++stats.awake; continue; }
      if (r.velocity.Magnitude() < r.sleepThreshold && std::fabs(r.angularVelocity) < r.sleepThreshold) {
        r.sleepTimer += dt;
        if (r.sleepTimer > 0.5f) { r.isSleeping = true; r.velocity = {}; r.angularVelocity = 0.f; }
      } else {
        r.sleepTimer = 0.f;
      }
      if (!r.isSleeping) ++stats.awake;
    }
  }

  // Par que o passo nao testou (os dois parados) e continua encostado.
  bool Resting(const std::vector<Collider2D>& col, size_t n, const PairInfo2D& p) const {
    if (p.a >= n || p.b >= n || p.a >= boxes_.size() || p.b >= boxes_.size() || tested_[p.a] || tested_[p.b]) return false;
    if (!col[p.a].enabled || !col[p.b].enabled) return false;
    constexpr float kNear = 0.05f;
    const AABB2D &x = boxes_[p.a], &y = boxes_[p.b];
    return x.min.x <= y.max.x + kNear && y.min.x <= x.max.x + kNear && x.min.y <= y.max.y + kNear && y.min.y <= x.max.y + kNear;
  }

  // Compara os pares deste passo com os do anterior (as duas listas estao ordenadas). Exit = separacao: o par em
  // repouso segue na lista, sem evento.
  void EmitPairEvents(const std::vector<Collider2D>& col, size_t n) {
    tested_.assign(n, 0);
    for (Entity e : activeIndices_) tested_[e] = 1;
    carried_.clear();
    auto leave = [&](const PairEntry2D& gone) {
      if (Resting(col, n, gone.info)) carried_.push_back(gone);
      else events_.push_back({gone.info.a, gone.info.b, {}, {}, 0.f, CollisionType::Exit, gone.info.trigger});
    };
    size_t i = 0, j = 0;
    while (i < curPairs_.size() && j < prevPairs_.size()) {
      if (curPairs_[i].key < prevPairs_[j].key) {
        const auto& p = curPairs_[i++].info;
        events_.push_back({p.a, p.b, p.p, p.n, p.impulse, CollisionType::Enter, p.trigger});
      } else if (prevPairs_[j].key < curPairs_[i].key) {
        leave(prevPairs_[j++]);
      } else {
        const auto& p = curPairs_[i++].info;
        ++j;
        events_.push_back({p.a, p.b, p.p, p.n, p.impulse, CollisionType::Stay, p.trigger});
      }
    }
    while (i < curPairs_.size()) {
      const auto& p = curPairs_[i++].info;
      events_.push_back({p.a, p.b, p.p, p.n, p.impulse, CollisionType::Enter, p.trigger});
    }
    while (j < prevPairs_.size()) leave(prevPairs_[j++]);
    const auto middle = static_cast<std::ptrdiff_t>(curPairs_.size());
    curPairs_.insert(curPairs_.end(), carried_.begin(), carried_.end());
    std::inplace_merge(curPairs_.begin(), curPairs_.begin() + middle, curPairs_.end(),
                       [](const PairEntry2D& x, const PairEntry2D& y) { return x.key < y.key; });
  }

  static uint64_t Key(Entity a, Entity b) { if (a > b) std::swap(a, b); return (static_cast<uint64_t>(a) << 32) | b; }
  const PhysicsMaterial& Mat(uint16_t id) const { return materials[id < materials.size() ? id : 0]; }
  void TrimEvents() { if (events_.size() > 20000) events_.erase(events_.begin(), events_.begin() + 10000); }

  static bool Collide2D(const Shape2D& A, const Shape2D& B, std::vector<Pt2D>& out) {
    if (A.circle && B.circle) return CircleCircle(A, B, out);
    if (A.circle) return CircleBox(A, B, out);
    if (B.circle) {
      const size_t first = out.size();
      if (!CircleBox(B, A, out)) return false;
      for (size_t i = first; i < out.size(); ++i) out[i].n = -out[i].n;
      return true;
    }
    return BoxBox2D(A, B, out);
  }

  static bool CircleCircle(const Shape2D& A, const Shape2D& B, std::vector<Pt2D>& out) {
    const Vec2 d = B.c - A.c;
    const float rr = A.r + B.r;
    const float d2 = d.SqrMagnitude();
    if (d2 >= rr * rr) return false;
    const float dist = std::sqrt(d2);
    const Vec2 n = dist > 1e-6f ? d * (1.f / dist) : Vec2{0.f, 1.f};
    out.push_back({A.c + n * (A.r - (rr - dist) * 0.5f), n, rr - dist});
    return true;
  }

  static bool CircleBox(const Shape2D& C, const Shape2D& X, std::vector<Pt2D>& out) {
    const Vec2 p = X.rot.InvRotate(C.c - X.c);
    Vec2 q{std::clamp(p.x, -X.e.x, X.e.x), std::clamp(p.y, -X.e.y, X.e.y)};
    Vec2 nLocal{};
    float depth = 0.f;
    const Vec2 d = p - q;
    const float d2 = d.SqrMagnitude();
    if (d2 > 1e-12f) {
      const float dist = std::sqrt(d2);
      if (dist >= C.r) return false;
      nLocal = d * (1.f / dist);
      depth = C.r - dist;
    } else {
      const float dx = X.e.x - std::fabs(p.x), dy = X.e.y - std::fabs(p.y);
      if (dx <= dy) { nLocal = {p.x >= 0.f ? 1.f : -1.f, 0.f}; q.x = nLocal.x * X.e.x; depth = C.r + dx; }
      else { nLocal = {0.f, p.y >= 0.f ? 1.f : -1.f}; q.y = nLocal.y * X.e.y; depth = C.r + dy; }
    }
    out.push_back({X.c + X.rot.Rotate(q), -X.rot.Rotate(nLocal), depth});
    return true;
  }

  // SAT 2D: apenas 4 eixos (2 de A + 2 de B) ao inves de 15 eixos no 3D.
  static bool BoxBox2D(const Shape2D& A, const Shape2D& B, std::vector<Pt2D>& out) {
    const Vec2 Aax[2] = {{A.rot.c, A.rot.s}, {-A.rot.s, A.rot.c}};
    const Vec2 Bax[2] = {{B.rot.c, B.rot.s}, {-B.rot.s, B.rot.c}};
    const Vec2 T = B.c - A.c;
    float best = 1e30f;
    Vec2 bn{0.f, 1.f};
    auto test = [&](const Vec2& L) {
      const float ra = A.e.x * std::fabs(Dot(Aax[0], L)) + A.e.y * std::fabs(Dot(Aax[1], L));
      const float rb = B.e.x * std::fabs(Dot(Bax[0], L)) + B.e.y * std::fabs(Dot(Bax[1], L));
      const float ov = ra + rb - std::fabs(Dot(T, L));
      if (ov < 0.f) return false;
      if (ov < best) { best = ov; bn = Dot(T, L) >= 0.f ? L : -L; }
      return true;
    };
    if (!test(Aax[0]) || !test(Aax[1]) || !test(Bax[0]) || !test(Bax[1])) return false;

    const float raN = A.e.x * std::fabs(Dot(Aax[0], bn)) + A.e.y * std::fabs(Dot(Aax[1], bn));
    const float rbN = B.e.x * std::fabs(Dot(Bax[0], bn)) + B.e.y * std::fabs(Dot(Bax[1], bn));
    const size_t first = out.size();
    auto inside = [](const Shape2D& S, const Vec2& pt) {
      const Vec2 l = S.rot.InvRotate(pt - S.c);
      return std::fabs(l.x) <= S.e.x + 1e-3f && std::fabs(l.y) <= S.e.y + 1e-3f;
    };
    for (int s = 0; s < 4; ++s) {
      const Vec2 v = B.c + Bax[0] * ((s & 1) ? B.e.x : -B.e.x) + Bax[1] * ((s & 2) ? B.e.y : -B.e.y);
      if (inside(A, v)) {
        const float d = raN - Dot(v - A.c, bn);
        if (d > 0.f) out.push_back({v, bn, d});
      }
    }
    for (int s = 0; s < 4; ++s) {
      const Vec2 v = A.c + Aax[0] * ((s & 1) ? A.e.x : -A.e.x) + Aax[1] * ((s & 2) ? A.e.y : -A.e.y);
      if (inside(B, v)) {
        const float d = Dot(v - B.c, bn) + rbN;
        if (d > 0.f) out.push_back({v, bn, d});
      }
    }
    if (out.size() == first) out.push_back({(A.c + B.c) * 0.5f, bn, std::max(best, 1e-4f)});
    if (out.size() - first > 2) {
      std::sort(out.begin() + static_cast<long>(first), out.end(), [](const Pt2D& x, const Pt2D& y) { return x.depth > y.depth; });
      out.resize(first + 2);
    }
    return true;
  }

  static bool RayShape2D(const Shape2D& S, const Vec2& o, const Vec2& d, float maxT, float& tOut, Vec2& nOut) {
    if (S.circle) {
      const Vec2 oc = o - S.c;
      const float b = Dot(oc, d), c = Dot(oc, oc) - S.r * S.r, disc = b * b - c;
      if (disc < 0.f) return false;
      float t = -b - std::sqrt(disc);
      if (t < 0.f) { t = -b + std::sqrt(disc); if (t < 0.f) return false; }
      if (t > maxT) return false;
      tOut = t; nOut = Normalized(o + d * t - S.c);
      return true;
    }
    const Vec2 lo = S.rot.InvRotate(o - S.c);
    const Vec2 ld = S.rot.InvRotate(d);
    float t0 = 0.f, t1 = maxT;
    int axis = -1; float sgn = 1.f;
    auto slab = [&](float oi, float di, float ei, int ax) {
      if (std::fabs(di) < 1e-9f) return std::fabs(oi) <= ei;
      float a = (-ei - oi) / di, b = (ei - oi) / di, s = -1.f;
      if (a > b) { std::swap(a, b); s = 1.f; }
      if (a > t0) { t0 = a; axis = ax; sgn = s; }
      t1 = std::min(t1, b);
      return t0 <= t1;
    };
    if (!slab(lo.x, ld.x, S.e.x, 0) || !slab(lo.y, ld.y, S.e.y, 1)) return false;
    tOut = t0;
    const Vec2 nl = axis == 0 ? Vec2{sgn, 0.f} : (axis == 1 ? Vec2{0.f, sgn} : Vec2{0.f, 1.f});
    nOut = S.rot.Rotate(nl);
    return true;
  }

  std::vector<Entity> activeIndices_;
  std::vector<Shape2D> cache_;
  std::vector<AABB2D> boxes_;
  // BVH 2D de raycast (preguicosa; mutable porque e construida dentro de Raycast const, protegida por mutex).
  mutable std::vector<RayNode2D> rayNodes_;
  mutable std::vector<Entity> rayIds_;
  mutable std::mutex rayMutex_;
  bool shapesStale_ = false;   // MarkMoved: refaz as formas mesmo num passo parado
  mutable std::atomic<bool> rayDirty_{true};
  std::vector<Entity> sorted_;
  std::vector<std::pair<Entity, Entity>> pairs_;
  std::vector<Contact2D> contacts_;
  std::vector<PairEntry2D> curPairs_, prevPairs_, carried_;
  std::vector<uint8_t> tested_;
  std::vector<WarmEntry2D> warmCache_, nextWarmCache_;
  std::vector<Transform2D> prevTransforms_;
  std::vector<CollisionEvent2D> events_;
  std::string lastError_;
  float acc_ = 0.f;
};

} // namespace Newtoon

#include "newtoon_2d_cast.hpp"
