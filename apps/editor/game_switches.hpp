#pragma once
// Partes do jogo que o console desliga no Play para medir quanto cada uma custa. O Stop devolve tudo.
#include <string>
#include <vector>

namespace editor {

struct GameSwitches {
  bool physics = true, ragdoll = true, scripts = true, audio = true, particles = true, detail = true;
};

// Tecla ou botao do mouse apertado pelo console, ate `until` segundos de jogo.
struct HeldInput {
  bool mouse = false;
  int code = 0;
  double until = 0.0;
};

struct GameTest {
  GameSwitches on;
  std::vector<HeldInput> held;
  float mouseDx = 0.f, mouseDy = 0.f;   // entregue uma vez, no proximo quadro
};

}  // namespace editor
