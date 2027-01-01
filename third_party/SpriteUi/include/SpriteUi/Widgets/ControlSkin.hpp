#pragma once

// Estilos prontos para botoes, paineis e barras (ControlSkin). Cada estilo e uma receita de formas em cima de UMA cor
// de destaque: trocar a cor muda o tema, trocar o estilo muda a cara. Desenha na ShapeList; nao guarda estado.
//
//   const SkinText t = DrawControlSkin(list, ControlSkin::Neon, rect, {.accent = PackRgba(0, 220, 255)});
//   list.TextAligned(centro + t.offset, "Jogar", 18, t.color, 0.5f, 0.5f, largura, 0);

#include "SpriteUi/Rendering/ShapeList.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace ToolEngine::SpriteUi::Widgets {

// A ordem vai para arquivos salvos: estilo novo entra no fim.
enum class ControlSkin : std::uint8_t { Modern, Flat, Outline, Glass, Retro, Pixel, Neon, Glow, Binary, Cartoon, Metal, Count };

inline constexpr std::array<const char*, static_cast<std::size_t>(ControlSkin::Count)> kControlSkinNames = {
    "Modern", "Flat", "Outline", "Glass", "Retro", "Pixel", "Neon", "Glow", "Binary", "Cartoon", "Metal"};

enum class SkinState : std::uint8_t { Normal, Hover, Pressed, Disabled };

struct SkinInput {
    Rendering::ShapeColor accent = Rendering::PackRgba(64, 128, 240);
    float radius = 8.0f;     // cantos dos estilos arredondados, em pixels
    float scale = 1.0f;      // 1 = tamanho de projeto; espessuras e brilho acompanham
    SkinState state = SkinState::Normal;
    float time = 0.0f;       // segundos; so o Binary usa (os digitos trocam). 0 = parado
};

struct SkinText {
    Rendering::ShapeColor color = 0xFFFFFFFFu;
    Vec2 offset{};           // o texto desce junto quando o botao afunda
};

namespace SkinDetail {

using Rendering::PackRgba;
using Rendering::ShapeColor;
using Rendering::ShapeList;

[[nodiscard]] constexpr int Channel(ShapeColor c, int i) noexcept { return static_cast<int>((c >> (8 * i)) & 0xFFu); }

// Mistura a cor com branco (t > 0) ou preto (t < 0), sem mexer no alfa.
[[nodiscard]] inline ShapeColor Shade(ShapeColor c, float t) noexcept {
    const float k = std::clamp(std::fabs(t), 0.0f, 1.0f), to = t > 0.0f ? 255.0f : 0.0f;
    const auto mix = [&](int i) { return static_cast<std::uint8_t>(static_cast<float>(Channel(c, i)) * (1.0f - k) + to * k + 0.5f); };
    return PackRgba(mix(0), mix(1), mix(2), static_cast<std::uint8_t>(Channel(c, 3)));
}

[[nodiscard]] inline ShapeColor Alpha(ShapeColor c, float a) noexcept {
    const float v = static_cast<float>(Channel(c, 3)) * std::clamp(a, 0.0f, 1.0f);
    return (c & 0x00FFFFFFu) | (static_cast<ShapeColor>(v + 0.5f) << 24);
}

// Preto ou branco, o que der mais contraste sobre a cor.
[[nodiscard]] inline ShapeColor InkOn(ShapeColor c) noexcept {
    const float y = 0.299f * static_cast<float>(Channel(c, 0)) + 0.587f * static_cast<float>(Channel(c, 1)) + 0.114f * static_cast<float>(Channel(c, 2));
    return y > 150.0f ? PackRgba(16, 18, 22) : PackRgba(248, 249, 252);
}

struct Pen {
    ShapeList& out;
    Vec2 a, b;               // cantos do controle
    SkinInput in;
    ShapeColor accent;       // ja com hover e pressionado aplicados
    bool down;

    void Fill(ShapeColor c, float r) { out.RectFilled(a, b, c, r); }
    void Halo(int layers, float step, float strength) {   // brilho: caixas maiores e mais fracas por tras
        for (int i = layers; i > 0; --i) {
            const float g = step * static_cast<float>(i) * in.scale;
            out.RectFilled({a.x - g, a.y - g}, {b.x + g, b.y + g}, Alpha(accent, strength / static_cast<float>(i)), in.radius * in.scale + g);
        }
    }
};

inline SkinText DrawModern(Pen& p) {
    const float s = p.in.scale, r = p.in.radius * s;
    if (!p.down) p.out.RectFilled({p.a.x, p.a.y + 2.0f * s}, {p.b.x, p.b.y + 2.0f * s}, PackRgba(0, 0, 0, 70), r);
    p.Fill(p.accent, r);
    p.out.RectFilled({p.a.x + r, p.a.y + s}, {p.b.x - r, p.a.y + 2.0f * s}, PackRgba(255, 255, 255, 60));
    return {InkOn(p.accent), {0.0f, p.down ? s : 0.0f}};
}

inline SkinText DrawOutline(Pen& p) {
    const float base = p.in.state == SkinState::Hover ? 0.18f : p.down ? 0.30f : 0.04f;
    p.out.Panel(p.a, p.b, p.in.radius * p.in.scale, Alpha(p.accent, base), p.accent, 2.0f * p.in.scale);
    return {p.accent, {}};
}

inline SkinText DrawGlass(Pen& p) {
    const float s = p.in.scale, r = p.in.radius * s, mid = (p.a.y + p.b.y) * 0.5f;
    p.out.Panel(p.a, p.b, r, Alpha(p.accent, p.down ? 0.45f : 0.28f), PackRgba(255, 255, 255, 110), s);
    p.out.RectFilledTop({p.a.x + s, p.a.y + s}, {p.b.x - s, mid}, PackRgba(255, 255, 255, 38), std::max(0.0f, r - s));
    return {PackRgba(255, 255, 255), {}};
}

inline SkinText DrawRetro(Pen& p) {
    const float w = 2.0f * p.in.scale;
    const ShapeColor light = Shade(p.accent, 0.55f), dark = Shade(p.accent, -0.55f);
    p.Fill(p.accent, 0.0f);
    const ShapeColor top = p.down ? dark : light, low = p.down ? light : dark;
    p.out.RectFilled(p.a, {p.b.x, p.a.y + w}, top);
    p.out.RectFilled(p.a, {p.a.x + w, p.b.y}, top);
    p.out.RectFilled({p.a.x, p.b.y - w}, p.b, low);
    p.out.RectFilled({p.b.x - w, p.a.y}, p.b, low);
    return {InkOn(p.accent), {p.down ? p.in.scale : 0.0f, p.down ? p.in.scale : 0.0f}};
}

// Cantos em degrau: dois retangulos cruzados formam a silhueta, sem nenhuma curva.
inline SkinText DrawPixel(Pen& p) {
    const float u = std::max(1.0f, std::floor(3.0f * p.in.scale));
    const auto cross = [&](float inset, ShapeColor c) {
        p.out.RectFilled({p.a.x + inset + u, p.a.y + inset}, {p.b.x - inset - u, p.b.y - inset}, c);
        p.out.RectFilled({p.a.x + inset, p.a.y + inset + u}, {p.b.x - inset, p.b.y - inset - u}, c);
    };
    cross(0.0f, PackRgba(14, 14, 20));
    cross(u, p.accent);
    p.out.RectFilled({p.a.x + 2.0f * u, p.a.y + u}, {p.b.x - 2.0f * u, p.a.y + 2.0f * u}, Shade(p.accent, p.down ? -0.3f : 0.5f));
    p.out.RectFilled({p.a.x + 2.0f * u, p.b.y - 2.0f * u}, {p.b.x - 2.0f * u, p.b.y - u}, Shade(p.accent, p.down ? 0.3f : -0.35f));
    return {InkOn(p.accent), {0.0f, p.down ? u : 0.0f}};
}

inline SkinText DrawNeon(Pen& p) {
    const float s = p.in.scale;
    p.Halo(4, 3.0f, p.in.state == SkinState::Hover ? 0.42f : 0.28f);
    p.out.Panel(p.a, p.b, p.in.radius * s, p.down ? Shade(p.accent, -0.55f) : PackRgba(10, 11, 20, 235), p.accent, 2.0f * s);
    return {Shade(p.accent, 0.45f), {}};
}

inline SkinText DrawGlow(Pen& p) {
    p.Halo(6, 4.0f, p.down ? 0.55f : 0.34f);
    p.Fill(p.accent, p.in.radius * p.in.scale);
    return {InkOn(p.accent), {}};
}

// Fundo escuro com fileiras de 0 e 1. O sorteio sai da posicao e do tempo: nao guarda estado e se repete igual.
inline SkinText DrawBinary(Pen& p) {
    const float s = p.in.scale, size = 11.0f * s, cell = 9.0f * s, w = p.b.x - p.a.x;
    p.out.Panel(p.a, p.b, 2.0f * s, Shade(p.accent, -0.88f), p.accent, s);
    const int cols = std::clamp(static_cast<int>(w / cell), 0, 96), rows = std::clamp(static_cast<int>((p.b.y - p.a.y) / (size + s)), 0, 24);
    const auto tick = static_cast<std::uint32_t>(std::max(0.0f, p.in.time) * 4.0f);
    p.out.PushClip(p.a, p.b);
    for (int r = 0; r < rows; ++r) {
        std::string line;
        std::uint32_t h = 2166136261u ^ (static_cast<std::uint32_t>(r) * 16777619u) ^ ((tick + static_cast<std::uint32_t>(r)) / 3u * 2654435761u);
        for (int c = 0; c < cols; ++c) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; line += (h & 8u) ? '1' : '0'; }
        p.out.Text({p.a.x + 3.0f * s, p.a.y + s + static_cast<float>(r) * (size + s)}, line, size, Alpha(p.accent, p.in.state == SkinState::Hover ? 0.42f : 0.24f));
    }
    p.out.PopClip();
    if (p.down) p.Fill(Alpha(p.accent, 0.35f), 2.0f * s);
    return {Shade(p.accent, 0.5f), {}};
}

inline SkinText DrawCartoon(Pen& p) {
    const float s = p.in.scale, r = p.in.radius * 1.5f * s, drop = p.down ? s : 4.0f * s;
    p.out.RectFilled({p.a.x, p.a.y + drop}, {p.b.x, p.b.y + drop}, PackRgba(20, 16, 24), r);
    p.out.Panel(p.a, p.b, r, p.accent, PackRgba(20, 16, 24), 3.0f * s);
    p.out.RectFilled({p.a.x + r, p.a.y + 6.0f * s}, {std::min(p.b.x - r, p.a.x + r + 26.0f * s), p.a.y + 10.0f * s}, PackRgba(255, 255, 255, 170), 2.0f * s);
    return {InkOn(p.accent), {0.0f, p.down ? 2.0f * s : 0.0f}};
}

inline SkinText DrawMetal(Pen& p) {
    const float s = p.in.scale, r = p.in.radius * 0.5f * s, h = p.b.y - p.a.y;
    constexpr std::array<float, 5> kBands = {0.42f, 0.22f, -0.05f, -0.22f, -0.02f};
    p.Fill(Shade(p.accent, -0.6f), r);
    for (std::size_t i = 0; i < kBands.size(); ++i) {
        const float y0 = p.a.y + s + (h - 2.0f * s) * static_cast<float>(i) / 5.0f, y1 = p.a.y + s + (h - 2.0f * s) * static_cast<float>(i + 1) / 5.0f;
        p.out.RectFilled({p.a.x + s, y0}, {p.b.x - s, y1}, Shade(p.accent, p.down ? -kBands[i] : kBands[i]), i == 0 || i == 4 ? std::max(0.0f, r - s) : 0.0f);
    }
    return {InkOn(p.accent), {0.0f, p.down ? s : 0.0f}};
}

inline SkinText DrawFlat(Pen& p) {
    p.Fill(p.accent, p.in.radius * p.in.scale);
    return {InkOn(p.accent), {}};
}

} // namespace SkinDetail

// Desenha o fundo do controle e devolve a cor e o deslocamento do texto. Caixa vazia ou nao finita nao desenha nada.
inline SkinText DrawControlSkin(Rendering::ShapeList& out, ControlSkin skin, Rect rect, SkinInput in) {
    using namespace SkinDetail;
    if (!IsFinite(rect.position) || !IsFinite(rect.size) || rect.size.x <= 0.0f || rect.size.y <= 0.0f) return {};
    if (!IsFinite(in.scale) || in.scale <= 0.0f) in.scale = 1.0f;
    if (!IsFinite(in.time)) in.time = 0.0f;
    in.radius = IsFinite(in.radius) ? std::clamp(in.radius, 0.0f, 0.5f * std::min(rect.size.x, rect.size.y) / in.scale) : 0.0f;
    const bool down = in.state == SkinState::Pressed;
    const std::size_t first = out.Size();
    Pen pen{out, rect.position, {rect.position.x + rect.size.x, rect.position.y + rect.size.y}, in,
            Shade(in.accent, down ? -0.18f : in.state == SkinState::Hover ? 0.14f : 0.0f), down};
    using Fn = SkinText (*)(Pen&);
    constexpr std::array<Fn, static_cast<std::size_t>(ControlSkin::Count)> kDraw = {
        &DrawModern, &DrawFlat, &DrawOutline, &DrawGlass, &DrawRetro, &DrawPixel, &DrawNeon, &DrawGlow, &DrawBinary, &DrawCartoon, &DrawMetal};
    const auto index = std::min(static_cast<std::size_t>(skin), kDraw.size() - 1);
    SkinText text = kDraw[index](pen);
    if (in.state == SkinState::Disabled) {
        out.FadeFrom(first, 0.45f);
        text.color = Alpha(text.color, 0.45f);
    }
    return text;
}

} // namespace ToolEngine::SpriteUi::Widgets
