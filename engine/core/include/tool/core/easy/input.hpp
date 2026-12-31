// ToolEngine - sintaxe facil: teclas, acoes, mouse e toque. Entra por tool/core/easy.hpp.
#pragma once
#include "tool/core/easy/base.hpp"

namespace tool {
inline bool key(const char* name) { return detail::now->keyDown(detail::now->host, name); }
inline bool held(const char* action) { return obj("").input.down(action); }
inline bool pressed(const char* action) { return obj("").input.pressed(action); }
inline bool released(const char* action) { return obj("").input.released(action); }
inline float axis(const char* action) { return obj("").input.axis(action); }
inline float clampAxis(float v) { return v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v; }
inline float moveX() { return clampAxis(axis("moveX") + (key("Right") ? 1.0f : 0.0f) - (key("Left") ? 1.0f : 0.0f)); }
inline float moveY() { return clampAxis(axis("moveY") + (key("Up") ? 1.0f : 0.0f) - (key("Down") ? 1.0f : 0.0f)); }

inline float mouseX() { return detail::now->mouseDx; }   // quanto o mouse andou neste quadro
inline float mouseY() { return detail::now->mouseDy; }   // para baixo e positivo
// Tocou ou clicou no jogo neste quadro, fora dos botoes do Canvas: if (auto t = tapped()) ... t.x, t.y (0 a 1).
inline void lockMouse(bool on = true) {   // jogo em primeira pessoa: chame no ON_START
  if (detail::now->apiVersion >= 14u) detail::now->lockMouse(detail::now->host, on);
}
inline auto tapped() {
  const Object any = obj("");
  for (int i = 0; auto t = any.input.touch(i); ++i) if (t.pressed) return t;
  return decltype(any.input.touch()){};
}
}  // namespace tool
