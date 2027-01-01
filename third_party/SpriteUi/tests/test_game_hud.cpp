// Estilos de controle, reticula e controles de toque: contas e desenho, sem janela.
#include "SpriteUi/Elements/Reticle.hpp"
#include "SpriteUi/Elements/TouchControls.hpp"
#include "SpriteUi/Widgets/ControlSkin.hpp"

#include <cmath>
#include <cstdio>
#include <limits>
#include <set>

using namespace ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;
namespace SE = ToolEngine::SpriteUi::Elements;
namespace SW = ToolEngine::SpriteUi::Widgets;

namespace {
int run = 0, failed = 0;
void Check(bool ok, const char* what, int line) {
    ++run;
    if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] %d: %s\n", line, what); }
}
#define CHECK(x) Check((x), #x, __LINE__)
bool Near(float a, float b, float e = 0.01f) { return std::fabs(a - b) <= e; }
const float kNan = std::numeric_limits<float>::quiet_NaN();

std::size_t Print(const SR::ShapeList& l) {   // resumo do desenho, para comparar estilos
    std::size_t h = 1469598103934665603ull;
    for (const SR::Shape& s : l.Shapes())
        for (const std::size_t v : {static_cast<std::size_t>(s.kind), static_cast<std::size_t>(s.color), static_cast<std::size_t>(s.edge),
                                    static_cast<std::size_t>(std::lround(s.a.x * 8)), static_cast<std::size_t>(std::lround(s.r * 8)), static_cast<std::size_t>(std::lround(s.b.y * 8))})
            h = (h ^ v) * 1099511628211ull;
    return h;
}

void SkinsAreDifferentAndReact() {
    const Rect box{{100, 50}, {160, 40}};
    std::set<std::size_t> looks;
    for (int i = 0; i < static_cast<int>(SW::ControlSkin::Count); ++i) {
        const auto skin = static_cast<SW::ControlSkin>(i);
        const auto draw = [&](SW::SkinState st, float time = 0.0f) {
            SR::ShapeList l;
            (void)SW::DrawControlSkin(l, skin, box, {.state = st, .time = time});
            CHECK(!l.Empty());
            return Print(l);
        };
        const std::size_t normal = draw(SW::SkinState::Normal);
        CHECK(looks.insert(normal).second);
        CHECK(draw(SW::SkinState::Hover) != normal);
        CHECK(draw(SW::SkinState::Pressed) != normal);
        CHECK(draw(SW::SkinState::Disabled) != normal);
        CHECK(draw(SW::SkinState::Normal) == normal);   // mesmo pedido, mesmo desenho
    }
    SR::ShapeList l;
    (void)SW::DrawControlSkin(l, SW::ControlSkin::Neon, {{0, 0}, {0, 40}}, {});
    (void)SW::DrawControlSkin(l, SW::ControlSkin::Neon, {{kNan, 0}, {10, 40}}, {});
    CHECK(l.Empty());
    (void)SW::DrawControlSkin(l, static_cast<SW::ControlSkin>(200), box, {.radius = kNan, .scale = kNan, .time = kNan});
    CHECK(!l.Empty());                                   // arquivo com estilo desconhecido ainda desenha
}

void SkinTextIsReadable() {
    CHECK(SW::SkinDetail::InkOn(SR::PackRgba(250, 250, 250)) == SR::PackRgba(16, 18, 22));
    CHECK(SW::SkinDetail::InkOn(SR::PackRgba(10, 30, 90)) == SR::PackRgba(248, 249, 252));
}

void ReticleListAddsRemovesAndSelects() {
    SE::ReticleSet set;
    CHECK(set.Current() == nullptr || set.items.empty());
    CHECK(set.Add(SE::MakeReticle(SE::ReticlePattern::Cross, "Rifle")) == 0);
    CHECK(set.Add(SE::MakeReticle(SE::ReticlePattern::Dot, "Pistola")) == 1);
    CHECK(set.Add(SE::MakeReticle(SE::ReticlePattern::Dot, "Pistola")) == 2 && set.items[2].name == "Pistola 2");
    CHECK(set.Select("Pistola") && set.active == 1);
    CHECK(!set.Select("Laser") && set.active == 1);      // nome errado nao apaga a mira
    CHECK(set.Remove(0) && set.active == 0 && set.Current()->name == "Pistola");
    CHECK(set.Select("") && set.Current() == nullptr);
    CHECK(!set.Remove(9));
    while (set.items.size() < SE::ReticleSet::kMax) (void)set.Add(SE::MakeReticle(SE::ReticlePattern::Box, "x"));
    CHECK(set.Add(SE::MakeReticle(SE::ReticlePattern::Box, "x")) == -1);
}

void ReticleOpensAndCloses() {
    SE::ReticleSet set;
    (void)set.Add(SE::MakeReticle(SE::ReticlePattern::Cross, "Rifle"));
    for (int i = 0; i < 60; ++i) SE::StepReticle(set, {.speed = 1.0f}, 1.0f / 60.0f);
    CHECK(Near(set.open, 10.0f, 0.1f));
    SE::FireReticle(set);
    CHECK(Near(set.open, 16.0f, 0.1f));
    for (int i = 0; i < 20; ++i) SE::FireReticle(set);
    CHECK(set.open <= 40.0f);
    for (int i = 0; i < 120; ++i) SE::StepReticle(set, {}, 1.0f / 60.0f);
    CHECK(set.open < 0.1f);
    // Mesmo tempo com passos diferentes da a mesma abertura.
    SE::ReticleSet slow = set, fast = set;
    slow.open = fast.open = 30.0f;
    for (int i = 0; i < 10; ++i) SE::StepReticle(slow, {}, 1.0f / 50.0f);
    for (int i = 0; i < 40; ++i) SE::StepReticle(fast, {}, 1.0f / 200.0f);
    CHECK(Near(slow.open, fast.open, 0.05f));
    SE::StepReticle(set, {.speed = kNan}, kNan);
    CHECK(std::isfinite(set.open));
}

void EveryReticleDrawsAndOpens() {
    std::set<std::size_t> looks;
    for (int i = 0; i < static_cast<int>(SE::ReticlePattern::Count); ++i) {
        const SE::ReticleSpec s = SE::MakeReticle(static_cast<SE::ReticlePattern>(i), "x");
        SR::ShapeList closed, open;
        SE::DrawReticle(closed, s, {500, 300}, 1.0f, 0.0f);
        SE::DrawReticle(open, s, {500, 300}, 1.0f, 20.0f);
        CHECK(!closed.Empty());
        if (s.pattern != SE::ReticlePattern::Dot) CHECK(Print(closed) != Print(open));
        CHECK(looks.insert(Print(closed)).second);
    }
    SE::ReticleSet set;
    SE::ReticleSpec sniper = SE::MakeReticle(SE::ReticlePattern::Cross, "Sniper");
    sniper.hideOnAim = true;
    (void)set.Add(sniper);
    SE::StepReticle(set, {.aiming = true}, 0.016f);
    SR::ShapeList l;
    SE::DrawReticle(l, set, {0, 0}, 1.0f);
    CHECK(l.Empty());
}

void StickAndPad() {
    const Rect box{{100, 100}, {200, 200}};              // centro 200,200 raio 100
    CHECK(SE::StickFromPointer(box, {205, 200}).axis.x == 0.0f);   // zona morta
    const auto right = SE::StickFromPointer(box, {900, 200});
    CHECK(Near(right.axis.x, 1.0f) && Near(right.axis.y, 0.0f) && Near(right.knob.x, 100.0f));
    CHECK(Near(SE::StickFromPointer(box, {200, 0}).axis.y, 1.0f));  // para cima e positivo
    CHECK(SE::StickFromPointer(box, {216, 200}).axis.x < 0.02f);    // sai da zona morta sem salto
    CHECK(SE::StickFromPointer(box, {kNan, 200}).axis.x == 0.0f);
    CHECK(SE::PadFromPointer(box, {200, 120}) == SE::PadUp);
    CHECK(SE::PadFromPointer(box, {270, 270}) == (SE::PadDown | SE::PadRight));
    CHECK(SE::PadFromPointer(box, {200, 201}) == SE::PadNone);
    SR::ShapeList l;
    SE::DrawStick(l, box, right.knob, true, {});
    SE::DrawPad(l, box, SE::PadUp, {});
    SE::DrawTouchButton(l, box, "A", false, {});
    CHECK(l.Size() >= 14);
    SR::ShapeList none;
    SE::DrawStick(none, {{0, 0}, {0, 0}}, {}, false, {});
    CHECK(none.Empty());
}
}  // namespace

int main() {
    SkinsAreDifferentAndReact();
    SkinTextIsReadable();
    ReticleListAddsRemovesAndSelects();
    ReticleOpensAndCloses();
    EveryReticleDrawsAndOpens();
    StickAndPad();
    std::printf("game hud: %d/%d checks passed\n", run - failed, run);
    return failed == 0 ? 0 : 1;
}
