// ToolEngine - Particulas ECS: mundo de emissores (ver world.hpp).
#include "tool/particles_ecs/world.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace tool::particles_ecs {

namespace {

// Corrige valores invalidos do descritor antes de usar (taxa negativa ou NaN, faixas invertidas, pool vazia).
EmitterDesc sanitize(EmitterDesc d) {
  SpawnDesc& s = d.spawn;
  if (!(s.rate >= 0.0f)) s.rate = 0.0f;
  if (s.maxParticles == 0) s.maxParticles = 1;
  if (!(s.lifeMin >= 0.0f)) s.lifeMin = 0.0f;
  if (!(s.lifeMax >= 0.0f)) s.lifeMax = 0.0f;
  if (s.lifeMax < s.lifeMin) std::swap(s.lifeMin, s.lifeMax);
  if (s.speedMax < s.speedMin) std::swap(s.speedMin, s.speedMax);
  if (s.sizeMax < s.sizeMin) std::swap(s.sizeMin, s.sizeMax);
  if (!(s.coneDeg >= 0.0f)) s.coneDeg = 0.0f;
  if (s.coneDeg > 180.0f) s.coneDeg = 180.0f;
  if (!(s.radius >= 0.0f)) s.radius = 0.0f;
  return d;
}

}  // namespace

ParticleWorld::ParticleWorld(u32 totalBudget, ISimBackend* backend)
    : budget_(totalBudget), backend_(backend != nullptr ? backend : &cpuBackend()) {}

ParticleWorld::~ParticleWorld() {
  if (backend_ != nullptr) {
    for (Slot& slot : slots_) {
      if (slot.used && slot.comp) backend_->release(*slot.comp);
    }
  }
}

ParticleWorld::ParticleWorld(ParticleWorld&& other) noexcept
    : slots_(std::move(other.slots_)),
      freeSlots_(std::move(other.freeSlots_)),
      budget_(other.budget_),
      reserved_(other.reserved_),
      spawnBudget_(other.spawnBudget_),
      backend_(other.backend_) {
  other.reserved_ = 0;
}

ParticleWorld& ParticleWorld::operator=(ParticleWorld&& other) noexcept {
  if (this == &other) return *this;
  if (backend_ != nullptr) {
    for (Slot& slot : slots_) {
      if (slot.used && slot.comp) backend_->release(*slot.comp);
    }
  }
  slots_ = std::move(other.slots_);
  freeSlots_ = std::move(other.freeSlots_);
  budget_ = other.budget_;
  reserved_ = other.reserved_;
  spawnBudget_ = other.spawnBudget_;
  backend_ = other.backend_;
  other.reserved_ = 0;
  return *this;
}

void ParticleWorld::setBackend(ISimBackend* backend) {
  ISimBackend* next = backend != nullptr ? backend : &cpuBackend();
  if (next == backend_) return;
  if (backend_ != nullptr) {
    for (Slot& slot : slots_) {
      if (slot.used && slot.comp) {
        backend_->syncToCpu(*slot.comp);
        backend_->release(*slot.comp);
      }
    }
  }
  backend_ = next;
}

// Reserva a capacidade do emissor no budget. Sem budget suficiente, devolve handle invalido e nada e criado.
EmitterHandle ParticleWorld::create(EmitterDesc desc) {
  desc = sanitize(std::move(desc));
  const u64 need = desc.spawn.maxParticles;
  if (reserved_ + need > budget_) return EmitterHandle{};

  u32 index = 0;
  if (!freeSlots_.empty()) {   // reaproveita um slot livre (a geracao dele ja mudou em destroy)
    index = freeSlots_.back();
    freeSlots_.pop_back();
  } else {
    index = static_cast<u32>(slots_.size());
    slots_.emplace_back();
  }
  Slot& slot = slots_[index];
  slot.used = true;
  slot.comp = std::make_unique<EmitterComponent>(std::move(desc));
  reserved_ += need;

  EmitterHandle h;
  h.index = index;
  h.generation = slot.generation;
  return h;
}

// Libera o slot, devolve a capacidade ao budget e muda a geracao, para o handle antigo deixar de valer.
void ParticleWorld::destroy(EmitterHandle h) {
  if (!valid(h)) return;
  Slot& slot = slots_[h.index];
  if (slot.comp && backend_ != nullptr) backend_->release(*slot.comp);
  reserved_ -= slot.comp->pool.capacity();
  slot.comp.reset();
  slot.used = false;
  ++slot.generation;
  freeSlots_.push_back(h.index);
}

// Handle valido: indice dentro da lista, slot ocupado e a mesma geracao.
bool ParticleWorld::valid(EmitterHandle h) const {
  return h.index != kNone && h.index < slots_.size() && slots_[h.index].used &&
         slots_[h.index].generation == h.generation;
}

EmitterComponent* ParticleWorld::get(EmitterHandle h) {
  return valid(h) ? slots_[h.index].comp.get() : nullptr;
}

const EmitterComponent* ParticleWorld::get(EmitterHandle h) const {
  return valid(h) ? slots_[h.index].comp.get() : nullptr;
}

// Soma a rajada pendente, com teto para nao estourar o u32.
void ParticleWorld::burst(EmitterHandle h, u32 count) {
  EmitterComponent* e = get(h);
  if (e == nullptr) return;
  const u64 sum = static_cast<u64>(e->pendingBurst) + count;
  e->pendingBurst = static_cast<u32>(std::min<u64>(sum, 0xFFFFFFFFull));
}

// Passo do mundo: para cada emissor ligado, calcula quantas nascem (taxa + rajada), aplica o teto da pool e o
// budget do passo, cria as particulas e simula.
void ParticleWorld::step(f32 dt) {
  if (!(dt > 0.0f) || !std::isfinite(dt)) return;   // dt invalido: o mundo nao avanca
  u64 spawnLeft = spawnBudget_;
  for (Slot& slot : slots_) {
    if (!slot.used) continue;
    EmitterComponent& e = *slot.comp;
    if (!e.enabled) continue;

    // Emissao continua: acumula taxa * dt e emite a parte inteira. A tolerancia evita perder uma particula por erro de ponto flutuante.
    if (e.emitting) e.accumulator += static_cast<f64>(e.desc.spawn.rate) * static_cast<f64>(dt);
    const f64 whole = std::min(std::floor(e.accumulator + 1e-9), 4.0e9);
    e.accumulator = std::max(0.0, e.accumulator - whole);
    const u64 wanted = static_cast<u64>(whole) + e.pendingBurst;
    e.pendingBurst = 0;

    // Limite duro: o espaco livre da pool e o budget que ainda sobra neste passo.
    const u64 room = std::min<u64>(e.pool.freeRows(), spawnLeft);
    const u32 take = static_cast<u32>(std::min(wanted, room));
    e.dropped += wanted - take;
    e.spawned += take;
    spawnLeft -= take;

    if (take > 0) {
      backend_->spawn(e, take);
      e.spawnedTotal += take;
    }
    backend_->simulate(e, dt);
  }
  // Fecha o passo: o backend le de uma vez as contagens pendentes (GPU) antes de o quadro seguir.
  backend_->endStep();
}

// Um lote por emissor com particulas vivas. Os ponteiros valem so durante a chamada do sink.
void ParticleWorld::collectDraws(const std::function<void(const DrawBatch&)>& sink) const {
  if (!sink) return;
  for (const Slot& slot : slots_) {
    if (!slot.used || !slot.comp) continue;
    EmitterComponent& e = *slot.comp;
    if (e.pool.alive() == 0) continue;
    if (backend_ != nullptr) backend_->syncToCpu(e);
    if (e.pool.alive() == 0) continue;
    DrawBatch b;
    b.mesh = e.desc.mesh;
    b.material = e.desc.material;
    b.count = e.pool.alive();
    b.px = e.pool.px.data();
    b.py = e.pool.py.data();
    b.pz = e.pool.pz.data();
    b.size = e.pool.size.data();
    b.stretch = e.pool.stretch.data();
    b.color = e.pool.color.data();
    b.vx = e.pool.vx.data(); b.vy = e.pool.vy.data(); b.vz = e.pool.vz.data();
    b.age = e.pool.age.data(); b.life = e.pool.life.data();
    sink(b);
  }
}

// Soma os contadores de todos os emissores vivos.
WorldStats ParticleWorld::stats() const {
  WorldStats st;
  for (const Slot& slot : slots_) {
    if (!slot.used) continue;
    const EmitterComponent& e = *slot.comp;
    ++st.emitters;
    st.alive += e.pool.alive();
    st.capacity += e.pool.capacity();
    st.spawned += e.spawned;
    st.dropped += e.dropped;
    st.killed += e.killed;
  }
  return st;
}

} // namespace tool::particles_ecs
