// ToolEngine IA - Intelligent Driver Model (so escalares, testavel sem World).
#pragma once
#include <algorithm>
#include <cmath>

namespace tool::ai {

inline constexpr float kIdmBrakeMax = 9.0f;   // desaceleracao maxima fisica (m/s2)
inline constexpr float kIdmFreeGap = 1.0e9f;  // "sem lider"

// gap = distancia para-choque a para-choque; dv = v - vLider. Retorna a aceleracao (>= -kIdmBrakeMax).
inline float idmAccel(float v0, float T, float s0, float aMax, float b, float v, float gap, float dv) {
  gap = std::max(gap, 0.01f);                                        // evita divisao por zero e gap negativo
  const float sStar = s0 + std::max(0.0f, v * T + v * dv / (2.0f * std::sqrt(aMax * b)));
  const float vr = v / std::max(v0, 0.01f);
  const float q = sStar / gap;
  const float a = aMax * (1.0f - vr * vr * vr * vr - q * q);
  return std::max(a, -kIdmBrakeMax);
}

// Passo balistico: se v + a dt < 0 o carro para no meio do passo (sem andar para tras).
inline void idmStep(float a, float dt, float& s, float& v) {
  const float vn = v + a * dt;
  if (vn < 0.0f) {
    if (a < 0.0f) s += -(v * v) / (2.0f * a);
    v = 0.0f;
  } else {
    s += v * dt + 0.5f * a * dt * dt;
    v = vn;
  }
}

} // namespace tool::ai
