// ToolEngine Editor - escala do texto da lista da Hierarchy (o slider da barra do topo).
// Funcoes puras, sem SpriteUI: a janela usa a escala para altura da linha e tamanho da fonte; o selftest valida a faixa
// e a conversao entre a posicao do slider (0..1) e a escala.
#pragma once
#include <algorithm>

namespace editor::hierarchy_text_scale {

inline constexpr float kMin = 0.8f;      // 80% do tamanho padrao da lista
inline constexpr float kMax = 2.0f;      // 200% do tamanho padrao
inline constexpr float kDefault = 1.0f;  // tamanho padrao (Q-198: linha 28 px, fonte 12 px; ver ui_type em ui_style.hpp)

// Limita a escala a faixa [kMin, kMax].
inline float clampScale(float s) { return std::clamp(s, kMin, kMax); }

// Posicao do slider (0 = esquerda, 1 = direita) correspondente a uma escala.
inline float sliderPos(float s) { return (clampScale(s) - kMin) / (kMax - kMin); }

// Escala correspondente a uma posicao do slider; posicoes fora de 0..1 sao limitadas.
inline float scaleFromSlider(float t) { return clampScale(kMin + std::clamp(t, 0.f, 1.f) * (kMax - kMin)); }

} // namespace editor::hierarchy_text_scale
