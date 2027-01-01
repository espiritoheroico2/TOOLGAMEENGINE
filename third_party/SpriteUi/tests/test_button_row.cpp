// ButtonRow: vao unico, conteudo centrado, quebra de linha, barra estreita e lista vazia.
#include "SpriteUi/Widgets/ButtonRow.hpp"
#include "SpriteUi/Widgets/Toolbar.hpp"

#include <cmath>
#include <cstdio>

namespace {
using namespace ToolEngine::SpriteUi;
using namespace ToolEngine::SpriteUi::Widgets;

int failed = 0, run = 0;
void check(bool ok, const char* what) { ++run; if (!ok) { ++failed; std::fprintf(stderr, "[FAIL] %s\n", what); } }
bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }
float right(const Rect& r) { return r.position.x + r.size.x; }
float middle(const Rect& r) { return r.position.x + r.size.x * 0.5f; }
const MeasureTextFn measure = [](std::string_view t, float) { return static_cast<float>(t.size()) * 7.0f; };

ButtonSpec spec(const char* label, int icon = -1, bool group = false) {
    ButtonSpec b;
    b.label = label; b.icon = icon; b.newGroup = group;
    return b;
}

void oneLine() {
    const std::vector<ButtonSpec> list{spec("Play", 0), spec("Pause"), spec("", 2), spec("Grid", 3, true)};
    const Rect bar{{10.0f, 100.0f}, {600.0f, 32.0f}};
    const auto p = LayoutButtonRow(bar, list, {}, measure);
    check(p.size() == 4 && near(p[0].box.position.x, 10.0f), "comeca no inicio da barra");
    for (const auto& b : p) check(near(b.box.size.y, 24.0f) && near(b.box.position.y, 104.0f), "altura unica, no meio da barra");
    check(near(p[1].box.position.x - right(p[0].box), 4.0f) && near(p[2].box.position.x - right(p[1].box), 4.0f), "vao unico no grupo");
    check(near(p[3].box.position.x - right(p[2].box), 12.0f), "vao maior entre grupos");
    check(near(middle(p[1].text), middle(p[1].box)), "texto sozinho no centro");
    check(near((p[0].icon.position.x + right(p[0].text)) * 0.5f, middle(p[0].box)), "icone e texto juntos no centro");
    check(near(p[2].box.size.x, p[2].box.size.y) && near(middle(p[2].icon), middle(p[2].box)), "so icone: quadrado e centrado");
}

void widthMatchesLayout() {
    const std::vector<ButtonSpec> list{spec("Play", 0), spec("Pause"), spec("Grid", 3, true)};
    const auto p = LayoutButtonRow({{0.0f, 0.0f}, {900.0f, 24.0f}}, list, {}, measure);
    check(near(ButtonRowWidth(list, {}, measure), right(p.back().box)) && ButtonRowWidth({}) == 0.0f, "a largura somada e a desenhada");
}

void aligned() {
    const std::vector<ButtonSpec> list{spec("Ok"), spec("Cancel")};
    const Rect bar{{0.0f, 0.0f}, {300.0f, 24.0f}};
    const auto end = LayoutButtonRow(bar, list, {}, measure, RowAlign::End);
    const auto mid = LayoutButtonRow(bar, list, {}, measure, RowAlign::Center);
    check(near(right(end[1].box), 300.0f), "alinhado no fim");
    check(near(mid[0].box.position.x, 300.0f - right(mid[1].box)), "alinhado no meio");
    check(near(middle(end[0].text), middle(end[0].box)), "o texto anda junto com o botao");
}

void wraps() {
    const std::vector<ButtonSpec> list(7, spec("Button"));
    ButtonRowMetrics m;
    m.wrap = true;
    const Rect bar{{5.0f, 5.0f}, {150.0f, 0.0f}};
    const auto p = LayoutButtonRow(bar, list, m, measure);
    for (std::size_t i = 0; i < p.size(); ++i) {
        check(p[i].box.position.x >= 5.0f && right(p[i].box) <= 155.01f, "nenhum botao sai da barra");
        for (std::size_t k = i + 1; k < p.size(); ++k)
            check(p[i].line != p[k].line || right(p[i].box) <= p[k].box.position.x, "nenhum botao por cima de outro");
    }
    check(p.back().line == 3 && near(ButtonRowHeight(150.0f, list, m, measure), 4 * 24.0f + 3 * 4.0f), "altura das linhas");
}

void narrowAndEmpty() {
    const std::vector<ButtonSpec> one{spec("A very long label", 1)};
    const auto p = LayoutButtonRow({{0.0f, 0.0f}, {60.0f, 24.0f}}, one, {}, measure);
    check(near(p[0].box.size.x, 60.0f) && right(p[0].text) <= 60.0f - 9.0f + 0.01f && p[0].text.size.x > 0.0f, "barra estreita: o texto encolhe");
    check(LayoutButtonRow({}, one, {}, measure).size() == 1, "barra sem largura nao quebra");
    check(LayoutButtonRow({{0.0f, 0.0f}, {60.0f, 24.0f}}, {}, {}, measure).empty() && ButtonRowHeight(60.0f, {}) == 0.0f, "lista vazia");
    const auto cell = PlaceInBox({{10.0f, 10.0f}, {200.0f, 24.0f}}, spec("Ok"), {}, measure);
    check(near(middle(cell.text), 110.0f) && near(cell.text.position.y, 16.0f), "caixa pronta: texto no centro");
}

// A barra antiga usa a mesma conta: com texto e sem icone, os dois dao a mesma caixa.
void toolbarUsesTheSameRule() {
    ToolbarRowLayout bar({3.0f, 4.0f}, {}, measure);
    const auto a = bar.NextButton("Save", false), b = bar.NextButton("Open", true);
    ButtonRowMetrics m;
    m.height = 22.0f; m.padding = 7.0f;
    check(near(a.buttonRect.size.x, ButtonWidth(spec("Save"), m, measure)), "mesma largura");
    check(near(a.textPosition.x, 10.0f) && near(b.buttonRect.position.x - right(a.buttonRect), 4.0f), "texto e vao como antes");
    check(near(b.buttonRect.size.x, 22.0f + 28.0f + 14.0f) && near(b.iconRect.position.x - b.buttonRect.position.x, right(b.buttonRect) - (b.textPosition.x + 28.0f)), "com icone: a largura de sempre e a mesma folga dos dois lados");
}
}  // namespace

int main() {
    oneLine();
    widthMatchesLayout();
    aligned();
    wraps();
    narrowAndEmpty();
    toolbarUsesTheSameRule();
    std::printf("button row: %d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
