#pragma once
// Espelho planar (docs/planos/54): matematica pura, sem GPU, para o passe de espelho do gpu_renderer.hpp e para os testes.
//
// Um espelho e uma superficie plana. O plano sai da matriz de mundo do objeto: o ponto e a origem do objeto e a normal
// e o eixo Y local (o plano e o XZ do objeto). O lado da normal e o lado de onde o reflexo e visto.
//
// Limites deste modelo (ver docs/planos/54):
//  - So superficies planas. Uma caixa com um lado espelhado pinta tambem os outros lados.
//  - O corte pelo plano e feito por lote (objeto inteiro), nao por triangulo: um objeto que atravessa o plano pode
//    aparecer parcialmente no reflexo.
//  - Objetos instanciados pelo Entity Manager ficam fora do reflexo (o passe usa a lista opaca comum).

#include "tool/math/math.hpp"

namespace tool::render::mirror {

// Parametros de um espelho, vindos do componente da cena.
struct Settings {
  bool on = false;
  f32 strength = 1.f;      // 0..1: quanto da imagem refletida aparece por cima do plano
  f32 resScale = 0.5f;     // escala da imagem refletida em relacao a tela (0.25..1)
  f32 cullRadius = 30.f;   // raio em torno do espelho: so objetos dentro dele entram no reflexo (sem culling de costas)
  f32 maxDist = 200.f;     // distancia da camera em que o reflexo some por completo (some de 80% a 100% dela)
};

struct Plane {
  Vec3 point;   // um ponto do plano (origem do objeto)
  Vec3 normal;  // normal unitaria; aponta para o lado onde o reflexo e visto
};

// Plano do espelho a partir da matriz de mundo (Mat4 e guardada como m[coluna][linha]: coluna 3 e a translacao).
inline Plane planeOf(const Mat4& world) {
  const Vec3 p{world.m[3][0], world.m[3][1], world.m[3][2]};
  const Vec3 n = normalize(Vec3{world.m[1][0], world.m[1][1], world.m[1][2]});
  return {p, n};
}

// Reflete um ponto no plano: a imagem de p do outro lado do espelho.
inline Vec3 reflectPoint(Vec3 p, const Plane& pl) {
  return p - pl.normal * (2.f * dot(p - pl.point, pl.normal));
}

// Reflete um vetor de direcao (sem componente de posicao): usado para o "up" da camera.
inline Vec3 reflectDir(Vec3 d, Vec3 n) {
  return d - n * (2.f * dot(d, n));
}

// Posicao e alvo da camera espelhada. O "up" tambem e refletido, para a imagem sair sem girar.
struct MirroredCamera { Vec3 eye, target, up; };
inline MirroredCamera mirroredCamera(Vec3 eye, Vec3 target, Vec3 up, const Plane& pl) {
  return {reflectPoint(eye, pl), reflectPoint(target, pl), reflectDir(up, pl.normal)};
}

// A camera ve o reflexo so pelo lado da normal. Atras do espelho nao ha imagem a mostrar.
inline bool cameraSeesFront(Vec3 eye, const Plane& pl) {
  return dot(eye - pl.point, pl.normal) > 1e-3f;
}

// Um objeto entra no reflexo se estiver do lado da normal (na frente do espelho) e dentro do raio do espelho.
// `objExtent` e a meia-extensao do objeto projetada ao longo da normal do plano (0 para um ponto ou plano sem espessura):
// objetos apoiados sobre o espelho (pivo y = 0, corpo estendido para cima) entram no reflexo, enquanto o proprio plano
// (espessura 0 na normal) e objetos atras do plano ficam de fora.
inline bool receivesReflection(Vec3 objPos, const Plane& pl, f32 radius, f32 objExtent = 0.f) {
  const Vec3 d = objPos - pl.point;
  if (dot(d, pl.normal) + objExtent <= 1e-4f) return false;
  const f32 reach = radius + objExtent;
  return dot(d, d) <= reach * reach;
}

}  // namespace tool::render::mirror
