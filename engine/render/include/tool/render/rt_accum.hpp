// Acumulacao temporal do GI/AO do RT (docs/planos/motion_vectors.md, passo 6a): espelho em C++ da matematica de
// assets/shaders/hlsl/rt_accum.hlsl (reprojecao, rejeicao e blend). Os testes comparam os dois.
//
// Desenho: um passe de compute na resolucao do RT, antes do composite. Para cada pixel RT ele le o resultado atual do RT, reprojeta
// pela velocidade (motion.hlsl) para o quadro anterior, valida cada vizinho da historia por profundidade e normal, e faz a media
// exponencial com contagem de amostras (1/(n+1) nos primeiros quadros, piso alfaMin depois: converge rapido sem virar media eterna).
#pragma once

#include <algorithm>
#include <cmath>

#include "tool/render/motion_vectors.hpp"

namespace tool::render {

inline constexpr f32 kRtAccumMaxCount = 16.f;    // teto da contagem de amostras guardada (o piso de alfa quase sempre chega antes)
inline constexpr f32 kRtAccumDepthRel = 0.08f;   // tolerancia relativa de profundidade (a distancia de view muda um pouco com a camera)
inline constexpr f32 kRtAccumDepthAbs = 0.02f;
inline constexpr f32 kRtAccumNormalMin = 0.8f;   // dot minimo entre as normais (o GBuf guarda a normal em view space: gira com a camera)
inline constexpr f32 kRtAccumClampSigma = 1.5f;  // largura do grampo de variancia 3x3 (media +- 1.5 * stddev)

// Posicao do mesmo ponto no quadro anterior, em pixels do RT (centro do pixel = coordenada inteira). mv = velocidade em UV.
inline void rtAccumPrevPos(u32 px, u32 py, u32 rtW, u32 rtH, MotionUv mv, f32& ox, f32& oy) {
  ox = ((static_cast<f32>(px) + 0.5f) / static_cast<f32>(rtW) + mv.x) * static_cast<f32>(rtW) - 0.5f;
  oy = ((static_cast<f32>(py) + 0.5f) / static_cast<f32>(rtH) + mv.y) * static_cast<f32>(rtH) - 0.5f;
}

// A historia (profundidade prevD e normal com produto escalar normalDot) serve para este pixel (profundidade d)?
inline bool rtAccumAccept(f32 d, f32 prevD, f32 normalDot) {
  return prevD > 0.f && std::fabs(d - prevD) <= kRtAccumDepthRel * d + kRtAccumDepthAbs && normalDot >= kRtAccumNormalMin;
}

// Peso do pixel atual no blend, dado quantas amostras a historia ja tem. count = 0 -> 1 (so o atual).
inline f32 rtAccumAlpha(f32 count, f32 alphaMin) { return std::max(1.f / (count + 1.f), alphaMin); }

inline f32 rtAccumNextCount(f32 count) { return std::min(count + 1.f, kRtAccumMaxCount); }

// Grampo 3x3 por variancia (media +- 1.5 * desvio padrao) em RGB/GI antes do blend temporal (espelho de rt_accum.hlsl).
inline void rtAccumClampHistory(const float curRgb[9][3], float histRgb[3]) {
  float m1[3] = {0.f, 0.f, 0.f};
  float m2[3] = {0.f, 0.f, 0.f};
  int nValid = 0;
  for (int i = 0; i < 9; ++i) {
    const float r = curRgb[i][0], g = curRgb[i][1], b = curRgb[i][2];
    if (!std::isfinite(r) || !std::isfinite(g) || !std::isfinite(b)) continue;
    m1[0] += r; m1[1] += g; m1[2] += b;
    m2[0] += r * r; m2[1] += g * g; m2[2] += b * b;
    ++nValid;
  }
  if (nValid > 0) {
    const float invN = 1.f / static_cast<float>(nValid);
    for (int ch = 0; ch < 3; ++ch) {
      const float mean = m1[ch] * invN;
      const float var = std::max(0.f, m2[ch] * invN - mean * mean);
      const float sd = kRtAccumClampSigma * std::sqrt(var);
      histRgb[ch] = std::clamp(histRgb[ch], mean - sd, mean + sd);
    }
  }
}

}  // namespace tool::render
