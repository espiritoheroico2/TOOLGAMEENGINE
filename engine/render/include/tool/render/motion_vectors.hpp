// Vetores de movimento (docs/planos/motion_vectors.md): matematica, memoria do quadro anterior por vista e o espelho em C++ do
// que assets/shaders/hlsl/motion.hlsl calcula na GPU (os testes comparam os dois).
//
// Convencao da velocidade gravada (alvo RG16F):
//   velocidade = uvAnterior - uvAtual, em UV (0..1), com UV no mesmo sentido da imagem (x para a direita, y para BAIXO, origem no
//   topo-esquerdo). Em NDC (y para cima) isso e (anteriorNdc - atualNdc) * (0.5, -0.5): o sinal de y inverte, porque o NDC sobe e o UV desce.
//   Um pixel que andou para a direita na tela (atual.x > anterior.x) tem velocidade x NEGATIVA. Somar a velocidade ao UV atual
//   da o UV do mesmo ponto no quadro anterior (reprojecao). Zero = sem movimento (ou sem geometria / sem historia).
#pragma once
#include "tool/core/cpp23_compat.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

#include "tool/math/math.hpp"

namespace tool::render {

// Deslocamento em coordenadas de tela normalizadas (NDC, -1..1), no sentido "quadro anterior - quadro atual".
struct MotionNdc {
  f32 x = 0.f, y = 0.f;
};

// Velocidade em UV (convencao acima).
struct MotionUv {
  f32 x = 0.f, y = 0.f;
};

// NDC (y para cima) -> UV (y para baixo): metade da escala e y invertido.
inline MotionUv ndcToUv(MotionNdc n) { return {n.x * 0.5f, -n.y * 0.5f}; }

// Corte de camera por giro: o limite vem da VELOCIDADE angular (graus/s) e nao de um valor fixo por quadro. Com limite fixo de 60
// graus/quadro, a 15 FPS um giro comum de mouse (~1000 graus/s) cortava a historia do RT-accum justamente quando o FPS esta baixo.
// 3600 graus/s * (1/60 s) = 60 graus: a 60 FPS ou mais o comportamento antigo (piso de 60 graus por quadro) fica igual.
// O teto de 150 graus mantem a meia-volta quase total como corte mesmo com dt grande (dot nunca passa de -1).
inline f32 cameraTurnCutMinDot(f32 dtSeconds) {
  constexpr f32 kDegPerSec = 3600.f, kFloorDeg = 60.f, kCapDeg = 150.f, kRad = 3.14159265f / 180.f;
  const f32 deg = dtSeconds > 0.f ? std::min(std::max(kDegPerSec * dtSeconds, kFloorDeg), kCapDeg) : kFloorDeg;
  return std::cos(deg * kRad);
}

// Memoria do quadro anterior de uma vista. Scene e Game sao vistas separadas: cada uma precisa da sua.
struct MotionHistory {
  Mat4 prevViewProj{};
  Vec3 prevEye{}, prevFwd{0.f, 0.f, -1.f};
  bool valid = false;
  bool hadPrev = false;   // o ultimo step() recebeu um quadro anterior valido (falso no primeiro quadro, apos reset ou corte de camera)

  // Devolve o viewProj do quadro anterior e guarda o atual para o proximo quadro.
  // Na primeira chamada (ou depois de reset) devolve o atual, para que o movimento seja zero.
  Mat4 step(const Mat4& cur) {
    hadPrev = valid;
    const Mat4 prev = valid ? prevViewProj : cur;
    prevViewProj = cur;
    valid = true;
    return prev;
  }

  // Como step(), mas detecta corte de camera: salto maior que maxJump metros ou giro acima do limite de cameraTurnCutMinDot(dt)
  // zera a historia (a velocidade desse quadro seria lixo e o historico temporal deve ser descartado).
  // dt = duracao do quadro em segundos (padrao 1/60: o piso de 60 graus).
  Mat4 step(const Mat4& cur, Vec3 eye, Vec3 fwd, f32 maxJump = 25.f, f32 dt = 1.f / 60.f) {
    if (valid && (length(eye - prevEye) > maxJump || dot(fwd, prevFwd) < cameraTurnCutMinDot(dt))) valid = false;
    prevEye = eye; prevFwd = fwd;
    return step(cur);
  }

  // Corte de camera ou troca de cena: o proximo quadro nao tem movimento.
  void reset() { valid = false; }
};

// Movimento de um ponto fixo do mundo entre o quadro anterior e o atual, so por causa da camera.
// Um ponto parado com a camera parada devolve (0, 0). Objetos que se movem entram em objectMotionUv.
inline MotionNdc cameraMotionNdc(const Mat4& prevVp, const Mat4& curVp, Vec3 worldPos) {
  const Vec3 a = prevVp.transformPoint(worldPos);
  const Vec3 b = curVp.transformPoint(worldPos);
  return {a.x - b.x, a.y - b.y};
}

// Inversa de uma matriz de vista (rotacao + translacao, sem escala): R^T e -R^T t. Evita uma inversa geral de 4x4.
inline Mat4 rigidInverse(const Mat4& v) {
  Mat4 r;
  for (int c = 0; c < 3; ++c)
    for (int row = 0; row < 3; ++row) r.m[c][row] = v.m[row][c];
  for (int row = 0; row < 3; ++row) {
    f32 s = 0.f;
    for (int k = 0; k < 3; ++k) s += r.m[k][row] * v.m[3][k];
    r.m[3][row] = -s;
  }
  return r;
}

// Espelho de MotionCamMain (motion.hlsl): velocidade de camera de um pixel a partir da distancia linear de view `d` (GBuf.w) e do
// NDC atual (ndcX, ndcY com y para cima). proj00/proj11 = P00 e P11 da projecao. d <= 0 (sem geometria) devolve zero.
inline MotionUv cameraMotionFromDepth(const Mat4& prevVp, const Mat4& invView, f32 proj00, f32 proj11, f32 ndcX, f32 ndcY, f32 d) {
  if (d <= 0.f) return {};
  const Vec4 world = invView.mul({ndcX * d / proj00, ndcY * d / proj11, -d, 1.f});
  const Vec4 pc = prevVp.mul({world.x, world.y, world.z, 1.f});
  if (pc.w <= 1e-6f) return {};
  return ndcToUv({pc.x / pc.w - ndcX, pc.y / pc.w - ndcY});
}

// Espelho do ramo "sem geometria" de MotionCamMain: o ceu esta no infinito, entao so a rotacao da camera move o pixel (direcao com w = 0
// no viewProj anterior; a translacao nao entra). Mesma convencao de velocidade.
inline MotionUv cameraMotionSky(const Mat4& prevVp, const Mat4& invView, f32 proj00, f32 proj11, f32 ndcX, f32 ndcY) {
  const Vec4 dir = invView.mul({ndcX / proj00, ndcY / proj11, -1.f, 0.f});
  const Vec4 pc = prevVp.mul({dir.x, dir.y, dir.z, 0.f});
  if (pc.w <= 1e-6f) return {};
  return ndcToUv({pc.x / pc.w - ndcX, pc.y / pc.w - ndcY});
}

// Matriz de mundo do quadro anterior dos objetos desenhados pela CPU (fora do Entity Manager), por chave estavel do objeto.
// So tem conteudo enquanto o chamador usa track(); clear() libera tudo (rastreio desligado, teleporte, troca de cena).
struct MotionPrevWorlds {
  FlatMap<u64, Mat4> prev, next;
  static bool same(const Mat4& a, const Mat4& b) { return std::memcmp(&a, &b, sizeof(Mat4)) == 0; }
  // Registra o mundo deste quadro. true (e `prevOut`) so se o objeto ja existia no quadro anterior e a matriz mudou.
  bool track(u64 key, const Mat4& w, Mat4& prevOut) {
    next[key] = w;
    const auto it = prev.find(key);
    if (it == prev.end() || same(it->second, w)) return false;
    prevOut = it->second;
    return true;
  }
  void endFrame() { prev.swap(next); next.clear(); }   // quem nao foi desenhado neste quadro e esquecido
  void clear() { FlatMap<u64, Mat4>().swap(prev); FlatMap<u64, Mat4>().swap(next); }
  bool empty() const { return prev.empty() && next.empty(); }
};

// Espelho de MotionObjMain (motion.hlsl): velocidade de um ponto local de um objeto que se moveu, com camera e matriz de mundo
// do quadro anterior e do atual. Inclui o movimento de camera (o objeto desenhado substitui o valor do passe de camera).
inline MotionUv objectMotionUv(const Mat4& prevVp, const Mat4& prevWorld, const Mat4& curVp, const Mat4& curWorld, Vec3 local) {
  const Vec4 c = curVp.mul(curWorld.mul({local.x, local.y, local.z, 1.f}));
  const Vec4 p = prevVp.mul(prevWorld.mul({local.x, local.y, local.z, 1.f}));
  if (c.w <= 1e-6f || p.w <= 1e-6f) return {};
  return ndcToUv({p.x / p.w - c.x / c.w, p.y / p.w - c.y / c.w});
}

// ---- Jitter de subpixel do FSR 4 (docs/planos/motion_vectors.md, passo 6b) ----
// Inverso radical de `index` (>= 1) na base dada: a sequencia de Halton. halton(1,2) = 0.5, halton(2,2) = 0.25, halton(3,2) = 0.75.
inline f32 halton(u32 index, u32 base) {
  f32 f = 1.f, r = 0.f;
  while (index > 0) { f /= static_cast<f32>(base); r += f * static_cast<f32>(index % base); index /= base; }
  return r;
}

// Fases da sequencia para a razao render -> saida (mesma conta do FFX: 8 * razao^2, arredondado para cima). Ex.: 2x -> 32.
inline int fsrJitterPhaseCount(u32 renderW, u32 outW) {
  const f32 r = static_cast<f32>(outW) / static_cast<f32>(renderW ? renderW : 1u);
  return std::max(1, static_cast<int>(std::ceil(8.f * r * r)));
}

// Offset de subpixel (em pixels do alvo de render, -0.5..0.5) da fase `index`: Halton(2,3), a mesma formula de ffxFsr2GetJitterOffset.
inline void fsrJitterPixels(int index, int phaseCount, f32& x, f32& y) {
  const u32 i = static_cast<u32>(((index % phaseCount) + phaseCount) % phaseCount) + 1u;
  x = halton(i, 2) - 0.5f;
  y = halton(i, 3) - 0.5f;
}

// Pixels (y para baixo) -> deslocamento NDC somado a projecao (y para cima): 2*jx/w e -2*jy/h.
inline void jitterPixelsToNdc(f32 jx, f32 jy, u32 w, u32 h, f32& nx, f32& ny) {
  nx = 2.f * jx / static_cast<f32>(w); ny = -2.f * jy / static_cast<f32>(h);
}

}  // namespace tool::render
