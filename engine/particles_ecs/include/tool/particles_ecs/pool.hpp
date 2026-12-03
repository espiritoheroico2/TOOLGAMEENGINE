// ToolEngine - Particulas ECS: pool de linhas (uma linha = uma particula) em SoA.
// Cada atributo e um vetor proprio com capacidade fixa, reservado na criacao: a simulacao nunca realoca.
// As linhas vivas ficam densas em [0, alive()). Morrer = sair da faixa; a compactacao mantem a ordem.
// Os campos sao publicos de proposito: os kernels (cpu_backend.cpp) leem e escrevem os vetores direto.
#pragma once
#include <cstddef>
#include <vector>

#include "tool/particles_ecs/types.hpp"

namespace tool::particles_ecs {

struct ParticlePool {
  // Cria o pool com `capacity` linhas (todos os vetores ja alocados e zerados).
  explicit ParticlePool(u32 capacity);

  // Capacidade total em linhas (teto fixo).
  u32 capacity() const { return cap_; }
  // Linhas vivas agora.
  u32 alive() const { return n_; }
  // Linhas livres no fim da faixa viva.
  u32 freeRows() const { return cap_ - n_; }

  // Reserva `count` linhas no fim da faixa viva e devolve a primeira. O chamador preenche essas linhas.
  // Exige count <= freeRows(); o emissor garante isso antes de chamar.
  u32 append(u32 count);

  // Remove as linhas com idade >= vida, mantendo a ordem das vivas. Devolve quantas saiu.
  u32 compactDead();

  // Mata todas as linhas (a memoria continua alocada para reuso).
  void clear() { n_ = 0; }

  // Define quantas linhas estao vivas (usado pelo backend GPU, que compacta na GPU e informa o resultado).
  void setAlive(u32 n) { n_ = n < cap_ ? n : cap_; }

  // Memoria ocupada pelos vetores, em bytes.
  size_t memoryBytes() const;

  // Atributos, um vetor por campo (cada um com capacity() posicoes; so [0, alive()) e valido).
  std::vector<f32> px, py, pz;      // posicao (mundo)
  std::vector<f32> vx, vy, vz;      // velocidade
  std::vector<f32> age, life;       // idade e vida total, em segundos
  std::vector<f32> size0;           // tamanho no nascimento (base para as curvas de vida)
  std::vector<f32> size;            // tamanho atual (o que o renderizador desenha)
  std::vector<f32> stretch;         // comprimento do rastro (faiscas); 0 quando o modulo Stretch nao existe
  std::vector<u32> color;           // cor RGBA8 atual

private:
  // Copia a linha `src` para `dst` em todos os vetores (usado pela compactacao).
  void copyRow(u32 dst, u32 src);

  u32 cap_ = 0;   // capacidade fixa
  u32 n_ = 0;     // linhas vivas: [0, n_)
};

} // namespace tool::particles_ecs
