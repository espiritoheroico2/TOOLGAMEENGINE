// Newtoon Physics - PhysicsWorld: veiculos (cadastro e passo das rodas).
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

inline VehicleId PhysicsWorld::AddVehicle(const Vehicle& vehicle) {
  if (const char* why = VehicleProblem(vehicle)) {
    lastError_ = std::string("PhysicsWorld::AddVehicle: ") + why;
    return kNoVehicle;
  }
  const VehicleId id = vehicles_.Add(vehicle);
  if (id == kNoVehicle) {
    lastError_ = "PhysicsWorld::AddVehicle: limite de veiculos atingido";
  } else if (!vehicle.wheels.empty() && !vehicle.propeller.enabled && !vehicle.rotor.enabled &&
             (vehicle.engine.enabled || vehicle.engineTorque > 0.f) &&
             std::none_of(vehicle.wheels.begin(), vehicle.wheels.end(), [](const WheelCollider& w) { return w.drives; })) {
    // So aviso: um reboque sem motor e valido, mas quase sempre faltou marcar a roda motriz.
    lastError_ = "PhysicsWorld::AddVehicle: aviso: nenhuma roda com drives = true, o motor nao move o carro";
  }
  return id;
}

inline bool PhysicsWorld::VehicleUsable(const StepIO& io, const Vehicle& v) noexcept {
  return v.chassis < io.n && io.col[v.chassis].enabled && io.rb[v.chassis].IsDynamic() && VehicleProblem(v) == nullptr;
}

// Comando do jogo ou chao que se move acorda o carro parado.
inline void PhysicsWorld::WakeVehicles(const StepIO& io) {
  vehicles_.ForEach([&](VehicleId, const Vehicle& v) {
    if (v.chassis >= io.n && simError_.empty()) simError_ = "PhysicsWorld::Simulate: veiculo parado, o corpo do chassi nao existe";
    if (!VehicleUsable(io, v) || !io.rb[v.chassis].isSleeping) return;
    const bool turning = std::clamp(v.steer, -1.f, 1.f) != v.used.steer;   // o volante ainda anda; a suavizacao chega no valor exato
    bool wake = v.throttle != 0.f || turning || (v.rotor.enabled && !v.rotor.landed);
    for (const WheelCollider& w : v.wheels) {
      if (w.isGrounded) wake |= w.ground >= io.n || !io.col[w.ground].enabled || IsBodyActive(io, w.ground);
    }
    if (wake) WakeBody(io, v.chassis);
  });
}

inline void PhysicsWorld::StepVehicles(const StepIO& io) {
  vehicles_.ForEach([&](VehicleId, Vehicle& v) {
    if (!VehicleUsable(io, v) || io.rb[v.chassis].isSleeping) return;
    if (simLod.enabled && LodStepsSkipped(LodDistance2(io, v.chassis), lodStep_)) return;
    StepVehicle(io, v, EffectiveDt(io, v.chassis));
    io.rb[v.chassis].Restrain();   // direcao e estabilidade escrevem o giro direto
  });
}

inline void PhysicsWorld::StepVehicle(const StepIO& io, Vehicle& v, float dt) {
  constexpr int kRounds = 12;
  vehicleWheels_.clear();
  const float torque = DriveVehicle(io, v, dt);
  for (WheelCollider& w : v.wheels) CastWheel(io, v, w, dt);
  PrepareWheels(io, v, torque, dt);
  TuneWheels(io, v, torque, dt);
  for (int round = 0; round < kRounds; ++round) {
    wheelImpulses_.clear();
    for (VehicleSolver::Wheel& s : vehicleWheels_) {
      if (!s.w->isGrounded) continue;
      const Vec3 rel = PointVelocity(io, v.chassis, s.loadPoint) - PointVelocity(io, s.w->ground, s.loadPoint);
      const Vec3 relSide = PointVelocity(io, v.chassis, s.sidePoint) - PointVelocity(io, s.w->ground, s.sidePoint);
      float along = 0.f, side = 0.f;
      const float normal = VehicleSolver::SolveSuspension(s, Dot(rel, s.normal));
      VehicleSolver::SolveTire(s, Dot(rel, s.along), Dot(relSide, s.side), along, side);
      wheelImpulses_.push_back({s.normal * normal + s.along * along, s.side * side});
    }
    size_t k = 0;
    for (const VehicleSolver::Wheel& s : vehicleWheels_) {
      if (!s.w->isGrounded) continue;
      const WheelImpulse& p = wheelImpulses_[k++];
      PushBody(io, v.chassis, s.loadPoint, p.contact);
      PushBody(io, s.w->ground, s.loadPoint, -p.contact);
      PushBody(io, v.chassis, s.sidePoint, p.side);
      PushBody(io, s.w->ground, s.sidePoint, -p.side);
    }
  }
  for (VehicleSolver::Wheel& s : vehicleWheels_) VehicleSolver::FinishSpin(s, dt);
}

// Procura o chao embaixo da roda e guarda o contato.
inline void PhysicsWorld::CastWheel(const StepIO& io, const Vehicle& v, WheelCollider& w, float dt) {
  const Transform& t = io.tf[v.chassis];
  const Vec3 up = t.rotation.Rotate(Normalized(v.up)), top = t.position + t.rotation.Rotate(w.attachPoint);
  RaycastFilter filter;
  filter.ignore = v.chassis;
  filter.triggers = QueryTriggerInteraction::Ignore;
  const RaycastHit hit = Raycast(top, -up, w.suspensionRestLength + w.radius, filter);
  w.isGrounded = hit.hit;
  w.ground = hit.entity;
  w.currentSuspensionLength = hit.hit ? std::max(0.f, hit.distance - w.radius) : w.suspensionRestLength;
  const float limit = HasRider(v) ? RiderSteerLimit(v, Dot(io.rb[v.chassis].velocity, t.rotation.Rotate(Normalized(v.forward))),
                                                    std::min(kRiderLateral, std::tan(v.handling.maxLean)) * gravity.Magnitude())
                                  : v.maxSteerAngle * v.handling.SteerScale(Dot(io.rb[v.chassis].velocity, t.rotation.Rotate(Normalized(v.forward))));
  w.steerAngle = w.steers ? v.used.steer * limit : 0.f;
  VehicleSolver::Wheel s;
  s.w = &w;
  s.inertia = 0.5f * w.mass * w.radius * w.radius;
  s.spinStart = w.spinSpeed;
  s.friction = w.friction;
  s.brake = (v.pedal * v.brakeTorque + v.rollingResistance * w.suspensionForce * w.radius) * dt;
  if (hit.hit) {
    w.contactPoint = hit.point;
    w.contactNormal = hit.normal;
    WakeBody(io, hit.entity);
  }
  vehicleWheels_.push_back(s);
}

// Eixos do pneu no plano do chao, massas efetivas e a parte de cada roda motriz no torque do motor.
inline void PhysicsWorld::PrepareWheels(const StepIO& io, const Vehicle& v, float torque, float dt) {
  const Quat& q = io.tf[v.chassis].rotation;
  const Vec3 up = q.Rotate(Normalized(v.up)), ahead = q.Rotate(Normalized(v.forward));
  int grounded = 0, driving = 0;
  for (const VehicleSolver::Wheel& s : vehicleWheels_) {
    grounded += s.w->isGrounded ? 1 : 0;
    driving += s.w->drives ? 1 : 0;
  }
  for (VehicleSolver::Wheel& s : vehicleWheels_) {
    const WheelCollider& w = *s.w;
    if (w.drives) s.drive = torque / static_cast<float>(driving) * dt;
    if (!w.isGrounded) continue;
    s.normal = w.contactNormal;
    const Vec3 right = Cross(ahead, up);
    const Vec3 heading = ahead * std::cos(w.steerAngle) + right * std::sin(w.steerAngle);
    s.along = Normalized(heading - s.normal * Dot(heading, s.normal));
    s.side = Cross(s.normal, s.along);
    const float n = static_cast<float>(grounded);   // todas as rodas corrigem ao mesmo tempo: cada uma leva a sua parte
    s.sidePoint = w.contactPoint + up * ((1.f - v.rollInfluence) * Dot(io.tf[v.chassis].position - w.contactPoint, up));
    s.loadPoint = w.contactPoint;
    if (HasRider(v)) {
      // Moto deitada apoia a roda ao lado do peso, e so isso a derrubaria. Quem segura a inclinacao e o piloto (BalanceVehicle).
      const Vec3 across = Normalized(Cross(ahead, s.normal));
      s.loadPoint += across * (v.balance * Dot(io.tf[v.chassis].position - w.contactPoint, across));
    }
    s.kAlong = n * WheelMass(io, v.chassis, w, s.loadPoint, s.along);
    s.kSide = n * WheelMass(io, v.chassis, w, s.sidePoint, s.side);
    VehicleSolver::PrepareSuspension(s, n * WheelMass(io, v.chassis, w, s.loadPoint, s.normal),
                                     w.suspensionRestLength - w.currentSuspensionLength + AntiRoll(v, w), dt);
  }
}

// Quanto a velocidade em `point` muda por unidade de impulso em `dir`, somando chassi e chao.
inline float PhysicsWorld::WheelMass(const StepIO& io, Entity chassis, const WheelCollider& w, const Vec3& point,
                                     const Vec3& dir) noexcept {
  return BodyMass(io, chassis, point, dir) + BodyMass(io, w.ground, point, dir);
}

inline Vec3 PhysicsWorld::PointVelocity(const StepIO& io, Entity e, const Vec3& point) noexcept {
  if (e >= io.n || !(io.rb[e].IsDynamic() || io.rb[e].isKinematic)) return {};
  return io.rb[e].velocity + Cross(io.rb[e].angularVelocity, point - io.tf[e].position);
}

inline void PhysicsWorld::PushBody(const StepIO& io, Entity e, const Vec3& point, const Vec3& impulse) noexcept {
  if (e >= io.n || !io.rb[e].IsDynamic()) return;
  io.rb[e].velocity += impulse * io.rb[e].inverseMass;
  io.rb[e].angularVelocity += InvInertiaWorldSym(io.rb[e], io.tf[e].rotation.ToMat3()) * Cross(point - io.tf[e].position, impulse);
  io.rb[e].Restrain();
}

}  // namespace Newtoon
