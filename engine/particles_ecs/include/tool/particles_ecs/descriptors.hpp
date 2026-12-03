// ToolEngine - Particulas ECS: descritores de dados (o que o emissor faz). Sao structs simples, sem codigo:
// um emissor inteiro pode vir de um JSON (a leitura ainda nao existe nesta fase; ver docs/planos/55).
// Cada ModuleDesc e uma etapa da simulacao escolhida pelo tipo; os parametros que o tipo nao usa sao ignorados.
#pragma once
#include <vector>

#include "tool/particles_ecs/types.hpp"

namespace tool::particles_ecs {

// Tipos de modulo disponiveis nesta fase.
enum class ModuleKind : u8 {
  Gravity,         // soma aceleracao constante a velocidade (gravity)
  Drag,            // reduz a velocidade a cada segundo (drag = fracao perdida por segundo, 0..1)
  SizeOverLife,    // tamanho = tamanho do nascimento * lerp(sizeStart, sizeEnd, idade/vida)
  ColorOverLife,   // cor = lerp(colorStart, colorEnd, idade/vida), canal a canal
  Noise,           // nuvens: soma a velocidade um campo de ruido de valor (amp, freq, noiseSeed)
  Stretch,         // faiscas: rastro = stretchFactor * |velocidade| (vai para o lote de desenho)
  Fluid,           // fluido: SPH (fluidRadius, stiffness, restDensity, viscosity); vizinhos na mesma pool
};

// Modulo: uma etapa de simulacao com seus parametros.
struct ModuleDesc {
  ModuleKind kind = ModuleKind::Gravity;
  Vec3 gravity{0.0f, -9.8f, 0.0f};              // Gravity: aceleracao em m/s2
  f32 drag = 0.0f;                              // Drag: fracao da velocidade perdida por segundo
  f32 sizeStart = 1.0f, sizeEnd = 1.0f;         // SizeOverLife: multiplicadores no nascimento e na morte
  u32 colorStart = packRgba8(255, 255, 255, 255);  // ColorOverLife: RGBA8 no nascimento
  u32 colorEnd = packRgba8(255, 255, 255, 0);      // ColorOverLife: RGBA8 na morte
  f32 amp = 0.0f, freq = 1.0f;                  // Noise: intensidade (m/s2) e frequencia espacial
  u64 noiseSeed = 1;                            // Noise: semente do campo
  f32 stretchFactor = 0.0f;                     // Stretch: comprimento do rastro por unidade de velocidade
  f32 fluidRadius = 1.0f;                       // Fluid: raio de suavizacao h (so vizinhos a menos de h contam)
  f32 stiffness = 1.0f;                         // Fluid: rigidez k em p = k (rho - rho0)
  f32 restDensity = 0.0f;                       // Fluid: densidade de repouso rho0
  f32 viscosity = 0.0f;                         // Fluid: viscosidade (0 = sem atrito entre vizinhos)
};

// Forma de onde as particulas nascem.
enum class EmitShape : u8 {
  Point,    // no ponto de origem
  Sphere,   // dentro de uma esfera de raio `radius` (uniforme no volume)
  Box,      // dentro de uma caixa de meias-larguras `boxHalf` (uniforme no volume)
};

// Como cada particula nasce: forma, vida, velocidade, tamanho, cor e semente.
struct SpawnDesc {
  f32 rate = 0.0f;                  // particulas por segundo (taxa continua)
  u32 maxParticles = 1024;          // teto de particulas vivas deste emissor (define a capacidade da pool)
  EmitShape shape = EmitShape::Point;
  f32 radius = 0.0f;                // Sphere: raio
  Vec3 boxHalf{0.0f, 0.0f, 0.0f};   // Box: meias-larguras nos eixos X, Y, Z
  f32 lifeMin = 1.0f, lifeMax = 1.0f;     // vida em segundos (sorteada entre min e max)
  f32 speedMin = 0.0f, speedMax = 0.0f;   // velocidade inicial (sorteada entre min e max)
  f32 coneDeg = 180.0f;             // abertura do cone em graus em torno de +Y (180 = todas as direcoes)
  f32 sizeMin = 1.0f, sizeMax = 1.0f;     // tamanho inicial (sorteado entre min e max)
  u32 color = packRgba8(255, 255, 255, 255);  // cor RGBA8 inicial
  u64 seed = 1;                     // semente: mesma semente + mesmos dados = mesma simulacao
};

// Emissor completo (dados): posicao, forma de nascimento, modulos e os recursos visuais.
struct EmitterDesc {
  Vec3 origin;                      // onde o emissor esta no mundo
  SpawnDesc spawn;                  // como as particulas nascem
  std::vector<ModuleDesc> modules;  // etapas da simulacao, aplicadas na ordem da lista
  u32 mesh = kNone;                 // id na MeshLibrary (malha por particula)
  u32 material = kNone;             // id na MaterialLibrary
};

} // namespace tool::particles_ecs
