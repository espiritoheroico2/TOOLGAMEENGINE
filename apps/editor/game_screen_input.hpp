#pragma once

// O que a tela do jogo (mouse e dedos) entrega ao quadro do jogo: toques soltos e botoes do Canvas segurados.
//
// O painel roda a cada quadro desenhado e o jogo a cada quadro simulado: um botao tocado e solto entre dois quadros do
// jogo ainda vale um quadro inteiro.
//
// Exemplo: um botao do Canvas com a acao "jump" segurado equivale a tecla da acao "jump" do primeiro mapa de botoes.

#include "game_pointers.hpp"
#include "input_map.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace editor {

class GameScreenInput {
 public:
  // `paused`: o jogo nao le a entrada; o que comeca na pausa nao pode virar acao quando ele continuar.
  void feed(const game_pointers::Out& o, std::vector<std::string> heldNow, bool paused) {
    using Kind = game_pointers::TouchEvent::Kind;
    for (const auto& t : o.touches) {
      if (t.kind == Kind::Begin) { if (!paused) touch_.begin(t.id, t.x, t.y); }
      else if (t.kind == Kind::Move) touch_.move(t.id, t.x, t.y);
      else touch_.end(t.id);
    }
    if (!paused) tapped_.insert(tapped_.end(), o.pressed.begin(), o.pressed.end());
    held_ = std::move(heldNow);
  }

  // Uma vez por quadro do jogo, antes de InputSystem::update.
  void step(const InputMap& map, tool::InputSystem& in) {
    touch_.step();
    for (const auto* list : {&held_, &tapped_}) {
      for (const std::string& name : *list) if (const std::string key = map.screenKey(name); !key.empty()) in.setVirtual(key, 1.f);
    }
    tapped_.clear();
  }

  void clear() { touch_.clear(); held_.clear(); tapped_.clear(); }
  [[nodiscard]] const std::vector<tool::Touch>& touches() const { return touch_.touches(); }

 private:
  tool::TouchState touch_;
  std::vector<std::string> held_, tapped_;
};

}  // namespace editor
