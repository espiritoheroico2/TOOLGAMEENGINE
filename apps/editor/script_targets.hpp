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

// Referencia: O(1), e objeto destruido ou apagado nao cai em outro. Nome: o que a checagem achou, se ainda vale;
// senao o primeiro com esse nome. So leitura const: a versao do componente de nome nao sobe.
template <class NameT, class Entity, class World>
Entity findScriptTarget(const World& world, const std::string& name, const ScriptFound& found) {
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
  world.template eachRead<NameT>([&](Entity e, const NameT& n) { if (!world.alive(r) && name == n.text) r = e; });
  return r;
}

}  // namespace editor
