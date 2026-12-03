// ToolEngine - Particulas ECS: implementacao do pool de linhas (ver pool.hpp).
#include "tool/particles_ecs/pool.hpp"

#include <cassert>

namespace tool::particles_ecs {

// Aloca todos os vetores de uma vez, com a capacidade fixa.
ParticlePool::ParticlePool(u32 capacity) : cap_(capacity), n_(0) {
  px.assign(cap_, 0.0f);
  py.assign(cap_, 0.0f);
  pz.assign(cap_, 0.0f);
  vx.assign(cap_, 0.0f);
  vy.assign(cap_, 0.0f);
  vz.assign(cap_, 0.0f);
  age.assign(cap_, 0.0f);
  life.assign(cap_, 0.0f);
  size0.assign(cap_, 0.0f);
  size.assign(cap_, 0.0f);
  stretch.assign(cap_, 0.0f);
  color.assign(cap_, 0u);
}

// Reserva no fim: so move a fronteira de linhas vivas. Quem chama preenche as linhas devolvidas.
u32 ParticlePool::append(u32 count) {
  assert(count <= freeRows() && "append acima da capacidade da pool");
  const u32 first = n_;
  n_ += count;
  return first;
}

// Compactacao estavel: copia para tras as linhas que sobrevivem. Mantem a ordem, o que deixa a simulacao reproduzivel.
u32 ParticlePool::compactDead() {
  u32 write = 0;
  u32 removed = 0;
  for (u32 read = 0; read < n_; ++read) {
    if (age[read] >= life[read]) {   // morta: nao copia
      ++removed;
      continue;
    }
    if (write != read) copyRow(write, read);
    ++write;
  }
  n_ = write;
  return removed;
}

// Bytes por linha: 11 atributos f32 + 1 u32 = 48 bytes.
size_t ParticlePool::memoryBytes() const {
  return static_cast<size_t>(cap_) * 12u * sizeof(u32);
}

// Copia todos os atributos de uma linha para outra.
void ParticlePool::copyRow(u32 dst, u32 src) {
  px[dst] = px[src]; py[dst] = py[src]; pz[dst] = pz[src];
  vx[dst] = vx[src]; vy[dst] = vy[src]; vz[dst] = vz[src];
  age[dst] = age[src]; life[dst] = life[src];
  size0[dst] = size0[src]; size[dst] = size[src]; stretch[dst] = stretch[src];
  color[dst] = color[src];
}

} // namespace tool::particles_ecs
