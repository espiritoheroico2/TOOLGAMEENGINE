// script_children.hpp - me.child("Arm"): a parte de um objeto pelo nome. O achado e conferido subindo pelos pais, entao nascer e
// morrer gente no jogo nao joga o indice fora. Quando falta, le os filhos daquele dono uma vez e guarda todos.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "editor_state.hpp"
#include "script_targets.hpp"

namespace editor {

class ScriptChildren {
public:
  std::string find(Editor& ed, const std::string& owner, const std::string& name) {
    const tool::Entity top = ed.findByName(owner);
    const tool::World& w = ed.scene.world();
    if (!w.alive(top)) return {};
    if (parts_.size() > 8192) parts_.clear();   // donos que ja morreram: o indice se refaz sozinho
    auto& parts = parts_[key(top)];
    const auto it = parts.find(name);
    if (it != parts.end() && isPart(w, it->second, top, name)) return scriptRefOf(it->second.index, it->second.generation);
    parts.clear();
    std::vector<tool::Entity> tree;
    ed.collectSubtree(top, tree);
    ++walks_;
    for (std::size_t i = 1; i < tree.size(); ++i)
      if (const Name* n = w.get<Name>(tree[i])) parts.emplace(n->text, tree[i]);   // emplace: o primeiro fica
    const auto now = parts.find(name);
    return now == parts.end() ? std::string{} : scriptRefOf(now->second.index, now->second.generation);
  }
  void clear() { parts_.clear(); walks_ = 0; }
  [[nodiscard]] std::uint64_t walks() const { return walks_; }

private:
  static std::uint64_t key(tool::Entity e) { return (static_cast<std::uint64_t>(e.generation) << 32) | e.index; }
  static bool isPart(const tool::World& w, tool::Entity e, tool::Entity top, const std::string& name) {
    const Name* n = w.alive(e) ? w.get<Name>(e) : nullptr;
    if (!n || name != n->text) return false;
    for (int level = 0; level < 256; ++level) {
      const Parent* p = w.get<Parent>(e);
      if (!p || !w.alive(p->e)) return false;
      if (p->e == top) return true;
      e = p->e;
    }
    return false;
  }

  std::unordered_map<std::uint64_t, std::unordered_map<std::string, tool::Entity>> parts_;
  std::uint64_t walks_ = 0;
};

}  // namespace editor
