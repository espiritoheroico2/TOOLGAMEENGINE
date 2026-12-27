// ToolEngine - Scene + ToolObject + DeleteAndReuse (pool de reaproveitamento).
#pragma once
#include "tool/ecs/world.hpp"
#include "tool/events/events.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <numeric>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace tool {

class Blueprint {
public:
  Blueprint& tag(TagId t) {
    mask_.set(t);
    hashDirty_ = true;
    return *this;
  }
  template <class T, class... Args> Blueprint& with(Args... args) {
    steps_.push_back({componentId<T>(),
                      [=](World& w, Entity e) { w.add<T>(e, args...); },
                      [](World& w, size_t extra) { w.reserveAdditional<T>(extra); }});
    hashDirty_ = true;
    return *this;
  }

  struct Step {
    ComponentId id;
    std::function<void(World&, Entity)> apply;
    void (*reserveAdditional)(World&, size_t) = nullptr;
  };
  const std::vector<Step>& steps() const { return steps_; }
  const TagMask& mask() const { return mask_; }

  // Hash FNV-1a 64-bit cacheado (0 alocacoes no hot path de spawn/pool).
  u64 signatureHash() const {
    if (!hashDirty_) return sigHash_;
    std::vector<ComponentId> ids;
    ids.reserve(steps_.size());
    for (auto& s : steps_) ids.push_back(s.id);
    std::sort(ids.begin(), ids.end());
    u64 h = 14695981039346656037ull;
    auto mix = [&](u64 v) { h ^= v; h *= 1099511628211ull; };
    for (auto i : ids) mix(static_cast<u64>(i));
    mix(mask_.lo);
    mix(mask_.hi);
    sigHash_ = h ? h : 1ull;   // 0 reservado para "sem assinatura"
    hashDirty_ = false;
    return sigHash_;
  }

  std::string signature() const {
    std::vector<ComponentId> ids;
    ids.reserve(steps_.size());
    for (auto& s : steps_) ids.push_back(s.id);
    std::sort(ids.begin(), ids.end());
    std::string sig;
    for (auto i : ids) sig += std::to_string(i) + ",";
    return sig + "|" + std::to_string(mask_.lo) + ":" + std::to_string(mask_.hi);
  }

private:
  std::vector<Step> steps_;
  TagMask mask_;
  mutable u64 sigHash_ = 0;
  mutable bool hashDirty_ = true;
};

// Padrao 3 (DOD): Prefab compilado sem std::function nem std::string no hot path de spawn.
struct ComponentBlobOp {
  ComponentId id = 0;
  u32 offsetInBlob = 0;
  u32 size = 0;
  void (*emplaceCopy)(World&, Entity, const void* src) = nullptr;
  void (*reserveAdditional)(World&, size_t extra) = nullptr;
};

struct CompiledPrefab {
  u64 archetypeHash = 0;
  TagMask mask;
  std::vector<ComponentBlobOp> ops;
  std::vector<std::byte> defaultBlob;
};

class PrefabBuilder {
public:
  PrefabBuilder& tag(TagId t) {
    out_.mask.set(t);
    return *this;
  }

  template <class T> PrefabBuilder& with(const T& value = T{}) {
    static_assert(std::is_trivially_copyable_v<T>, "CompiledPrefab::with<T> requer tipo trivially copyable");
    const ComponentId cid = componentId<T>();
    // Deduplicacao: se o componente ja existe no builder, sobrescreve o blob no lugar (evita op duplicada e hash divergente).
    for (const auto& existing : out_.ops) {
      if (existing.id == cid) {
        std::memcpy(out_.defaultBlob.data() + existing.offsetInBlob, &value, sizeof(T));
        return *this;
      }
    }
    const size_t align = alignof(T);
    const size_t pad = (align - (out_.defaultBlob.size() % align)) % align;
    out_.defaultBlob.resize(out_.defaultBlob.size() + pad);
    const u32 off = static_cast<u32>(out_.defaultBlob.size());
    out_.defaultBlob.resize(out_.defaultBlob.size() + sizeof(T));
    std::memcpy(out_.defaultBlob.data() + off, &value, sizeof(T));
    ComponentBlobOp op;
    op.id = cid;
    op.offsetInBlob = off;
    op.size = static_cast<u32>(sizeof(T));
    op.emplaceCopy = [](World& w, Entity e, const void* src) {
      T tmp;
      std::memcpy(&tmp, src, sizeof(T));
      w.add<T>(e, tmp);
    };
    op.reserveAdditional = [](World& w, size_t extra) { w.reserveAdditional<T>(extra); };
    out_.ops.push_back(op);
    return *this;
  }

  CompiledPrefab compile() const {
    CompiledPrefab cp = out_;
    std::vector<ComponentId> ids;
    ids.reserve(cp.ops.size());
    for (const auto& op : cp.ops) ids.push_back(op.id);
    std::sort(ids.begin(), ids.end());
    u64 h = 14695981039346656037ull;
    auto mix = [&](u64 v) { h ^= v; h *= 1099511628211ull; };
    for (auto i : ids) mix(static_cast<u64>(i));
    mix(cp.mask.lo);
    mix(cp.mask.hi);
    cp.archetypeHash = h ? h : 1ull;
    return cp;
  }

private:
  CompiledPrefab out_;
};

struct PoolPolicy {
  double maxIdleSeconds = 30.0;
  size_t maxPerSignature = 256;
  size_t maxTotal = 4096;
};

struct PoolStats {
  size_t dormant = 0, reused = 0, freed = 0;
};

class Scene;

class ToolObject {
public:
  ToolObject() = default;
  ToolObject(Scene* s, Entity e) : scene_(s), e_(e) {}

  bool valid() const;
  Entity entity() const { return e_; }
  template <class T> T* get() const;
  template <class T> bool has() const;
  template <class T, class... Args> T* add(Args&&... args) const;
  template <class T, class... Args> T* tryAdd(Args&&... args) const;
  template <class T> bool remove() const;
  template <class T> T* component() const;
  template <class T> T* module() const { return component<T>(); }
  void addTag(TagId t) const;
  bool hasTag(TagId t) const;
  void destroy();
  void recycle();
  void deleteAndReuse();
  void DeleteAndReuse();

private:
  Scene* scene_ = nullptr;
  Entity e_;
};

class Scene {
public:
#if defined(__cpp_explicit_this_parameter) && __cpp_explicit_this_parameter >= 202110L
  template <class Self> auto&& world(this Self&& self) noexcept { return std::forward<Self>(self).world_; }
#else
  World& world() { return world_; }
  const World& world() const { return world_; }
#endif
  TagRegistry& tags() { return tags_; }
  EventBus& events() { return events_; }
  PoolStats stats() const { return stats_; }

  [[nodiscard]] ToolObject object(Entity entity) {
    return world_.alive(entity) ? ToolObject{this, entity} : ToolObject{};
  }
  void setPoolPolicy(PoolPolicy p) { policy_ = p; }
  double clock() const { return clock_; }
  void setClock(double t) { clock_ = t; }
  TagId tag(std::string_view name) { return tags_.intern(name); }

  ToolObject spawn(const Blueprint& bp, double now = 0) {
    const u64 sig = bp.signatureHash();
    auto it = pool_.find(sig);
    if (it != pool_.end() && !it->second.empty()) {
      Dormant dormant = it->second.popBack();
      --dormantCount_;

      Entity e = world_.renew(dormant.entity);
      keepScratch_.clear();
      keepScratch_.reserve(bp.steps().size());
      for (const auto& step : bp.steps()) keepScratch_.push_back(step.id);
      world_.resetTo(e, keepScratch_, bp.mask());
      for (const auto& step : bp.steps()) step.apply(world_, e);
      world_.setDormant(e, false);
      world_.setSimulating(e, true);
      ++stats_.reused;
      setEntitySig(e.index, sig);
      (void)now;
      return {this, e};
    }

    Entity e = world_.create();
    for (const auto& step : bp.steps()) step.apply(world_, e);
    for (TagId tag = 0; tag < kMaxTags; ++tag)
      if (bp.mask().test(tag)) world_.addTag(e, tag);
    setEntitySig(e.index, sig);
    return {this, e};
  }

  // Spawn em lote: resolve o hash uma unica vez, pre-reserva os storages e reaproveita o DormantRing em O(1).
  std::vector<ToolObject> spawnBatch(const Blueprint& bp, size_t count, double now = 0) {
    std::vector<ToolObject> out;
    out.reserve(count);
    const u64 sig = bp.signatureHash();
    keepScratch_.clear();
    keepScratch_.reserve(bp.steps().size());
    for (const auto& step : bp.steps()) keepScratch_.push_back(step.id);
    auto it = pool_.find(sig);
    const size_t pooled = (it != pool_.end()) ? std::min(count, it->second.size()) : 0u;
    const size_t fresh = count - pooled;
    if (fresh > 0) {
      world_.reserve(world_.liveCount() + dormantCount_ + fresh);
      signatureByEntity_.reserve(signatureByEntity_.size() + fresh);
      for (const auto& step : bp.steps()) if (step.reserveAdditional) step.reserveAdditional(world_, fresh);
    }
    for (size_t i = 0; i < count; ++i) {
      if (it != pool_.end() && !it->second.empty()) {
        Dormant dormant = it->second.popBack();
        --dormantCount_;
        Entity e = world_.renew(dormant.entity);
        world_.resetTo(e, keepScratch_, bp.mask());
        for (const auto& step : bp.steps()) step.apply(world_, e);
        world_.setDormant(e, false);
        world_.setSimulating(e, true);
        ++stats_.reused;
        setEntitySig(e.index, sig);
        out.push_back({this, e});
      } else {
        Entity e = world_.create();
        for (const auto& step : bp.steps()) step.apply(world_, e);
        for (TagId tag = 0; tag < kMaxTags; ++tag)
          if (bp.mask().test(tag)) world_.addTag(e, tag);
        setEntitySig(e.index, sig);
        out.push_back({this, e});
      }
    }
    (void)now;
    return out;
  }

  // Spawn zero-overhead a partir de CompiledPrefab (zero std::function, zero std::string).
  ToolObject spawn(const CompiledPrefab& cp, double now = 0) {
    const u64 sig = cp.archetypeHash;
    auto it = pool_.find(sig);
    if (it != pool_.end() && !it->second.empty()) {
      Dormant dormant = it->second.popBack();
      --dormantCount_;
      Entity e = world_.renew(dormant.entity);
      keepScratch_.clear();
      keepScratch_.reserve(cp.ops.size());
      for (const auto& op : cp.ops) keepScratch_.push_back(op.id);
      world_.resetTo(e, keepScratch_, cp.mask);
      const std::byte* base = cp.defaultBlob.data();
      for (const auto& op : cp.ops) op.emplaceCopy(world_, e, base + op.offsetInBlob);
      world_.setDormant(e, false);
      world_.setSimulating(e, true);
      ++stats_.reused;
      setEntitySig(e.index, sig);
      (void)now;
      return {this, e};
    }
    Entity e = world_.create();
    const std::byte* base = cp.defaultBlob.data();
    for (const auto& op : cp.ops) op.emplaceCopy(world_, e, base + op.offsetInBlob);
    for (TagId tag = 0; tag < kMaxTags; ++tag)
      if (cp.mask.test(tag)) world_.addTag(e, tag);
    setEntitySig(e.index, sig);
    (void)now;
    return {this, e};
  }

  std::vector<ToolObject> spawnBatch(const CompiledPrefab& cp, size_t count, double now = 0) {
    std::vector<ToolObject> out;
    out.reserve(count);
    const u64 sig = cp.archetypeHash;
    keepScratch_.clear();
    keepScratch_.reserve(cp.ops.size());
    for (const auto& op : cp.ops) keepScratch_.push_back(op.id);
    const std::byte* base = cp.defaultBlob.data();
    auto it = pool_.find(sig);
    const size_t pooled = (it != pool_.end()) ? std::min(count, it->second.size()) : 0u;
    const size_t fresh = count - pooled;
    if (fresh > 0) {
      world_.reserve(world_.liveCount() + dormantCount_ + fresh);
      signatureByEntity_.reserve(signatureByEntity_.size() + fresh);
      for (const auto& op : cp.ops) if (op.reserveAdditional) op.reserveAdditional(world_, fresh);
    }
    for (size_t i = 0; i < count; ++i) {
      if (it != pool_.end() && !it->second.empty()) {
        Dormant dormant = it->second.popBack();
        --dormantCount_;
        Entity e = world_.renew(dormant.entity);
        world_.resetTo(e, keepScratch_, cp.mask);
        for (const auto& op : cp.ops) op.emplaceCopy(world_, e, base + op.offsetInBlob);
        world_.setDormant(e, false);
        world_.setSimulating(e, true);
        ++stats_.reused;
        setEntitySig(e.index, sig);
        out.push_back({this, e});
      } else {
        Entity e = world_.create();
        for (const auto& op : cp.ops) op.emplaceCopy(world_, e, base + op.offsetInBlob);
        for (TagId tag = 0; tag < kMaxTags; ++tag)
          if (cp.mask.test(tag)) world_.addTag(e, tag);
        setEntitySig(e.index, sig);
        out.push_back({this, e});
      }
    }
    (void)now;
    return out;
  }

  void recycle(ToolObject o, double now) {
    if (!o.valid()) {
      debug().report(diag::kStaleHandle, Severity::Warning, "recycle() com handle obsoleto");
      return;
    }

    const Entity e = o.entity();
    const u64 sig = entitySig(e.index);
    if (sig == 0) {
      destroy(o);
      return;
    }

    const Entity fresh = world_.renew(e);
    world_.setDormant(fresh, true);
    pool_[sig].insertSorted({fresh, now});
    ++dormantCount_;
    ++stats_.dormant;
  }

  void deleteAndReuse(ToolObject o, double now) { recycle(o, now); }

  void destroy(ToolObject o) {
    if (!o.valid()) return;
    const Entity e = o.entity();
    clearEntitySig(e.index);
    world_.destroy(e);
  }

  void collectPool(double now) {
    if (dormantCount_ == 0) return;
    for (auto& [signature, entries] : pool_) {
      while (!entries.empty() && now - entries.front().since >= policy_.maxIdleSeconds) {
        freeDormant(entries.popFront());
      }
      while (entries.size() > policy_.maxPerSignature) {
        freeDormant(entries.popFront());
      }
    }

    while (dormantCount_ > policy_.maxTotal) {
      u64 oldestSignature = 0;
      double oldestTime = std::numeric_limits<double>::infinity();

      for (auto& [signature, entries] : pool_) {
        if (!entries.empty() && entries.front().since < oldestTime) {
          oldestTime = entries.front().since;
          oldestSignature = signature;
        }
      }

      if (oldestSignature == 0) break;
      debug().report(diag::kPoolPressure, Severity::Warning, "limite total do pool excedido; apagando o mais antigo");
      freeDormant(pool_[oldestSignature].popFront());
    }
  }

  void flushPool() {
    for (auto& [signature, entries] : pool_) {
      while (!entries.empty()) freeDormant(entries.popFront());
      entries.clear();
    }
  }

  size_t dormantCount() const { return dormantCount_; }

private:
  struct Dormant {
    Entity entity;
    double since;
  };

  // Ring buffer contiguo (potencia de 2): substitui std::deque<Dormant> que no MSVC aloca 1 bloco por elemento (sizeof == 16 B).
  class DormantRing {
  public:
    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }
    const Dormant& front() const { return buf_[head_]; }
    const Dormant& back() const { return buf_[(head_ + size_ - 1u) & (buf_.size() - 1u)]; }
    void clear() { head_ = 0; size_ = 0; }

    void pushBack(const Dormant& d) {
      if (size_ == buf_.size()) grow();
      buf_[(head_ + size_) & (buf_.size() - 1u)] = d;
      ++size_;
    }
    Dormant popFront() {
      const Dormant d = buf_[head_];
      head_ = (head_ + 1u) & (buf_.size() - 1u);
      --size_;
      return d;
    }
    Dormant popBack() {
      --size_;
      return buf_[(head_ + size_) & (buf_.size() - 1u)];
    }
    void insertSorted(const Dormant& d) {
      if (empty() || d.since >= back().since) { pushBack(d); return; }
      if (size_ == buf_.size()) grow();
      const size_t mask = buf_.size() - 1u;
      size_t pos = size_;
      while (pos > 0 && d.since < buf_[(head_ + pos - 1u) & mask].since) {
        buf_[(head_ + pos) & mask] = buf_[(head_ + pos - 1u) & mask];
        --pos;
      }
      buf_[(head_ + pos) & mask] = d;
      ++size_;
    }

  private:
    void grow() {
      const size_t oldCap = buf_.size();
      const size_t newCap = oldCap == 0 ? 16u : oldCap * 2u;
      std::vector<Dormant> next(newCap);
      const size_t mask = oldCap - 1u;
      for (size_t i = 0; i < size_; ++i) next[i] = buf_[(head_ + i) & mask];
      buf_.swap(next);
      head_ = 0;
    }
    std::vector<Dormant> buf_;
    size_t head_ = 0, size_ = 0;
  };

  void setEntitySig(u32 idx, u64 sig) {
    if (idx >= signatureByEntity_.size()) signatureByEntity_.resize(static_cast<size_t>(idx) + 1u, 0ull);
    signatureByEntity_[idx] = sig;
  }
  u64 entitySig(u32 idx) const {
    return idx < signatureByEntity_.size() ? signatureByEntity_[idx] : 0ull;
  }
  void clearEntitySig(u32 idx) {
    if (idx < signatureByEntity_.size()) signatureByEntity_[idx] = 0ull;
  }

  void freeDormant(const Dormant& d) {
    clearEntitySig(d.entity.index);
    world_.setDormant(d.entity, false);
    world_.destroy(d.entity);
    --dormantCount_;
    ++stats_.freed;
  }

  World world_;
  TagRegistry tags_;
  EventBus events_;
  PoolPolicy policy_;
  PoolStats stats_;
  std::unordered_map<u64, DormantRing> pool_;
  std::vector<u64> signatureByEntity_;
  std::vector<ComponentId> keepScratch_;
  size_t dormantCount_ = 0;
  double clock_ = 0;
};

inline bool ToolObject::valid() const { return scene_ && scene_->world().alive(e_) && !scene_->world().isDormant(e_); }
template <class T> T* ToolObject::get() const { return valid() ? scene_->world().get<T>(e_) : nullptr; }
template <class T> bool ToolObject::has() const { return valid() && scene_->world().has<T>(e_); }
template <class T, class... Args> T* ToolObject::add(Args&&... args) const {
  return valid() ? scene_->world().tryAdd<T>(e_, std::forward<Args>(args)...) : nullptr;
}
template <class T, class... Args> T* ToolObject::tryAdd(Args&&... args) const {
  return valid() ? scene_->world().tryAdd<T>(e_, std::forward<Args>(args)...) : nullptr;
}
template <class T> bool ToolObject::remove() const {
  if (!valid()) return false;
  if (!scene_->world().has<T>(e_)) return false;
  scene_->world().remove<T>(e_);
  return true;
}
template <class T> T* ToolObject::component() const { return get<T>(); }
inline void ToolObject::addTag(TagId t) const {
  if (valid()) scene_->world().addTag(e_, t);
}
inline bool ToolObject::hasTag(TagId t) const { return valid() && scene_->world().hasTag(e_, t); }
inline void ToolObject::destroy() {
  if (scene_) scene_->destroy(*this);
}
inline void ToolObject::recycle() {
  if (scene_) scene_->recycle(*this, scene_->clock());
}
inline void ToolObject::deleteAndReuse() { recycle(); }
inline void ToolObject::DeleteAndReuse() { recycle(); }

} // namespace tool