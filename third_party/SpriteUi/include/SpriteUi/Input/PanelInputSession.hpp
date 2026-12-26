#pragma once

// Sessao de roteamento entre paineis, popups e modais usando a ordem oficial da SpriteUI (camada,
// zOrder, paintOrder). Cada painel registra sua area no quadro; cliques que caem em areas
// registradas vao apenas para o painel de cima, e popups/modais bloqueiam paineis de tras.
//
// Pontos fora de qualquer area registrada nao tem dono fixo: MayReceive devolve true para que os
// paineis decidam sozinhos.

#include "SpriteUi/Core/DrawOrder.hpp"
#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Input/InputRouter.hpp"

#include <cstdint>
#include <vector>

namespace ToolEngine::SpriteUi::Input {

// Identificador de ponteiro em 64 bits para suportar mouse (0) e dedos sem truncar ids de plataforma.
using PointerId = std::uint64_t;
inline constexpr PointerId kMousePointerId = 0;

// Modais ficam na camada Popup com zOrder maior para bloquear qualquer menu/lista aberta abaixo.
inline constexpr float kModalLayerZ = 1000.0f;

enum class PanelPointerPhase : std::uint8_t { Down, Up, Move, Wheel };

enum class PanelRouteDecision : std::uint8_t {
    Deliver,  // O painel recebe o evento normalmente.
    HoverOff, // Movimento bloqueado por outro painel: apagar hover (ponto fora da tela).
    Skip      // Clique, soltura ou roda bloqueados: ignorar.
};

class PanelInputSession {
public:
    // Limpa os alvos do quadro mantendo as capturas de ponteiro ativas entre quadros.
    void BeginFrame() noexcept;

    // Registra a area de um painel na ordem de pintura do quadro atual.
    void Add(UIHandle handle, Rect area, UILayer layer, float zOrder = 0.0f);

    // Verdadeiro se `handle` pode receber um evento em `point` (nenhum alvo acima o cobre).
    [[nodiscard]] bool MayReceive(UIHandle handle, Vec2 point) const noexcept;

    // Registra um popup (fundo de captura na tela + area da lista) na camada Popup.
    void AddPopup(UIHandle owner, Rect screenArea, Rect listArea);

    // Registra um modal bloqueando a tela acima de qualquer popup.
    void AddModal(UIHandle owner, Rect screenArea, float zOrder = kModalLayerZ);

    [[nodiscard]] bool PopupOpen() const noexcept;
    [[nodiscard]] UIHandle CaptureOwner() const noexcept;

    // Verdadeiro quando `owner` detem a captura de popup e o ponto caiu fora da sua lista.
    [[nodiscard]] bool ConsumesOutsidePopup(UIHandle owner, Vec2 point) const noexcept;

    // Captura de ponteiro por id (do pressionar ao soltar, ex.: arraste de slider fora do painel).
    void BeginPress(UIHandle owner, PointerId id = kMousePointerId);
    void EndPress(PointerId id = kMousePointerId) noexcept;
    [[nodiscard]] UIHandle PressOwner(PointerId id = kMousePointerId) const noexcept;

    // Regra unica de entrega: dono do ponteiro > alvo de cima por camada/zOrder > painel decide.
    [[nodiscard]] PanelRouteDecision Route(
        UIHandle handle,
        PanelPointerPhase phase,
        Vec2 point,
        PointerId id = kMousePointerId) const noexcept;

    // Verdadeiro se qualquer alvo registrado cobre `point`.
    [[nodiscard]] bool CoveredByAny(Vec2 point) const noexcept;

private:
    [[nodiscard]] bool OnPopupList(UIHandle owner, Vec2 point) const noexcept;

    struct ActivePress {
        PointerId id = kMousePointerId;
        UIHandle owner{};
    };

    std::vector<HitTarget> targets_;
    std::vector<ActivePress> presses_;
    std::uint64_t order_ = 0;
};

} // namespace ToolEngine::SpriteUi::Input
