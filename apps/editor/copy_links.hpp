// copy_links.hpp - Copia de um objeto com filhos: o que apontava por nome para dentro do original passa a apontar para a copia.
#pragma once
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "physics_link_comps.hpp"
#include "script_targets.hpp"

namespace editor::copy_links {

// Posicao em `order` do primeiro objeto com esse nome; -1 = o nome e de fora da copia.
inline int insideOf(const tool::World& w, const std::vector<tool::Entity>& order, const char* name) {
  for (std::size_t i = 0; name[0] && i < order.size(); ++i) {
    const Name* n = w.get<Name>(order[i]);
    if (n && std::strcmp(n->text, name) == 0) return static_cast<int>(i);
  }
  return -1;
}

// Nome mudou na copia (editor): vale o nome novo, que se salva. Nome igual (jogo): so a referencia separa um do outro.
inline std::string targetText(const tool::World& w, tool::Entity copy, const char* before) {
  const char* now = w.get<Name>(copy)->text;
  return std::strcmp(now, before) == 0 ? scriptRefOf(copy.index, copy.generation) : std::string(now);
}

// `order` e `clones` andam juntos: clones[i] e a copia de order[i].
inline void retarget(tool::World& w, const std::vector<tool::Entity>& order, const std::vector<tool::Entity>& clones) {
  const tool::World& cw = w;
  for (const tool::Entity c : clones) {
    if (cw.has<JointComp>(c)) {
      JointComp& j = *w.get<JointComp>(c);
      const int at = insideOf(cw, order, j.target);
      if (at >= 0) std::snprintf(j.target, sizeof j.target, "%s", targetText(cw, clones[static_cast<std::size_t>(at)], j.target).c_str());
    }
    if (!cw.has<RagdollComp>(c)) continue;
    for (RagdollMember& m : w.get<RagdollComp>(c)->members) {
      const int at = insideOf(cw, order, m.name);
      if (at >= 0) std::snprintf(m.name, sizeof m.name, "%s", cw.get<Name>(clones[static_cast<std::size_t>(at)])->text);
    }
  }
}

}  // namespace editor::copy_links
