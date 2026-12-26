// script_targets.hpp - Quem e o alvo de um comando de script: o proprio objeto (indice+geracao) ou um nome.
// Sem dependencia do editor nem do ECS (o mundo entra por template): o teste usa o mesmo codigo que o jogo.
#pragma once
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>

namespace editor {

struct ScriptRef { std::uint32_t index = 0, generation = 0; };
using ScriptFound = std::unordered_map<std::string, ScriptRef>;   // nome -> objeto achado ao checar o comando

// Referencia em texto, para passar pela ABI de nomes. Comeca com \x01, que nenhum nome digitado tem; cabe em 40.
inline std::string scriptRefOf(std::uint32_t index, std::uint32_t generation) {
  char b[20];
  std::snprintf(b, sizeof b, "\x01%08x%08x", index, generation);
  return b;
}

inline bool decodeScriptRef(const std::string& s, ScriptRef& out) {
  if (s.size() != 17 || s[0] != '\x01') return false;
  const char* p = s.data() + 1;
  return std::from_chars(p, p + 8, out.index, 16).ptr == p + 8 && std::from_chars(p + 8, p + 16, out.generation, 16).ptr == p + 16;
}

// Nome -> primeiro objeto com esse nome. Remonta so quando um nome mudou ou um objeto nasceu,
// morreu ou adormeceu, e nao a cada busca.
template <class NameT, class Entity> class ScriptNameIndex {
public:
  template <class World> Entity find(const World& world, const std::string& name) {
    const auto names = world.template epochOf<NameT>(), structure = world.structuralEpoch();
    if (names != names_ || structure != structure_ || &world != world_) {
      map_.clear();
      world.template eachRead<NameT>([&](Entity e, const NameT& n) { map_.emplace(n.text, e); });   // emplace: o primeiro fica
      names_ = names; structure_ = structure; world_ = &world;
    }
    const auto it = map_.find(name);
    return it != map_.end() && world.alive(it->second) && !world.isDormant(it->second) ? it->second : Entity{};
  }

private:
  std::unordered_map<std::string, Entity> map_;
  const void* world_ = nullptr;
  std::uint64_t names_ = 0, structure_ = 0;
};

// Referencia: O(1), e objeto destruido ou apagado nao cai em outro. Nome: o que a checagem achou, se ainda vale;
// senao o primeiro com esse nome, pelo indice. So leitura const: a versao do componente de nome nao sobe.
template <class NameT, class Entity, class World>
Entity findScriptTarget(const World& world, const std::string& name, const ScriptFound& found, ScriptNameIndex<NameT, Entity>& index) {
  const auto usable = [&](Entity e) { return world.alive(e) && !world.isDormant(e); };
  Entity r{};
  ScriptRef ref;
  if (decodeScriptRef(name, ref)) {
    r.index = ref.index;
    r.generation = ref.generation;
    return usable(r) ? r : Entity{};
  }
  if (const auto it = found.find(name); it != found.end()) {
    Entity e{};
    e.index = it->second.index;
    e.generation = it->second.generation;
    const NameT* n = usable(e) ? world.template get<NameT>(e) : nullptr;
    if (n && name == n->text) return e;
  }
  return index.find(world, name);
}

}  // namespace editor
