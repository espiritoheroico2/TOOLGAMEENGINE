// ToolEngine - Particulas ECS: material minimo (asset) e gancho de shader.
// O material nao sabe desenhar: guarda cor, alfa, slot de textura e o NOME do shader. O renderizador registra,
// no ShaderRegistry, a funcao que liga esse shader; a biblioteca so consulta o nome e o gancho.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "tool/particles_ecs/types.hpp"

namespace tool::particles_ecs {

// Material de particula: cor base, alfa, textura e shader por nome.
struct Material {
  std::string name = "material";           // nome unico (usado para achar o material pelo nome)
  f32 color[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // cor RGBA 0..1; multiplica a cor de cada particula
  f32 alpha = 1.0f;                        // alfa extra 0..1; multiplica o alfa da cor
  u32 textureSlot = kNone;                 // slot de textura da engine (kNone = sem textura)
  std::string shader = "particle_unlit";   // nome do shader, procurado no ShaderRegistry
};

// Gancho de shader: o renderizador escreve a funcao que liga o shader do material. `ctx` e do renderizador.
using ShaderBindFn = void (*)(const Material& material, void* ctx);

// Registro nome -> gancho de shader. O renderizador registra os seus; a biblioteca apenas consulta.
class ShaderRegistry {
public:
  // Registra (ou troca) o gancho de um nome. Devolve false se o nome estiver vazio ou o gancho for nulo.
  bool add(const std::string& name, ShaderBindFn fn);
  // Gancho registrado para o nome, ou nullptr se nao existir.
  ShaderBindFn find(const std::string& name) const;
  // Quantos nomes estao registrados.
  u32 count() const { return static_cast<u32>(entries_.size()); }

private:
  std::vector<std::pair<std::string, ShaderBindFn>> entries_;  // lista pequena: poucos shaders
};

// Biblioteca de materiais. Os emissores guardam o id (indice estavel) e nao a copia do material.
class MaterialLibrary {
public:
  // Adiciona um material e devolve o seu id.
  u32 add(Material material);
  // Material do id, ou nullptr se o id for invalido.
  const Material* get(u32 id) const;
  // Id do material com este nome, ou kNone.
  u32 find(const std::string& name) const;
  // Quantos materiais existem.
  u32 count() const { return static_cast<u32>(items_.size()); }

private:
  std::vector<Material> items_;
};

} // namespace tool::particles_ecs
