// Newtoon Physics - PhysicsWorld: motor, helice, casco, asas e equilibrio dos veiculos (dados em newtoon_drive.hpp).
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

// Quanto a velocidade do corpo em `point` muda por unidade de impulso em `dir`.
inline float PhysicsWorld::BodyMass(const StepIO& io, Entity e, const Vec3& point, const Vec3& dir) noexcept {
  if (e >= io.n || !io.rb[e].IsDynamic()) return 0.f;
  const Vec3 arm = Cross(point - io.tf[e].position, dir);
  return io.rb[e].inverseMass + Dot(arm, InvInertiaWorldSym(io.rb[e], io.tf[e].rotation.ToMat3()) * arm);
}

// Tudo que age no veiculo fora das rodas. Devolve o torque que o motor manda para elas neste passo.
inline float PhysicsWorld::DriveVehicle(const StepIO& io, Vehicle& v, float dt) {
  const Rigidbody& rb = io.rb[v.chassis];
  const Vec3 ahead = io.tf[v.chassis].rotation.Rotate(Normalized(v.forward));
  const float speed = Dot(rb.velocity, ahead);
  ReadCommands(v, speed, dt);
  float throttle = v.used.throttle;
  v.pedal = v.used.brake;
  if (v.hull.enabled) FloatHull(io, v, dt);
  if (!v.surfaces.empty()) PushSurfaces(io, v, dt);
  if (v.dragArea > 0.f) {
    const Vec3 gust = wind * v.windInfluence, air = rb.velocity - gust;
    const float k = 0.5f * kAirDensity * v.dragArea * air.Magnitude() * rb.inverseMass * dt;
    io.rb[v.chassis].velocity = gust + air * (1.f / (1.f + k));    // implicito: nunca inverte a velocidade
  }
  if (v.drivetrain.enabled && v.drivetrain.downforce > 0.f) {
    const Vec3 down = io.tf[v.chassis].rotation.Rotate(Normalized(v.up)) * (0.5f * kAirDensity * v.drivetrain.downforce * speed * speed);
    io.rb[v.chassis].velocity -= down * (rb.inverseMass * dt);
  }
  if (v.rotor.enabled) {
    PushRotor(io, v, dt);
    return 0.f;
  }
  if (v.balance > 0.f) BalanceVehicle(io, v, dt);
  HelpTurn(io, v, speed, dt);
  if (!v.engine.enabled) {
    const float fade = std::clamp(1.f - speed * std::copysign(1.f, throttle) / v.maxSpeed, 0.f, 1.f);
    return throttle * fade * v.engineTorque;
  }
  if (std::fabs(speed) > v.maxSpeed && speed * throttle > 0.f) throttle = 0.f;
  if (v.propeller.enabled) {
    PushPropeller(io, v, throttle, speed, dt);
    return 0.f;
  }
  // Acelerar para o lado contrario primeiro freia; so depois a marcha entra.
  if (!v.engine.manual && speed * throttle < -0.5f * std::fabs(throttle)) {
    v.pedal = std::max(v.pedal, std::fabs(throttle));
    throttle = 0.f;
  }
  float spin = 0.f, radius = 0.f, driving = 0.f;
  for (const WheelCollider& w : v.wheels) {
    if (w.drives) { spin += w.spinSpeed; radius += w.radius; driving += 1.f; }
  }
  return driving > 0.f ? v.engine.Drive(throttle, spin / driving, speed * driving / radius, dt) * Turbo(v, dt) : 0.f;
}

inline void PhysicsWorld::PushPropeller(const StepIO& io, Vehicle& v, float throttle, float speed, float dt) {
  Engine& e = v.engine;
  e.Spin(throttle, dt);
  const Transform& t = io.tf[v.chassis];
  const Vec3 point = t.position + t.rotation.Rotate(v.propeller.point);
  if (v.propeller.needsWater && !(v.hull.enabled && Dot(point, WorldUp()) < v.hull.waterLevel)) return;
  const float turn = std::max(0.f, (e.rpm - e.idleRpm) / (e.maxRpm - e.idleRpm));
  const float thrust = std::min(v.propeller.maxThrust * turn * turn, 0.8f * e.Power() / std::max(1.f, std::fabs(speed)));
  const Vec3 up = Normalized(v.up), ahead = Normalized(v.forward);
  const float angle = v.propeller.steers ? v.used.steer * v.maxSteerAngle * v.handling.SteerScale(speed) : 0.f;
  const Vec3 dir = ahead * std::cos(angle) - Cross(ahead, up) * std::sin(angle);   // popa para um lado, proa para o outro
  PushBody(io, v.chassis, point, t.rotation.Rotate(dir) * std::copysign(thrust * dt, throttle));
}

// Empuxo de Arquimedes em oito colunas do casco: a parte mais funda empurra mais e endireita o barco.
inline void PhysicsWorld::FloatHull(const StepIO& io, Vehicle& v, float dt) {
  Hull& h = v.hull;
  const Transform& t = io.tf[v.chassis];
  Rigidbody& rb = io.rb[v.chassis];
  const Vec3 up = WorldUp();
  const float g = (rb.useGravity ? (rb.overrideGravity ? rb.gravity : gravity * rb.gravityScale) : Vec3{}).Magnitude();
  constexpr int kAcross = 2, kAlong = 4, kColumns = kAcross * kAlong;
  const float area = 4.f * h.halfSize.x * h.halfSize.z / kColumns, tall = 2.f * h.halfSize.y;
  const float share = 1.f / (rb.inverseMass * kColumns);       // massa que cabe a cada coluna
  const float damper = 2.f * h.damping * std::sqrt(h.waterDensity * g * area * share);
  std::array<Vec3, kColumns> at, push;
  h.submerged = 0.f;
  for (int i = 0; i < kColumns; ++i) {
    const float x = (static_cast<float>(i % kAcross) + 0.5f) * 2.f / kAcross - 1.f, z = (static_cast<float>(i / kAcross) + 0.5f) * 2.f / kAlong - 1.f;
    const Vec3 foot = h.center + Vec3{x * h.halfSize.x, -h.halfSize.y, z * h.halfSize.z};
    Vec3 low = t.position + t.rotation.Rotate(foot), high = t.position + t.rotation.Rotate(foot + Vec3{0.f, tall, 0.f});
    if (Dot(low, up) > Dot(high, up)) std::swap(low, high);    // virado de cabeca para baixo
    const float bottom = Dot(low, up), rise = std::max(Dot(high, up) - bottom, 0.1f * tall);
    const float wet = std::clamp((h.waterLevel - bottom) / rise, 0.f, 1.f);
    at[static_cast<size_t>(i)] = low + (high - low) * (0.5f * wet);
    const float bob = Dot(PointVelocity(io, v.chassis, at[static_cast<size_t>(i)]), up), c = damper * std::min(1.f, 4.f * wet) * dt;
    push[static_cast<size_t>(i)] = up * (h.waterDensity * g * area * tall * wet * dt - bob * c / (1.f + c / share));
    // De lado, cada coluna segura a sua parte: e isso que faz o barco virar em vez de rodar no lugar.
    const Vec3 side = t.rotation.Rotate({1.f, 0.f, 0.f});
    const float slip = Dot(PointVelocity(io, v.chassis, at[static_cast<size_t>(i)]), side);
    const float hold = 0.5f * h.waterDensity * h.drag.x * (2.f * h.halfSize.z / kAlong) * tall * wet / kAcross * std::fabs(slip) * dt;
    push[static_cast<size_t>(i)] -= side * (slip * hold / (1.f + hold / share));
    h.submerged += wet / kColumns;
  }
  for (int i = 0; i < kColumns; ++i) PushBody(io, v.chassis, at[static_cast<size_t>(i)], push[static_cast<size_t>(i)]);
  const float draft = h.submerged * tall;
  Vec3 local = Conjugate(t.rotation).Rotate(rb.velocity);
  const auto slow = [&](float speed, float cd, float side) { return speed / (1.f + 0.5f * h.waterDensity * cd * side * std::fabs(speed) * rb.inverseMass * dt); };
  local.z = slow(local.z, h.drag.z, 2.f * h.halfSize.x * draft);
  local.y = slow(local.y, h.drag.y, h.submerged >= 1.f ? 4.f * h.halfSize.x * h.halfSize.z : 0.f);   // boiando, o amortecedor ja cuida
  rb.velocity = t.rotation.Rotate(local);
  rb.angularVelocity = rb.angularVelocity * (1.f / (1.f + 1.5f * h.submerged * dt));
}

// Todas as superficies leem a mesma velocidade e so depois empurram: a ordem delas nao inclina o aviao.
inline void PhysicsWorld::PushSurfaces(const StepIO& io, const Vehicle& v, float dt) {
  surfacePush_.clear();
  for (const AeroSurface& s : v.surfaces) surfacePush_.push_back(SurfaceImpulse(io, v, s, dt));
  const Transform& t = io.tf[v.chassis];
  for (size_t i = 0; i < v.surfaces.size(); ++i) PushBody(io, v.chassis, t.position + t.rotation.Rotate(v.surfaces[i].point), surfacePush_[i]);
}

inline Vec3 PhysicsWorld::SurfaceImpulse(const StepIO& io, const Vehicle& v, const AeroSurface& s, float dt) const noexcept {
  const Transform& t = io.tf[v.chassis];
  const Vec3 point = t.position + t.rotation.Rotate(s.point), vel = AirVelocity(io, v, point);
  const Vec3 chord = t.rotation.Rotate(Normalized(s.chord)), normal = t.rotation.Rotate(Normalized(s.normal));
  const float ahead = Dot(vel, chord), across = Dot(vel, normal), speed = std::hypot(ahead, across);
  if (speed < 0.1f) return {};
  const float turn = s.control.x * v.used.pitch + s.control.y * v.used.roll + s.control.z * v.used.yaw;
  float lift = 0.f, drag = 0.f;
  s.Coefficients(std::remainder(std::atan2(-across, ahead) + s.incidence + turn, 6.28318531f), lift, drag);
  const Vec3 along = (chord * ahead + normal * across) * (1.f / speed), above = (normal * ahead - chord * across) * (1.f / speed);
  Vec3 push = (above * lift - along * drag) * (0.5f * kAirDensity * speed * speed * s.area * dt);
  // Num passo so a asa nao tira mais que metade da velocidade do ponto: a conta continua estavel em qualquer velocidade.
  const float size = push.Magnitude();
  if (size <= 0.f) return {};
  const float most = 0.5f * speed / BodyMass(io, v.chassis, point, push * (1.f / size));
  return size > most ? push * (most / size) : push;
}

// O que o piloto faz com o corpo: a moto fica em pe e deita na curva; o aviao volta a nivelar as asas sem comando.
inline void PhysicsWorld::BalanceVehicle(const StepIO& io, const Vehicle& v, float dt) {
  Rigidbody& rb = io.rb[v.chassis];
  const Quat& q = io.tf[v.chassis].rotation;
  const Vec3 up = q.Rotate(Normalized(v.up)), ahead = q.Rotate(Normalized(v.forward)), sky = WorldUp();
  const bool flies = !v.surfaces.empty();
  if (flies && std::fabs(v.used.roll) > 0.05f) return;
  Vec3 want = sky;
  if (!flies) {
    Vec3 pull = Cross(sky * Dot(rb.angularVelocity, sky), rb.velocity);                 // aceleracao da curva
    const float g = std::max(1.f, gravity.Magnitude()), size = pull.Magnitude();
    const float most = g * std::tan(v.handling.maxLean);
    if (size > most) pull = pull * (most / size);
    want = Normalized(sky * g + pull);
  }
  const float error = std::atan2(Dot(Cross(up, want), ahead), Dot(up, want));
  const float rate = error * (flies ? 1.5f : v.handling.leanRate), grip = 1.f - std::exp(-(flies ? 3.f : 25.f) * v.balance * dt);
  rb.angularVelocity += ahead * ((rate - Dot(rb.angularVelocity, ahead)) * grip);
}

inline Vec3 PhysicsWorld::WorldUp() const noexcept {
  return gravity.SqrMagnitude() > 1e-8f ? Normalized(-gravity) : Vec3{0.f, 1.f, 0.f};
}

}  // namespace Newtoon
