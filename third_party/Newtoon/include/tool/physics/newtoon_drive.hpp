// Newtoon Physics - o que move um veiculo alem das rodas: motor com marchas, helice, casco na agua e asas no ar.
// So dados e contas de cada peca; quem aplica as forcas no corpo e newtoon_world_drive.hpp.
#pragma once
#include "newtoon_types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace Newtoon {

constexpr float kAirDensity = 1.225f;                          // kg/m3, ao nivel do mar

// Motor a combustao: forca que depende do giro, caixa automatica e freio-motor. O giro das pecas do motor nao pesa na conta.
struct Engine {
  static constexpr int kMaxGears = 8;
  bool enabled = false;
  float peakTorque = 240.f, peakRpm = 4200.f;                  // N.m e o giro em que ela acontece
  float idleRpm = 850.f, maxRpm = 6500.f;
  std::array<float, kMaxGears> gears{3.6f, 2.1f, 1.4f, 1.05f, 0.84f, 0.7f, 0.6f, 0.5f};
  int gearCount = 6;
  float reverseRatio = 3.4f, finalDrive = 3.7f;
  float efficiency = 0.9f;                                     // o que sobra depois da transmissao
  float shiftTime = 0.25f;                                     // segundos sem tracao em cada troca
  float engineBrake = 0.15f;                                   // fracao de peakTorque que segura o carro sem acelerador
  bool manual = false;                                         // as marchas so mudam com Vehicle::ShiftGear

  // Estado escrito pelo mundo.
  int gear = 1;                                                // -1 = re
  float rpm = 0.f, shiftLeft = 0.f;

  // Curva de duas parabolas com o topo em peakRpm; corta em maxRpm.
  float Torque(float at) const noexcept {
    if (at >= maxRpm) return 0.f;
    const float below = (peakRpm - at) / peakRpm, above = (at - peakRpm) / (maxRpm - peakRpm);
    return peakTorque * (at < peakRpm ? 1.f - 0.45f * below * below : 1.f - 0.3f * above * above);
  }
  float Power() const noexcept { return Torque(rpm) * rpm * kRadPerSecond; }   // W
  float Ratio() const noexcept { return finalDrive * (gear < 0 ? -reverseRatio : gears[static_cast<size_t>(gear - 1)]); }

  // Torque total nas rodas motrizes (N.m, positivo = para a frente). `spin` = giro medio delas em rad/s; `rolling` = o giro
  // que elas teriam sem patinar: a caixa troca por ele, senao a roda que patina na largada pediria a proxima marcha.
  float Drive(float throttle, float spin, float rolling, float dt) noexcept {
    if (manual) throttle = std::fabs(throttle);                // na caixa manual a re e uma marcha
    else if (throttle < 0.f) gear = -1;
    else if (gear < 0 && throttle > 0.f) gear = 1;
    const float gas = std::fabs(throttle), shaft = std::max(0.f, spin * Ratio()) / kRadPerSecond;
    shiftLeft = std::max(0.f, shiftLeft - dt);
    if (shiftLeft <= 0.f) Shift(gas, std::min(shaft, std::max(0.f, rolling * Ratio()) / kRadPerSecond));
    // A embreagem patina na largada: o motor sobe de giro antes da roda.
    rpm = std::max(shaft, idleRpm + gas * 0.6f * (peakRpm - idleRpm));
    if (shiftLeft > 0.f) return 0.f;
    const float hold = shaft > idleRpm ? engineBrake * peakTorque * (1.f - gas) * shaft / maxRpm : 0.f;
    return (gas * Torque(rpm) - hold) * Ratio() * efficiency;
  }

  // Barco e aviao: a helice acompanha o acelerador com um pequeno atraso.
  void Spin(float throttle, float dt) noexcept {
    const float target = idleRpm + std::fabs(throttle) * 0.999f * (maxRpm - idleRpm);
    rpm += (target - rpm) * (1.f - std::exp(-dt / 0.4f));
  }

  static constexpr float kRadPerSecond = 6.28318531f / 60.f;   // de rpm para rad/s

 private:
  // Pe no fundo troca perto do limite; andando devagar troca cedo. O giro para descer fica abaixo do que sobra depois de subir.
  void Shift(float gas, float shaft) noexcept {
    if (gear < 1 || manual) return;
    const size_t g = static_cast<size_t>(gear - 1);
    if (gear < gearCount && shaft > maxRpm * (0.6f + 0.33f * gas)) ++gear;
    else if (gear > 1 && shaft * gears[g - 1] / gears[g] < maxRpm * (0.35f + 0.35f * gas)) --gear;
    else return;
    shiftLeft = shiftTime;
  }
};

// Empurra ao longo de Vehicle::forward. A forca cresce com o quadrado do giro e nunca pede mais potencia do que o motor tem.
struct Propeller {
  bool enabled = false;
  Vec3 point;                                                  // no espaco do chassi
  float maxThrust = 3000.f;                                    // N, parado e com o motor no maximo
  bool needsWater = false, steers = false;                     // steers: motor de popa, vira com a direcao
};

// Casco: a caixa que desloca agua. A agua e um plano parado na altura waterLevel.
struct Hull {
  bool enabled = false;
  Vec3 center, halfSize{1.f, 0.5f, 2.5f};
  float waterLevel = 0.f, waterDensity = 1000.f;               // m e kg/m3
  Vec3 drag{1.1f, 1.f, 0.12f};                                 // coeficientes de lado, de cima e de frente
  float damping = 0.5f;                                        // 1 = para de balancar sem repique
  float submerged = 0.f;                                       // estado: fracao do casco dentro da agua
};

// Superficie de asa, leme ou estabilizador. O angulo de ataque sai da velocidade do proprio ponto: rolar, subir e virar ja
// mudam a forca de cada uma, e e isso que estabiliza o aviao.
struct AeroSurface {
  Vec3 point, chord{0.f, 0.f, -1.f}, normal{0.f, 1.f, 0.f};    // no espaco do chassi: centro, frente e lado de cima
  float area = 1.f, aspect = 6.f;                              // m2 e alongamento (envergadura^2 / area)
  float incidence = 0.f, stall = 0.27f;                        // rad
  Vec3 control;                                                // rad de deflexao por comando: pitch, roll e yaw

  float Slope() const noexcept { return 6.28318531f / (1.f + 2.f / aspect); }
  float MaxLift() const noexcept { return Slope() * stall; }

  // Ate o estol, sustentacao linear e arrasto induzido; depois dele a asa vira uma placa plana.
  void Coefficients(float angle, float& lift, float& drag) const noexcept {
    const float a = std::fabs(angle), linear = std::min(a, stall) * Slope();
    const float past = std::clamp((a - stall) / stall, 0.f, 1.f), s = std::sin(a);
    lift = std::copysign(linear + (std::sin(2.f * a) - linear) * past, angle);
    const float induced = 0.01f + linear * linear / (3.14159265f * aspect * 0.8f);
    drag = induced + (2.f * s * s - induced) * past;
  }
};

// Aviao comum: duas meias asas, estabilizador e leme. Eixos: frente -Z, direita +X. O peso fica um pouco a frente das asas.
// `trim` (rad) positivo baixa o nariz: o aviao se equilibra numa velocidade maior.
inline std::vector<AeroSurface> MakeAirplaneSurfaces(float area, float span, float tail, float stall, float trim = 0.f) {
  const float chord = area / span, aspect = span / chord;
  AeroSurface left;
  left.area = 0.5f * area; left.aspect = aspect; left.stall = stall; left.incidence = 0.07f;
  left.point = {-0.25f * span, 0.f, 0.1f * chord};
  left.control = {0.f, 0.12f, 0.f};
  AeroSurface right = left;
  right.point.x = -left.point.x;
  right.control.y = -left.control.y;
  AeroSurface flat;                                            // estabilizador: puxar o manche baixa a cauda
  flat.area = 0.2f * area; flat.aspect = 4.f; flat.stall = stall;
  flat.incidence = trim - 0.02f;                               // segura o nariz contra o peso, que fica a frente das asas
  flat.point = {0.f, 0.f, tail};
  flat.control = {-0.3f, 0.f, 0.f};
  AeroSurface fin = flat;
  fin.area = 0.1f * area; fin.aspect = 2.f; fin.incidence = 0.f;
  fin.normal = {1.f, 0.f, 0.f};
  fin.control = {0.f, 0.f, -0.35f};
  return {left, right, flat, fin};
}

inline const char* EngineProblem(const Engine& e) noexcept {
  if (!e.enabled) return nullptr;
  if (e.gearCount < 1 || e.gearCount > Engine::kMaxGears) return "o motor precisa de 1 a 8 marchas";
  for (int i = 0; i < e.gearCount; ++i)
    if (!(e.gears[static_cast<size_t>(i)] > 0.f)) return "relacao de marcha precisa ser maior que zero";
  if (!(e.idleRpm > 0.f && e.peakRpm > e.idleRpm && e.maxRpm > e.peakRpm && std::isfinite(e.maxRpm)))
    return "os giros do motor precisam crescer: marcha lenta, forca maxima e limite";
  if (!(e.peakTorque >= 0.f && e.reverseRatio > 0.f && e.finalDrive > 0.f && e.efficiency > 0.f && e.shiftTime >= 0.f && e.engineBrake >= 0.f))
    return "motor com valor negativo ou invalido";
  return nullptr;
}

inline const char* HullProblem(const Hull& h) noexcept {
  if (!h.enabled) return nullptr;
  const bool size = h.halfSize.x > 0.f && h.halfSize.y > 0.f && h.halfSize.z > 0.f && h.halfSize.IsFinite() && h.center.IsFinite();
  const bool water = std::isfinite(h.waterLevel) && h.waterDensity > 0.f && h.damping >= 0.f && h.drag.x >= 0.f && h.drag.y >= 0.f && h.drag.z >= 0.f;
  return size && water ? nullptr : "casco com tamanho, agua ou arrasto invalido";
}

inline const char* SurfaceProblem(const AeroSurface& s) noexcept {
  const bool axes = s.point.IsFinite() && Cross(s.chord, s.normal).SqrMagnitude() > 1e-6f;
  return axes && s.area > 0.f && s.aspect > 0.f && s.stall > 0.f && std::isfinite(s.incidence) && s.control.IsFinite()
             ? nullptr : "asa com area, alongamento, angulo ou eixos invalidos";
}

}  // namespace Newtoon
