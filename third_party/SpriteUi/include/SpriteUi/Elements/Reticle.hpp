#pragma once

// Reticula de jogo: UM elemento com uma lista de miras (uma por arma). O jogo so troca a ativa e informa o movimento;
// a abertura cresce ao andar, pular e atirar e fecha sozinha. Cada elemento tem o proprio estado, entao a tela dividida
// usa um por canvas.
//
//   ReticleSet set;  set.Add(MakeReticle(ReticlePattern::Cross, "Rifle"));  set.Select("Rifle");
//   StepReticle(set, {.speed = 0.6f}, dt);  FireReticle(set);  DrawReticle(list, set, centro, escala);

#include "SpriteUi/Rendering/ShapeList.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ToolEngine::SpriteUi::Elements {

// A ordem vai para arquivos salvos: desenho novo entra no fim.
enum class ReticlePattern : std::uint8_t { Cross, TShape, Dot, Circle, CircleDot, CircleCross, Brackets, Box, Chevron, Triangle, Diagonal, Arcs, Scope, Count };

inline constexpr std::array<const char*, static_cast<std::size_t>(ReticlePattern::Count)> kReticlePatternNames = {
    "Cross", "T shape", "Dot", "Circle", "Circle and dot", "Circle and cross", "Brackets", "Box", "Chevron", "Triangle", "Diagonal cross", "Arcs (shotgun)", "Scope"};

// Medidas em pixels de projeto (1080 linhas). Aberturas somam ao vao `gap`.
struct ReticleSpec {
    std::string name = "Reticle";
    ReticlePattern pattern = ReticlePattern::Cross;
    float size = 12.0f;        // comprimento dos tracos, ou raio nos desenhos redondos
    float gap = 6.0f;          // vao do centro ate o traco, parado
    float thickness = 2.0f;
    float dot = 0.0f;          // raio do ponto central; 0 = sem ponto
    float outline = 1.0f;      // contorno escuro, para aparecer em fundo claro; 0 = sem
    float color[4] = {1.0f, 1.0f, 1.0f, 0.92f};       // RGBA 0 a 1
    float outlineColor[4] = {0.0f, 0.0f, 0.0f, 0.63f};
    float openMove = 10.0f;    // abertura correndo
    float openAir = 18.0f;     // abertura no ar
    float openFire = 6.0f;     // somada a cada tiro
    float openMax = 40.0f;
    float closeSpeed = 9.0f;   // o quanto fecha por segundo (maior = mais rapido)
    float aimScale = 0.35f;    // multiplica a abertura ao mirar
    bool hideOnAim = false;    // a luneta assume
};

inline ReticleSpec MakeReticle(ReticlePattern pattern, std::string name) {
    ReticleSpec s;
    s.name = std::move(name);
    s.pattern = pattern;
    switch (pattern) {
        case ReticlePattern::Dot: s.dot = 3.0f; break;
        case ReticlePattern::Circle: s.size = 16.0f; s.gap = 0.0f; break;
        case ReticlePattern::CircleDot: s.size = 16.0f; s.gap = 0.0f; s.dot = 2.0f; break;
        case ReticlePattern::Arcs: s.size = 26.0f; s.gap = 0.0f; s.thickness = 3.0f; s.openFire = 14.0f; break;
        case ReticlePattern::Scope: s.size = 320.0f; s.gap = 10.0f; s.thickness = 1.5f; s.dot = 1.5f; s.openMove = s.openAir = s.openFire = 0.0f; break;
        default: break;
    }
    return s;
}

struct ReticleMotion {
    float speed = 0.0f;        // 0 parado a 1 correndo
    bool airborne = false;
    bool aiming = false;
};

struct ReticleSet {
    static constexpr std::size_t kMax = 32;

    std::vector<ReticleSpec> items;
    int active = 0;            // indice em items; -1 = nenhuma mira na tela
    float open = 0.0f;         // abertura de agora
    bool aiming = false;

    // Devolve o indice novo, ou -1 com a lista cheia. Nome repetido ganha um numero.
    int Add(ReticleSpec spec) {
        if (items.size() >= kMax) return -1;
        const std::string base = spec.name.empty() ? "Reticle" : spec.name;
        spec.name = base;
        for (int n = 2; Find(spec.name) >= 0; ++n) spec.name = base + " " + std::to_string(n);
        items.push_back(std::move(spec));
        return static_cast<int>(items.size()) - 1;
    }
    bool Remove(int index) {
        if (index < 0 || static_cast<std::size_t>(index) >= items.size()) return false;
        items.erase(items.begin() + index);
        if (active > index || active >= static_cast<int>(items.size())) --active;
        if (active < 0 && !items.empty()) active = 0;
        return true;
    }
    [[nodiscard]] int Find(std::string_view name) const noexcept {
        for (std::size_t i = 0; i < items.size(); ++i) if (items[i].name == name) return static_cast<int>(i);
        return -1;
    }
    // Nome vazio esconde. Nome que nao existe nao muda nada e devolve falso.
    bool Select(std::string_view name) noexcept {
        const int i = name.empty() ? -1 : Find(name);
        if (i < 0 && !name.empty()) return false;
        if (i != active) open = 0.0f;
        active = i;
        return true;
    }
    [[nodiscard]] const ReticleSpec* Current() const noexcept {
        return active >= 0 && static_cast<std::size_t>(active) < items.size() ? &items[static_cast<std::size_t>(active)] : nullptr;
    }
};

inline void FireReticle(ReticleSet& set) noexcept {
    if (const ReticleSpec* s = set.Current()) set.open = std::min(std::max(0.0f, s->openMax), set.open + std::max(0.0f, s->openFire));
}

// Abre rapido e fecha na velocidade da mira. O passo e exponencial: o resultado nao depende do FPS.
inline void StepReticle(ReticleSet& set, const ReticleMotion& motion, float dt) noexcept {
    set.aiming = motion.aiming;
    const ReticleSpec* s = set.Current();
    if (!s || !IsFinite(dt) || dt <= 0.0f) return;
    float want = s->openMove * (IsFinite(motion.speed) ? std::clamp(motion.speed, 0.0f, 1.0f) : 0.0f) + (motion.airborne ? s->openAir : 0.0f);
    if (motion.aiming) want *= s->aimScale;
    want = std::clamp(want, 0.0f, std::max(0.0f, s->openMax));
    const float rate = std::max(0.1f, s->closeSpeed) * (want > set.open ? 2.0f : 1.0f);
    set.open = want + (set.open - want) * std::exp(-rate * dt);
    if (!IsFinite(set.open)) set.open = 0.0f;
}

namespace ReticleDetail {

struct Pen {
    Rendering::ShapeList& out;
    Vec2 c;
    float k;                   // pixels de tela por pixel de projeto
    float size, gap, thick;
    float grow;                // contorno: engorda o traco dos dois lados
    Rendering::ShapeColor color;

    // Traco reto entre dois pontos dados a partir do centro.
    void Stroke(Vec2 a, Vec2 b) const {
        const float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
        if (len <= 0.0f) return;
        const float ex = dx / len * grow, ey = dy / len * grow;
        out.Line({c.x + a.x - ex, c.y + a.y - ey}, {c.x + b.x + ex, c.y + b.y + ey}, thick + 2.0f * grow, color);
    }
    void Ring(float r) const { out.Circle(c, r, color, thick + 2.0f * grow); }
    void Arc(float r, float from, float to) const {
        constexpr int kSteps = 8;
        Vec2 last{r * std::cos(from), r * std::sin(from)};
        for (int i = 1; i <= kSteps; ++i) {
            const float t = from + (to - from) * static_cast<float>(i) / kSteps;
            const Vec2 next{r * std::cos(t), r * std::sin(t)};
            Stroke(last, next);
            last = next;
        }
    }
    void Arms(bool top) const {
        const float in = gap, end = gap + size;
        Stroke({in, 0}, {end, 0}); Stroke({-in, 0}, {-end, 0}); Stroke({0, in}, {0, end});
        if (top) Stroke({0, -in}, {0, -end});
    }
};

inline void Brackets(const Pen& p, bool closed) {
    const float r = p.gap + p.size, arm = closed ? 2.0f * r : p.size * 0.6f;
    for (const float sx : {-1.0f, 1.0f})
        for (const float sy : {-1.0f, 1.0f}) {
            if (closed && sx * sy < 0.0f) continue;   // dois cantos opostos ja fecham a caixa
            p.Stroke({sx * r, sy * r}, {sx * (r - arm), sy * r});
            p.Stroke({sx * r, sy * r}, {sx * r, sy * (r - arm)});
        }
}

inline void Scope(const Pen& p) {
    p.Ring(p.size);
    const float end = p.size, tick = 5.0f * p.k;
    p.Stroke({p.gap, 0}, {end, 0}); p.Stroke({-p.gap, 0}, {-end, 0}); p.Stroke({0, p.gap}, {0, end}); p.Stroke({0, -p.gap}, {0, -end});
    for (int i = 1; i <= 4; ++i) {
        const float d = end * static_cast<float>(i) / 5.0f;
        p.Stroke({-tick, d}, {tick, d});
        p.Stroke({d, -tick}, {d, tick});
        p.Stroke({-d, -tick}, {-d, tick});
    }
}

inline void Triangle(const Pen& p, float r) {
    const Vec2 top{0, -r}, right{r * 0.866f, r * 0.5f}, left{-r * 0.866f, r * 0.5f};
    p.Stroke(top, right);
    p.Stroke(right, left);
    p.Stroke(left, top);
}

inline void Diagonal(const Pen& p, float r) {
    constexpr float d = 0.70710678f;
    for (const float sx : {-d, d}) for (const float sy : {-d, d}) p.Stroke({sx * p.gap, sy * p.gap}, {sx * r, sy * r});
}

inline void Arcs(const Pen& p, float r) {
    for (int i = 0; i < 4; ++i) p.Arc(r, 1.5707963f * static_cast<float>(i) - 0.5f, 1.5707963f * static_cast<float>(i) + 0.5f);
}

inline void Pattern(const Pen& p, ReticlePattern pattern) {
    const float r = p.gap + p.size;
    switch (pattern) {
        case ReticlePattern::Cross: p.Arms(true); break;
        case ReticlePattern::TShape: p.Arms(false); break;
        case ReticlePattern::Circle:
        case ReticlePattern::CircleDot: p.Ring(r); break;
        case ReticlePattern::CircleCross: p.Ring(p.gap); p.Arms(true); break;
        case ReticlePattern::Brackets: Brackets(p, false); break;
        case ReticlePattern::Box: Brackets(p, true); break;
        case ReticlePattern::Chevron: p.Stroke({0, p.gap * 0.5f}, {-p.size, r}); p.Stroke({0, p.gap * 0.5f}, {p.size, r}); break;
        case ReticlePattern::Triangle: Triangle(p, r); break;
        case ReticlePattern::Diagonal: Diagonal(p, r); break;
        case ReticlePattern::Arcs: Arcs(p, r); break;
        case ReticlePattern::Scope: Scope(p); break;
        default: break;        // Dot: so o ponto central
    }
}

} // namespace ReticleDetail

// `open` = abertura em pixels de projeto. `scale` = pixels de tela por pixel de projeto.
inline void DrawReticle(Rendering::ShapeList& out, const ReticleSpec& s, Vec2 center, float scale, float open = 0.0f) {
    if (!IsFinite(center) || !IsFinite(scale) || scale <= 0.0f) return;
    const auto px = [&](float v) { return IsFinite(v) ? std::max(0.0f, v) * scale : 0.0f; };
    const auto pack = [](const float (&c)[4]) { return Rendering::PackRgbaF(c[0], c[1], c[2], c[3]); };
    const Rendering::ShapeColor outline = pack(s.outlineColor), color = pack(s.color);
    const float dot = px(s.pattern == ReticlePattern::Dot ? std::max(s.dot, 1.0f) : s.dot), edge = px(s.outline);
    ReticleDetail::Pen pen{out, center, scale, px(s.size), px(s.gap) + px(open), std::max(1.0f, px(s.thickness)), edge, outline};
    if (edge > 0.0f) {         // o contorno inteiro primeiro: nenhum traco fica por baixo da borda do vizinho
        ReticleDetail::Pattern(pen, s.pattern);
        if (dot > 0.0f) out.CircleFilled(center, dot + edge, outline);
    }
    pen.grow = 0.0f;
    pen.color = color;
    ReticleDetail::Pattern(pen, s.pattern);
    if (dot > 0.0f) out.CircleFilled(center, dot, color);
}

inline void DrawReticle(Rendering::ShapeList& out, const ReticleSet& set, Vec2 center, float scale) {
    const ReticleSpec* s = set.Current();
    if (s && !(set.aiming && s->hideOnAim)) DrawReticle(out, *s, center, scale, set.open);
}

} // namespace ToolEngine::SpriteUi::Elements
