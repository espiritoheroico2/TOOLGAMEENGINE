// Sonda de reflexo (plano 43, escopo 2): o cubemap de 6 faces e guardado num atlas 2D de 3 x 2 faces, porque o RHI nao tem
// amostrador nem leitura de cubemap em todos os backends (o shader faz Load, como o resto do pbr.hlsl). Ordem das faces:
// coluna f % 3, linha f / 3, com f = 0 +X, 1 -X, 2 +Y, 3 -Y, 4 +Z, 5 -Z (mesma convencao do cubemap D3D).
// O calculo de direcao -> texel aqui e o mesmo de assets/shaders/hlsl/pbr.hlsl (ProbeReflection): o teste
// tests/test_probe_atlas.cpp confere a face e o texel contra a projecao real da camera de cada face.
#pragma once

#include "soft_renderer.hpp"   // Camera (projecao e lookAt usados pela captura)
#include "tool/math/math.hpp"

#include <algorithm>

namespace tool::render::probe {

inline constexpr u32 kCols = 3, kRows = 2, kFaces = 6;
// Lado de cada face em pixels. Fixo: o atlas nunca muda de tamanho (trocar a textura no meio da sessao travou o Vulkan).
// O LightProbeComp.resolution acima de kFaceSize e limitado a este valor nesta versao.
inline constexpr u32 kFaceSize = 128;

// Direcao para onde cada face olha e o "cima" dela. A direita da face e cross(forward, up), igual ao lookAt do motor.
struct FaceBasis { Vec3 forward, up; };
inline FaceBasis faceBasis(u32 f) {
  static const FaceBasis b[kFaces] = {
      {{1, 0, 0}, {0, 1, 0}},  {{-1, 0, 0}, {0, 1, 0}}, {{0, 1, 0}, {0, 0, -1}},
      {{0, -1, 0}, {0, 0, 1}}, {{0, 0, 1}, {0, 1, 0}},  {{0, 0, -1}, {0, 1, 0}}};
  return b[f % kFaces];
}

// Face do cubo que recebe a direcao d: a de maior produto escalar com o "para frente" da face (mesmo que a maior componente).
inline u32 faceOf(Vec3 d) {
  u32 best = 0;
  f32 bestDot = -1e30f;
  for (u32 f = 0; f < kFaces; ++f) {
    const f32 k = dot(d, faceBasis(f).forward);
    if (k > bestDot) { bestDot = k; best = f; }
  }
  return best;
}

// Texel (px, py) do atlas para a direcao d, com faces de `size` pixels (atlas = 3*size x 2*size).
// Coordenadas dentro da face: x = d.right / d.forward, y = d.up / d.forward; u = 0.5 + 0.5 x, v = 0.5 - 0.5 y (linha 0 no topo).
inline void atlasTexel(Vec3 d, u32 size, u32& px, u32& py) {
  const u32 f = faceOf(d);
  const FaceBasis b = faceBasis(f);
  const Vec3 right = cross(b.forward, b.up);
  const f32 z = dot(d, b.forward);
  const f32 x = z > 1e-8f ? dot(d, right) / z : 0.f;
  const f32 y = z > 1e-8f ? dot(d, b.up) / z : 0.f;
  const f32 u = std::clamp(0.5f + 0.5f * x, 0.f, 0.99999f), v = std::clamp(0.5f - 0.5f * y, 0.f, 0.99999f);
  px = (f % kCols) * size + static_cast<u32>(u * static_cast<f32>(size));
  py = (f / kCols) * size + static_cast<u32>(v * static_cast<f32>(size));
}

// Camera que captura a face f a partir de `eye`: campo de visao de 90 graus e aspecto 1 para a face cobrir exatamente o quarto de cubo.
inline Camera faceCamera(Vec3 eye, u32 f, f32 nearZ, f32 farZ) {
  const FaceBasis b = faceBasis(f);
  Camera c;
  c.eye = eye;
  c.target = eye + b.forward;
  c.up = b.up;
  c.fovY = 1.5707963f;   // 90 graus
  c.nearZ = nearZ;
  c.farZ = farZ;
  return c;
}

} // namespace tool::render::probe
