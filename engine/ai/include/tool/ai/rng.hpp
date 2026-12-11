// ToolEngine IA - sorteio deterministico. Sem <random>: as distribuicoes da std mudam de plataforma para plataforma.
#pragma once
#include "tool/core/types.hpp"

#include <algorithm>
#include <cmath>

namespace tool::ai {

// Mesmo algoritmo do Pcg32 do World Builder (o editor pode trocar o dele por este sem mudar nenhum mapa).
struct Pcg32 {
  u64 state = 0, inc = 1;
  Pcg32(u64 seed = 0, u64 stream = 0) {
    inc = (stream << 1) | 1u;
    next();
    state += seed;
    next();
  }
  u32 next() {
    const u64 old = state;
    state = old * 6364136223846793005ULL + inc;
    const u32 x = static_cast<u32>(((old >> 18) ^ old) >> 27);
    const u32 r = static_cast<u32>(old >> 59);
    return (x >> r) | (x << ((0u - r) & 31u));
  }
  // 24 bits: representa exato em float, resultado em [0, 1).
  float u01() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
  float uniform(float a, float b) { return a + (b - a) * u01(); }
};

inline u64 splitmix64(u64 x) {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31);
}

// Escolha por tick sem estado compartilhado: o resultado nao depende de thread nem de ordem de visita.
inline u64 hashAgent(u32 seed, u32 index, u64 tick) {
  return splitmix64(splitmix64((static_cast<u64>(seed) << 32) | index) ^ tick);
}
inline float hashU01(u64 h) { return static_cast<float>(h >> 40) * (1.0f / 16777216.0f); }

// Paciencia (R35): normal(10, 1.2) por Box-Muller proprio, cortada em [7.5, 12.5].
inline float patienceDraw(Pcg32& r) {
  const float u1 = static_cast<float>((r.next() >> 8) + 1u) * (1.0f / 16777216.0f);
  const float u2 = static_cast<float>(r.next() >> 8) * (1.0f / 16777216.0f);
  const float z = std::sqrt(-2.0f * std::log(u1)) * std::cos(6.2831853f * u2);
  return std::clamp(10.0f + 1.2f * z, 7.5f, 12.5f);
}

} // namespace tool::ai
