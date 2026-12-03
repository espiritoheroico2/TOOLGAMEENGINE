// ToolEngine - Particulas ECS (fase 2): modulos de campo sobre a pool. Cada funcao trabalha nas linhas vivas
// [0, alive()) de uma ParticlePool e nao cria objeto por particula.
//   - noiseStep:   nuvens (ruido de valor determinista soma velocidade);
//   - stretchStep: faiscas (rastro proporcional a velocidade);
//   - fluidStep:   fluido SPH (densidade, pressao e viscosidade entre vizinhos).
// Sao CPU e seriais por enquanto (ver docs/planos/55, secao 3.4 para o caminho GPU).
#pragma once
#include "tool/particles_ecs/descriptors.hpp"
#include "tool/particles_ecs/pool.hpp"

namespace tool::particles_ecs::fields {

// Ruido de valor 3D em [0, 1]: valores aleatorios nos vertices de uma grade, interpolados com suavizacao.
// Determinista para (x, y, z, seed): a mesma entrada sempre da a mesma saida.
f32 valueNoise3(f32 x, f32 y, f32 z, u64 seed);

// Modulo Noise: soma a cada particula um vetor de ruido com intensidade m.amp (m/s2), durante dt.
// Cada canal vem de uma amostra do ruido deslocada, para os tres eixos nao ficarem correlacionados.
void noiseStep(ParticlePool& p, const ModuleDesc& m, f32 dt);

// Modulo Stretch: grava em stretch o valor factor * |velocidade| (rastro das faiscas).
void stretchStep(ParticlePool& p, f32 factor);

// Modulo Fluid: SPH com nucleos de Muller (poly6 para densidade, spiky para pressao, viscosidade laplaciana).
// Atualiza a velocidade das linhas vivas; a posicao fica para a integracao normal. Vizinhos: grade com celulas de
// tamanho h, ordenada por chave. Pares com distancia zero sao ignorados (nao ha direcao definida).
void fluidStep(ParticlePool& p, const ModuleDesc& m, f32 dt);

} // namespace tool::particles_ecs::fields
