// ToolEngine - Particulas ECS: eixos de cada malha de particula. Nao depende do renderizador.
#pragma once
#include <algorithm>
#include <bit>
#include <cmath>

#include "tool/particles_ecs/world.hpp"

namespace tool::particles_ecs {

enum class MeshTurn : u8 { None, Velocity, Tumble };   // mesma ordem de tool::particles::MeshTurn

struct MeshPose {
  MeshTurn turn = MeshTurn::None;
  f32 spin = 0;   // radianos por segundo, so Tumble
};

// Eixos X, Y e Z da malha no mundo, ja com a escala.
struct MeshAxes { f32 x[3], y[3], z[3]; };

namespace detail {
inline void scaleAxis(f32 (&a)[3], f32 s) { for (f32& v : a) v *= s; }

// -Z para a velocidade; parada, a malha fica sem rotacao.
inline MeshAxes alongVelocity(f32 vx, f32 vy, f32 vz) {
  const f32 len = std::sqrt(vx * vx + vy * vy + vz * vz);
  if (!(len > 1e-5f)) return {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  const f32 z[3] = {-vx / len, -vy / len, -vz / len};
  const bool steep = std::fabs(z[1]) > 0.999f;   // quase vertical: o eixo de apoio troca para X
  f32 x[3] = {steep ? 0.0f : z[2], steep ? z[2] : 0.0f, steep ? -z[1] : -z[0]};
  const f32 xl = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
  scaleAxis(x, 1.0f / xl);
  return {{x[0], x[1], x[2]}, {z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]}, {z[0], z[1], z[2]}};
}

// Gira num eixo sorteado pelos bits de `life`, a partir de um angulo tambem sorteado.
inline MeshAxes tumbling(f32 age, f32 life, f32 spin) {
  u32 h = std::bit_cast<u32>(life) * 2654435761u;
  const auto next = [&h] { h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return static_cast<f32>(h >> 8) * (1.0f / 16777216.0f); };
  const f32 up = next() * 2.0f - 1.0f, around = next() * 6.2831853f, flat = std::sqrt(std::max(0.0f, 1.0f - up * up));
  const f32 ax = flat * std::cos(around), ay = up, az = flat * std::sin(around);
  const f32 angle = next() * 6.2831853f + spin * age, c = std::cos(angle), s = std::sin(angle), k = 1.0f - c;
  return {{c + ax * ax * k, ay * ax * k + az * s, az * ax * k - ay * s},
          {ax * ay * k - az * s, c + ay * ay * k, az * ay * k + ax * s},
          {ax * az * k + ay * s, ay * az * k - ax * s, c + az * az * k}};
}
}  // namespace detail

// O rastro (stretch) alonga a malha no sentido da velocidade quando ela aponta para la; senao, na altura.
inline MeshAxes meshAxes(const DrawBatch& b, u32 i, const MeshPose& pose) {
  MeshAxes a{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  const bool aim = pose.turn == MeshTurn::Velocity && b.vx && b.vy && b.vz;
  if (aim) a = detail::alongVelocity(b.vx[i], b.vy[i], b.vz[i]);
  else if (pose.turn == MeshTurn::Tumble && b.age && b.life) a = detail::tumbling(b.age[i], b.life[i], pose.spin);
  const f32 size = b.size[i], tall = b.stretch ? std::max(size, size + b.stretch[i]) : size;
  detail::scaleAxis(a.x, size);
  detail::scaleAxis(a.y, aim ? size : tall);
  detail::scaleAxis(a.z, aim ? tall : size);
  return a;
}

}  // namespace tool::particles_ecs
