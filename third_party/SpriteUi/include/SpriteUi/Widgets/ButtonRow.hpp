#pragma once
// Fila de botoes: a unica conta de largura, altura, vao, icone e texto centrado da biblioteca (ToolbarRowLayout tambem usa).
// So geometria: quem chama desenha. A medicao de texto entra por funcao, sem SDL nem STB.

#include "SpriteUi/Core/Math.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ToolEngine::SpriteUi::Widgets {

struct ButtonSpec {
    std::string label;     // texto ja traduzido; vazio = so icone
    std::string tooltip;   // obrigatorio quando nao ha texto
    std::string key;       // atalho desenhado depois do texto; vazio = nenhum
    int icon = -1;         // indice do icone de quem chama; -1 = sem icone
    bool active = false;
    bool enabled = true;
    bool danger = false;   // acao que apaga: quem desenha usa a cor de perigo
    bool newGroup = false; // espaco maior antes: comeca outro grupo
};

struct ButtonRowMetrics {
    float height = 24.0f;       // minimo confortavel para o mouse
    float fontSize = 12.0f;
    float gap = 4.0f;           // entre botoes do mesmo grupo
    float groupGap = 12.0f;     // entre grupos
    float lineGap = 4.0f;       // entre linhas, quando a fila quebra
    float padding = 9.0f;       // folga de cada lado do conteudo
    float iconSize = 16.0f;
    float iconGap = 5.0f;       // entre icone, texto e atalho
    bool wrap = false;          // verdadeiro = o que nao cabe desce para outra linha
};

enum class RowAlign { Start, Center, End };

struct ButtonPlacement {
    Rect box{};
    Rect icon{};      // tamanho zero = sem icone
    Rect text{};      // tamanho zero = sem texto; largura cortada quando o botao e mais largo que a barra
    Rect key{};       // tamanho zero = sem atalho
    std::size_t line = 0;
};

using MeasureTextFn = std::function<float(std::string_view text, float fontSize)>;
using MeasureKeyFn = std::function<float(std::string_view key)>;

namespace ButtonRowDetail {
inline float Side(float v) noexcept { return std::max(0.0f, v); }

struct Content {
    float icon = 0.0f, text = 0.0f, key = 0.0f, total = 0.0f;
};

inline Content MeasureContent(const ButtonSpec& b, const ButtonRowMetrics& m, const MeasureTextFn& measure, const MeasureKeyFn& measureKey) {
    Content c;
    c.icon = b.icon >= 0 ? Side(m.iconSize) : 0.0f;
    if (!b.label.empty()) c.text = measure ? Side(measure(b.label, m.fontSize)) : static_cast<float>(b.label.size()) * m.fontSize * 0.55f;
    if (!b.key.empty()) c.key = measureKey ? Side(measureKey(b.key)) : static_cast<float>(b.key.size()) * m.fontSize * 0.55f;
    const int parts = (c.icon > 0.0f) + (c.text > 0.0f) + (c.key > 0.0f);
    c.total = c.icon + c.text + c.key + Side(m.iconGap) * static_cast<float>(std::max(0, parts - 1));
    return c;
}

// Conteudo no meio exato do botao, nos dois eixos.
inline ButtonPlacement Fill(Rect box, const Content& c, const ButtonRowMetrics& m) {
    ButtonPlacement p;
    p.box = box;
    const float room = Side(box.size.x - 2.0f * std::min(Side(m.padding), box.size.x * 0.5f));
    const float text = Side(c.text - Side(c.total - room));   // so o texto encolhe: icone e atalho mandam no centro
    float x = box.position.x + (box.size.x - (c.total - c.text + text)) * 0.5f;
    const auto put = [&](Rect& r, float w, float h) {
        if (w <= 0.0f) return;
        r = {{x, box.position.y + (box.size.y - h) * 0.5f}, {w, h}};
        x += w + Side(m.iconGap);
    };
    put(p.icon, c.icon, c.icon);
    put(p.text, text, m.fontSize);
    put(p.key, c.key, m.fontSize);
    return p;
}
}  // namespace ButtonRowDetail

// Largura que o botao pede sozinho. So com icone, e um quadrado.
[[nodiscard]] inline float ButtonWidth(const ButtonSpec& b, const ButtonRowMetrics& m = {}, const MeasureTextFn& measure = {}, const MeasureKeyFn& measureKey = {}) {
    const auto c = ButtonRowDetail::MeasureContent(b, m, measure, measureKey);
    if (c.text <= 0.0f && c.key <= 0.0f) return std::max(m.height, c.icon);
    return c.total + 2.0f * ButtonRowDetail::Side(m.padding);
}

// Largura da fila inteira numa linha so, com os vaos.
[[nodiscard]] inline float ButtonRowWidth(std::span<const ButtonSpec> specs, const ButtonRowMetrics& m = {}, const MeasureTextFn& measure = {}, const MeasureKeyFn& measureKey = {}) {
    float w = 0.0f;
    for (std::size_t i = 0; i < specs.size(); ++i) w += ButtonWidth(specs[i], m, measure, measureKey) + (i == 0 ? 0.0f : specs[i].newGroup ? m.groupGap : m.gap);
    return w;
}

// Conteudo de um botao cuja caixa ja existe (celula de grade, linha do Inspector).
[[nodiscard]] inline ButtonPlacement PlaceInBox(Rect box, const ButtonSpec& b, const ButtonRowMetrics& m = {}, const MeasureTextFn& measure = {}, const MeasureKeyFn& measureKey = {}) {
    return ButtonRowDetail::Fill(box, ButtonRowDetail::MeasureContent(b, m, measure, measureKey), m);
}

// Um lugar por botao, na mesma ordem. Sem quebra, a fila fica centrada na altura da barra; com quebra, comeca no topo.
// Nenhum botao passa da largura da barra: o texto e que encolhe.
[[nodiscard]] inline std::vector<ButtonPlacement> LayoutButtonRow(Rect bar, std::span<const ButtonSpec> specs, const ButtonRowMetrics& m = {},
                                                                  const MeasureTextFn& measure = {}, RowAlign align = RowAlign::Start,
                                                                  const MeasureKeyFn& measureKey = {}) {
    std::vector<ButtonPlacement> out;
    out.reserve(specs.size());
    const float room = ButtonRowDetail::Side(bar.size.x), height = ButtonRowDetail::Side(m.height);
    float y = m.wrap ? bar.position.y : bar.position.y + (bar.size.y - height) * 0.5f;
    std::size_t first = 0, line = 0;
    float used = 0.0f;
    const auto closeLine = [&] {
        const float shift = align == RowAlign::Start ? 0.0f : ButtonRowDetail::Side(room - used) * (align == RowAlign::Center ? 0.5f : 1.0f);
        for (std::size_t i = first; i < out.size(); ++i) for (Rect* r : {&out[i].box, &out[i].icon, &out[i].text, &out[i].key}) r->position.x += shift;
    };
    for (const ButtonSpec& b : specs) {
        const auto c = ButtonRowDetail::MeasureContent(b, m, measure, measureKey);
        const float w = std::min(ButtonWidth(b, m, measure, measureKey), room);
        float lead = out.size() == first ? 0.0f : (b.newGroup ? m.groupGap : m.gap);
        if (m.wrap && out.size() > first && used + lead + w > room) {
            closeLine();
            first = out.size();
            ++line;
            used = lead = 0.0f;
            y += height + m.lineGap;
        }
        out.push_back(ButtonRowDetail::Fill({{bar.position.x + used + lead, y}, {w, height}}, c, m));
        out.back().line = line;
        used += lead + w;
    }
    closeLine();
    return out;
}

// Altura que a fila ocupa numa barra desta largura.
[[nodiscard]] inline float ButtonRowHeight(float width, std::span<const ButtonSpec> specs, const ButtonRowMetrics& m = {}, const MeasureTextFn& measure = {}, const MeasureKeyFn& measureKey = {}) {
    if (specs.empty()) return 0.0f;
    const auto all = LayoutButtonRow({{0.0f, 0.0f}, {width, m.height}}, specs, m, measure, RowAlign::Start, measureKey);
    return static_cast<float>(all.back().line + 1) * m.height + static_cast<float>(all.back().line) * m.lineGap;
}

}  // namespace ToolEngine::SpriteUi::Widgets
