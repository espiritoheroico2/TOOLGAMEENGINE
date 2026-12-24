// Newtoon Physics - como o veiculo responde: comandos suavizados e ajudas (Handling), rotor de helicoptero (Rotor) e a parte
// realista da transmissao, dos pneus e da eletronica (Drivetrain). So dados e contas; as forcas saem em newtoon_world_handling.hpp.
#pragma once
#include "newtoon_types.hpp"

#include <algorithm>
#include <cmath>

namespace Newtoon {

// Comandos ja limitados e suavizados: e o que as rodas, a helice, as asas e o rotor leem.
struct VehicleCommand {
  float throttle = 0.f, steer = 0.f, brake = 0.f;
  float pitch = 0.f, roll = 0.f, yaw = 0.f;
};

// Dirigibilidade. Os valores padrao nao mudam nada: o veiculo responde na hora e sem ajuda.
struct Handling {
  float steerTime = 0.f, steerReturn = 0.f;                    // segundos do centro ao fim e de volta
  float throttleTime = 0.f, releaseTime = 0.f, brakeTime = 0.f;
  float fastSteer = 1.f, fastSpeed = 30.f;                     // fracao do angulo que sobra a partir de fastSpeed (m/s)
  float topSpeed = 0.f, reverseSpeed = 0.f;                    // m/s; 0 = sem limite proprio
  float turnHelp = 0.f;                                        // 0 a 1: leva o giro do corpo para a curva pedida
  float maxLean = 0.785398f, leanRate = 8.f;                   // moto: inclinacao maxima (rad) e rapidez (1/s)

  // Anda de `now` ate `want`: `rise` segundos por unidade ao se afastar do zero, `fall` ao voltar.
  static float Ease(float now, float want, float rise, float fall, float dt) noexcept {
    const float time = now * want >= 0.f && std::fabs(want) > std::fabs(now) ? rise : fall;
    if (!(time > 0.f)) return want;
    const float step = dt / time;
    return now + std::clamp(want - now, -step, step);
  }
  float SteerScale(float speed) const noexcept {
    return 1.f + (fastSteer - 1.f) * std::clamp(std::fabs(speed) / fastSpeed, 0.f, 1.f);
  }
};

// Rotor principal e de cauda. O motor do veiculo da a potencia. Eixo do rotor = Vehicle::up.
struct Rotor {
  bool enabled = false;
  // Piloto automatico: throttle pede subida, pitch e roll pedem velocidade horizontal e yaw pede giro; solto, fica parado no ar.
  // Falso: throttle e o coletivo (0 a 1) e pitch, roll e yaw giram o corpo, como nos comandos de verdade.
  bool hold = true;
  float radius = 5.f, maxLift = 14000.f;                       // metros e N
  float spinUp = 3.f;                                          // segundos do motor desligado ao giro de voo
  float moveSpeed = 40.f, climbSpeed = 6.f;                    // m/s, com o piloto automatico
  float maxTilt = 0.45f, response = 1.2f;                      // rad e segundos para chegar na velocidade pedida
  float turnRate = 1.2f, tiltRate = 1.1f;                      // rad/s com o comando no fim
  float stability = 0.f;                                       // sem piloto automatico: 0 = segue inclinado; 1 = volta a nivelar
  float torqueReaction = 0.f;                                  // sem piloto automatico: 1 = subir o coletivo gira o corpo, o pedal compensa

  // Estado escrito pelo mundo.
  float turn = -1.f;                                           // giro do rotor, de 0 a 1; -1 = ainda nao comecou
  float lift = 0.f, height = 0.f;                              // N e metros do corpo ate o chao
  bool landed = false;

  float Disk() const noexcept { return 3.14159265f * radius * radius; }
  // Maior forca que `power` (W) sustenta parado no ar (teoria do disco, com 70% de rendimento).
  float LiftFromPower(float power) const noexcept {
    const float x = std::max(0.f, power) * 0.7f * std::sqrt(2.f * 1.225f * Disk());
    return std::cbrt(x * x);
  }
  // Perto do chao o ar nao escapa e o rotor empurra mais (Cheeseman e Bennett, limitado a 30%).
  float GroundEffect() const noexcept {
    const float z = std::max(height + 0.3f * radius, 0.5f * radius), q = radius / (4.f * z);
    return std::min(1.3f, 1.f / (1.f - q * q));
  }
};

enum class Differential { Open, LimitedSlip, Locked };

// Transmissao, pneus e eletronica realistas. Desligado, o veiculo usa o modelo simples.
struct Drivetrain {
  bool enabled = false;
  float flywheel = 0.15f;                                      // kg.m2 das pecas que giram no motor: pesa muito em primeira
  Differential differential = Differential::LimitedSlip;
  float lockTorque = 250.f;                                    // N.m que o diferencial limitado passa de uma roda para a outra
  float frontShare = 0.5f, brakeFront = 0.6f;                  // parte da frente no torque (4x4) e no freio
  float antiRollFront = 0.f, antiRollRear = 0.f;               // barra estabilizadora, em fracao da mola
  float downforce = 0.f;                                       // m2: apoio do ar (coeficiente x area)
  float slipPeak = 0.12f, slideGrip = 0.8f;                    // deslizamento com mais aderencia e o que sobra patinando
  float loadLoss = 0.12f;                                      // aderencia perdida a cada peso extra igual ao de repouso
  float turbo = 0.f, turboLag = 1.2f;                          // forca extra (0.4 = +40%) e segundos para encher
  float abs = 0.f, traction = 0.f, stability = 0.f;            // 0 a 1

  float boost = 0.f;                                           // estado: quanto o turbo encheu, de 0 a 1

  // Aderencia de um pneu: sobe ate slipPeak e cai ate slideGrip quando patina; pneu mais carregado rende menos por quilo.
  float Grip(float slip, float load) const noexcept {
    const float past = std::max(1.f, slip / slipPeak);
    return (slideGrip + (1.f - slideGrip) / past) * std::clamp(1.f - loadLoss * (load - 1.f), 0.5f, 1.3f);
  }
};

inline const char* HandlingProblem(const Handling& h) noexcept {
  const bool times = h.steerTime >= 0.f && h.steerReturn >= 0.f && h.throttleTime >= 0.f && h.releaseTime >= 0.f && h.brakeTime >= 0.f;
  const bool rest = h.fastSteer >= 0.f && h.fastSteer <= 1.f && h.fastSpeed > 0.f && h.topSpeed >= 0.f && h.reverseSpeed >= 0.f &&
                    h.turnHelp >= 0.f && h.turnHelp <= 1.f && h.maxLean > 0.f && h.maxLean < 1.5f && h.leanRate > 0.f;
  return times && rest ? nullptr : "dirigibilidade com tempo, velocidade ou inclinacao invalida";
}

inline const char* RotorProblem(const Rotor& r) noexcept {
  if (!r.enabled) return nullptr;
  const bool size = r.radius > 0.f && r.maxLift > 0.f && r.spinUp >= 0.f && std::isfinite(r.maxLift);
  const bool fly = r.moveSpeed >= 0.f && r.climbSpeed >= 0.f && r.maxTilt > 0.f && r.maxTilt < 1.4f && r.response > 0.f && r.turnRate >= 0.f && r.tiltRate >= 0.f;
  return size && fly && r.stability >= 0.f && r.stability <= 1.f && r.torqueReaction >= 0.f ? nullptr : "rotor com tamanho, forca ou resposta invalida";
}

inline const char* DrivetrainProblem(const Drivetrain& d) noexcept {
  if (!d.enabled) return nullptr;
  const auto unit = [](float x) { return x >= 0.f && x <= 1.f; };
  const bool parts = d.flywheel >= 0.f && d.lockTorque >= 0.f && d.antiRollFront >= 0.f && d.antiRollRear >= 0.f && d.downforce >= 0.f &&
                     d.slipPeak > 0.f && d.loadLoss >= 0.f && d.turbo >= 0.f && d.turboLag >= 0.f;
  return parts && unit(d.frontShare) && unit(d.brakeFront) && unit(d.slideGrip) && unit(d.abs) && unit(d.traction) && unit(d.stability)
             ? nullptr : "transmissao, pneus ou eletronica com valor invalido";
}

}  // namespace Newtoon
