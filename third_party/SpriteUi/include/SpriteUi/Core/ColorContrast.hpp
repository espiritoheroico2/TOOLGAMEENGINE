#pragma once

// Contraste WCAG 2.x entre cores, para escolher texto legivel sobre um fundo.
//
// Entrada: Vec4 RGBA em sRGB reto (como ToolbarStyle), nunca linear. O alfa e ignorado: quem tem
// transparencia compoe com o fundo antes de chamar. So cabecalho, sem estado global.

#include "SpriteUi/Core/Math.hpp"

#include <algorithm>
#include <cmath>

namespace ToolEngine::SpriteUi {

// Luminancia relativa (0 = preto, 1 = branco).
[[nodiscard]] inline float RelativeLuminance(Vec4 srgb) noexcept {
    auto lin = [](float v) { return v <= 0.03928f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * lin(srgb.x) + 0.7152f * lin(srgb.y) + 0.0722f * lin(srgb.z);
}

// Razao de contraste, de 1 (iguais) a 21 (preto e branco). A ordem dos dois nao importa.
[[nodiscard]] inline float ContrastRatio(Vec4 a, Vec4 b) noexcept {
    const float la = RelativeLuminance(a);
    const float lb = RelativeLuminance(b);
    return (std::max(la, lb) + 0.05f) / (std::min(la, lb) + 0.05f);
}

// Puxa fg para toward em ate 12 passos de 25% ate o contraste com bg chegar a minRatio.
// Devolve fg sem mudanca se ja cumpre; quando muda, o alfa sai 1.
[[nodiscard]] inline Vec4 EnsureContrast(Vec4 fg, Vec4 bg, Vec4 toward, float minRatio) noexcept {
    for (int i = 0; i < 12 && ContrastRatio(fg, bg) < minRatio; ++i) {
        fg = {fg.x + (toward.x - fg.x) * 0.25f, fg.y + (toward.y - fg.y) * 0.25f, fg.z + (toward.z - fg.z) * 0.25f, 1.0f};
    }
    return fg;
}

} // namespace ToolEngine::SpriteUi
