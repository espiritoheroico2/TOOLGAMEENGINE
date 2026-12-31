// fx.hpp - Formatacao do texto de UI do jogo ("{variavel}"). As particulas (biblioteca engine/particles) ficam em
// fx_particles.hpp; o desenho delas e da UI do jogo esta em view_overlays.hpp (SpriteUI). O sistema antigo de particulas
// (ParticleComp + Editor::updateParticles) foi removido: cenas antigas sao convertidas ao abrir (components.hpp).
#pragma once
#include "editor_state.hpp"

#include <cstdio>
#include <string>
#include <utility>

namespace editor {

// Verdadeiro enquanto algum script da cena ainda nao rodou o ON_START, que e quem costuma criar as variaveis.
inline bool scriptsStarting(Editor& ed) {
  const auto& w = std::as_const(ed.scene.world());
  for (const auto& in : ed.scriptHost.instances()) {
    tool::Entity e; e.index = in->entity; e.generation = in->gen;
    if (!in->started && !in->failed && w.alive(e) && !w.has<Inactive>(e)) return true;
  }
  return false;
}

// "{nome}" no texto vira o valor da variavel do jogo (ed.vars); suporta varias por texto.
// Nome sem variavel mostra 0 e, durante o Play, avisa uma vez por texto (TOOL-W171): um erro de digitacao parecia placar zerado.
inline std::string uiFormat(Editor& ed, const char* text) {
  std::string out, src = text;
  for (size_t i = 0; i < src.size();) {
    if (src[i] == '{') { const size_t e = src.find('}', i); if (e != std::string::npos && e - i < 40) {
      const auto it = ed.vars.find(src.substr(i + 1, e - i - 1)); char buf[32];
      if (it == ed.vars.end() && ed.playing && !scriptsStarting(ed)) ed.scriptHost.warn(nullptr, "TOOL-W171", "Canvas: \"" + src + "\" usa a variavel '" + src.substr(i + 1, e - i - 1) + "', que nao existe neste jogo. Crie-a no Narrative ou com self.game.set");
      std::snprintf(buf, sizeof buf, "%g", static_cast<double>(it == ed.vars.end() ? 0.f : it->second)); out += buf; i = e + 1; continue; } }
    out += src[i++];
  }
  return out;
}

} // namespace editor
