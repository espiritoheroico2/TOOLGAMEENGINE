#pragma once

// Gesto da tecla Alt sobre a Scene. Apertar ja solta a visao (a camera segue o mouse); soltar decide o que foi:
//   toque (rapido, mouse quase parado, sem outra tecla): fica no modo livre;
//   segurar: o mouse volta ao normal e a camera fica onde esta.
// Sem SDL e sem Editor: quem chama informa o tempo, o movimento e o que mais foi usado.

#include <cmath>

namespace editor::alt_gesture {

inline constexpr double kTapSeconds = 0.2;   // mais que isto e segurar
inline constexpr float kTapPixels = 6.f;     // soma do movimento do mouse que ainda conta como parado

// Entrar exige o mouse sobre a Scene; sair, nao: no modo livre o mouse esta preso e pode ter ficado fora dela.
inline bool canPress(bool hovered, bool flying) { return hovered || flying; }

enum class Result { None, KeepFlying, StopLooking };

class Gesture {
 public:
  [[nodiscard]] bool active() const { return active_; }

  void press(double now) { active_ = true; used_ = false; start_ = now; moved_ = 0.f; }

  // Um quadro com o gesto em curso. held: Alt ainda apertado; focused: a janela tem o teclado; used: outra tecla ou
  // botao entrou no meio (Alt+Tab, Alt+clique, WASD): deixa de ser toque.
  Result frame(double now, float dx, float dy, bool used, bool held, bool focused) {
    if (!active_) return Result::None;
    moved_ += std::fabs(dx) + std::fabs(dy);
    used_ = used_ || used;
    if (held && focused) return Result::None;
    active_ = false;
    const bool tap = focused && !used_ && now - start_ < kTapSeconds && moved_ < kTapPixels;
    return tap ? Result::KeepFlying : Result::StopLooking;
  }

  // Quem chama saiu do modo livre por outro caminho (Esc, gizmo da camera, Play): esquece o gesto.
  void cancel() { active_ = false; }

 private:
  bool active_ = false, used_ = false;
  double start_ = 0.0;
  float moved_ = 0.f;
};

}  // namespace editor::alt_gesture
