// ToolEngine Editor - epoch-invalidated O(1) name lookup cache for ToolKind::FollowTarget.
#pragma once

#include "tool/ecs/world.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace editor {

namespace follow_detail {

template <std::size_t N>
inline std::string_view boundedNameView(const char (&buf)[N]) noexcept {
  const char* end = std::find(buf, buf + N, '\0');
  return {buf, static_cast<std::size_t>(end - buf)};
}

struct TransparentStringHash {
  using is_transparent = void;
  std::size_t operator()(std::string_view sv) const noexcept {
    return std::hash<std::string_view>{}(sv);
  }
};

}  // namespace follow_detail

// Maps entity Name strings to live entities in O(1), rebuilding only when the World pointer,
// structuralEpoch(), or epochOf<NameT>() changes. Stores up to two entities per name so
// self-exclusion (o != self) remains O(1) even with duplicate names.
template <class NameT>
class FollowTargetNameCache {
 public:
  bool sync(const tool::World& w) {
    const tool::u64 se = w.structuralEpoch();
    const tool::u64 ne = w.template epochOf<NameT>();
    if (valid_ && world_ == &w && structEpoch_ == se && nameEpoch_ == ne) return false;

    byName_.clear();
    const auto dv = w.template denseView<NameT>();
    if (dv.n > 0) byName_.reserve(dv.n);
    for (std::size_t p = 0; p < dv.n; ++p) {
      const tool::u32 idx = dv.idx[p];
      if (w.dormantAt(idx) || !w.aliveIndex(idx)) continue;
      const tool::Entity ent{idx, w.generationAt(idx)};
      const std::string_view key = follow_detail::boundedNameView(dv.data[p].text);
      auto [it, inserted] = byName_.emplace(std::string(key), Bucket{ent, tool::Entity{}});
      if (!inserted && it->second.second.isNull()) it->second.second = ent;
    }
    world_ = &w;
    structEpoch_ = se;
    nameEpoch_ = ne;
    valid_ = true;
    ++rebuildCount_;
    return true;
  }

  tool::Entity resolve(const tool::World& w, tool::Entity self, std::string_view targetName) {
    sync(w);
    const auto it = byName_.find(targetName);
    if (it == byName_.end()) return tool::Entity{};
    if (it->second.first != self && w.alive(it->second.first)) return it->second.first;
    if (!it->second.second.isNull() && it->second.second != self && w.alive(it->second.second)) {
      return it->second.second;
    }
    return tool::Entity{};
  }

  void invalidate() noexcept {
    valid_ = false;
    world_ = nullptr;
  }

  std::uint64_t rebuildCount() const noexcept { return rebuildCount_; }
  std::size_t size() const noexcept { return byName_.size(); }

 private:
  struct Bucket {
    tool::Entity first{};
    tool::Entity second{};
  };

  const tool::World* world_ = nullptr;
  tool::u64 structEpoch_ = 0;
  tool::u64 nameEpoch_ = 0;
  bool valid_ = false;
  std::uint64_t rebuildCount_ = 0;
  std::unordered_map<std::string, Bucket, follow_detail::TransparentStringHash, std::equal_to<>> byName_;
};

}  // namespace editor
