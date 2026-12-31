// ToolEngine - Particulas ECS: componente do emissor.
// No modelo ECS, o emissor e um componente (dados + estado de emissao) e as particulas sao linhas da pool dele.
// Nao ha objeto por particula: a pool e a unica coisa que cresce com o numero de particulas.
#pragma once
#include "tool/particles_ecs/descriptors.hpp"
#include "tool/particles_ecs/pool.hpp"

namespace tool::particles_ecs {

// Componente de emissor: descricao, estado de emissao (acumulador, rajada) e a pool das suas particulas.
struct EmitterComponent {
  // Cria o componente com a descricao dada; a pool e dimensionada por spawn.maxParticles.
  explicit EmitterComponent(EmitterDesc desc);

  EmitterDesc desc;                // dados do emissor (somente leitura durante a simulacao)
  ParticlePool pool;               // linhas de particula deste emissor
  f64 accumulator = 0.0;           // fracao de particula acumulada entre passos (taxa * dt)
  u32 pendingBurst = 0;            // rajada pedida pelo codigo, gasta no proximo passo
  u64 spawnedTotal = 0;            // indice global da proxima particula (base do sorteio determinista)
  u64 spawned = 0;                 // contador: particulas criadas
  u64 dropped = 0;                 // contador: particulas pedidas e nao criadas (teto ou budget)
  u64 killed = 0;                  // contador: particulas removidas por fim de vida
  u64 uid = 0;                     // identificador unico monotonico (evita colisao ABA de ponteiro no GpuBackend)
  bool enabled = true;             // emissor desligado nao emite nem simula
  bool emitting = true;            // falso = nao cria novas, mas as vivas continuam
};

} // namespace tool::particles_ecs
