// ToolEngine - Particulas ECS (fase 2): implementacao dos modulos de campo (ver fields.hpp).
#include "tool/particles_ecs/fields.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace tool::particles_ecs::fields {

namespace {

constexpr f32 kPi = 3.14159265358979f;

// Mistura de 64 bits (splitmix64), sem estado: a mesma entrada sempre da a mesma saida.
inline u64 mix64(u64 z) {
  z += 0x9E3779B97F4A7C15ull;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

// Valor aleatorio em [0, 1] para um vertice inteiro da grade de ruido.
inline f32 latticeValue(i32 ix, i32 iy, i32 iz, u64 seed) {
  const u64 h = mix64(seed ^ mix64(static_cast<u64>(static_cast<u32>(ix)) * 73856093ull ^
                                   static_cast<u64>(static_cast<u32>(iy)) * 19349663ull ^
                                   static_cast<u64>(static_cast<u32>(iz)) * 83492791ull));
  return static_cast<f32>((h >> 40) * (1.0 / 16777215.0));
}

// Converte coordenada escalar para indice de celula inteiro com protecao contra NaN/Inf/estouro de i64.
inline i64 cellCoord(f32 v, f32 invH) {
  const double scaled = static_cast<double>(v) * static_cast<double>(invH);
  if (!std::isfinite(scaled)) return 0;
  const double c = std::clamp(std::floor(scaled), -1.0e15, 1.0e15);
  return static_cast<i64>(c);
}

// Chave de celula para a grade de vizinhos: 21 bits mascarados por eixo (sem transbordar nos eixos vizinhos).
inline u64 cellKey(i64 cx, i64 cy, i64 cz) {
  constexpr i64 kBias = 1 << 20;
  constexpr u64 kMask21 = 0x1FFFFFull;
  const u64 ux = static_cast<u64>(cx + kBias) & kMask21;
  const u64 uy = static_cast<u64>(cy + kBias) & kMask21;
  const u64 uz = static_cast<u64>(cz + kBias) & kMask21;
  return (ux << 42) | (uy << 21) | uz;
}

struct FluidScratch {
  std::vector<std::pair<u64, u32>> grid;
  std::vector<i64> cx, cy, cz;
  std::vector<f32> rho, pressure, ax, ay, az;
};

}  // namespace

// Interpolacao trilinear dos vertices com suavizacao 3t^2 - 2t^3 (evita as quinas retas da interpolacao linear).
f32 valueNoise3(f32 x, f32 y, f32 z, u64 seed) {
  const f32 fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
  const i32 ix = static_cast<i32>(fx), iy = static_cast<i32>(fy), iz = static_cast<i32>(fz);
  const f32 tx = x - fx, ty = y - fy, tz = z - fz;
  const f32 sx = tx * tx * (3.0f - 2.0f * tx);
  const f32 sy = ty * ty * (3.0f - 2.0f * ty);
  const f32 sz = tz * tz * (3.0f - 2.0f * tz);
  const f32 c000 = latticeValue(ix, iy, iz, seed), c100 = latticeValue(ix + 1, iy, iz, seed);
  const f32 c010 = latticeValue(ix, iy + 1, iz, seed), c110 = latticeValue(ix + 1, iy + 1, iz, seed);
  const f32 c001 = latticeValue(ix, iy, iz + 1, seed), c101 = latticeValue(ix + 1, iy, iz + 1, seed);
  const f32 c011 = latticeValue(ix, iy + 1, iz + 1, seed), c111 = latticeValue(ix + 1, iy + 1, iz + 1, seed);
  const f32 x00 = c000 + (c100 - c000) * sx, x10 = c010 + (c110 - c010) * sx;
  const f32 x01 = c001 + (c101 - c001) * sx, x11 = c011 + (c111 - c011) * sx;
  const f32 y0 = x00 + (x10 - x00) * sy, y1 = x01 + (x11 - x01) * sy;
  return clamp01(y0 + (y1 - y0) * sz);
}

// Cada eixo amostra o ruido em um ponto deslocado; o centro 0,5 vira zero, entao a forca fica em [-amp, amp].
// shortcut: serial sobre a pool, sem SIMD; upgrade para blocos paralelos se o nuvem passar de 1 milhao.
void noiseStep(ParticlePool& p, const ModuleDesc& m, f32 dt) {
  if (m.amp == 0.0f) return;
  const u32 n = p.alive();
  const f32 k = 2.0f * m.amp * dt;
  for (u32 i = 0; i < n; ++i) {
    const f32 x = p.px[i] * m.freq, y = p.py[i] * m.freq, z = p.pz[i] * m.freq;
    p.vx[i] += k * (valueNoise3(x, y, z, m.noiseSeed) - 0.5f);
    p.vy[i] += k * (valueNoise3(x + 31.7f, y, z, m.noiseSeed) - 0.5f);
    p.vz[i] += k * (valueNoise3(x, y + 47.1f, z + 13.3f, m.noiseSeed) - 0.5f);
  }
}

// Rastro = fator * velocidade. Roda depois da integracao, entao usa a velocidade do passo.
void stretchStep(ParticlePool& p, f32 factor) {
  const u32 n = p.alive();
  for (u32 i = 0; i < n; ++i) {
    p.stretch[i] = factor * std::sqrt(p.vx[i] * p.vx[i] + p.vy[i] * p.vy[i] + p.vz[i] * p.vz[i]);
  }
}

// SPH em duas passadas sobre as mesmas posicoes: primeiro densidade e pressao, depois forcas.
// Reutiliza buffers thread_local para evitar alocacoes no heap a cada passo.
void fluidStep(ParticlePool& p, const ModuleDesc& m, f32 dt) {
  const u32 n = p.alive();
  const f32 h = m.fluidRadius;
  if (n < 2 || !(h > 0.0f) || !std::isfinite(h)) return;
  const f32 invH = 1.0f / h;
  const f32 h2 = h * h;

  thread_local FluidScratch s;
  s.grid.resize(n);
  s.cx.resize(n);
  s.cy.resize(n);
  s.cz.resize(n);
  s.rho.resize(n);
  s.pressure.resize(n);
  s.ax.assign(n, 0.0f);
  s.ay.assign(n, 0.0f);
  s.az.assign(n, 0.0f);

  // Grade: cada particula vai para a celula de tamanho h; a lista ordenada permite achar cada celula por busca binaria.
  for (u32 i = 0; i < n; ++i) {
    const i64 ix = cellCoord(p.px[i], invH), iy = cellCoord(p.py[i], invH), iz = cellCoord(p.pz[i], invH);
    s.cx[i] = ix; s.cy[i] = iy; s.cz[i] = iz;
    s.grid[i] = {cellKey(ix, iy, iz), i};
  }
  std::sort(s.grid.begin(), s.grid.end());

  // Visita os vizinhos de i (celulas 3x3x3 em volta da propria) chamando f(j) para cada j != i.
  auto forEachNeighbor = [&](u32 i, auto&& f) {
    const i64 cx = s.cx[i], cy = s.cy[i], cz = s.cz[i];
    for (i64 dx = -1; dx <= 1; ++dx)
      for (i64 dy = -1; dy <= 1; ++dy)
        for (i64 dz = -1; dz <= 1; ++dz) {
          const u64 key = cellKey(cx + dx, cy + dy, cz + dz);
          auto it = std::lower_bound(s.grid.begin(), s.grid.end(), std::make_pair(key, u32{0}));
          for (; it != s.grid.end() && it->first == key; ++it) {
            if (it->second != i) f(it->second);
          }
        }
  };

  // Densidade: poly6 = 315 / (64 pi h^9) * (h^2 - r^2)^3, contando a propria particula (r = 0).
  const f32 poly6 = 315.0f / (64.0f * kPi * h2 * h2 * h2 * h2 * h);
  const f32 spikyK = 45.0f / (kPi * h2 * h2 * h2);   // 45 / (pi h^6): modulo do gradiente spiky = spikyK (h - r)^2
  for (u32 i = 0; i < n; ++i) {
    f32 r = poly6 * h2 * h2 * h2;
    forEachNeighbor(i, [&](u32 j) {
      const f32 dx = p.px[i] - p.px[j], dy = p.py[i] - p.py[j], dz = p.pz[i] - p.pz[j];
      const f32 r2 = dx * dx + dy * dy + dz * dz;
      if (r2 < h2) r += poly6 * (h2 - r2) * (h2 - r2) * (h2 - r2);
    });
    s.rho[i] = r;
  }

  // Pressao: p = k (rho - rho0), nunca negativa (a superficie nao puxa; so empurra).
  for (u32 i = 0; i < n; ++i) s.pressure[i] = std::max(0.0f, m.stiffness * (s.rho[i] - m.restDensity));

  // Aceleracao: pressao (repulsao) mais viscosidade (alinha a velocidade dos vizinhos). Divide por rho_i.
  for (u32 i = 0; i < n; ++i) {
    f32 fx = 0.0f, fy = 0.0f, fz = 0.0f;
    forEachNeighbor(i, [&](u32 j) {
      const f32 dx = p.px[i] - p.px[j], dy = p.py[i] - p.py[j], dz = p.pz[i] - p.pz[j];
      const f32 r2 = dx * dx + dy * dy + dz * dz;
      if (!(r2 < h2) || r2 < 1e-12f) return;   // fora do raio, ou coincidentes: sem direcao, sem forca
      const f32 r = std::sqrt(r2);
      const f32 d = h - r;
      const f32 pres = (s.pressure[i] + s.pressure[j]) / (2.0f * s.rho[j]) * spikyK * d * d / r;
      fx += pres * dx;
      fy += pres * dy;
      fz += pres * dz;
      if (m.viscosity != 0.0f) {
        const f32 visc = m.viscosity * spikyK * d / s.rho[j];
        fx += visc * (p.vx[j] - p.vx[i]);
        fy += visc * (p.vy[j] - p.vy[i]);
        fz += visc * (p.vz[j] - p.vz[i]);
      }
    });
    s.ax[i] = fx / s.rho[i];
    s.ay[i] = fy / s.rho[i];
    s.az[i] = fz / s.rho[i];
  }
  for (u32 i = 0; i < n; ++i) {
    p.vx[i] += s.ax[i] * dt;
    p.vy[i] += s.ay[i] * dt;
    p.vz[i] += s.az[i] * dt;
  }
}

}  // namespace tool::particles_ecs::fields
