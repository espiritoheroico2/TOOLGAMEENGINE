#pragma once

// Quem aperta o que na tela do jogo: o mouse e cada dedo, ao mesmo tempo. Sem SDL e sem desenho (testavel).
//
// Exemplo: um dedo segura o botao "moveX+" e outro toca em "jump". Os dois botoes ficam apertados, cada um com o seu
// dono; soltar um nao solta o outro. Um dedo que comeca fora dos botoes vira um toque do jogo, que o script le.
//
// `Cells` e a lista de celulas do game_view_panel.hpp: cada uma com `hits` (a, b, action) e `image` (x, y, w, h).

#include "tool/input/touch.hpp"

#include "SpriteUi/Elements/TouchControls.hpp"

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

// O que o dedo aciona. Stick e Cross leem a posicao do dedo dentro da caixa e nao clicam.
enum class Pad : std::uint8_t { None, Stick, Cross };

// Alavanca ou direcional com o dedo em cima agora.
struct PadHold {
  std::string action;
  float x = 0.f, y = 0.f;          // eixos, -1 a 1; y para cima
  float knobX = 0.f, knobY = 0.f;  // bolinha, em fracao do raio (tela: y para baixo)
  std::uint8_t bits = 0;           // direcoes do direcional (SpriteUi PadBits)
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
    for (const Press& p : presses_) if (p.pad == Pad::None) names.push_back(p.action);
    return names;
  }

  // Alavancas e direcionais seguros agora. Chamar depois de held(), que tira os que sumiram da tela.
  template <class Cells>
  [[nodiscard]] std::vector<PadHold> pads(const Cells& cells) const {
    namespace SE = ToolEngine::SpriteUi::Elements;
    std::vector<PadHold> all;
    for (const Press& p : presses_) {
      if (p.pad == Pad::None || p.hit.cell >= cells.size() || p.hit.index >= cells[p.hit.cell].hits.size()) continue;
      const auto& h = cells[p.hit.cell].hits[p.hit.index];
      const ToolEngine::SpriteUi::Rect box{{h.a.x, h.a.y}, {h.b.x - h.a.x, h.b.y - h.a.y}};
      PadHold out{p.action};
      if (p.pad == Pad::Cross) {
        out.bits = SE::PadFromPointer(box, {p.x, p.y});
        out.x = static_cast<float>(((out.bits & SE::PadRight) != 0) - ((out.bits & SE::PadLeft) != 0));
        out.y = static_cast<float>(((out.bits & SE::PadUp) != 0) - ((out.bits & SE::PadDown) != 0));
      } else {
        const SE::StickValue v = SE::StickFromPointer(box, {p.x, p.y});
        const float r = std::max(1.f, 0.5f * std::min(box.size.x, box.size.y));
        out.x = v.axis.x; out.y = v.axis.y; out.knobX = v.knob.x / r; out.knobY = v.knob.y / r;
      }
      all.push_back(std::move(out));
    }
    return all;
  }

  // Indices dos botoes apertados na celula, para o desenho.
  [[nodiscard]] std::vector<int> pressedIn(std::size_t cell) const {
    std::vector<int> all;
    for (const Press& p : presses_) if (p.hit.cell == cell) all.push_back(static_cast<int>(p.hit.index));
    return all;
  }

 private:
  struct Press { std::uint64_t id; HitRef hit; std::string action; Pad pad = Pad::None; float x = 0.f, y = 0.f; };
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
      const auto& target = cells[hit->cell].hits[hit->index];
      presses_.push_back({ev.id, *hit, target.action, target.pad, ev.x, ev.y});
      if (target.pad == Pad::None) out.pressed.push_back(target.action);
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
    for (Press& p : presses_) if (p.id == ev.id) { p.x = ev.x; p.y = ev.y; }
    for (const Touching& t : touches_) if (t.id == ev.id) out.touches.push_back(at(TouchEvent::Kind::Move, ev, cells, t.cell));
  }

  template <class Cells>
  void up(const Event& ev, const Cells& cells, Out& out) {
    if (ev.kind == Event::Kind::Up) {
      for (const Press& p : presses_) {
        if (p.id == ev.id && p.pad == Pad::None && hitAt(cells, ev.x, ev.y) == p.hit) out.clicks.push_back(p.action);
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
