// Contas da hierarquia usadas por editor_hier.cpp (processo 114, parte A).
#pragma once

#include "editor_state.hpp"

#include <cstddef>

namespace editor {

// Matriz de mundo de um objeto durante a atualizacao incremental. Com a chave ligada usa o pai ja calculado em qualquer nivel.
tool::Mat4 incrementalWorldMat(Editor& ed, tool::Entity e, const Transform& t);

// Matriz de mundo na reconstrucao completa. Com a chave ligada grava tambem os pais que ainda faltavam.
tool::Mat4 filledWorldMat(Editor& ed, tool::Entity e);

// Quantos objetos a atualizacao incremental visita antes de desistir e refazer a cena toda.
std::size_t incrementalBudget(const Editor& ed, std::size_t transforms);

}  // namespace editor
