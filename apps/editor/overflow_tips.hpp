#pragma once

// Q-198: dica para texto cortado com "...". Quem corta um rotulo (Canvas::addTextTip) registra aqui o retangulo do
// rotulo em coordenadas de tela e o texto inteiro. No fim do quadro o host (TooltipLayer, main.cpp) passa os
// registros ao Tooltip global, que mostra o texto inteiro depois do atraso normal. Sem dependencias: roda no ctest.
//
// shortcut: o registro nao sabe se outra janela cobre o rotulo; quem desenha janela coberta deve nao registrar.
#include <string>
#include <utility>
#include <vector>

namespace editor::tooltip {

class OverflowTips {
 public:
  struct Item {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    std::string text;
  };

  // Registra um rotulo cortado (retangulo em coordenadas de tela). Vale ate o proximo flush().
  void add(float x, float y, float w, float h, const std::string& text) {
    if (w <= 0.f || h <= 0.f || text.empty()) return;
    cur_.push_back(Item{x, y, w, h, text});
  }

  // Fim do quadro: `fn(x, y, w, h, texto)` para cada registro; os textos ficam vivos ate o proximo flush().
  template <class Fn>
  void flush(Fn&& fn) {
    last_.swap(cur_);
    cur_.clear();
    for (const Item& it : last_) fn(it.x, it.y, it.w, it.h, it.text.c_str());
  }

  // O ponto esta sobre algum rotulo cortado do ultimo quadro? (o host usa para pedir quadros enquanto o balao nao vem)
  [[nodiscard]] bool hovering(float px, float py) const {
    for (const Item& it : last_)
      if (px >= it.x && py >= it.y && px < it.x + it.w && py < it.y + it.h) return true;
    return false;
  }

  [[nodiscard]] std::size_t pending() const { return cur_.size(); }

 private:
  std::vector<Item> cur_, last_;
};

inline OverflowTips& overflow() {
  static OverflowTips t;
  return t;
}

}  // namespace editor::tooltip
