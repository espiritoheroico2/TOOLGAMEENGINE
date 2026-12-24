// Newtoon Physics - PhysicsWorld: resposta do veiculo, rotor de helicoptero e transmissao realista (dados em newtoon_handling.hpp).
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

// Limita e suaviza os comandos do jogo uma vez por passo.
inline void PhysicsWorld::ReadCommands(Vehicle& v, float speed, float dt) noexcept {
  const auto unit = [](float x) { return std::clamp(x, -1.f, 1.f); };
  const Handling& h = v.handling;
  VehicleCommand& u = v.used;
  float gas = unit(v.throttle);
  if ((h.topSpeed > 0.f && gas > 0.f && speed > h.topSpeed) || (h.reverseSpeed > 0.f && gas < 0.f && -speed > h.reverseSpeed)) gas = 0.f;
  u.throttle = Handling::Ease(u.throttle, gas, h.throttleTime, h.releaseTime, dt);
  u.brake = Handling::Ease(u.brake, std::clamp(v.brake, 0.f, 1.f), h.brakeTime, 0.f, dt);
  u.steer = Handling::Ease(u.steer, unit(v.steer), h.steerTime, h.steerReturn, dt);
  u.pitch = Handling::Ease(u.pitch, unit(v.pitch), h.steerTime, h.steerReturn, dt);
  u.roll = Handling::Ease(u.roll, unit(v.roll), h.steerTime, h.steerReturn, dt);
  u.yaw = Handling::Ease(u.yaw, unit(v.yaw), h.steerTime, h.steerReturn, dt);
}

// Vento que o veiculo sente. O jogo escreve `wind` no mundo; Vehicle::windInfluence decide quanto dele vale.
inline Vec3 PhysicsWorld::AirVelocity(const StepIO& io, const Vehicle& v, const Vec3& point) const noexcept {
  return PointVelocity(io, v.chassis, point) - wind * v.windInfluence;
}

// Giro pedido pela curva (rad/s, positivo = esquerda) para um veiculo de rodas a `speed`, sem passar do que os pneus aguentam.
inline float PhysicsWorld::WantedTurn(const Vehicle& v, float speed) const noexcept {
  float front = -1e9f, rear = 1e9f, angle = 0.f, grip = 0.f;
  for (const WheelCollider& w : v.wheels) {
    const float z = Dot(w.attachPoint, v.forward);
    front = std::max(front, z);
    rear = std::min(rear, z);
    if (w.steers) angle = w.steerAngle;
    grip += w.friction / static_cast<float>(v.wheels.size());
  }
  const float base = front - rear, most = grip * gravity.Magnitude() / std::max(std::fabs(speed), 1.f);
  return base > 0.f ? std::clamp(-speed * std::tan(angle) / base, -most, most) : 0.f;
}

// Ajuda de curva: leva o giro do corpo para o que a direcao pede. So com apoio: no ar nao ha o que virar.
inline void PhysicsWorld::HelpTurn(const StepIO& io, const Vehicle& v, float speed, float dt) {
  if (v.handling.turnHelp <= 0.f) return;
  const bool grounded = std::any_of(v.wheels.begin(), v.wheels.end(), [](const WheelCollider& w) { return w.isGrounded; });
  const bool floats = v.hull.enabled && v.hull.submerged > 0.f;
  if (!grounded && !floats) return;
  const float want = grounded ? WantedTurn(v, speed) : -v.used.steer * std::clamp(speed / 8.f, -1.f, 1.f);
  Rigidbody& rb = io.rb[v.chassis];
  const Vec3 up = io.tf[v.chassis].rotation.Rotate(Normalized(v.up));
  rb.angularVelocity += up * ((want - Dot(rb.angularVelocity, up)) * (1.f - std::exp(-6.f * v.handling.turnHelp * dt)));
}

// ------------------------------------------------------------------ helicoptero
// Altura do corpo ate o chao e giro do rotor.
inline void PhysicsWorld::ReadRotor(const StepIO& io, Vehicle& v, float dt) {
  Rotor& r = v.rotor;
  const Vec3 sky = WorldUp();
  const Transform& t = io.tf[v.chassis];
  const Collider& c = io.col[v.chassis];
  const Mat3 axes = t.rotation.ToMat3();
  const float under = c.type == ShapeType::Sphere ? c.radius : std::fabs(Dot(axes.Col(0), sky)) * c.extents.x +
                      std::fabs(Dot(axes.Col(1), sky)) * c.extents.y + std::fabs(Dot(axes.Col(2), sky)) * c.extents.z;
  RaycastFilter filter;
  filter.ignore = v.chassis;
  filter.triggers = QueryTriggerInteraction::Ignore;
  const float reach = under + 3.f * r.radius;
  const Vec3 middle = t.position + t.rotation.Rotate(c.offset);
  const RaycastHit hit = Raycast(middle, -sky, reach, filter);
  r.height = std::max(0.f, (hit.hit ? hit.distance : reach) - under);
  const bool wheels = std::any_of(v.wheels.begin(), v.wheels.end(), [](const WheelCollider& w) { return w.isGrounded; });
  r.landed = (hit.hit && r.height < 0.15f) || wheels;
  if (r.turn < 0.f) r.turn = r.landed ? 0.f : 1.f;             // cena que comeca voando ja tem o rotor girando
  const bool runs = !r.landed || v.used.throttle > 0.f || (v.used.throttle == 0.f && r.turn >= 1.f);   // pousado e descendo: desliga
  r.turn = std::clamp(r.turn + (r.spinUp > 0.f ? dt / r.spinUp : 1.f) * (runs ? 1.f : -1.f), 0.f, 1.f);
  v.engine.rpm = v.engine.idleRpm + (v.engine.peakRpm - v.engine.idleRpm) * r.turn;
}

inline void PhysicsWorld::PushRotor(const StepIO& io, Vehicle& v, float dt) {
  Rotor& r = v.rotor;
  ReadRotor(io, v, dt);
  Rigidbody& rb = io.rb[v.chassis];
  const Quat& q = io.tf[v.chassis].rotation;
  const Vec3 up = q.Rotate(Normalized(v.up)), air = AirVelocity(io, v, io.tf[v.chassis].position);
  // Andando, o rotor pega ar limpo e rende mais; subindo depressa, pega ar que ja desce e rende menos.
  const float along = Dot(air, up), across = (air - up * along).Magnitude();
  const float power = v.engine.Torque(v.engine.peakRpm) * v.engine.peakRpm * Engine::kRadPerSecond;
  float most = std::min(r.maxLift, r.LiftFromPower(power)) * r.turn * r.turn * r.GroundEffect() * (1.f + 0.2f * std::min(1.f, across / 15.f));
  most *= std::clamp(1.f - along / 40.f, 0.5f, 1.5f);
  const float want = r.hold ? HoldRotor(io, v, most, dt) : FlyRotor(io, v, most, dt);
  r.lift += (std::clamp(want, 0.f, most) - r.lift) * (1.f - std::exp(-dt / 0.12f));
  rb.velocity += up * (r.lift * rb.inverseMass * dt);
}

// Piloto automatico: calcula a aceleracao pedida, inclina o corpo para ela e devolve a forca do rotor.
inline float PhysicsWorld::HoldRotor(const StepIO& io, Vehicle& v, float most, float dt) {
  Rotor& r = v.rotor;
  Rigidbody& rb = io.rb[v.chassis];
  const Quat& q = io.tf[v.chassis].rotation;
  const VehicleCommand& u = v.used;
  const Vec3 sky = WorldUp(), up = q.Rotate(Normalized(v.up));
  if (r.landed && u.throttle <= 0.05f) return 0.f;             // pousado: o peso volta para o chao
  Vec3 ahead = q.Rotate(Normalized(v.forward));
  ahead = Normalized(ahead - sky * Dot(ahead, sky));
  const Vec3 right = Cross(ahead, sky), flat = rb.velocity - sky * Dot(rb.velocity, sky);
  const float g = std::max(0.1f, gravity.Magnitude()), top = g * std::tan(r.maxTilt);
  // Nariz para baixo (pitch negativo) anda para a frente. No chao nao inclina: a pa bateria nele.
  Vec3 pull = ((right * u.roll - ahead * u.pitch) * r.moveSpeed - flat) * (1.f / r.response);
  if (pull.Magnitude() > top) pull = pull * (top / pull.Magnitude());
  pull = pull * std::clamp(r.height / 1.5f, 0.f, 1.f);
  const Vec3 lean = Normalized(sky * g + pull);
  const Vec3 off = Cross(up, lean);
  const float angle = std::atan2(off.Magnitude(), Dot(up, lean));
  const Vec3 turn = Normalized(off) * std::min(angle * 4.f, 2.f * r.tiltRate) - sky * (u.yaw * r.turnRate);
  rb.angularVelocity += (turn - rb.angularVelocity) * ((1.f - std::exp(-8.f * dt)) * r.turn);
  // Perto do chao desce devagar. A gravidade deste passo ja entrou na velocidade: sem desconta-la ele subiria aos poucos.
  const float climb = std::max(u.throttle * r.climbSpeed, -(0.5f + 0.5f * r.height)), rise = Dot(rb.velocity, sky) + g * dt;
  const float need = g + std::clamp((climb - rise) / 0.4f, -0.6f * g, 0.6f * g);
  return std::min(most, need / (rb.inverseMass * std::max(0.5f, Dot(up, sky))));
}

// Comandos de verdade: o coletivo da a forca e o ciclico da a velocidade de giro. Nada segura a posicao pelo piloto.
inline float PhysicsWorld::FlyRotor(const StepIO& io, Vehicle& v, float most, float dt) {
  Rotor& r = v.rotor;
  Rigidbody& rb = io.rb[v.chassis];
  const Quat& q = io.tf[v.chassis].rotation;
  const VehicleCommand& u = v.used;
  const Vec3 sky = WorldUp(), up = q.Rotate(Normalized(v.up)), ahead = q.Rotate(Normalized(v.forward)), right = Cross(ahead, up);
  const float collective = std::clamp(u.throttle, 0.f, 1.f), weight = std::max(1.f, gravity.Magnitude()) / rb.inverseMass;
  if (r.landed && collective * most < 0.8f * weight) return collective * most;   // ainda apoiado nos esquis
  Vec3 turn = right * (u.pitch * r.tiltRate) + ahead * (u.roll * r.tiltRate) - up * (u.yaw * r.turnRate);
  // O corpo gira ao contrario do rotor conforme a forca; o pedal parado esta acertado para o peso em repouso.
  turn += up * (r.torqueReaction * r.turnRate * (r.lift / weight - 1.f));
  turn += Cross(up, sky) * (1.5f * r.stability);
  rb.angularVelocity += (turn - rb.angularVelocity) * ((1.f - std::exp(-4.f * dt)) * r.turn);
  return collective * most;
}

// ------------------------------------------------------------------ transmissao realista
// Mola que a barra estabilizadora soma a esta roda: a diferenca de curso para a roda do outro lado do mesmo eixo.
inline float PhysicsWorld::AntiRoll(const Vehicle& v, const WheelCollider& w) noexcept {
  if (!v.drivetrain.enabled) return 0.f;
  const Vec3 right = Cross(v.forward, v.up);
  const float z = Dot(w.attachPoint, v.forward), x = Dot(w.attachPoint, right);
  for (const WheelCollider& o : v.wheels) {
    if (&o == &w || std::fabs(Dot(o.attachPoint, v.forward) - z) > 0.5f * w.radius || Dot(o.attachPoint, right) * x >= 0.f) continue;
    const float mine = w.suspensionRestLength - w.currentSuspensionLength, other = o.suspensionRestLength - o.currentSuspensionLength;
    return (mine - other) * (z > 0.f ? v.drivetrain.antiRollFront : v.drivetrain.antiRollRear);
  }
  return 0.f;
}

// Turbo: enche com o motor trabalhando e esvazia sem acelerador. Devolve quanto multiplica o torque.
inline float PhysicsWorld::Turbo(Vehicle& v, float dt) noexcept {
  Drivetrain& d = v.drivetrain;
  if (!d.enabled || d.turbo <= 0.f) return 1.f;
  const Engine& e = v.engine;
  const float spin = std::clamp((e.rpm - e.idleRpm) / (0.5f * (e.maxRpm - e.idleRpm)), 0.f, 1.f), want = std::fabs(v.used.throttle) * spin;
  d.boost = d.turboLag > 0.f ? d.boost + (want - d.boost) * (1.f - std::exp(-3.f * dt / d.turboLag)) : want;
  return 1.f + d.turbo * d.boost;
}

// Reparte torque e freio, trava o diferencial e aplica pneu, ABS, controle de tracao e de estabilidade em cada roda.
inline void PhysicsWorld::TuneWheels(const StepIO& io, const Vehicle& v, float torque, float dt) {
  const Drivetrain& d = v.drivetrain;
  if (!d.enabled) return;
  const Rigidbody& rb = io.rb[v.chassis];
  const Vec3 up = io.tf[v.chassis].rotation.Rotate(Normalized(v.up));
  const float speed = Dot(rb.velocity, io.tf[v.chassis].rotation.Rotate(Normalized(v.forward)));
  const float count = static_cast<float>(v.wheels.size()), rest = gravity.Magnitude() / (rb.inverseMass * count);
  float axle[2] = {}, driven[2] = {}, spin[2] = {};             // 0 = frente, 1 = tras
  const auto at = [&](const WheelCollider& w) { return Dot(w.attachPoint, v.forward) >= 0.f ? 0 : 1; };
  for (const WheelCollider& w : v.wheels) {
    axle[at(w)] += 1.f;
    if (w.drives) { driven[at(w)] += 1.f; spin[at(w)] += w.spinSpeed; }
  }
  const float ratio = v.engine.enabled ? v.engine.Ratio() : 0.f;
  const bool clutch = v.engine.shiftLeft <= 0.f && v.engine.rpm > 1.05f * v.engine.idleRpm;
  const float yaw = Dot(rb.angularVelocity, up), want = WantedTurn(v, speed), wrong = yaw - want;   // positivo = virando demais para a esquerda
  const int hold = std::fabs(yaw) > std::fabs(want) ? 0 : 1;                // traseira saindo: roda da frente; frente saindo: a de tras
  for (VehicleSolver::Wheel& s : vehicleWheels_) {
    const WheelCollider& w = *s.w;
    const int a = at(w);
    if (axle[0] > 0.f && axle[1] > 0.f) s.brake *= (a == 0 ? d.brakeFront : 1.f - d.brakeFront) * count / axle[a];
    const Vec3 rel = PointVelocity(io, v.chassis, w.contactPoint) - PointVelocity(io, w.ground, w.contactPoint);
    const float go = w.isGrounded ? Dot(rel, s.along) : speed, room = d.slipPeak * std::max(std::fabs(go), 4.f);
    const float load = w.suspensionForce > 0.f ? w.suspensionForce / rest : 1.f;
    const float top = w.friction * d.Grip(0.f, load) * w.suspensionForce * w.radius * dt;   // o que o pneu aguenta neste passo
    if (w.drives) {
      const float share = driven[0] > 0.f && driven[1] > 0.f ? (a == 0 ? d.frontShare : 1.f - d.frontShare) : 1.f;
      s.drive = torque * share / driven[a] * dt;
      if (clutch) s.inertia += d.flywheel * ratio * ratio / (driven[0] + driven[1]);
      // Controle de tracao: so o torque que leva a roda ate o deslizamento de maior aderencia, sem passar dele.
      const float way = s.drive < 0.f ? -1.f : 1.f;
      const float most = std::max(0.f, top + s.inertia * ((go * way + room) / w.radius - w.spinSpeed * way));
      s.drive += (std::min(std::fabs(s.drive), most) * way - s.drive) * d.traction;
      const float lock = d.differential == Differential::Open ? 0.f : d.differential == Differential::Locked ? 1e9f : d.lockTorque * dt;
      s.drive += std::clamp((spin[a] / driven[a] - w.spinSpeed) * s.inertia * 0.8f, -lock, lock);
    }
    if (std::fabs(speed) > 2.f) {                                           // ABS: a mesma conta, freando
      const float way = go < 0.f ? -1.f : 1.f;
      const float most = std::max(0.f, top + s.inertia * (w.spinSpeed * way - (std::fabs(go) - room) / w.radius));
      s.brake += (std::min(s.brake, most) - s.brake) * d.abs;
    }
    if (a == 1) s.brake = std::max(s.brake, std::clamp(v.handbrake, 0.f, 1.f) * (2.f * top + s.inertia * std::fabs(w.spinSpeed)));   // freio de mao
    if (!w.isGrounded) continue;
    if (d.stability > 0.f && a == hold && std::fabs(speed) > 5.f && std::fabs(wrong) > 0.08f) {
      const bool left = Dot(w.attachPoint, Cross(v.forward, v.up)) < 0.f;
      if (left == (wrong * speed < 0.f)) s.brake += d.stability * std::min(1.f, 4.f * std::fabs(wrong)) * 0.9f * top;
    }
    s.friction *= d.Grip(std::hypot(w.radius * w.spinSpeed - go, Dot(rel, s.side)) / std::max(std::fabs(go), 4.f), load);
  }
}

}  // namespace Newtoon
