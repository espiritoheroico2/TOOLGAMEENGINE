#pragma once

// Guarda contra perda de BUTTON_UP quando a janela perde foco (evita arraste preso).
// Nao depende de SDL/plataforma: recebe apenas estados booleanos do host.

namespace ToolEngine::SpriteUi::Elements {

struct PointerGuardState {
    bool leftHeld = false;
};

inline void ObserveLeftButton(PointerGuardState& state, bool down) noexcept {
    state.leftHeld = down;
}

// Retorna true se o botao esquerdo estava marcado como pressionado, mas o host nao o segura mais e nenhum UP esta na fila.
[[nodiscard]] inline bool ReleaseMissed(PointerGuardState& state, bool hostLeftHeld,
                                        bool scriptActive, bool upQueued) noexcept {
    if (!state.leftHeld || hostLeftHeld || scriptActive || upQueued) return false;
    state.leftHeld = false;
    return true;
}

} // namespace ToolEngine::SpriteUi::Elements
