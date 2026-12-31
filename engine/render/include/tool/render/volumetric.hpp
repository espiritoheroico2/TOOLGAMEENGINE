// ToolEngine - luz volumetrica (docs/planos/66): parametros e matematica de CPU. A marcha fica em volumetric.hlsl.
//
// Cada luz escolhe entre desligada, ajustes globais (Settings > Advanced Light) ou proprios. A "janela de luz" (LightWindow) e um
// retangulo posto num vao: o feixe do sol sai dele com comprimento proprio, o que a marcha do sol sozinha nao sabe medir
// (o mapa de sombra diz se um ponto esta iluminado, nao a que distancia fica a abertura).
#pragma once
#include "tool/math/math.hpp"

#include <algorithm>
#include <cmath>

namespace tool {

enum class VolumetricMode : u32 { Off = 0, Global = 1, Custom = 2 };

struct VolumetricParams {
  f32 intensity = 1.f;     // 0..10: brilho do feixe
  f32 density = 0.05f;     // 0.001..0.25 (1/m): quanto ar/poeira espalha a luz
  f32 anisotropy = 0.3f;   // -0.9..0.95: > 0 brilha mais olhando contra a luz
  f32 distance = 60.f;     // metros. Sol: a partir da camera. Ponto/spot: a partir da luz, 0 = alcance da luz
};

inline VolumetricParams clampVolumetric(VolumetricParams p) {
  p.intensity = std::clamp(p.intensity, 0.f, 10.f);
  p.density = std::clamp(p.density, 0.001f, 0.25f);
  p.anisotropy = std::clamp(p.anisotropy, -0.9f, 0.95f);
  p.distance = std::clamp(p.distance, 0.f, 250.f);
  return p;
}

// Ajustes que valem para uma luz. Devolve false quando ela nao tem feixe. `Custom` vale mesmo com o efeito global desligado.
inline bool resolveVolumetric(VolumetricMode mode, const VolumetricParams& own, bool globalOn, const VolumetricParams& global,
                              VolumetricParams& out) {
  if (mode == VolumetricMode::Off || (mode == VolumetricMode::Global && !globalOn)) return false;
  out = clampVolumetric(mode == VolumetricMode::Custom ? own : global);
  return out.intensity > 0.f;
}

// Alcance do feixe de um ponto ou spot: nunca passa do alcance da luz (o mapa de sombra acaba ali).
// A distancia global e so do sol: com ajustes globais a luz local usa o proprio alcance.
inline f32 localBeamRange(VolumetricMode mode, f32 distance, f32 lightRange) {
  return mode == VolumetricMode::Custom && distance > 0.f ? std::min(distance, lightRange) : lightRange;
}

// Quanto do feixe aparece a esta distancia da camera: inteiro ate 60% de viewDist, some aos poucos ate viewDist.
// 0 = sem limite. Sem isto o feixe surgia de uma vez ao chegar perto da luz.
inline f32 beamViewFade(f32 distance, f32 viewDist) {
  if (viewDist <= 0.f) return 1.f;
  const f32 t = std::clamp((viewDist - distance) / (viewDist * 0.4f), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}
// Peso de um feixe pela folga sobre o primeiro que ficou fora do limite de luzes: o que esta quase saindo ja esta fraco.
inline f32 beamBudgetFade(f32 score, f32 firstOut) {
  if (firstOut <= 0.f) return 1.f;
  const f32 t = std::clamp((score / firstOut - 1.f) / 0.35f, 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}

struct LightWindow {
  Vec3 center{}, axisX{1, 0, 0}, axisY{0, 1, 0};   // eixos unitarios do retangulo, no mundo
  f32 halfX = 0.5f, halfY = 0.5f;                  // metros
  VolumetricParams params;                         // distance = comprimento do feixe a partir da janela
  Vec3 tint{1, 1, 1};
};

// Plano (xyz, w) que da uma coordenada afim: valor = dot(xyz, P) + w.
struct AffineRow { Vec3 n{}; f32 w = 0.f; f32 at(const Vec3& p) const { return dot(n, p) + w; } };

// Espaco do feixe de uma janela: u e v em [-1, 1] dentro do retangulo e t de 0 (janela) a 1 (fim do feixe), seguindo a luz.
struct BeamSpace { AffineRow u, v, t; };

// `travel` = direcao unitaria em que a luz viaja. Falso quando a luz corre rente a janela ou a janela nao tem tamanho.
inline bool makeBeamSpace(const LightWindow& win, const Vec3& travel, BeamSpace& out) {
  const Vec3 n = cross(win.axisX, win.axisY);
  const f32 facing = dot(travel, n), len = win.params.distance;
  if (std::fabs(facing) < 0.02f || len <= 0.f || win.halfX <= 0.f || win.halfY <= 0.f) return false;
  const Vec3 perMeter = n * (1.f / facing);   // dot(P - centro, perMeter) = metros andados pela luz desde o plano da janela
  // Ponto de entrada H = P - travel * metros; u = dot(H - centro, eixoX) / meia largura. Tudo linear em P.
  const Vec3 nu = (win.axisX - perMeter * dot(travel, win.axisX)) * (1.f / win.halfX);
  const Vec3 nv = (win.axisY - perMeter * dot(travel, win.axisY)) * (1.f / win.halfY);
  const Vec3 nt = perMeter * (1.f / len);
  out.u = {nu, -dot(nu, win.center)};
  out.v = {nv, -dot(nv, win.center)};
  out.t = {nt, -dot(nt, win.center)};
  return true;
}

}  // namespace tool
