// Testes de theme_colors.hpp: as cores de janelas e barras vem da paleta em uso, entao trocar o tema as muda.
// Sem janela (da SpriteUI so o cabecalho ColorContrast.hpp, via theme_colors.hpp).
#include "theme.hpp"
#include "theme_colors.hpp"
#include "SpriteUi/Core/ColorContrast.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int gFailures = 0;  // Quantidade de verificacoes que falharam.

// Imprime ok/FALHOU para a verificacao e conta as falhas.
void Check(bool ok, const std::string& what) {
  if (!ok) ++gFailures;
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what.c_str());
}

using editor::palette::Rgb;
namespace tc = editor::theme_colors;

// As duas cores diferem em algum canal (tolerancia 1e-4)?
bool Differ(const Rgb& a, const Rgb& b) {
  return std::fabs(a.r - b.r) > 1e-4f || std::fabs(a.g - b.g) > 1e-4f || std::fabs(a.b - b.b) > 1e-4f || std::fabs(a.a - b.a) > 1e-4f;
}

// Token de cor com nome, para percorrer todos os campos de Colors em laco.
struct Named {
  const char* name;
  Rgb tc::Colors::*member;
};

// Todo token que janelas e barras usam. O erro fica de fora na comparacao entre presets (varios usam o mesmo vermelho).
const Named kTokens[] = {
    {"panel", &tc::Colors::panel},       {"surface", &tc::Colors::surface},   {"text", &tc::Colors::text},
    {"textDim", &tc::Colors::textDim},   {"accent", &tc::Colors::accent},     {"border", &tc::Colors::border},
    {"scroll", &tc::Colors::scroll},     {"btn", &tc::Colors::btn},           {"btnHover", &tc::Colors::btnHover},
    {"btnPressed", &tc::Colors::btnPressed}, {"btnOn", &tc::Colors::btnOn},   {"field", &tc::Colors::field},
    {"fieldFocus", &tc::Colors::fieldFocus}, {"selection", &tc::Colors::selection}, {"rowHover", &tc::Colors::rowHover},
    {"rowSel", &tc::Colors::rowSel},     {"heading", &tc::Colors::heading},   {"headerActive", &tc::Colors::headerActive},
    {"headerInactive", &tc::Colors::headerInactive}, {"headerDragging", &tc::Colors::headerDragging},
    {"borderDragging", &tc::Colors::borderDragging},
    // Q-198: papeis de acabamento (todos derivados do tema). good e warn sao constantes de significado: ficam de fora do "muda".
    {"hairline", &tc::Colors::hairline},   {"toggleOn", &tc::Colors::toggleOn}, {"toggleOnText", &tc::Colors::toggleOnText},
    {"keycapBg", &tc::Colors::keycapBg},   {"keycapText", &tc::Colors::keycapText}, {"helpBubble", &tc::Colors::helpBubble},
};

// Copia da formula que o editor usava antes de passar a conta para a SpriteUI: e o gabarito, nao mude.
namespace old {
float Luminance(const Rgb& c) {
  auto lin = [](float v) { return v <= 0.03928f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
  return 0.2126f * lin(c.r) + 0.7152f * lin(c.g) + 0.0722f * lin(c.b);
}
float Contrast(const Rgb& a, const Rgb& b) {
  const float la = Luminance(a), lb = Luminance(b);
  return (std::max(la, lb) + 0.05f) / (std::min(la, lb) + 0.05f);
}
Rgb EnsureContrast(Rgb fg, const Rgb& bg, const Rgb& toward, float minRatio) {
  for (int i = 0; i < 12 && Contrast(fg, bg) < minRatio; ++i) fg = editor::palette::mixRgb(fg, toward, 0.25f);
  return fg;
}
}  // namespace old

// Os 4 presets e os 6 temas de theme.hpp (os dois que a janela pode receber), como paletas.
std::vector<editor::palette::Palette> AllPalettes() {
  namespace pl = editor::palette;
  std::vector<pl::Palette> out(pl::kPresets.begin(), pl::kPresets.end());
  for (const auto& t : editor::builtinThemes()) {
    pl::Custom c = pl::custom();
    const editor::Rgba b[5] = {t.base.bg, t.base.surface, t.base.text, t.base.accent, t.base.border};
    for (int i = 0; i < 5; ++i) c.base[i] = {b[i].x, b[i].y, b[i].z};
    pl::deriveTokens(c);
    out.push_back({t.key, c.token[0], c.token[1], c.token[2], c.token[3], c.token[4], c.token[5], c.token[6], c.token[7]});
  }
  return out;
}

// contrast_library_matches_editor_formula: bit a bit, todos os pares de cor de cada paleta.
void contrast_library_matches_editor_formula() {
  const auto pals = AllPalettes();
  int pairs = 0, ratio = 0, ensure = 0;
  for (const auto& p : pals) {
    const tc::Colors c = tc::From(p);
    const Rgb all[] = {c.panel, c.surface, c.text, c.textDim, c.accent, c.btn, c.btnHover, c.toggleOn, c.toggleOnText, c.hairline};
    for (const Rgb& a : all)
      for (const Rgb& b : all) {
        ++pairs;
        const float x = old::Contrast(a, b), y = tc::Contrast(a, b);
        if (std::memcmp(&x, &y, sizeof x) != 0) ++ratio;
        const Rgb u = old::EnsureContrast(a, b, c.text, 4.5f), v = tc::EnsureContrast(a, b, c.text, 4.5f);
        if (std::memcmp(&u, &v, sizeof u) != 0) ++ensure;
      }
  }
  std::printf("contraste: %zu paletas, %d pares\n", pals.size(), pairs);
  Check(pals.size() == 10 && pairs == 1000, "contrast_library_matches_editor_formula: 10 paletas, 1000 pares");
  Check(ratio == 0, "contrast_library_matches_editor_formula: razao igual bit a bit");
  Check(ensure == 0, "contrast_library_matches_editor_formula: EnsureContrast igual bit a bit");
}

}  // namespace

// Roda os testes: troca de tema muda cada token, assinatura muda com a paleta, Custom reage a cor-base e tokens ficam em 0..1.
int main() {
  contrast_library_matches_editor_formula();
  editor::palette::fade().enabled = false;   // aqui so importam as cores de cada tema; a troca animada tem teste proprio (test_ui_anim)
  // Escuro azul x Claro: todo token usado por janelas e barras muda (incluindo o erro).
  const tc::Colors dark = tc::From(editor::palette::kPresets[0]);
  const tc::Colors light = tc::From(editor::palette::kPresets[2]);
  for (const Named& n : kTokens) Check(Differ(dark.*(n.member), light.*(n.member)), std::string("Dark blue x Light muda: ") + n.name);
  Check(Differ(dark.error, light.error), "Dark blue x Light muda: error");
  Check(Differ(dark.bad, light.bad), "Dark blue x Light muda: bad (= erro do tema)");

  // Q-198: o ligado e um degrau de superficie, nao o destaque cheio; a bolinha de status tem tres cores distintas.
  for (std::size_t i = 0; i < editor::palette::kCount; ++i) {
    const tc::Colors c = tc::From(editor::palette::kPresets[i]);
    const std::string n = std::to_string(i);
    Check(Differ(c.toggleOn, c.accent) && Differ(c.toggleOn, c.btnOn), "toggleOn nao e o destaque cheio (" + n + ")");
    Check(tc::Contrast(c.toggleOnText, c.toggleOn) >= 4.5f, "texto do ligado tem contraste >= 4.5:1 (" + n + ")");
    Check(Differ(c.toggleOn, c.btn), "toggleOn se distingue do botao parado (" + n + ")");
    Check(Differ(c.hairline, c.panel) && Differ(c.hairline, c.text), "hairline fica entre painel e texto (" + n + ")");
    Check(Differ(c.good, c.warn) && Differ(c.warn, c.bad) && Differ(c.good, c.bad), "semaforo com tres cores (" + n + ")");
  }

  // Qualquer par de presets: o fundo, a superficie, o texto e o cabecalho da moldura mudam.
  for (std::size_t i = 0; i < editor::palette::kCount; ++i) {
    for (std::size_t j = i + 1; j < editor::palette::kCount; ++j) {
      const tc::Colors a = tc::From(editor::palette::kPresets[i]);
      const tc::Colors b = tc::From(editor::palette::kPresets[j]);
      const std::string pair = std::to_string(i) + " x " + std::to_string(j);
      Check(Differ(a.panel, b.panel), "painel difere (" + pair + ")");
      Check(Differ(a.headerActive, b.headerActive), "cabecalho difere (" + pair + ")");
      Check(Differ(a.field, b.field), "campo difere (" + pair + ")");
      Check(Differ(a.btn, b.btn), "botao difere (" + pair + ")");
      Check(tc::Signature(editor::palette::kPresets[i]) != tc::Signature(editor::palette::kPresets[j]), "assinatura difere (" + pair + ")");
    }
  }

  // Active() segue palette::active(): trocar o indice troca as cores, e voltar restaura.
  editor::palette::activeIndex() = 0;
  const tc::Colors a0 = tc::Active();
  const unsigned long long s0 = tc::Signature();
  editor::palette::activeIndex() = 2;
  const tc::Colors a2 = tc::Active();
  const unsigned long long s2 = tc::Signature();
  editor::palette::activeIndex() = 0;
  Check(Differ(a0.panel, a2.panel) && Differ(a0.headerActive, a2.headerActive) && Differ(a0.rowHover, a2.rowHover), "Active() depende do indice ativo");
  Check(s0 != s2, "Signature() muda com o tema");
  Check(tc::Signature() == s0 && !Differ(tc::Active().panel, a0.panel), "voltar ao tema restaura as cores");

  // Paleta Custom: mudar uma cor-base muda as cores derivadas e a assinatura.
  editor::palette::activeIndex() = editor::palette::kCustomIndex;
  const unsigned long long c0 = tc::Signature();
  const Rgb before = tc::Active().panel;
  editor::palette::custom().base[0] = Rgb{0.9f, 0.2f, 0.2f};
  editor::palette::deriveTokens(editor::palette::custom());
  Check(Differ(before, tc::Active().panel) && tc::Signature() != c0, "Custom: cor-base nova muda painel e assinatura");
  editor::palette::activeIndex() = 0;

  // Sem tokens fora de 0..1 (cor invalida pintaria errado).
  bool range = true;
  for (std::size_t i = 0; i < editor::palette::kCount; ++i) {
    const tc::Colors c = tc::From(editor::palette::kPresets[i]);
    const float ratio = tc::Contrast(c.helpBubble, c.headerActive);
    Check(ratio >= 3.0f, std::string("helpBubble contraste >= 3:1 sobre cabecalho em ") + editor::palette::kPresets[i].name);
    for (const Named& n : kTokens) {
      const Rgb& v = c.*(n.member);
      if (v.r < 0.f || v.r > 1.f || v.g < 0.f || v.g > 1.f || v.b < 0.f || v.b > 1.f || v.a < 0.f || v.a > 1.f) range = false;
    }
  }
  Check(range, "todos os tokens ficam em 0..1");

  std::printf("%s (%d falhas)\n", gFailures == 0 ? "OK" : "FALHOU", gFailures);
  return gFailures == 0 ? 0 : 1;
}
