// ToolEngine - sintaxe facil: Canvas, particulas e som. Entra por tool/core/easy.hpp.
#pragma once
#include "tool/core/easy/base.hpp"

namespace tool {
inline void show(const char* canvas, bool on = true) { detail::now->setCanvasVisible(detail::now->host, canvas, on); }
inline void hide(const char* canvas) { show(canvas, false); }
inline void text(const char* canvas, const char* element, const char* value) {
  if (detail::v13()) detail::now->setCanvasText(detail::now->host, canvas, element, value);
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
