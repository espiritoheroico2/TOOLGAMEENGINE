#pragma once

// Unificacao do roteamento de ponteiro na SpriteUi (Etapa 2):
// Consolida posse de clique por camada (PressOwner), captura segura de arraste mesmo fora da
// janela (PointerCapture) e histerese para distinguir clique de arraste/resize.

#include "SpriteUi/Core/Handle.hpp"
#include "SpriteUi/Core/Math.hpp"
#include "SpriteUi/Input/InputRouter.hpp"

#include <cmath>
#include <cstdint>

namespace ToolEngine::SpriteUi::Input {

enum class LayerPhase : std::uint8_t { Down, Up, Move, Wheel };

// Arbitro de camadas entre UI superior (paineis/popups) e conteudo abaixo (viewport 3D/canvas).
class LayerPressArbitrator {
public:
    [[nodiscard]] bool LowerLayerMaySee(LayerPhase phase, int button, bool upperUiOwns) noexcept {
        const int b = (button < 0 || button >= kSlots) ? 0 : button;
        switch (phase) {
        case LayerPhase::Down:
            owned_[b] = upperUiOwns;
            lowerHeld_[b] = !upperUiOwns;
            return !upperUiOwns;
        case LayerPhase::Up: {
            const bool mine = lowerHeld_[b];
            owned_[b] = lowerHeld_[b] = false;
            return mine;
        }
        case LayerPhase::Move:
            if (AnyOwned()) return false;
            if (AnyLowerHeld()) return true;
            return !upperUiOwns;
        case LayerPhase::Wheel:
            return !upperUiOwns;
        }
        return true;
    }

    void Reset() noexcept {
        for (int i = 0; i < kSlots; ++i) owned_[i] = lowerHeld_[i] = false;
    }

private:
    static constexpr int kSlots = 6;
    [[nodiscard]] bool AnyOwned() const noexcept {
        for (bool v : owned_) if (v) return true;
        return false;
    }
    [[nodiscard]] bool AnyLowerHeld() const noexcept {
        for (bool v : lowerHeld_) if (v) return true;
        return false;
    }
    bool owned_[kSlots]{};
    bool lowerHeld_[kSlots]{};
};

// Sessao unificada de ponteiro: guarda captura, histerese de arraste (4 px) e perda de foco/soltura.
class PointerSession {
public:
    float dragThresholdPx = 4.0f;

    void BeginPress(UIHandle target, Vec2 logicalPos) noexcept {
        captured_ = target;
        pressPos_ = logicalPos;
        dragging_ = false;
    }

    [[nodiscard]] bool UpdateMove(Vec2 logicalPos, bool primaryHeld) noexcept {
        if (!captured_.IsValid()) return false;
        if (!primaryHeld) {
            ResetCapture();
            return true; // captura perdida fora da janela: host deve finalizar controle com Up
        }
        if (!dragging_ && IsFinite(logicalPos) && IsFinite(pressPos_)) {
            const float dx = logicalPos.x - pressPos_.x;
            const float dy = logicalPos.y - pressPos_.y;
            if (dx * dx + dy * dy >= dragThresholdPx * dragThresholdPx) {
                dragging_ = true;
            }
        }
        return false;
    }

    [[nodiscard]] UIHandle EndPress() noexcept {
        const UIHandle prev = captured_;
        ResetCapture();
        return prev;
    }

    void ResetCapture() noexcept {
        captured_ = InvalidUIHandle;
        dragging_ = false;
    }

    [[nodiscard]] bool IsCaptured() const noexcept { return captured_.IsValid(); }
    [[nodiscard]] bool IsDragging() const noexcept { return dragging_; }
    [[nodiscard]] UIHandle CapturedTarget() const noexcept { return captured_; }

private:
    UIHandle captured_{};
    Vec2 pressPos_{};
    bool dragging_ = false;
};

} // namespace ToolEngine::SpriteUi::Input
