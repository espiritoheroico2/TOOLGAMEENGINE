// Mudancas que afetam mapas de sombra: diario das esferas (antiga e nova) de quem faz sombra, com numero de ordem crescente.
// O Entity Manager escreve; o GpuRenderer pergunta, por cascata ou face, se algo mudou dentro do volume dela.
#pragma once
#include "tool/core/types.hpp"
#include "tool/render/frustum_cull.hpp"

#include <cstring>
#include <vector>

namespace tool::render {

class ShadowChanges {
public:
  static constexpr std::size_t kMax = 4096;   // acima disto perguntar custa mais do que redesenhar: vale "tudo mudou"

  // Anota uma esfera. Sem limites conhecidos nao da para saber o que ela cobre: vale "tudo mudou".
  void record(const SphereBounds& s) {
    if (full_) return;
    if (!s.valid || log_.size() >= kMax) { recordAll(); return; }
    log_.push_back(s);
  }
  void recordAll() { base_ = head() + 1; log_.clear(); full_ = true; }
  // Verdadeiro ate o fim do quadro depois de "tudo mudou": quem escreve pode pular a conta da esfera.
  bool full() const { return full_; }

  u64 head() const { return base_ + log_.size(); }
  // Fim do quadro: quem nao perguntou neste quadro fica para tras e, na proxima pergunta, recebe "mudou".
  void endFrame() { base_ = head(); log_.clear(); full_ = false; }

  // Algo mudou neste volume desde `seen`? sidesOnly = cascata do sol, onde quem esta atras do plano proximo ainda faz sombra.
  bool touched(u64 seen, const Frustum& f, bool sidesOnly) const {
    if (seen < base_) return true;
    for (std::size_t i = static_cast<std::size_t>(seen - base_); i < log_.size(); ++i)
      if (sidesOnly ? sphereInFrustumSides(f, log_[i]) : sphereInFrustum(f, log_[i])) return true;
    return false;
  }

private:
  std::vector<SphereBounds> log_;
  u64 base_ = 1;      // numero de ordem da primeira esfera guardada (0 = nunca perguntou)
  bool full_ = false;
};

// O que um mapa de sombra guardado sabe de si: com que casters, regras de culling e camera foi desenhado.
struct ShadowMapMark {
  u64 seen = 0;       // ate onde leu o ShadowChanges
  u64 culling = 0;    // assinatura do culling da GPU (Entity Manager, camadas, LOD); 0 = sem Entity Manager
  u64 drawn = 0;      // assinatura dos casters enviados pela CPU
  f32 eye[3] = {0.f, 0.f, 0.f};
};

// O LOD da sombra depende da distancia da camera: acima disto o mapa e refeito mesmo sem ninguem mudar.
inline constexpr f32 kShadowEyeStep = 2.f;

inline bool shadowEyeMoved(const ShadowMapMark& m, f32 x, f32 y, f32 z) {
  const f32 dx = x - m.eye[0], dy = y - m.eye[1], dz = z - m.eye[2];
  return dx * dx + dy * dy + dz * dz > kShadowEyeStep * kShadowEyeStep;
}

inline void shadowMix(u64& h, u64 v) { h = (h ^ v) * 1099511628211ull; h ^= h >> 32; }
inline void shadowMixBytes(u64& h, const void* p, std::size_t n) {
  const auto* b = static_cast<const unsigned char*>(p);
  for (; n >= 8; n -= 8, b += 8) { u64 v; std::memcpy(&v, b, 8); shadowMix(h, v); }
  u64 tail = 0;
  if (n > 0) { std::memcpy(&tail, b, n); shadowMix(h, tail); }
}

} // namespace tool::render
