// ToolEngine - sintaxe facil: Canvas, particulas e som. Entra por tool/core/easy.hpp.
#pragma once
#include "tool/core/easy/base.hpp"

namespace tool {
inline void show(const char* canvas, bool on = true) { detail::now->setCanvasVisible(detail::now->host, canvas, on); }
inline void hide(const char* canvas) { show(canvas, false); }
inline void text(const char* canvas, const char* element, const char* value) {
  if (detail::v13()) detail::now->setCanvasText(detail::now->host, canvas, element, value);
}

// Reticula do Canvas. setReticle troca a mira pelo nome da lista ("" esconde); reticleShot abre a mira a cada tiro;
// aimReticle(true) fecha a mira enquanto o jogador aponta (a luneta da camera ja faz isso sozinha).
inline void setReticle(const char* canvas, const char* element, const char* name) { text(canvas, element, name); }
inline void reticleShot(const char* canvas, const char* element) {
  if (detail::now->apiVersion >= 16u) detail::now->reticleCommand(detail::now->host, canvas, element, 0, 0.0f);
}
inline void aimReticle(const char* canvas, const char* element, bool on) {
  if (detail::now->apiVersion >= 16u) detail::now->reticleCommand(detail::now->host, canvas, element, 1, on ? 1.0f : 0.0f);
}

inline void particles(const char* object, bool on = true) { detail::now->setParticlesPlaying(detail::now->host, object, on); }

// play("wall") = Assets/Sounds/wall.wav. Com barra ou ponto, vale o que foi escrito.
inline void play(const char* sound) {
  char path[128];
  const int n = snprintf(path, sizeof path, "%s%s%s", strncmp(sound, "Assets/", 7) == 0 ? "" : "Assets/Sounds/",
                         sound, strchr(sound, '.') ? "" : ".wav");
  if (n > 0 && n < static_cast<int>(sizeof path)) detail::now->setSoundPlaying(detail::now->host, path, true);
  else detail::now->logError(detail::now->host, "play: nome de som longo demais");
}

}  // namespace tool
