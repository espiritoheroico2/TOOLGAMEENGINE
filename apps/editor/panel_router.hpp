#pragma once

// Roteador de paineis do editor. Decide quem recebe um evento de ponteiro usando a regra da SpriteUI (camada,
// zOrder, ordem de pintura), a mesma do clique. Cada painel SpriteUI registra a sua area no quadro. Um clique que cai
// numa area registrada so vai ao painel que a cobre por cima: menu aberto (Popup) bloqueia as janelas de tras.
//
// Pontos fora de qualquer area registrada ficam com os paineis, que decidem sozinhos.
// Por isso `mayReceive` devolve true quando nada registrado cobre o ponto.

#include "SpriteUi/Input/PanelInputSession.hpp"

#include <cstdint>

namespace editor::panel_router {

namespace SU = ToolEngine::SpriteUi;

// Identificadores fixos dos paineis que participam do roteamento.
inline constexpr SU::UIHandle kMenuBarHandle{0xE0000001u, 1u};
inline constexpr SU::UIHandle kSettingsHandle{0xE0000002u, 1u};
inline constexpr SU::UIHandle kScenesHandle{0xE0000003u, 1u};
inline constexpr SU::UIHandle kAssetsHandle{0xE0000004u, 1u};
inline constexpr SU::UIHandle kCodingHandle{0xE0000005u, 1u};
inline constexpr SU::UIHandle kNarrativeHandle{0xE0000006u, 1u};
inline constexpr SU::UIHandle kShaderGraphHandle{0xE0000007u, 1u};   // Shader Graph (janela SpriteUI)
inline constexpr SU::UIHandle kFluidHandle{0xE0000008u, 1u};        // Fluid Mechanics (janela SpriteUI)
inline constexpr SU::UIHandle kSssCurveHandle{0xE0000009u, 1u};     // Subsurface Prismatic: curvas (janela SpriteUI)
inline constexpr SU::UIHandle kAnimGraphHandle{0xE000000Du, 1u};    // Animator Graph (janela SpriteUI)
inline constexpr SU::UIHandle kMcpServerHandle{0xE000000Eu, 1u};    // MCP Server (janela SpriteUI)
inline constexpr SU::UIHandle kHierarchyHandle{0xE000000Au, 1u};    // Hierarchy (janela SpriteUI + menus flutuantes)
inline constexpr SU::UIHandle kInspectorHandle{0xE000000Bu, 1u};    // Inspector (janela + listas/seletor de cor)
inline constexpr SU::UIHandle kModalHandle{0xE000000Cu, 1u};        // popup modal (confirmar, nova cena...)

// Modal fica acima de qualquer popup: mesma camada Popup, zOrder maior.
inline constexpr float kModalZ = 1000.f;

// Id de ponteiro: mouse = 0; dedo SDL = fingerID + 1 (o chamador converte). Captura, dono do clique e hover valem por id.
using PointerId = SU::Input::PointerId;
inline constexpr PointerId kMousePointer = SU::Input::kMousePointerId;

// Fase do evento de ponteiro e o que fazer com ele num painel (Q-208).
enum class Phase { Down, Up, Move, Wheel };
enum class Route {
  Deliver,   // o painel recebe o evento
  HoverOff,  // movimento: o painel nao recebe, mas precisa apagar o hover (recebe um ponto fora da tela)
  Skip       // clique/soltar/roda: o painel nao recebe nada
};

struct Area {
  float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
};

class PanelRouter {
 public:
  // Limpa o quadro. Registrar na ordem de pintura: quem e registrado depois fica por cima dentro da mesma camada.
  void beginFrame() { session_.BeginFrame(); }

  void add(SU::UIHandle handle, Area area, SU::UILayer layer, float zOrder = 0.f) {
    session_.Add(handle, {{area.x, area.y}, {area.w, area.h}}, layer, zOrder);
  }

  // true: o painel `handle` pode receber o ponteiro em (x, y). false: outro painel registrado cobre o ponto.
  [[nodiscard]] bool mayReceive(SU::UIHandle handle, float x, float y) const {
    return session_.MayReceive(handle, {x, y});
  }

  // Popup (lista/menu): fundo de captura na tela toda + a propria lista, na camada Popup.
  void addPopup(SU::UIHandle owner, Area screen, Area list) {
    session_.AddPopup(owner, {{screen.x, screen.y}, {screen.w, screen.h}}, {{list.x, list.y}, {list.w, list.h}});
  }
  // Modal: captura a tela toda acima de qualquer popup.
  void addModal(SU::UIHandle owner, Area screen) {
    session_.AddModal(owner, {{screen.x, screen.y}, {screen.w, screen.h}}, kModalZ);
  }

  // Camada e fundo de captura mais altos registrados: quem os abriu e o dono do ponteiro enquanto estiverem abertos.
  [[nodiscard]] bool popupOpen() const { return session_.PopupOpen(); }
  [[nodiscard]] SU::UIHandle captureOwner() const { return session_.CaptureOwner(); }
  // Clique fora da lista de um popup: o dono o recebe (para fechar) e o resto nao o ve.
  [[nodiscard]] bool consumesOutsidePopup(SU::UIHandle owner, float x, float y) const {
    return session_.ConsumesOutsidePopup(owner, {x, y});
  }

  // Dono do clique, POR PONTEIRO (mouse = 0, cada dedo = id proprio).
  void beginPress(SU::UIHandle owner, PointerId id = kMousePointer) { session_.BeginPress(owner, id); }
  void endPress(PointerId id = kMousePointer) { session_.EndPress(id); }
  [[nodiscard]] SU::UIHandle pressOwner(PointerId id = kMousePointer) const { return session_.PressOwner(id); }

  // Unica regra de entrega: dono do clique (do mesmo ponteiro) > quem cobre o ponto (camadas) > o painel decide.
  [[nodiscard]] Route route(SU::UIHandle handle, Phase phase, float x, float y, PointerId id = kMousePointer) const {
    const auto d = session_.Route(handle, toSessionPhase(phase), {x, y}, id);
    if (d == SU::Input::PanelRouteDecision::Deliver) return Route::Deliver;
    return d == SU::Input::PanelRouteDecision::HoverOff ? Route::HoverOff : Route::Skip;
  }

  // true quando um painel SpriteUI registrado cobre o ponto. Nesse caso os outros paineis nao devem receber o clique.
  [[nodiscard]] bool coveredBySui(float x, float y) const { return session_.CoveredByAny({x, y}); }

 private:
  static constexpr SU::Input::PanelPointerPhase toSessionPhase(Phase p) noexcept {
    switch (p) {
      case Phase::Down: return SU::Input::PanelPointerPhase::Down;
      case Phase::Up: return SU::Input::PanelPointerPhase::Up;
      case Phase::Move: return SU::Input::PanelPointerPhase::Move;
      case Phase::Wheel: return SU::Input::PanelPointerPhase::Wheel;
    }
    return SU::Input::PanelPointerPhase::Move;
  }

  SU::Input::PanelInputSession session_;
};

}  // namespace editor::panel_router
