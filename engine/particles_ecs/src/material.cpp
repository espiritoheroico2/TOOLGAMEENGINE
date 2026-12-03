// ToolEngine - Particulas ECS: implementacao de materiais e do registro de shaders (ver material.hpp).
#include "tool/particles_ecs/material.hpp"

namespace tool::particles_ecs {

// Registra ou troca o gancho do nome. Nome vazio ou gancho nulo e recusado.
bool ShaderRegistry::add(const std::string& name, ShaderBindFn fn) {
  if (name.empty() || fn == nullptr) return false;
  for (auto& entry : entries_) {
    if (entry.first == name) {   // ja existe: troca o gancho
      entry.second = fn;
      return true;
    }
  }
  entries_.emplace_back(name, fn);
  return true;
}

// Busca linear: a lista de shaders e pequena.
ShaderBindFn ShaderRegistry::find(const std::string& name) const {
  for (const auto& entry : entries_) {
    if (entry.first == name) return entry.second;
  }
  return nullptr;
}

// Guarda o material e devolve o id (posicao na lista).
u32 MaterialLibrary::add(Material material) {
  items_.push_back(std::move(material));
  return static_cast<u32>(items_.size() - 1);
}

// Id fora da faixa devolve nullptr em vez de acessar memoria invalida.
const Material* MaterialLibrary::get(u32 id) const {
  return id < items_.size() ? &items_[id] : nullptr;
}

// Primeiro material com este nome. Nomes repetidos sao permitidos, mas o primeiro vence.
u32 MaterialLibrary::find(const std::string& name) const {
  for (u32 i = 0; i < items_.size(); ++i) {
    if (items_[i].name == name) return i;
  }
  return kNone;
}

} // namespace tool::particles_ecs
