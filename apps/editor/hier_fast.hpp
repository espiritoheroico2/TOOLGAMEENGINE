// Processo 114, parte A: matriz local guardada para filhos que nao se mexem em relacao ao pai.
// Ligado por padrao desde o 124 (horda); TOOL_HIER_FAST=0 desliga. O ultimo bit pode variar do caminho antigo. Dono: Editor. So beginWorldMatFrame escreve, na linha principal.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace editor {

// 4 bytes por objeto e uma matriz so para quem tem pai e ja foi recalculado uma vez.
struct LocalMatCache {
  explicit LocalMatCache(bool on = false) : enabled(on) {}

  bool enabled;
  unsigned long long computed = 0;   // matrizes locais montadas (seno e cosseno); o teste confere que nao sobe a toa

  void clear() { slotOf_.clear(); entries_.clear(); }
  void invalidate(std::uint32_t i) { if (i < slotOf_.size() && slotOf_[i] != kNone) entries_[slotOf_[i]].valid = false; }

  const tool::Mat4& of(std::uint32_t i, std::uint32_t gen, const Transform& t) {
    if (slotOf_.size() <= i) slotOf_.resize(static_cast<std::size_t>(i) + 1 + (i >> 2), kNone);
    if (slotOf_[i] == kNone) { slotOf_[i] = static_cast<std::uint32_t>(entries_.size()); entries_.push_back({}); }
    Entry& e = entries_[slotOf_[i]];
    if (!e.valid || e.gen != gen) { e.m = worldMatrix(t); e.gen = gen; e.valid = true; ++computed; }
    return e.m;
  }

 private:
  static constexpr std::uint32_t kNone = ~0u;
  struct Entry { tool::Mat4 m; std::uint32_t gen = 0; bool valid = false; };
  std::vector<std::uint32_t> slotOf_;
  std::vector<Entry> entries_;
};

} // namespace editor
