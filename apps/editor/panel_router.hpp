#pragma once

// Roteador de paineis do editor. Decide quem recebe um evento de ponteiro usando a regra da SpriteUI (camada,
// zOrder, ordem de pintura), a mesma do clique. Cada painel SpriteUI registra a sua area no quadro. Um clique que cai
// numa area registrada so vai ao painel que a cobre por cima: menu aberto (Popup) bloqueia as janelas de tras.
//
// Pontos fora de qualquer area registrada ficam com os paineis, que decidem sozinhos.
// Por isso `mayReceive` devolve true quando nada registrado cobre o ponto.

#include "SpriteUi/Input/InputRouter.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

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
using PointerId = std::uint64_t;
inline constexpr PointerId kMousePointer = 0;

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
  void beginFrame() {
    targets_.clear();
    order_ = 0;
  }

  void add(SU::UIHandle handle, Area area, SU::UILayer layer, float zOrder = 0.f) {
    if (!(area.w > 0.f) || !(area.h > 0.f)) return;
    SU::Input::HitTarget target;
    target.handle = handle;
    target.localSize = {area.w, area.h};
    target.localToScreen.tx = area.x;
    target.localToScreen.ty = area.y;
    target.layer = static_cast<std::int32_t>(layer);
    target.zOrder = zOrder;
    target.paintOrder = ++order_;
    targets_.push_back(target);
  }

  // true: o painel `handle` pode receber o ponteiro em (x, y). false: outro painel registrado cobre o ponto.
  [[nodiscard]] bool mayReceive(SU::UIHandle handle, float x, float y) const {
    const SU::UIHandle top = SU::Input::UIEventRouter::TopmostAt(targets_, {x, y});
    return !top.IsValid() || top == handle;
  }

  // Popup (lista/menu): fundo de captura na tela toda + a propria lista, na camada Popup.
  void addPopup(SU::UIHandle owner, Area screen, Area list) {
    add(owner, screen, SU::UILayer::Popup);
    add(owner, list, SU::UILayer::Popup);
  }
  // Modal: captura a tela toda acima de qualquer popup.
  void addModal(SU::UIHandle owner, Area screen) { add(owner, screen, SU::UILayer::Popup, kModalZ); }

  // Camada e fundo de captura mais altos registrados: quem os abriu e o dono do ponteiro enquanto estiverem abertos.
  [[nodiscard]] bool popupOpen() const { return captureOwner().IsValid(); }
  [[nodiscard]] SU::UIHandle captureOwner() const {
    const SU::Input::HitTarget* best = nullptr;
    for (const auto& t : targets_) {
      if (t.layer < static_cast<std::int32_t>(SU::UILayer::Popup)) continue;
      if (!best || t.zOrder > best->zOrder || (t.zOrder == best->zOrder && t.paintOrder > best->paintOrder)) best = &t;
    }
    return best ? best->handle : SU::UIHandle{};
  }
  // Clique fora da lista de um popup: o dono o recebe (para fechar) e o resto nao o ve.
  [[nodiscard]] bool consumesOutsidePopup(SU::UIHandle owner, float x, float y) const {
    return captureOwner() == owner && !onPopupList(owner, x, y);
  }

  // Dono do clique, POR PONTEIRO (mouse = 0, cada dedo = id proprio): do pressionar ao soltar so ele recebe mover/soltar
  // daquele ponteiro (arraste de slider/barra sai da area do painel). Dois ponteiros ao mesmo tempo nao se atrapalham.
  void beginPress(SU::UIHandle owner, PointerId id = kMousePointer) {
    for (auto& p : presses_) if (p.id == id) { p.owner = owner; return; }
    presses_.push_back({id, owner});
  }
  void endPress(PointerId id = kMousePointer) {
    presses_.erase(std::remove_if(presses_.begin(), presses_.end(), [&](const Press& p) { return p.id == id; }), presses_.end());
  }
  [[nodiscard]] SU::UIHandle pressOwner(PointerId id = kMousePointer) const {
    for (const auto& p : presses_) if (p.id == id) return p.owner;
    return SU::UIHandle{};
  }

  // Unica regra de entrega: dono do clique (do mesmo ponteiro) > quem cobre o ponto (camadas) > o painel decide.
  [[nodiscard]] Route route(SU::UIHandle handle, Phase phase, float x, float y, PointerId id = kMousePointer) const {
    const SU::UIHandle owner = pressOwner(id);
    const bool deliver = owner.IsValid() ? owner == handle : mayReceive(handle, x, y);
    if (deliver) return Route::Deliver;
    return phase == Phase::Move ? Route::HoverOff : Route::Skip;
  }

  // true quando um painel SpriteUI registrado cobre o ponto. Nesse caso os outros paineis nao devem receber o clique.
  [[nodiscard]] bool coveredBySui(float x, float y) const {
    return SU::Input::UIEventRouter::TopmostAt(targets_, {x, y}).IsValid();
  }

 private:
  // Ultimo alvo (a lista) do dono do popup: o fundo e o primeiro, a lista vem depois dele.
  [[nodiscard]] bool onPopupList(SU::UIHandle owner, float x, float y) const {
    bool first = true;
    for (const auto& t : targets_) {
      if (t.handle != owner || t.layer < static_cast<std::int32_t>(SU::UILayer::Popup)) continue;
      if (first) { first = false; continue; }   // fundo de captura
      if (x >= t.localToScreen.tx && y >= t.localToScreen.ty && x < t.localToScreen.tx + t.localSize.x && y < t.localToScreen.ty + t.localSize.y) return true;
    }
    return false;
  }

  std::vector<SU::Input::HitTarget> targets_;
  struct Press { PointerId id; SU::UIHandle owner; };
  std::vector<Press> presses_;
  std::uint64_t order_ = 0;
};

}  // namespace editor::panel_router
