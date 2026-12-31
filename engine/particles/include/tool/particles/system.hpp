// ToolEngine - Particulas: sistema = efeito + pool + estado do emissor + sub-emissores + residuos persistentes.
// update(dt) emite e atualiza os chunks em paralelo com tool::parallelFor (pool persistente da engine).
#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "tool/core/parallel.hpp"
#include "tool/particles/effect.hpp"
#include "tool/particles/presets.hpp"

namespace tool::particles {

// Contadores do sistema.
struct SystemStats {
  u64 spawned = 0;   // particulas emitidas com sucesso
  u64 dropped = 0;   // particulas descartadas por pool cheio
};

// Residuo persistente depositado sobre uma superficie (fuligem, chamuscado, sangue, respingo, poca).
struct SurfaceResidue {
  Vec3 pos;
  Vec3 normal;
  f32 radius = 0.35f;
  f32 rot = 0.0f;
  f32 age = 0.0f;
  f32 lifetime = 15.0f;
  f32 fadeOut = 3.0f;
  f32 color[4] = {0.06f, 0.05f, 0.05f, 0.85f};
  u8 kind = 0;
  f32 wetness = 0.1f;
  f32 roughness = 0.85f;
  u32 seed = 0;
};

// Sistema de particulas de um emissor (suporta sub-emissores ate maxDepth = 2 e buffer circular de residuos).
class ParticleSystem {
public:
  static constexpr u8 kMaxSubDepth = 2;
  static constexpr size_t kMaxEventQueue = 4096u;
  using PresetResolver = std::function<std::optional<Effect>(const std::string&)>;

  // Cria o sistema para o efeito, com capacidade maxima de `maxParticles` e profundidade de recursao `depth`.
  // O pool cresce em chunks de kChunkSize, mas nunca ficam vivas mais que `maxParticles` (o excedente e descartado).
  ParticleSystem(Effect fx, u32 maxParticles, u8 depth = 0, PresetResolver resolver = {})
      : fx_(std::move(fx)), pool_(std::max<u32>(1u, maxParticles)), limit_(std::max<u32>(1u, maxParticles)),
        depth_(depth), resolver_(std::move(resolver)) {
    std::stable_sort(fx_.emitter.bursts.begin(), fx_.emitter.bursts.end(),
                     [](const Burst& a, const Burst& b) { return a.time < b.time; });
    birthEvents_.reserve(256);
    deathEvents_.reserve(256);
    collisionEvents_.reserve(256);
    pendingBirthEvents_.reserve(64);
    pendingCollisionEvents_.reserve(64);
    ensureResidueCapacity(fx_.persistent.maxResidueBudget);
    syncChildEmitter();
  }

  // Posicao do emissor no mundo (as particulas novas nascem relativas a ela).
  void setOrigin(f32 x, f32 y, f32 z) { origin_[0] = x; origin_[1] = y; origin_[2] = z; }
  // Pede `count` particulas extras no proximo update (rajada manual).
  void burst(u32 count) { pending_ += count; }
  // Desligar para de criar particulas; as que ja nasceram continuam ate o fim da vida.
  // Ao religar, o rastro comeca de onde o emissor esta, sem riscar o caminho feito desligado.
  void setEmitting(bool on) { if (on && !emitting_) havePath_ = false; emitting_ = on; }
  // Recomeca o ciclo de emissao (um tiro, uma explosao) sem apagar o que esta no ar.
  void restart() { state_.restart(); }
  // Nada para criar nem para mover: quem chama pode pular o update.
  bool idle() const { return (!emitting_ || state_.finished) && pending_ == 0 && totalAlive() == 0 && totalResidueCount() == 0; }
  // Reinicia o emissor, mata todas as particulas, limpa eventos, residuos e sub-emissor.
  void reset() {
    state_.restart();
    pool_.clear();
    pending_ = 0;
    simTime_ = 0;
    frame_ = 0;
    accumDt_ = 0.0f;
    haveLastOrigin_ = havePath_ = false;
    trailAccum_ = 0.0f;
    birthEvents_.clear();
    deathEvents_.clear();
    collisionEvents_.clear();
    pendingBirthEvents_.clear();
    pendingCollisionEvents_.clear();
    residueHead_ = 0;
    residueCount_ = 0;
    eventSeq_ = 0;
    residueSeq_ = 0;
    if (child_) child_->reset();
  }
  void clear() { reset(); }

  // Troca o efeito em execucao (edicao ao vivo no editor): as particulas vivas continuam, os modulos novos valem do
  // proximo quadro. A capacidade do pool nao muda (para isso, crie outro sistema).
  void setEffect(const Effect& fx) {
    const bool subChanged = fx_.subEmitter.enabled != fx.subEmitter.enabled ||
                            fx_.subEmitter.preset != fx.subEmitter.preset;
    const u32 oldBudget = fx_.persistent.maxResidueBudget;
    fx_ = fx;
    std::stable_sort(fx_.emitter.bursts.begin(), fx_.emitter.bursts.end(),
                     [](const Burst& a, const Burst& b) { return a.time < b.time; });
    if (fx_.persistent.maxResidueBudget != oldBudget) {
      resizeResidueBudget(fx_.persistent.maxResidueBudget);
    }
    if (subChanged || (fx_.subEmitter.enabled && !child_ && depth_ < kMaxSubDepth)) {
      syncChildEmitter();
    }
  }

  // Define resolvedor customizado de presets (ex.: Effects/<nome>.json no editor). Propaga ao filho.
  void setPresetResolver(PresetResolver fn) {
    resolver_ = std::move(fn);
    if (child_) child_->setPresetResolver(resolver_);
    syncChildEmitter(true);
  }

  // Origem atual do emissor (x, y, z).
  const f32* origin() const { return origin_; }

  // Notifica colisao externa (ex.: Newtoon Physics ou teste direto). Gera evento OnCollision e residuo se habilitado.
  void notifyCollision(Vec3 pos, Vec3 vel, Vec3 normal) {
    const SpawnEvent ev{pos, vel, normal};
    if (collisionEvents_.size() < kMaxEventQueue) collisionEvents_.push_back(ev);
    if (pendingCollisionEvents_.size() < kMaxEventQueue) pendingCollisionEvents_.push_back(ev);
    if (fx_.persistent.enabled && fx_.persistent.trigger == SubTrigger::OnCollision) {
      spawnResidue(pos, normal);
    }
  }
  void notifyCollision(const SpawnEvent& ev) { notifyCollision(ev.pos, ev.vel, ev.normal); }

  // Emite `count` particulas diretamente em `pos` somando `baseVel` a velocidade inicial (usado por sub-emissores).
  void spawnAt(Vec3 pos, Vec3 baseVel, u32 count) {
    if (count == 0) return;
    const u32 room = limit_ > pool_.alive() ? limit_ - pool_.alive() : 0u;
    u32 want = count;
    if (want > room) { stats_.dropped += want - room; want = room; }
    if (want == 0) return;
    const u32 got = pool_.acquire(want, spans_);
    stats_.dropped += want - got;
    const f32 spawnOrigin[3] = {pos.x, pos.y, pos.z};
    u64 idx = state_.spawned;
    for (size_t s = 0; s < spans_.size(); ++s) {
      const Span& sp = spans_[s];
      Chunk& ch = pool_.chunk(sp.chunk);
      initRange(ch, sp.first, sp.count, idx, fx_.emitter, fx_.init, spawnOrigin);
      for (u32 k = 0; k < sp.count; ++k) {
        const u32 i = sp.first + k;
        ch.vx[i] += baseVel.x;
        ch.vy[i] += baseVel.y;
        ch.vz[i] += baseVel.z;
        if (pendingBirthEvents_.size() < kMaxEventQueue) {
          const SpawnEvent bev{{ch.px[i], ch.py[i], ch.pz[i]}, {ch.vx[i], ch.vy[i], ch.vz[i]}, {0.0f, 1.0f, 0.0f}};
          pendingBirthEvents_.push_back(bev);
          if (birthEvents_.size() < kMaxEventQueue) birthEvents_.push_back(bev);
        }
      }
      idx += sp.count;
    }
    state_.spawned += got;
    stats_.spawned += got;
  }

  // Avanca dt segundos respeitando fx_.updateRateHz (para uso do editor/orcamento).
  // Devolve true se executou um passo de simulacao neste quadro.
  bool updateBudgeted(f32 dt, bool parallel = true) {
    if (fx_.updateRateHz <= 0.0f || fx_.updateRateHz >= 240.0f) {
      update(dt, parallel);
      return true;
    }
    const f32 stepDt = 1.0f / std::clamp(fx_.updateRateHz, 1.0f, 240.0f);
    accumDt_ += dt;
    if (accumDt_ + 1e-5f < stepDt) return false;
    const f32 simDt = std::min(accumDt_, stepDt * 3.0f);
    accumDt_ = std::max(0.0f, accumDt_ - simDt);
    update(simDt, parallel);
    return true;
  }

  // Avanca dt segundos: emite (taxa + rajadas) e atualiza todos os chunks. `parallel=false` roda tudo na thread
  // chamadora (mesmo resultado, util para teste e comparacao).
  void update(f32 dt, bool parallel = true) {
    birthEvents_.clear();
    if (!pendingBirthEvents_.empty()) {
      birthEvents_.swap(pendingBirthEvents_);
    }
    deathEvents_.clear();
    collisionEvents_.clear();
    const size_t externalCollCount = pendingCollisionEvents_.size();
    if (!pendingCollisionEvents_.empty()) {
      collisionEvents_.insert(collisionEvents_.end(), pendingCollisionEvents_.begin(), pendingCollisionEvents_.end());
      pendingCollisionEvents_.clear();
    }

    const u32 trail = advanceTrail();   // antes de a origem antiga ser trocada

    followOrigin(parallel);

    // 1) Emissao: quantas nascem e onde cabem (serial e barato: so contas por chunk).
    u32 want = trail + emitted(dt) + pending_;
    pending_ = 0;
    if (want > 0) {
      const u32 room = limit_ > pool_.alive() ? limit_ - pool_.alive() : 0u;
      if (want > room) { stats_.dropped += want - room; want = room; }
    }
    if (want > 0) {
      const u32 got = pool_.acquire(want, spans_);
      stats_.dropped += want - got;
      // 2) Inicializacao dos slots reservados. A semente de cada particula vem do indice global: independe de threads.
      std::vector<u64>& base = bases_;
      base.resize(spans_.size());
      u64 idx = state_.spawned;
      for (size_t s = 0; s < spans_.size(); ++s) { base[s] = idx; idx += spans_[s].count; }
      auto initSpan = [&](size_t s) {
        const Span& sp = spans_[s];
        initRange(pool_.chunk(sp.chunk), sp.first, sp.count, base[s], fx_.emitter, fx_.init, origin_);
      };
      runRange(spans_.size(), parallel, [&](size_t b, size_t e) { for (size_t s = b; s < e; ++s) initSpan(s); });
      if (trail > 0) spreadTrail(std::min(trail, got));
      for (const Span& sp : spans_) {
        const Chunk& ch = pool_.chunk(sp.chunk);
        for (u32 k = 0; k < sp.count && birthEvents_.size() < kMaxEventQueue; ++k) {
          const u32 i = sp.first + k;
          birthEvents_.push_back({{ch.px[i], ch.py[i], ch.pz[i]}, {ch.vx[i], ch.vy[i], ch.vz[i]}, {0.0f, 1.0f, 0.0f}});
        }
      }
      state_.spawned += got;
      stats_.spawned += got;
    }

    // 3) Atualizacao por chunk (cada chunk e independente; filas scratch por chunk evitam races).
    const u32 nc = pool_.chunkCount();
    chunkDeathEvents_.resize(nc);
    chunkCollisionEvents_.resize(nc);
    for (u32 c = 0; c < nc; ++c) {
      chunkDeathEvents_[c].clear();
      chunkCollisionEvents_[c].clear();
    }
    runRange(nc, parallel, [&](size_t b, size_t e) {
      for (size_t c = b; c < e; ++c) {
        const u32 ci = static_cast<u32>(c);
        updateChunk(pool_.chunk(ci), dt, ci, chunkDeathEvents_[ci], chunkCollisionEvents_[ci]);
      }
    });
    for (u32 c = 0; c < nc; ++c) {
      if (!chunkDeathEvents_[c].empty()) {
        const size_t room = deathEvents_.size() < kMaxEventQueue ? kMaxEventQueue - deathEvents_.size() : 0u;
        const size_t take = std::min(room, chunkDeathEvents_[c].size());
        if (take > 0u)
          deathEvents_.insert(deathEvents_.end(), chunkDeathEvents_[c].begin(), chunkDeathEvents_[c].begin() + take);
      }
      if (!chunkCollisionEvents_[c].empty()) {
        const size_t room = collisionEvents_.size() < kMaxEventQueue ? kMaxEventQueue - collisionEvents_.size() : 0u;
        const size_t take = std::min(room, chunkCollisionEvents_[c].size());
        if (take > 0u)
          collisionEvents_.insert(collisionEvents_.end(), chunkCollisionEvents_[c].begin(),
                                  chunkCollisionEvents_[c].begin() + take);
      }
    }
    simTime_ += dt;
    ++frame_;
    // 4) Os chunks compactaram: refaz a lista de livres e o contador de vivas.
    pool_.rebuildFreeList();

    // 5) Envelhece e remove residuos expirados; depois deposita novos residuos por gatilho.
    advanceResidues(dt);
    if (fx_.persistent.enabled) {
      if (fx_.persistent.trigger == SubTrigger::OnBirth) {
        for (const SpawnEvent& ev : birthEvents_) spawnResidue(ev.pos, ev.normal);
      } else if (fx_.persistent.trigger == SubTrigger::OnDeath) {
        for (const SpawnEvent& ev : deathEvents_) spawnResidue(ev.pos, ev.normal);
      } else if (fx_.persistent.trigger == SubTrigger::OnCollision) {
        // Colisoes externas ja depositaram residuo em notifyCollision(); aqui entram apenas impactos de Floor.
        for (size_t i = externalCollCount; i < collisionEvents_.size(); ++i) {
          spawnResidue(collisionEvents_[i].pos, collisionEvents_[i].normal);
        }
      }
    }

    // 6) Sub-emissor encadeado (respeitando maxDepth = 2).
    if (fx_.subEmitter.enabled && depth_ < kMaxSubDepth) {
      if (!child_) syncChildEmitter();
      if (child_) {
        const std::vector<SpawnEvent>* evs = &deathEvents_;
        if (fx_.subEmitter.trigger == SubTrigger::OnBirth) evs = &birthEvents_;
        else if (fx_.subEmitter.trigger == SubTrigger::OnCollision) evs = &collisionEvents_;
        const f32 inh = fx_.subEmitter.inheritVel;
        const f32 prob = std::clamp(fx_.subEmitter.probability, 0.0f, 1.0f);
        for (const SpawnEvent& ev : *evs) {
          Rng r(Rng::hash(fx_.emitter.seed ^ 0x9E3779B97F4A7C15ull, eventSeq_++));
          if (prob >= 1.0f || r.f01() <= prob) {
            child_->spawnAt(ev.pos, {ev.vel.x * inh, ev.vel.y * inh, ev.vel.z * inh}, fx_.subEmitter.count);
          }
        }
        child_->update(dt, parallel);
      }
    } else if (child_) {
      child_->update(dt, parallel);
    }
  }

  // Acesso ao pool e estado (leitura para desenho/testes).
  ParticlePool& pool() { return pool_; }
  const ParticlePool& pool() const { return pool_; }
  const Effect& effect() const { return fx_; }
  const SystemStats& stats() const { return stats_; }
  u32 alive() const { return pool_.alive(); }
  u32 totalAlive() const { return pool_.alive() + (child_ ? child_->totalAlive() : 0u); }
  size_t totalResidueCount() const { return residueCount_ + (child_ ? child_->totalResidueCount() : 0u); }
  u8 depth() const { return depth_; }
  ParticleSystem* child() { return child_.get(); }
  const ParticleSystem* child() const { return child_.get(); }

  const std::vector<SpawnEvent>& birthEvents() const { return birthEvents_; }
  const std::vector<SpawnEvent>& deathEvents() const { return deathEvents_; }
  const std::vector<SpawnEvent>& collisionEvents() const { return collisionEvents_; }

  size_t residueCount() const { return residueCount_; }
  const SurfaceResidue& residueAt(size_t idx) const {
    return residues_[(residueHead_ + idx) % residues_.size()];
  }
  std::vector<SurfaceResidue> residues() const {
    std::vector<SurfaceResidue> out;
    out.reserve(residueCount_);
    for (size_t i = 0; i < residueCount_; ++i) out.push_back(residueAt(i));
    return out;
  }

private:
  static constexpr f32 kMaxTrailStep = 25.0f;   // metros num passo: acima disso o emissor foi teleportado, nao andou

  // Trajetoria e redemoinho que "acompanham o emissor": as particulas vivas andam junto com a origem (as novas nascem ja nela).
  void followOrigin(bool parallel) {
    if (haveLastOrigin_) {
      const f32 dx = origin_[0] - lastOrigin_[0], dy = origin_[1] - lastOrigin_[1], dz = origin_[2] - lastOrigin_[2];
      bool follow = false;
      for (const Module& m : fx_.modules) follow = follow || ((m.kind == ModuleKind::Route || m.kind == ModuleKind::Swirl) && m.follow);
      if (follow && (dx != 0 || dy != 0 || dz != 0)) {
        runRange(pool_.chunkCount(), parallel, [&](size_t b, size_t e) {
          for (size_t c = b; c < e; ++c) {
            Chunk& ch = pool_.chunk(static_cast<u32>(c));
            for (u32 i = 0; i < ch.count; ++i) { ch.px[i] += dx; ch.py[i] += dy; ch.pz[i] += dz; }
          }
        });
      }
    }
    lastOrigin_[0] = origin_[0]; lastOrigin_[1] = origin_[1]; lastOrigin_[2] = origin_[2]; haveLastOrigin_ = true;
  }

  // Quantas particulas o caminho deste passo pede; guarda o caminho em path_.
  u32 advanceTrail() {
    const bool moved = havePath_ && emitting_ && fx_.emitter.perMeter > 0.0f;
    f32 len2 = 0.0f;
    for (int k = 0; k < 3; ++k) {
      path_[k] = moved ? origin_[k] - pathFrom_[k] : 0.0f;
      pathFrom_[k] = origin_[k];
      len2 += path_[k] * path_[k];
    }
    havePath_ = true;
    if (!(len2 > 0.0f) || len2 > kMaxTrailStep * kMaxTrailStep) return 0;
    trailAccum_ += std::sqrt(len2) * fx_.emitter.perMeter;
    const u32 n = static_cast<u32>(trailAccum_);
    trailAccum_ -= static_cast<f32>(n);
    return n;
  }
  // As primeiras `n` recem-nascidas voltam para pontos iguais do caminho, da ponta nova para a antiga.
  void spreadTrail(u32 n) {
    u32 k = 0;
    for (const Span& sp : spans_) {
      Chunk& ch = pool_.chunk(sp.chunk);
      for (u32 i = sp.first; i < sp.first + sp.count && k < n; ++i, ++k) {
        const f32 back = static_cast<f32>(k) / static_cast<f32>(n);
        ch.px[i] -= path_[0] * back; ch.py[i] -= path_[1] * back; ch.pz[i] -= path_[2] * back;
      }
    }
  }

  template <class F> void runRange(size_t n, bool parallel, F&& fn) {
    if (parallel && n > 1) parallelFor(n, 1, fn);
    else if (n > 0) fn(size_t{0}, n);
  }

  void ensureResidueCapacity(u32 budget) {
    const size_t cap = std::max<size_t>(1u, budget);
    if (residues_.size() != cap) residues_.assign(cap, SurfaceResidue{});
    residueHead_ = 0;
    residueCount_ = 0;
  }

  void resizeResidueBudget(u32 budget) {
    const size_t cap = std::max<size_t>(1u, budget);
    std::vector<SurfaceResidue> next(cap);
    const size_t keep = std::min(residueCount_, cap);
    const size_t skip = residueCount_ - keep;
    for (size_t i = 0; i < keep; ++i) next[i] = residueAt(skip + i);
    residues_ = std::move(next);
    residueHead_ = 0;
    residueCount_ = keep;
  }

  void spawnResidue(Vec3 pos, Vec3 normal) {
    if (residues_.empty()) ensureResidueCapacity(fx_.persistent.maxResidueBudget);
    const size_t cap = residues_.size();
    Rng r(Rng::hash(fx_.emitter.seed ^ 0xA5A55A5Au, residueSeq_++));
    SurfaceResidue sr;
    sr.pos = pos;
    const f32 nl = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
    if (nl > 1e-5f) sr.normal = {normal.x / nl, normal.y / nl, normal.z / nl};
    else sr.normal = {0.0f, 1.0f, 0.0f};
    const f32 rMin = std::min(fx_.persistent.radiusMin, fx_.persistent.radiusMax);
    const f32 rMax = std::max(fx_.persistent.radiusMin, fx_.persistent.radiusMax);
    sr.radius = r.range(rMin, rMax);
    sr.rot = r.range(0.0f, 6.2831853f);
    sr.age = 0.0f;
    sr.lifetime = std::max(0.05f, fx_.persistent.persistLifetime);
    sr.fadeOut = std::max(0.0f, fx_.persistent.fadeOutDuration);
    for (int k = 0; k < 4; ++k) sr.color[k] = fx_.persistent.color[k];
    sr.kind = static_cast<u8>(fx_.persistent.kind);
    sr.wetness = fx_.persistent.wetness;
    sr.roughness = fx_.persistent.roughness;
    sr.seed = r.next32();
    if (residueCount_ < cap) {
      residues_[(residueHead_ + residueCount_) % cap] = sr;
      ++residueCount_;
    } else {
      residues_[residueHead_] = sr;
      residueHead_ = (residueHead_ + 1) % cap;
    }
  }

  void advanceResidues(f32 dt) {
    if (residueCount_ == 0 || residues_.empty()) return;
    const size_t cap = residues_.size();
    size_t write = 0;
    for (size_t i = 0; i < residueCount_; ++i) {
      SurfaceResidue sr = residues_[(residueHead_ + i) % cap];
      sr.age += dt;
      if (sr.age < sr.lifetime) {
        residues_[(residueHead_ + write) % cap] = sr;
        ++write;
      }
    }
    residueCount_ = write;
    if (residueCount_ == 0) residueHead_ = 0;
  }

  std::optional<Effect> resolvePreset(const std::string& name) const {
    if (name.empty()) return std::nullopt;
    if (resolver_) {
      if (auto fx = resolver_(name)) return fx;
    }
    if (const char* txt = presetJson(name)) return effectFromText(txt);
    return std::nullopt;
  }

  void syncChildEmitter(bool force = false) {
    if (!fx_.subEmitter.enabled || depth_ >= kMaxSubDepth || fx_.subEmitter.preset.empty()) {
      child_.reset();
      childPresetName_.clear();
      return;
    }
    if (!force && child_ && childPresetName_ == fx_.subEmitter.preset) return;
    auto subFx = resolvePreset(fx_.subEmitter.preset);
    if (!subFx) {
      child_.reset();
      childPresetName_.clear();
      return;
    }
    // O filho emite somente em resposta aos eventos do emissor pai (sem taxa autonoma na origem).
    subFx->emitter.rate = 0.0f;
    subFx->emitter.bursts.clear();
    const u32 childCap = std::max<u32>(64u, std::min<u32>(limit_, subFx->maxParticles));
    // Passa resolver_ no construtor para que child_->syncChildEmitter() (depth 2) ja use presets customizados.
    child_ = std::make_unique<ParticleSystem>(std::move(*subFx), childCap, static_cast<u8>(depth_ + 1), resolver_);
    childPresetName_ = fx_.subEmitter.preset;
  }

  // Atualiza um chunk: modulos de velocidade, integracao, modulos de vida e compactacao dos mortos.
  void updateChunk(Chunk& c, f32 dt, u32 chunkIndex, std::vector<SpawnEvent>& deaths,
                   std::vector<SpawnEvent>& hits) const {
    if (c.count == 0) return;
    for (const Module& m : fx_.modules) {
      if (m.kind == ModuleKind::Gravity) modGravity(c, m.g, dt);
      else if (m.kind == ModuleKind::Drag) modDrag(c, m.drag, dt);
      else if (m.kind == ModuleKind::Turbulence) {
        if (m.every <= 1) modTurbulence(c, m, simTime_, dt);
        else if ((frame_ + chunkIndex) % m.every == 0) modTurbulence(c, m, simTime_, dt * static_cast<f32>(m.every));
      }
      else if (m.kind == ModuleKind::CurlTurbulence) {
        if (m.every <= 1) modCurlTurbulence(c, m, simTime_, dt);
        else if ((frame_ + chunkIndex) % m.every == 0) modCurlTurbulence(c, m, simTime_, dt * static_cast<f32>(m.every));
      }
      else if (m.kind == ModuleKind::Buoyancy) modBuoyancy(c, m.amp, m.cooling, dt);
    }
    modIntegrate(c, dt);
    // Modulos de posicao (depois da integracao): chao com rebote, trajetoria e redemoinho.
    for (const Module& m : fx_.modules) {
      if (m.kind == ModuleKind::Floor) modFloor(c, m.floorY, m.bounce, m.friction, &hits);
      else if (m.kind == ModuleKind::Route) modRoute(c, m, dt);
      else if (m.kind == ModuleKind::Swirl) modSwirl(c, m, dt);
    }
    for (const Module& m : fx_.modules) {
      if (m.kind == ModuleKind::ColorOverLife) {
        if (m.stops >= 4) modColorOverLife4(c, m.c0, m.c2, m.c3, m.c1);
        else modColorOverLife(c, m.c0, m.c1);
      }
      else if (m.kind == ModuleKind::SizeOverLife) modSizeOverLife(c, m.s0, m.s1);
      else if (m.kind == ModuleKind::AlphaOverLife) modAlphaOverLife(c, m.a0, m.a1, m.delay);
    }
    for (u32 i = 0; i < c.count && deaths.size() < kMaxEventQueue; ++i) {
      if (c.age[i] >= c.life[i]) {
        deaths.push_back({{c.px[i], c.py[i], c.pz[i]}, {c.vx[i], c.vy[i], c.vz[i]}, {0.0f, 1.0f, 0.0f}});
      }
    }
    c.compactDead();
  }

  Effect fx_;
  ParticlePool pool_;
  u32 limit_ = 0;              // maximo de particulas vivas pedido (<= capacidade do pool, que arredonda para chunks)
  u8 depth_ = 0;
  EmitterState state_;
  SystemStats stats_;
  u32 emitted(f32 dt) { return emitting_ ? state_.step(fx_.emitter, static_cast<double>(dt)) : 0u; }

  f32 origin_[3] = {0, 0, 0};
  bool emitting_ = true;
  f32 path_[3] = {0, 0, 0}, pathFrom_[3] = {0, 0, 0}, trailAccum_ = 0.0f;   // rastro por metro andado
  bool havePath_ = false;
  f32 lastOrigin_[3] = {0, 0, 0};   // origem do update anterior (para as particulas que acompanham o emissor)
  bool haveLastOrigin_ = false;
  u32 pending_ = 0;
  f32 simTime_ = 0;            // tempo simulado acumulado (anima o campo de turbulencia)
  f32 accumDt_ = 0;            // acumulador de passo para updateRateHz
  u64 frame_ = 0;              // quadros simulados (fase da taxa de amostragem da turbulencia)
  u64 eventSeq_ = 0;
  u64 residueSeq_ = 0;
  std::vector<Span> spans_;    // reutilizados a cada quadro (sem alocar)
  std::vector<u64> bases_;
  std::vector<SpawnEvent> birthEvents_;
  std::vector<SpawnEvent> deathEvents_;
  std::vector<SpawnEvent> collisionEvents_;
  std::vector<SpawnEvent> pendingBirthEvents_;
  std::vector<SpawnEvent> pendingCollisionEvents_;
  std::vector<std::vector<SpawnEvent>> chunkDeathEvents_;
  std::vector<std::vector<SpawnEvent>> chunkCollisionEvents_;
  std::vector<SurfaceResidue> residues_;
  size_t residueHead_ = 0;
  size_t residueCount_ = 0;
  std::unique_ptr<ParticleSystem> child_;
  std::string childPresetName_;
  PresetResolver resolver_;
};

} // namespace tool::particles
