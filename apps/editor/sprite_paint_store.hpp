#pragma once

// Gaveta das pinturas nao salvas do Sprite Editor: trocar de imagem nao pode apagar o que foi pintado.
// Modulo puro (sem SDL e sem disco), usado pelo editor e pelos testes.

#include "sprite_paint.hpp"

#include <string>
#include <utility>
#include <vector>

namespace editor::sprite_paint {

struct Shelf {
  std::vector<State> kept;   // so imagens com mudanca nao salva; a imagem aberta nunca esta aqui
};

// Ferramenta, cor e tamanho sao do usuario, nao da imagem: passam de um documento para o outro.
inline void copyTools(State& to, const State& from) {
  to.active = from.active;
  to.tool = from.tool;
  to.shape = from.shape;
  std::copy(std::begin(from.color), std::end(from.color), std::begin(to.color));
  to.size = from.size;
  to.fillTolerance = from.fillTolerance;
  to.shapeFilled = from.shapeFilled;
}

// Vai abrir `path`: guarda a pintura atual se tem mudanca e devolve a de `path`, com camadas e desfazer.
// false = nao ha copia guardada e quem chama le o arquivo.
inline bool reopen(State& cur, Shelf& shelf, const std::string& path) {
  if (cur.path == path && !cur.rgba.empty()) return true;
  State next;
  copyTools(next, cur);
  if (cur.dirty && !cur.path.empty()) {
    cur.shapeActive = false;   // arraste pela metade nao volta
    cur.lastX = cur.lastY = -1;
    shelf.kept.push_back(std::move(cur));
    cur = std::move(next);
  }
  for (auto it = shelf.kept.begin(); it != shelf.kept.end(); ++it) {
    if (it->path != path) continue;
    copyTools(*it, cur);
    cur = std::move(*it);
    shelf.kept.erase(it);
    return true;
  }
  return false;
}

// Arquivo ou pasta renomeado: a pintura acompanha o nome novo.
inline void renamePath(State& cur, Shelf& shelf, const std::string& from, const std::string& to) {
  auto fix = [&](std::string& s) {
    if (s == from) s = to;
    else if (s.size() > from.size() && s.compare(0, from.size(), from) == 0 && s[from.size()] == '/') s = to + s.substr(from.size());
  };
  fix(cur.path);
  for (State& s : shelf.kept) fix(s.path);
}

// Nomes para o aviso de saida ("a.png, b.png e mais 3"); vazio = nada a perder.
inline std::string unsavedNames(const State& cur, const Shelf& shelf) {
  std::vector<std::string> names;
  auto add = [&](const State& s) {
    if (s.dirty && !s.path.empty()) names.push_back(s.path.substr(s.path.find_last_of('/') + 1));
  };
  add(cur);
  for (const State& s : shelf.kept) add(s);
  std::string out;
  for (std::size_t i = 0; i < names.size() && i < 2; ++i) out += (i ? ", " : "") + names[i];
  if (names.size() > 2) out += " e mais " + std::to_string(names.size() - 2);
  return out;
}

} // namespace editor::sprite_paint
