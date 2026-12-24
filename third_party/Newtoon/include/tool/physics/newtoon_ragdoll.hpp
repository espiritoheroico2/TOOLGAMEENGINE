// Newtoon Physics - ragdoll: corpo articulado que alterna entre animado (cinematico) e solto na fisica.
#pragma once
#include "newtoon_world.hpp"

#include <algorithm>
#include <vector>

namespace Newtoon {

// Uma parte do corpo. A primeira parte (sem pai) e a raiz; as outras se prendem ao pai por uma junta.
struct RagdollPart {
  Entity body = kNoEntity, parent = kNoEntity;
  float mass = 5.f;
  JointType joint = JointType::BallAndSocket;
  Vec3 anchor, axis{0.f, 1.f, 0.f};                  // no mundo, na pose passada a Build
  bool enableLimit = true;
  float lowerAngle = -0.5f, upperAngle = 0.5f;       // radianos: torcao da bola ou angulo da dobradica
  float swingLimit = 0.8f;                           // radianos: abertura da bola
};

// O que solta o boneco sem ninguem pedir.
struct RagdollWake {
  bool onHit = false;                                // pancada de um corpo que se move
  bool onScenery = false;                            // tambem queda e batida do `mover` no que e fixo
  float minImpulse = 50.f;                           // kg*m/s: massa x velocidade da pancada
  Entity mover = kNoEntity;                          // corpo que carrega o boneco animado (capsula do personagem)
};
struct RagdollStrike {
  Entity body = kNoEntity;                           // parte (ou mover) atingida
  Vec3 impulse, point;
  bool scenery = false;                              // o mover bateu em algo fixo: o proprio boneco ainda vai bater
  Entity striker = kNoEntity;                        // corpo solto que bateu no boneco animado como numa parede
};

class RagdollController {
 public:
  std::vector<RagdollPart> parts;
  RagdollWake wake;

  // Procura nos eventos do ultimo Simulate a pancada mais forte acima do minimo.
  bool Struck(const EventRingBuffer& events, const std::vector<Rigidbody>& bodies, RagdollStrike& out) const {
    if (active_ || !wake.onHit) return false;
    float best = -1.f;
    for (const CollisionEvent& ev : events) {
      if (ev.type != CollisionType::Enter || ev.trigger || std::max(ev.entityA, ev.entityB) >= bodies.size()) continue;
      const bool a = Owns(ev.entityA), b = Owns(ev.entityB);
      if (a == b) continue;                          // nada do boneco, ou duas partes dele
      const Entity self = a ? ev.entityA : ev.entityB, other = a ? ev.entityB : ev.entityA;
      if (bodies[other].IsStatic() && !(wake.onScenery && self == wake.mover)) continue;
      const Vec3 into = a ? -ev.contactNormal : ev.contactNormal;
      float hit = ev.impactForce;
      // Dois corpos animados nao trocam impulso: vale o peso do boneco vezes a velocidade com que se encontram.
      if (!bodies[self].IsDynamic() && !bodies[other].IsDynamic())
        hit = TotalMass() * std::max(0.f, Dot(bodies[other].velocity - bodies[self].velocity, into));
      if (hit < wake.minImpulse || hit <= best) continue;
      best = hit;
      out = {self, into * hit, ev.contactPoint, bodies[other].IsStatic()};
      if (!bodies[self].IsDynamic() && bodies[other].IsDynamic()) out.striker = other;
    }
    return best >= 0.f;
  }

  // Depois de Enable: entrega a pancada que o corpo animado nao sentiu. A parte atingida ganha no maximo o triplo da
  // velocidade do resto; o impulso inteiro num braco leve arrancaria o braco. Quem bateu parou como numa parede: recebe
  // de volta o que um boneco deste peso nao seguraria.
  void Push(std::vector<Rigidbody>& bodies, const RagdollStrike& hit) const {
    if (!active_ || hit.scenery) return;
    Vec3 impulse = hit.impulse;
    if (hit.striker < bodies.size()) {
      Rigidbody& other = bodies[hit.striker];
      impulse *= TotalMass() * other.inverseMass / (1.f + TotalMass() * other.inverseMass);
      other.velocity += (hit.impulse - impulse) * other.inverseMass;
    }
    const Vec3 all = impulse * (1.f / TotalMass());
    float struck = 0.f;
    for (const RagdollPart& p : parts) if (p.body == hit.body) struck = p.mass;
    const float direct = struck > 0.f ? std::min(0.5f, 2.f * struck / TotalMass()) : 0.f;   // fracao que vai so para ela
    for (const RagdollPart& p : parts) {
      bodies[p.body].velocity += all * (1.f - direct);
      if (p.body == hit.body) bodies[p.body].velocity += impulse * (direct / p.mass);
    }
  }

  float TotalMass() const noexcept {
    float sum = 0.f;
    for (const RagdollPart& p : parts) sum += p.mass;
    return sum;
  }

  // Mede as juntas na pose de repouso; os limites de angulo contam a partir dela.
  void Build(const std::vector<Transform>& restPose) {
    joints_.clear();
    for (const RagdollPart& p : parts) {
      if (p.parent == kNoEntity) continue;
      Joint j = MakeJoint(p.joint, p.parent, p.body, p.anchor, p.axis, restPose);
      j.enableLimit = p.enableLimit && p.joint != JointType::Fixed;
      j.lowerAngle = p.lowerAngle;
      j.upperAngle = p.upperAngle;
      j.swingLimit = p.swingLimit;
      joints_.push_back(j);
    }
  }

  // Solta o corpo na fisica, da pose e da velocidade atuais. Falso (e nada muda) se alguma parte ou junta for invalida.
  bool Enable(PhysicsWorld& world, std::vector<Rigidbody>& bodies, const std::vector<Collider>& colliders) {
    if (active_ || parts.empty()) return false;
    for (const RagdollPart& p : parts) {
      const bool parentOk = p.parent == kNoEntity || p.parent < bodies.size();
      if (p.body >= bodies.size() || p.body >= colliders.size() || !(p.mass > 0.f) || !parentOk) {
        world.ReportError("RagdollController::Enable: uma parte tem corpo ou pai inexistente, ou massa que nao e maior que zero");
        return false;
      }
    }
    // Sem as juntas medidas as partes cairiam soltas, cada uma para um lado.
    const auto needed = std::count_if(parts.begin(), parts.end(), [](const RagdollPart& p) { return p.parent != kNoEntity; });
    if (joints_.size() != static_cast<size_t>(needed)) {
      world.ReportError("RagdollController::Enable: chame Build(pose de repouso) antes, faltam as juntas");
      return false;
    }
    for (const Joint& j : joints_) {
      const JointId id = world.AddJoint(j);
      if (id == kNoJoint) {
        RemoveJoints(world);
        return false;
      }
      ids_.push_back(id);
    }
    saved_.clear();
    for (const RagdollPart& p : parts) {
      Rigidbody& b = bodies[p.body];
      saved_.push_back(b);
      b.isKinematic = false;
      b.useCCD = true;                               // arremessado, um braco fino atravessaria o chao entre dois passos
      SetMassFromShape(b, colliders[p.body], p.mass);
      b.WakeUp();
      world.NotifyBodyChanged(p.body);
    }
    active_ = true;
    return true;
  }

  // Devolve as partes ao que eram antes de Enable, paradas: a animacao volta a mandar.
  void Disable(PhysicsWorld& world, std::vector<Rigidbody>& bodies) {
    if (!active_) return;
    RemoveJoints(world);
    for (size_t i = 0; i < parts.size() && i < saved_.size(); ++i) {
      if (parts[i].body >= bodies.size()) continue;
      bodies[parts[i].body] = saved_[i];
      bodies[parts[i].body].velocity = bodies[parts[i].body].angularVelocity = {};
      bodies[parts[i].body].forceAccumulator = bodies[parts[i].body].torqueAccumulator = {};
      world.NotifyBodyChanged(parts[i].body);
    }
    active_ = false;
  }

  bool Active() const noexcept { return active_; }
  const std::vector<JointId>& Joints() const noexcept { return ids_; }

 private:
  bool Owns(Entity e) const noexcept {
    return e == wake.mover || std::any_of(parts.begin(), parts.end(), [e](const RagdollPart& p) { return p.body == e; });
  }
  void RemoveJoints(PhysicsWorld& world) {
    for (JointId id : ids_) world.RemoveJoint(id);
    ids_.clear();
  }

  bool active_ = false;
  std::vector<Joint> joints_;
  std::vector<JointId> ids_;
  std::vector<Rigidbody> saved_;   // estado de cada parte antes de soltar
};

}  // namespace Newtoon
