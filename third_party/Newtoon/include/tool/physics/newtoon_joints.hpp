// Newtoon Physics - juntas: o que o jogo descreve (Joint) e o que o solver guarda entre passos.
// Quem resolve as juntas e o PhysicsWorld (newtoon_world_joints.hpp).
#pragma once
#include "newtoon_types.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace Newtoon {

// Lista com ids que nao se repetem: o id de um item removido nunca aponta para o item que ocupou o lugar dele.
template <class T>
class SlotPool {
 public:
  using Id = uint32_t;
  static constexpr Id kNone = 0xFFFFFFFFu;

  Id Add(T value) {
    uint32_t i;
    if (!free_.empty()) {
      i = free_.back();
      free_.pop_back();
    } else {
      if (slots_.size() >= kIndexMask) return kNone;
      i = static_cast<uint32_t>(slots_.size());
      slots_.emplace_back();
    }
    slots_[i].value = std::move(value);
    slots_[i].alive = true;
    ++count_;
    return MakeId(i);
  }
  bool Remove(Id id) {
    if (!Get(id)) return false;
    Slot& s = slots_[id & kIndexMask];
    s.alive = false;
    s.value = T{};
    s.generation = (s.generation + 1) & kGenerationMask;
    free_.push_back(id & kIndexMask);
    --count_;
    return true;
  }
  void Clear() {
    for (uint32_t i = 0; i < slots_.size(); ++i)
      if (slots_[i].alive) Remove(MakeId(i));
  }
  T* Get(Id id) noexcept { return const_cast<T*>(std::as_const(*this).Get(id)); }
  const T* Get(Id id) const noexcept {
    const uint32_t i = id & kIndexMask;
    return i < slots_.size() && slots_[i].alive && MakeId(i) == id ? &slots_[i].value : nullptr;
  }
  // f(id, item) em ordem de posicao: a mesma ordem em toda execucao.
  template <class F>
  void ForEach(F&& f) {
    for (uint32_t i = 0; i < slots_.size(); ++i)
      if (slots_[i].alive) f(MakeId(i), slots_[i].value);
  }
  bool Empty() const noexcept { return count_ == 0; }
  size_t AllocatedBytes() const noexcept { return slots_.capacity() * sizeof(Slot) + free_.capacity() * sizeof(uint32_t); }

 private:
  static constexpr uint32_t kIndexBits = 20, kIndexMask = (1u << kIndexBits) - 1u, kGenerationMask = 0x7FFu;
  struct Slot {
    T value{};
    uint32_t generation = 0;
    bool alive = false;
  };
  Id MakeId(uint32_t i) const noexcept { return (slots_[i].generation << kIndexBits) | i; }

  std::vector<Slot> slots_;
  std::vector<uint32_t> free_;
  size_t count_ = 0;
};

// Fixed: os dois corpos viram um so. Hinge: giram em torno de um eixo. BallAndSocket: giram livres em torno de um ponto.
enum class JointType : uint8_t { Fixed, Hinge, BallAndSocket };

// Liga dois corpos. MakeJoint preenche ancoras, eixo e rotacao de repouso a partir das poses atuais.
struct Joint {
  JointType type = JointType::Fixed;
  Entity bodyA = kNoEntity, bodyB = kNoEntity;   // kNoEntity = o mundo (a ancora desse lado fica em coordenadas do mundo)
  Vec3 anchorPointA, anchorPointB;               // no espaco de cada corpo, sem escala
  Vec3 hingeAxis{0.f, 1.f, 0.f};                 // no espaco de A: eixo da dobradica, ou eixo de torcao da bola
  Quat referenceRotation;                        // rotacao de B vista de A em repouso (angulo zero)
  bool collideConnected = false;                 // corpos ligados colidem entre si?

  bool enableLimit = false;
  float lowerAngle = 0.f, upperAngle = 0.f;      // radianos: angulo da dobradica ou torcao da bola
  float swingLimit = 0.f;                        // radianos: abertura do cone da bola

  bool enableMotor = false;                      // so na dobradica
  float motorSpeed = 0.f, maxMotorTorque = 0.f;  // rad/s e N.m

  float breakForce = 0.f, breakTorque = 0.f;     // N e N.m; 0 = nao quebra
  float hertz = 0.f, dampingRatio = 1.f;         // 0 = rigida; acima disso a junta cede como mola com essa frequencia
};

using JointId = uint32_t;
constexpr JointId kNoJoint = SlotPool<Joint>::kNone;

// Situacao da junta no ultimo passo.
struct JointState {
  float angle = 0.f;                 // radianos: dobradica ou torcao da bola
  float force = 0.f, torque = 0.f;   // reacao que a junta aplicou (N e N.m)
  bool broken = false;
};

inline Quat Conjugate(const Quat& q) noexcept { return {-q.x, -q.y, -q.z, q.w}; }

// Junta no ponto e no eixo dados em coordenadas do mundo; as poses de `tf` viram o repouso (angulo zero).
inline Joint MakeJoint(JointType type, Entity a, Entity b, const Vec3& worldAnchor, const Vec3& worldAxis,
                       const std::vector<Transform>& tf) {
  const Transform world;
  const Transform& ta = a < tf.size() ? tf[a] : world;
  const Transform& tb = b < tf.size() ? tf[b] : world;
  Joint j;
  j.type = type;
  j.bodyA = a;
  j.bodyB = b;
  j.anchorPointA = Conjugate(ta.rotation).Rotate(worldAnchor - ta.position);
  j.anchorPointB = Conjugate(tb.rotation).Rotate(worldAnchor - tb.position);
  j.hingeAxis = Conjugate(ta.rotation).Rotate(Normalized(worldAxis));
  j.referenceRotation = (Conjugate(ta.rotation) * tb.rotation).Normalized();
  return j;
}

// Texto do problema, ou nullptr se a junta pode ser usada.
inline const char* JointProblem(const Joint& j) noexcept {
  if (j.bodyA == j.bodyB) return "a junta precisa de dois corpos diferentes";
  if (!j.anchorPointA.IsFinite() || !j.anchorPointB.IsFinite() || !j.hingeAxis.IsFinite() || !j.referenceRotation.IsFinite())
    return "ancora, eixo ou rotacao da junta nao e um numero valido";
  if (j.type != JointType::Fixed && j.hingeAxis.SqrMagnitude() < 1e-12f) return "o eixo da junta e nulo";
  const bool angles = std::isfinite(j.lowerAngle) && std::isfinite(j.upperAngle) && j.lowerAngle <= j.upperAngle;
  if (j.enableLimit && !(angles && j.swingLimit >= 0.f))
    return "limite da junta invertido ou invalido";
  if (j.enableMotor && !(std::isfinite(j.motorSpeed) && j.maxMotorTorque >= 0.f)) return "motor da junta invalido";
  if (!(j.breakForce >= 0.f && j.breakTorque >= 0.f)) return "limite de quebra da junta invalido";
  if (!(j.hertz >= 0.f && j.dampingRatio >= 0.f && std::isfinite(j.hertz) && std::isfinite(j.dampingRatio)))
    return "rigidez da junta invalida";
  return nullptr;
}

// Uma linha angular do solver: segura (ou empurra) a rotacao relativa em torno de um eixo do mundo.
struct JointRow {
  Vec3 axis;
  float mass = 0.f, bias = 0.f;
  float impulse = 0.f, lo = 0.f, hi = 0.f;
  uint8_t kind = 0;   // posicao em JointSlot::rowImpulse
};

// Trava da junta: 3 linhas do ponto de ancora e ate 3 eixos de rotacao, resolvidas juntas (matriz N x N ja invertida).
// Separadas, a correcao de uma desfaz a da outra e uma viga de poucas pecas oscila ate explodir.
struct JointLock {
  int size = 3;
  Vec3 ra, rb;                  // do centro de cada corpo ate a ancora, no mundo
  Vec3 axis[3];                 // eixos de rotacao travados (size - 3 deles)
  float error[6] = {};          // metros (0-2) e radianos (3-5) fora do lugar
  float inv[6][6] = {};
  float impulse[6] = {};        // 0-2 ponto, 3-5 rotacao
};

// Junta mais o que ela guarda de um passo para o outro.
struct JointSlot {
  static constexpr int kRowKinds = 4;   // motor, limite de baixo, limite de cima, cone
  Joint joint;
  JointState state;
  float lockImpulse[6] = {};
  float rowImpulse[kRowKinds] = {};
};

// Dados de uma junta durante um passo.
struct JointSolve {
  JointSlot* slot = nullptr;
  uint32_t sa = 0, sb = 0;
  JointLock lock;
  Vec3 curve;                   // velocidade extra da ancora por andar em curva
  float biasRate = 0.f, massScale = 1.f, impulseScale = 0.f;   // mola da junta macia (hertz > 0)
  JointRow rows[3];
  uint8_t rowCount = 0;
};

}  // namespace Newtoon
