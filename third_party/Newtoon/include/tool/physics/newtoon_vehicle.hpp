// Newtoon Physics - veiculos: chassi (corpo dinamico) apoiado em rodas que sao raios com mola, pneu e freio.
// Cadastro no mundo com PhysicsWorld::AddVehicle; o mundo resolve as rodas dentro do passo (newtoon_world_vehicles.hpp).
#pragma once
#include "newtoon_drive.hpp"
#include "newtoon_handling.hpp"
#include "newtoon_joints.hpp"

#include <cmath>
#include <vector>

namespace Newtoon {

struct WheelCollider {
  // Montagem, no espaco do chassi: ponto de cima da suspensao. A roda desce dele na direcao contraria a Vehicle::up.
  Vec3 attachPoint;
  float radius = 0.3f, suspensionRestLength = 0.5f;            // metros
  float springStiffness = 30000.f, springDamper = 3000.f;      // N/m e N.s/m
  float mass = 15.f;                                           // kg, so para o giro da roda
  float friction = 1.f;                                        // forca maxima do pneu = friction x peso apoiado
  float sideGrip = 1.f;                                        // aderencia de lado em relacao a de frente: menos de 1 = derrapa
  bool steers = false, drives = false;

  // Estado escrito pelo mundo a cada passo.
  bool isGrounded = false;
  float currentSuspensionLength = 0.f;
  float steerAngle = 0.f, spinAngle = 0.f, spinSpeed = 0.f;    // rad, rad e rad/s
  float suspensionForce = 0.f;                                 // N
  Entity ground = kNoEntity;
  Vec3 contactPoint, contactNormal{0.f, 1.f, 0.f};
};

struct Vehicle {
  Entity chassis = kNoEntity;
  std::vector<WheelCollider> wheels;
  Vec3 forward{0.f, 0.f, -1.f}, up{0.f, 1.f, 0.f};              // no espaco do chassi
  float engineTorque = 800.f, brakeTorque = 1500.f;            // N.m: motor dividido entre as rodas motrizes; freio por roda
  float maxSteerAngle = 0.6f, maxSpeed = 40.f;                 // rad e m/s (o motor perde forca ate zerar em maxSpeed)

  // Quanto a forca lateral dos pneus inclina o carro. 1 = aplicada no chao: um corpo alto tomba na curva; 0 = na altura do
  // centro de massa: nao inclina. Num carro de verdade o peso fica embaixo; aqui o centro e o meio da caixa.
  float rollInfluence = 0.3f;

  float handbrake = 0.f;                                       // 0 a 1: trava as rodas de tras; precisa de drivetrain.enabled

  // Pecas opcionais (newtoon_drive.hpp). Com engine.enabled ela substitui engineTorque, e maxSpeed vira so um limitador.
  Engine engine;
  Propeller propeller;
  Hull hull;
  std::vector<AeroSurface> surfaces;
  float dragArea = 0.f, rollingResistance = 0.f;               // Cd x area (m2) e coeficiente dos pneus
  float balance = 0.f;                                         // 0 a 1: ajuda para a moto nao cair e o aviao nivelar
  Handling handling;                                           // tempo de resposta e ajudas (newtoon_handling.hpp)
  Rotor rotor;
  Drivetrain drivetrain;
  float windInfluence = 0.f;                                   // 0 a 1: quanto PhysicsWorld::wind empurra este veiculo

  // Comandos do jogo.
  float throttle = 0.f, steer = 0.f;                           // -1 a 1 (steer positivo = direita)
  float brake = 0.f;                                           // 0 a 1
  float pitch = 0.f, roll = 0.f, yaw = 0.f;                    // -1 a 1: nariz para cima, asa direita para baixo, nariz para a direita
  float pedal = 0.f;                                           // estado: freio usado neste passo
  VehicleCommand used;                                         // estado: comandos ja suavizados

  // Caixa manual: +1 sobe, -1 desce. A marcha antes da primeira e a re, que so entra quase parado.
  void ShiftGear(int by, float speed) noexcept {
    int next = engine.gear + by;
    if (next == 0) next = by > 0 ? 1 : -1;
    next = std::clamp(next, -1, engine.gearCount);
    if (next == engine.gear || (next < 0 && speed > 3.f)) return;
    engine.gear = next;
    engine.shiftLeft = engine.shiftTime;
  }
};

// Moto: `balance` faz o papel do piloto, que segura a inclinacao e nao pede curva impossivel.
constexpr float kRiderLateral = 0.8f;                          // curva mais forte que o piloto pede, em gravidades
inline bool HasRider(const Vehicle& v) noexcept { return v.balance > 0.f && v.surfaces.empty() && !v.rotor.enabled; }

// Maior angulo do guidao em `speed` (m/s) com o qual a curva pede no maximo `lateral` (m/s2).
inline float RiderSteerLimit(const Vehicle& v, float speed, float lateral) noexcept {
  float front = -1e9f, rear = 1e9f;
  for (const WheelCollider& w : v.wheels) {
    const float z = Dot(w.attachPoint, v.forward);
    front = std::max(front, z);
    rear = std::min(rear, z);
  }
  const float base = front - rear;
  if (!(base > 0.f)) return v.maxSteerAngle;
  const float safe = std::atan(base * lateral / std::max(speed * speed, 0.01f));
  return v.maxSteerAngle + (std::min(safe, v.maxSteerAngle) - v.maxSteerAngle) * v.balance;
}

using VehicleId = uint32_t;
constexpr VehicleId kNoVehicle = SlotPool<Vehicle>::kNone;

// Texto do problema, ou nullptr se o veiculo pode ser usado.
inline const char* VehicleProblem(const Vehicle& v) noexcept {
  if (v.chassis == kNoEntity) return "o veiculo nao tem chassi";
  if (v.wheels.empty() && !v.propeller.enabled && !v.hull.enabled && v.surfaces.empty() && !v.rotor.enabled) return "o veiculo nao tem rodas";
  if (v.propeller.enabled && !(v.engine.enabled && v.propeller.maxThrust >= 0.f && v.propeller.point.IsFinite()))
    return "a helice precisa de um motor ligado e de uma forca valida";
  if (v.rotor.enabled && !v.engine.enabled) return "o rotor precisa de um motor ligado";
  if (const char* why = EngineProblem(v.engine)) return why;
  if (const char* why = HandlingProblem(v.handling)) return why;
  if (const char* why = RotorProblem(v.rotor)) return why;
  if (const char* why = DrivetrainProblem(v.drivetrain)) return why;
  if (const char* why = HullProblem(v.hull)) return why;
  for (const AeroSurface& s : v.surfaces)
    if (const char* why = SurfaceProblem(s)) return why;
  if (!(v.dragArea >= 0.f && v.rollingResistance >= 0.f && v.balance >= 0.f && v.balance <= 1.f && v.windInfluence >= 0.f && v.windInfluence <= 1.f))
    return "arrasto, resistencia dos pneus, equilibrio ou vento invalido";
  if (!v.forward.IsFinite() || !v.up.IsFinite() || Cross(v.forward, v.up).SqrMagnitude() < 1e-6f)
    return "eixos do veiculo invalidos";
  if (!(v.engineTorque >= 0.f && v.brakeTorque >= 0.f && v.maxSpeed > 0.f && std::isfinite(v.maxSteerAngle)))
    return "motor, freio ou direcao invalidos";
  if (!(v.rollInfluence >= 0.f && v.rollInfluence <= 1.f)) return "rollInfluence precisa ficar entre 0 e 1";
  for (const WheelCollider& w : v.wheels) {
    const bool shape = w.attachPoint.IsFinite() && w.radius > 0.f && w.suspensionRestLength > 0.f;
    const bool forces = w.springStiffness > 0.f && w.springDamper >= 0.f && w.mass > 0.f && w.friction >= 0.f && w.sideGrip > 0.f;
    if (!shape || !forces) return "roda com ancora, raio, mola, massa ou atrito invalido";
  }
  return nullptr;
}

// Contas de uma roda durante um passo. Todas as rodas leem a mesma velocidade e so depois os impulsos sao
// aplicados: a ordem das rodas nao inclina o carro.
class VehicleSolver {
 public:
  struct Wheel {
    WheelCollider* w = nullptr;
    Vec3 along, side, normal;                                  // eixos do contato no mundo
    Vec3 loadPoint;                                            // onde o peso e a tracao agem: o contato, ou embaixo do centro numa moto
    Vec3 sidePoint;                                            // onde a forca lateral age (Vehicle::rollInfluence)
    float kAlong = 0.f, kSide = 0.f, gamma = 0.f, bias = 0.f, normalMass = 0.f;
    float pNormal = 0.f, pAlong = 0.f, pSide = 0.f;            // impulsos somados (N.s)
    float spinStart = 0.f, drive = 0.f, brake = 0.f, inertia = 1.f, friction = 1.f;
  };

  // Mola e amortecedor implicitos: estaveis com qualquer rigidez e tamanho de passo. A roda empurra, nunca puxa.
  static void PrepareSuspension(Wheel& s, float k, float compression, float dt) noexcept {
    s.gamma = 1.f / (dt * (s.w->springDamper + dt * s.w->springStiffness));
    s.bias = -compression * dt * s.w->springStiffness * s.gamma;
    s.normalMass = 1.f / (k + s.gamma);
  }
  static float SolveSuspension(Wheel& s, float speed) noexcept {
    const float old = s.pNormal;
    s.pNormal = std::max(0.f, old - s.normalMass * (speed + s.bias + s.gamma * old));
    return s.pNormal - old;
  }

  // Pneu: segura o lado, transmite motor e freio no comprimento, e os dois juntos nao passam de atrito x apoio.
  static void SolveTire(Wheel& s, float speedAlong, float speedSide, float& dAlong, float& dSide) noexcept {
    const float oldAlong = s.pAlong, oldSide = s.pSide, r = s.w->radius;
    s.pSide = oldSide - speedSide / s.kSide;
    s.pAlong = oldAlong - speedAlong / s.kAlong;               // roda travada pelo freio
    const float free = s.spinStart + (s.drive - s.pAlong * r) / s.inertia;
    if (std::fabs(free) * s.inertia > s.brake) {               // o freio nao segura: a roda gira
      const float spin = s.spinStart + (s.drive - std::copysign(s.brake, free)) / s.inertia;
      s.pAlong = (r * spin - speedAlong + s.kAlong * oldAlong) / (s.kAlong + r * r / s.inertia);
    }
    const float top = s.friction * s.pNormal, size = std::hypot(s.pAlong, s.pSide / s.w->sideGrip);
    if (size > top) {
      const float scale = size > 0.f ? top / size : 0.f;
      s.pAlong *= scale;
      s.pSide *= scale;
    }
    dAlong = s.pAlong - oldAlong;
    dSide = s.pSide - oldSide;
  }

  // Giro da roda no fim do passo: motor, reacao do chao e, por ultimo, o freio ate parar.
  static void FinishSpin(Wheel& s, float dt) noexcept {
    const float free = s.spinStart + (s.drive - s.pAlong * s.w->radius) / s.inertia;
    s.w->spinSpeed = std::copysign(std::max(0.f, std::fabs(free) - s.brake / s.inertia), free);
    s.w->spinAngle = std::remainder(s.w->spinAngle + s.w->spinSpeed * dt, 6.28318531f);
    s.w->suspensionForce = s.pNormal / dt;
  }
};

}  // namespace Newtoon
