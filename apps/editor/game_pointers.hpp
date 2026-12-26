#pragma once

// Quem aperta o que na tela do jogo: o mouse e cada dedo, ao mesmo tempo. Sem SDL e sem desenho (testavel).
//
// Exemplo: um dedo segura o botao "moveX+" e outro toca em "jump". Os dois botoes ficam apertados, cada um com o seu
// dono; soltar um nao solta o outro. Um dedo que comeca fora dos botoes vira um toque do jogo, que o script le.
//
// `Cells` e a lista de celulas do game_view_panel.hpp: cada uma com `hits` (a, b, action) e `image` (x, y, w, h).

#include "tool/input/touch.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace editor::game_pointers {

inline constexpr std::uint64_t kMouse = 0;   // dedo = numero do SDL + 1

struct Event {
  enum class Kind : std::uint8_t { Move, Down, Up, Cancel };
  Kind kind = Kind::Move;
  std::uint64_t id = kMouse;
  float x = 0.f, y = 0.f;
};

struct TouchEvent {
  enum class Kind : std::uint8_t { Begin, Move, End };
  Kind kind = Kind::Begin;
  std::uint64_t id = 0;
  float x = 0.f, y = 0.f;   // 0 a 1 na imagem da camera onde o toque comecou
};

struct Out {
  std::vector<std::string> clicks;    // apertou e soltou no mesmo botao
  std::vector<std::string> pressed;   // botoes que foram apertados agora, mesmo que ja soltos
  std::vector<TouchEvent> touches;
};

struct HitRef {
  std::size_t cell = 0, index = 0;
  friend bool operator==(const HitRef&, const HitRef&) = default;
};

// Botao sob o ponto. O ultimo desenhado (por cima) vence.
template <class Cells>
[[nodiscard]] std::optional<HitRef> hitAt(const Cells& cells, float x, float y) {
  for (std::size_t c = cells.size(); c-- > 0;) {
    const auto& hits = cells[c].hits;
    for (std::size_t i = hits.size(); i-- > 0;) {
      if (x >= hits[i].a.x && x < hits[i].b.x && y >= hits[i].a.y && y < hits[i].b.y) return HitRef{c, i};
    }
  }
  return std::nullopt;
}

class Pointers {
 public:
  template <class Cells>
  void handle(const Event& ev, const Cells& cells, Out& out) {
    if (ev.kind == Event::Kind::Down) down(ev, cells, out);
    else if (ev.kind == Event::Kind::Move) moveTouch(ev, cells, out);
    else up(ev, cells, out);
  }

  // Solta tudo sem clicar: janela escondida, foco perdido, Stop.
  void cancelAll(Out& out) {
    for (const Touching& t : touches_) out.touches.push_back({TouchEvent::Kind::End, t.id, 0.f, 0.f});
    presses_.clear();
    touches_.clear();
  }

  // Acoes dos botoes apertados agora. Um botao que saiu da tela, ou virou outro, deixa de contar.
  template <class Cells>
  [[nodiscard]] std::vector<std::string> held(const Cells& cells) {
    std::erase_if(presses_, [&](const Press& p) {
      return p.hit.cell >= cells.size() || p.hit.index >= cells[p.hit.cell].hits.size() || cells[p.hit.cell].hits[p.hit.index].action != p.action;
    });
    std::vector<std::string> names;
    for (const Press& p : presses_) names.push_back(p.action);
    return names;
  }

  // Indices dos botoes apertados na celula, para o desenho.
  [[nodiscard]] std::vector<int> pressedIn(std::size_t cell) const {
    std::vector<int> all;
    for (const Press& p : presses_) if (p.hit.cell == cell) all.push_back(static_cast<int>(p.hit.index));
    return all;
  }

 private:
  struct Press { std::uint64_t id; HitRef hit; std::string action; };
  struct Touching { std::uint64_t id; std::size_t cell; };

  template <class Cells>
  static TouchEvent at(TouchEvent::Kind kind, const Event& ev, const Cells& cells, std::size_t cell) {
    TouchEvent t{kind, ev.id};
    if (cell >= cells.size() || cells[cell].image.w <= 0.f || cells[cell].image.h <= 0.f) return t;
    const auto& r = cells[cell].image;
    t.x = std::clamp((ev.x - r.x) / r.w, 0.f, 1.f);
    t.y = std::clamp((ev.y - r.y) / r.h, 0.f, 1.f);
    return t;
  }

  template <class Cells>
  void down(const Event& ev, const Cells& cells, Out& out) {
    drop(ev.id, out);   // um soltar perdido nao deixa o botao antigo preso
    if (const auto hit = hitAt(cells, ev.x, ev.y)) {
      const std::string& action = cells[hit->cell].hits[hit->index].action;
      presses_.push_back({ev.id, *hit, action});
      out.pressed.push_back(action);
      return;
    }
    for (std::size_t c = 0; c < cells.size(); ++c) {
      const auto& r = cells[c].image;
      if (ev.x < r.x || ev.y < r.y || ev.x >= r.x + r.w || ev.y >= r.y + r.h) continue;
      touches_.push_back({ev.id, c});
      out.touches.push_back(at(TouchEvent::Kind::Begin, ev, cells, c));
      return;
    }
  }

  template <class Cells>
  void moveTouch(const Event& ev, const Cells& cells, Out& out) {
    for (const Touching& t : touches_) if (t.id == ev.id) out.touches.push_back(at(TouchEvent::Kind::Move, ev, cells, t.cell));
  }

  template <class Cells>
  void up(const Event& ev, const Cells& cells, Out& out) {
    if (ev.kind == Event::Kind::Up) {
      for (const Press& p : presses_) {
        if (p.id == ev.id && hitAt(cells, ev.x, ev.y) == p.hit) out.clicks.push_back(p.action);
      }
      moveTouch(ev, cells, out);
    }
    drop(ev.id, out);
  }

  void drop(std::uint64_t id, Out& out) {
    std::erase_if(presses_, [id](const Press& p) { return p.id == id; });
    std::erase_if(touches_, [&](const Touching& t) {
      if (t.id == id) out.touches.push_back({TouchEvent::Kind::End, id, 0.f, 0.f});
      return t.id == id;
    });
  }

  std::vector<Press> presses_;
  std::vector<Touching> touches_;
};

}  // namespace editor::game_pointers
