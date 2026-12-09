#pragma once

// Mistura de cores em OKLab. Interpolar em OKLab evita o "meio sujo" e a mudanca de brilho que a mistura
// linear de RGB causa entre cores distantes.
//
// Entrada e saida: Vec4 RGBA linear (sRGB linear, sem curva gamma). t e clampado em [0,1].
// Qualquer valor nao finito (cor ou t) devolve {0,0,0,0}, como ApplyOpacityPremultiplied.
// Se um dos lados tem alfa 0, o matiz do outro lado e mantido (nao escurece ao sair do transparente).
// Sem estado global; seguro entre threads.

#include "SpriteUi/Core/Math.hpp"

namespace ToolEngine::SpriteUi {

// Cores com alfa premultiplicado (formato de tintPremultipliedLinear). Saida premultiplicada.
[[nodiscard]] Vec4 MixOklabPremultiplied(Vec4 a, Vec4 b, float t) noexcept;

// Cores com alfa reto (rgb independente do alfa, como em StylePalette). Saida com alfa reto.
[[nodiscard]] Vec4 MixOklabStraight(Vec4 a, Vec4 b, float t) noexcept;

} // namespace ToolEngine::SpriteUi
