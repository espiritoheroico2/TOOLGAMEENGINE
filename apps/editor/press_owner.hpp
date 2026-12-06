#pragma once

// Dono do clique. Regra unica: a camada de cima sob o ponteiro e dona do clique inteiro (pressao, arraste e soltura).
// A vista Scene/Game (camada de baixo) so ve o evento se o clique nao foi de uma camada de cima. "Camada de cima" e
// qualquer painel que consumiu a pressao OU um popup (menu, lista suspensa, menu de contexto, seletor de cor) que
// estava aberto quando a pressao chegou: o clique que so FECHA o popup tambem e dele, e nao atravessa.
// Sem SDL: quem chama traduz o evento em Phase/botao e diz se a UI de cima o tomou (`uiOwns`).

namespace editor::press_owner {

enum class Phase { Down, Up, Move, Wheel };

class PressOwner {
 public:
  // true: a camada de baixo (vista) pode receber o evento. `button` 1..3 (esquerdo, meio, direito); 0 = sem botao.
  [[nodiscard]] bool lowerMaySee(Phase phase, int button, bool uiOwns) {
    const int b = slot(button);
    switch (phase) {
      case Phase::Down:
        owned_[b] = uiOwns;
        viewHeld_[b] = !uiOwns;
        return !uiOwns;
      case Phase::Up: {
        const bool mine = viewHeld_[b];   // a vista que recebeu a pressao sempre recebe a soltura (gizmo nao fica preso)
        owned_[b] = viewHeld_[b] = false;
        return mine;
      }
      case Phase::Move:
        if (anyOwned()) return false;     // arraste de um clique que e da UI de cima
        if (anyViewHeld()) return true;   // arraste da vista passando por cima de um painel
        return !uiOwns;
      case Phase::Wheel:
        return !uiOwns;
    }
    return true;
  }

  // Janela perdeu o foco / soltura perdida: esquece os donos.
  void reset() { for (int i = 0; i < kSlots; ++i) owned_[i] = viewHeld_[i] = false; }

 private:
  static constexpr int kSlots = 6;
  static int slot(int button) { return button < 0 || button >= kSlots ? 0 : button; }
  [[nodiscard]] bool anyOwned() const { for (bool o : owned_) if (o) return true; return false; }
  [[nodiscard]] bool anyViewHeld() const { for (bool o : viewHeld_) if (o) return true; return false; }

  bool owned_[kSlots] = {};
  bool viewHeld_[kSlots] = {};
};

}  // namespace editor::press_owner
