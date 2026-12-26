// Limite de objetos de uma cena, igual para abrir, salvar e o World Builder: acima dele recusa com aviso, nunca corta em silencio.
#pragma once

#include "tool/core/json.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace editor {

inline constexpr std::size_t kMaxSceneObjects = 100000;   // protege de arquivo estragado; o plano 04 mede o numero certo

// Vazio = pode. Abrir confere ANTES de apagar a cena atual; salvar, antes de tocar no arquivo.
inline std::string sceneCountProblem(std::size_t objects, std::size_t limit = kMaxSceneObjects) {
  if (objects <= limit) return {};
  return "the scene has " + std::to_string(objects) + " objects (limit " + std::to_string(limit) + ")";
}
// `entities` do arquivo. Cena sem a chave e uma cena vazia.
inline std::string sceneEntitiesProblem(const tool::Json& entities, std::size_t limit = kMaxSceneObjects) {
  if (entities.isNull()) return {};
  if (!entities.isArray()) return "the object list of the scene is not valid";
  return sceneCountProblem(entities.items().size(), limit);
}
// Texto que o proprio editor gerou nesta sessao (Desfazer, Stop). Sem limite de tamanho: o padrao do leitor, 16 MB, apagaria a cena.
inline std::optional<tool::Json> parseSessionEntities(const std::string& text) {
  auto j = tool::Json::parse(text, tool::Json::Limits{64, static_cast<std::size_t>(-1)});
  if (j && j->isArray()) return j;
  return std::nullopt;
}

}  // namespace editor
