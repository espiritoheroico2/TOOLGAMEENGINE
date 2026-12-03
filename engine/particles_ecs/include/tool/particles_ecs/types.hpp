// ToolEngine - Particulas ECS (biblioteca nova, fase 1): tipos basicos.
// Tudo aqui e dado puro. Nada de objeto por particula: cada atributo e um vetor proprio (SoA) em pool_.hpp.
// Cores ficam empacotadas em u32 RGBA8, com o canal R no byte mais baixo (igual a biblioteca particulas v2).
#pragma once
#include <cstdint>

#include "tool/core/types.hpp"

namespace tool::particles_ecs {

using tool::f32;
using tool::f64;
using tool::i32;
using tool::i64;
using tool::u32;
using tool::u64;
using tool::u8;

// Indice "nenhum": malha, material, textura ou slot invalido.
inline constexpr u32 kNone = tool::kInvalidIndex;

// Vetor de 3 componentes em f32 (posicoes, velocidades, direcoes, forca).
struct Vec3 {
  f32 x = 0.0f;
  f32 y = 0.0f;
  f32 z = 0.0f;
};

// Monta uma cor RGBA8 a partir de canais inteiros 0..255 (R no byte baixo).
constexpr u32 packRgba8(u32 r, u32 g, u32 b, u32 a) {
  return (r & 0xFFu) | ((g & 0xFFu) << 8) | ((b & 0xFFu) << 16) | ((a & 0xFFu) << 24);
}

// Monta uma cor RGBA8 a partir de canais 0..1 (valores fora da faixa sao cortados).
u32 packRgbaF(f32 r, f32 g, f32 b, f32 a);

// Canal i de uma cor RGBA8 (0 = R, 1 = G, 2 = B, 3 = A), como inteiro 0..255.
constexpr u32 channel(u32 rgba, u32 i) { return (rgba >> (8u * i)) & 0xFFu; }

// Interpola duas cores RGBA8 canal a canal. t em 0..1 (0 = a, 1 = b); fora da faixa e cortado.
u32 lerpRgba8(u32 a, u32 b, f32 t);

// Corta v em 0..1.
f32 clamp01(f32 v);

// Handle de emissor: indice no mundo + geracao. A geracao muda quando o slot e reaproveitado,
// assim um handle antigo deixa de valer (World::valid devolve falso) em vez de apontar para outro emissor.
struct EmitterHandle {
  u32 index = kNone;
  u32 generation = 0;
};

} // namespace tool::particles_ecs
