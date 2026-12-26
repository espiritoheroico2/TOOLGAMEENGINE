// ToolEngine - toques na tela, com varios dedos ao mesmo tempo. Sem SDL: o backend avisa comeco, movimento e fim de
// cada dedo; o jogo chama step() uma vez por quadro e le touches().
//
// Exemplo: um toque rapido que comeca e acaba entre dois quadros aparece em dois quadros seguidos: primeiro com
// `pressed`, depois com `released`. Assim nada se perde quando o jogo roda mais devagar que a tela.
#pragma once
#include "tool/core/types.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tool {

// Um dedo no quadro. x e y: 0 a 1 na imagem do jogo, a partir do canto de cima a esquerda.
struct Touch {
  std::uint64_t id = 0;   // numero do aparelho
  int finger = 0;         // 0 a 9: o menor livre quando o dedo encostou; o mesmo ate ele sair
  f32 x = 0.f, y = 0.f;
  bool pressed = false;    // comecou neste quadro
  bool released = false;   // acabou neste quadro (a ultima posicao ainda vale)
};

class TouchState {
public:
  static constexpr std::size_t kMaxTouches = 10;

  // Um dedo encostou. O mesmo id ainda encostado vira movimento; acima do limite, o dedo novo e ignorado.
  void begin(std::uint64_t id, f32 x, f32 y) {
    if (Contact* c = find(id)) { c->x = x; c->y = y; return; }
    if (contacts_.size() < kMaxTouches) contacts_.push_back({id, freeFinger(), x, y});
  }
  void move(std::uint64_t id, f32 x, f32 y) {
    if (Contact* c = find(id)) { c->x = x; c->y = y; }
  }
  void end(std::uint64_t id) {
    if (Contact* c = find(id)) c->ended = true;
  }
  void endAll() {
    for (Contact& c : contacts_) c.ended = true;
  }
  void clear() { contacts_.clear(); touches_.clear(); }

  // Fecha o quadro: monta a lista que o jogo le ate o proximo step().
  void step() {
    touches_.clear();
    std::size_t kept = 0;
    for (Contact& c : contacts_) {
      const bool first = !c.seen, last = c.ended && c.seen;   // quem ja acabou ainda aparece um quadro inteiro
      touches_.push_back({c.id, c.finger, c.x, c.y, first, last});
      c.seen = true;
      if (!last) contacts_[kept++] = c;
    }
    contacts_.resize(kept);
  }
  // Na ordem em que os dedos encostaram.
  const std::vector<Touch>& touches() const { return touches_; }

private:
  struct Contact {
    std::uint64_t id = 0;
    int finger = 0;
    f32 x = 0.f, y = 0.f;
    bool seen = false, ended = false;
  };
  // Um dedo que ja acabou nao conta: o aparelho pode usar o mesmo id no toque seguinte.
  Contact* find(std::uint64_t id) {
    for (Contact& c : contacts_) if (c.id == id && !c.ended) return &c;
    return nullptr;
  }
  int freeFinger() const {
    int n = 0;
    while (std::any_of(contacts_.begin(), contacts_.end(), [n](const Contact& c) { return c.finger == n; })) ++n;
    return n;
  }

  std::vector<Contact> contacts_;
  std::vector<Touch> touches_;
};

} // namespace tool
