#pragma once

// Controles de toque para jogo no celular: alavanca, direcional e botao redondo. As contas (dedo -> eixo) ficam separadas
// do desenho. Quem segue cada dedo e o chamador (MultiPointerRouter); aqui entra so a posicao dele.

#include "SpriteUi/Rendering/ShapeList.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

namespace ToolEngine::SpriteUi::Elements {

struct StickValue {
    Vec2 axis{};               // -1 a 1 em cada eixo, comprimento ate 1; y positivo para cima
    Vec2 knob{};               // deslocamento da bolinha em pixels, a partir do centro
};

// Alavanca: o eixo cresce de zero na borda da zona morta ate 1 na borda do circulo, sem salto.
[[nodiscard]] inline StickValue StickFromPointer(Rect rect, Vec2 pointer, float deadZone = 0.15f) noexcept {
    StickValue v;
    const float radius = 0.5f * std::min(rect.size.x, rect.size.y);
    if (!IsFinite(pointer) || !IsFinite(rect.position) || !IsFinite(rect.size) || radius <= 0.0f) return v;
    const float dead = IsFinite(deadZone) ? std::clamp(deadZone, 0.0f, 0.9f) : 0.0f;
    const Vec2 d{pointer.x - (rect.position.x + rect.size.x * 0.5f), pointer.y - (rect.position.y + rect.size.y * 0.5f)};
    const float len = std::sqrt(d.x * d.x + d.y * d.y);
    if (len <= 0.0f) return v;
    const float held = std::min(len, radius);
    v.knob = {d.x / len * held, d.y / len * held};
    const float amount = held / radius;
    if (amount <= dead) return v;
    const float k = (amount - dead) / (1.0f - dead);
    v.axis = {d.x / len * k, -d.y / len * k};
    return v;
}

enum PadBits : std::uint8_t { PadNone = 0, PadUp = 1, PadDown = 2, PadLeft = 4, PadRight = 8 };

// Direcional: oito direcoes, com o miolo neutro.
[[nodiscard]] inline std::uint8_t PadFromPointer(Rect rect, Vec2 pointer) noexcept {
    const StickValue v = StickFromPointer(rect, pointer, 0.25f);
    const float len = std::sqrt(v.axis.x * v.axis.x + v.axis.y * v.axis.y);
    if (len <= 0.0f) return PadNone;
    constexpr float kDiagonal = 0.38268343f;   // seno de 22,5 graus: cada direcao ocupa uma fatia de 45
    const float x = v.axis.x / len, y = v.axis.y / len;
    std::uint8_t bits = PadNone;
    if (y > kDiagonal) bits |= PadUp;
    if (y < -kDiagonal) bits |= PadDown;
    if (x < -kDiagonal) bits |= PadLeft;
    if (x > kDiagonal) bits |= PadRight;
    return bits;
}

struct TouchLook {
    Rendering::ShapeColor color = Rendering::PackRgba(255, 255, 255);
    float opacity = 0.45f;     // controles por cima do jogo: transparentes por padrao
    float scale = 1.0f;
};

namespace TouchDetail {
[[nodiscard]] inline Rendering::ShapeColor Tint(const TouchLook& l, float k) noexcept {
    const float a = std::clamp((IsFinite(l.opacity) ? l.opacity : 0.45f) * k, 0.0f, 1.0f) * static_cast<float>(l.color >> 24);
    return (l.color & 0x00FFFFFFu) | (static_cast<Rendering::ShapeColor>(a + 0.5f) << 24);
}
[[nodiscard]] inline Vec2 Center(Rect r) noexcept { return {r.position.x + r.size.x * 0.5f, r.position.y + r.size.y * 0.5f}; }
[[nodiscard]] inline float Radius(Rect r) noexcept {
    return IsFinite(r.position) && IsFinite(r.size) ? std::max(0.0f, 0.5f * std::min(r.size.x, r.size.y)) : 0.0f;
}
} // namespace TouchDetail

inline void DrawStick(Rendering::ShapeList& out, Rect rect, Vec2 knob, bool held, const TouchLook& look) {
    const Vec2 c = TouchDetail::Center(rect);
    const float r = TouchDetail::Radius(rect);
    if (r <= 0.0f) return;
    out.CircleFilled(c, r, TouchDetail::Tint(look, 0.35f));
    out.Circle(c, r, TouchDetail::Tint(look, 1.0f), 2.0f * look.scale);
    out.CircleFilled({c.x + knob.x, c.y + knob.y}, r * 0.42f, TouchDetail::Tint(look, held ? 1.9f : 1.2f));
}

inline void DrawPad(Rendering::ShapeList& out, Rect rect, std::uint8_t bits, const TouchLook& look) {
    const Vec2 c = TouchDetail::Center(rect);
    const float r = TouchDetail::Radius(rect), w = r * 0.34f, tip = r * 0.80f, base = r * 0.52f, half = r * 0.16f;
    if (r <= 0.0f) return;
    const auto arm = [&](std::uint8_t bit, float dx, float dy) {
        const float k = (bits & bit) != 0 ? 1.7f : 0.7f;
        const Vec2 p{c.x + dx * (r + w) * 0.5f, c.y + dy * (r + w) * 0.5f};
        const Vec2 h{dx != 0.0f ? (r - w) * 0.5f : w, dy != 0.0f ? (r - w) * 0.5f : w};
        out.RectFilled({p.x - h.x, p.y - h.y}, {p.x + h.x, p.y + h.y}, TouchDetail::Tint(look, k), r * 0.12f);
        out.TriangleFilled({c.x + dx * tip, c.y + dy * tip}, {c.x + dx * base - dy * half, c.y + dy * base + dx * half},
                           {c.x + dx * base + dy * half, c.y + dy * base - dx * half}, TouchDetail::Tint(look, 2.0f));
    };
    arm(PadUp, 0.0f, -1.0f); arm(PadDown, 0.0f, 1.0f); arm(PadLeft, -1.0f, 0.0f); arm(PadRight, 1.0f, 0.0f);
    out.RectFilled({c.x - w, c.y - w}, {c.x + w, c.y + w}, TouchDetail::Tint(look, 0.7f));
}

inline void DrawTouchButton(Rendering::ShapeList& out, Rect rect, std::string label, bool held, const TouchLook& look) {
    const Vec2 c = TouchDetail::Center(rect);
    const float r = TouchDetail::Radius(rect);
    if (r <= 0.0f) return;
    out.CircleFilled(c, held ? r * 0.94f : r, TouchDetail::Tint(look, held ? 1.3f : 0.45f));
    out.Circle(c, r, TouchDetail::Tint(look, 1.2f), 2.0f * look.scale);
    if (!label.empty()) out.TextAligned(c, std::move(label), r * 0.62f, TouchDetail::Tint(look, 2.2f), 0.5f, 0.5f, 1.8f * r, 0.0f);
}

} // namespace ToolEngine::SpriteUi::Elements
