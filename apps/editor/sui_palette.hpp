#pragma once

// Paleta da interface SpriteUI: tokens de cor em um lugar so. Sem dependencia de SpriteUI, para o
// teste (tests/test_sui_palette.cpp) rodar sem janela. sui_panel.hpp converte para o espaco de cor da SpriteUI.
//
// Padrao: "Azul escuro" (tom das referencias em docs/imagens). A troca pelo usuario vai na aba
// Configuracoes > Appearance (ligada: as molduras e os paineis SpriteUI leem palette::active() a cada quadro).
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace editor::palette {

struct Rgb {
  float r = 0.f, g = 0.f, b = 0.f, a = 1.f;   // sRGB, sem pre-multiplicar
};

struct Palette {
  const char* name;   // chave de traducao (T(name))
  Rgb panel;          // fundo do corpo da janela
  Rgb surface;        // campos, cartoes e trilhos
  Rgb text;           // texto principal
  Rgb textDim;        // rotulos e dicas
  Rgb accent;         // botoes marcados e destaque
  Rgb scroll;         // polegar da barra de rolagem
  Rgb border;         // contorno e separadores
  Rgb error;          // erros e avisos
};

inline constexpr std::size_t kCount = 4;

// Presets. Ordem fixa: o indice e o que a aba Appearance grava.
// Paletas refinadas segundo Apple HIG / WCAG AA (contraste >= 4.5:1, superficies com hierarquia limpa, sem saturacao excessiva).
inline constexpr std::array<Palette, kCount> kPresets{{
    // Dark blue (padrao): midnight-slate moderno (estilo macOS Sequoia / UE5), sem distorcer cores da viewport 3D.
    {"Dark blue",
     {0.075f, 0.088f, 0.118f}, {0.118f, 0.136f, 0.178f}, {0.935f, 0.948f, 0.972f}, {0.615f, 0.660f, 0.745f},
     {0.220f, 0.560f, 0.980f}, {0.360f, 0.420f, 0.540f}, {0.200f, 0.235f, 0.305f}, {0.960f, 0.360f, 0.360f}},
    // Graphite: estudio neutro (zero color cast para iluminacao/materiais PBR).
    {"Graphite",
     {0.085f, 0.090f, 0.102f}, {0.132f, 0.140f, 0.158f}, {0.935f, 0.940f, 0.952f}, {0.605f, 0.620f, 0.655f},
     {0.235f, 0.565f, 0.985f}, {0.380f, 0.405f, 0.460f}, {0.220f, 0.232f, 0.260f}, {0.960f, 0.360f, 0.360f}},
    // Light: tema claro limpo estilo macOS.
    {"Light",
     {0.945f, 0.950f, 0.962f}, {0.992f, 0.994f, 0.998f}, {0.095f, 0.105f, 0.125f}, {0.360f, 0.385f, 0.435f},
     {0.140f, 0.460f, 0.920f}, {0.580f, 0.610f, 0.670f}, {0.800f, 0.815f, 0.845f}, {0.820f, 0.180f, 0.180f}},
    // Night: OLED profundo para longas sessoes no escuro.
    {"Night",
     {0.042f, 0.046f, 0.058f}, {0.082f, 0.090f, 0.110f}, {0.915f, 0.925f, 0.945f}, {0.580f, 0.605f, 0.665f},
     {0.310f, 0.570f, 1.000f}, {0.320f, 0.355f, 0.430f}, {0.165f, 0.180f, 0.215f}, {0.960f, 0.380f, 0.380f}},
}};

// Paleta personalizada (Configuracoes > Appearance > Custom). 5 cores-base geram os 8 tokens;
// a lista avancada troca um token sem mexer nos outros. Trocar uma cor-base recalcula todos os tokens.
inline constexpr std::size_t kCustomIndex = kCount;   // indice da paleta Custom (depois das prontas)
inline constexpr std::size_t kTokenCount = 8;
inline constexpr std::size_t kBaseCount = 5;
inline constexpr const char* kBaseNames[kBaseCount] = {"Background", "Surface", "Text", "Accent", "Border"};
inline constexpr const char* kTokenNames[kTokenCount] = {"Panel", "Surface", "Text", "Dim text", "Accent", "Scroll", "Border", "Error"};

struct Custom {
  Rgb base[kBaseCount];     // bg, surface, text, accent, border
  Rgb token[kTokenCount];   // panel, surface, text, textDim, accent, scroll, border, error (ordem de Palette)
};

inline Rgb mixRgb(const Rgb& a, const Rgb& b, float t) {
  return Rgb{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1.f};
}

// HIG / WCAG: escolhe texto escuro ou claro automaticamente para manter contraste >= 4.5:1 sobre destaque (ex.: amarelo High Contrast).
inline Rgb textOn(const Rgb& bg) noexcept {
  const float luma = 0.2126f * bg.r + 0.7152f * bg.g + 0.0722f * bg.b;
  return luma > 0.45f ? Rgb{0.04f, 0.05f, 0.07f, 1.f} : Rgb{0.97f, 0.98f, 1.0f, 1.f};
}

// Tom suave para abas laterais de camadas do usuario (6 cores-base sobre surface, WCAG >= 4.5:1 nos presets).
inline Rgb layerTabColor(std::uint32_t id, bool selected, const Palette& p) {
  static constexpr std::array<Rgb, 6> kBase{{
      {0.28f, 0.56f, 0.96f}, {0.26f, 0.78f, 0.48f}, {0.92f, 0.68f, 0.22f},
      {0.64f, 0.44f, 0.94f}, {0.92f, 0.42f, 0.38f}, {0.24f, 0.76f, 0.84f},
  }};
  const bool light = (0.2126f * p.surface.r + 0.7152f * p.surface.g + 0.0722f * p.surface.b) > 0.5f;
  const float t = selected ? (light ? 0.24f : 0.28f) : (light ? 0.14f : 0.16f);
  return mixRgb(p.surface, kBase[id % kBase.size()], t);
}

// Recalcula os tokens a partir das cores-base (o erro fica como no preset). Usado ao trocar uma cor-base.
inline void deriveTokens(Custom& c) {
  const Rgb& bg = c.base[0];
  c.token[0] = bg;
  c.token[1] = c.base[1];
  c.token[2] = c.base[2];
  c.token[3] = mixRgb(bg, c.base[2], 0.5f);
  c.token[4] = c.base[3];
  c.token[5] = c.base[3];
  c.token[6] = c.base[4];
  c.token[7] = kPresets[0].error;
}

// Estado da paleta personalizada. Comeca igual ao padrao (Azul escuro).
inline Custom& custom() {
  static Custom c = [] {
    Custom out{};
    const Palette& p = kPresets[0];
    out.base[0] = p.panel; out.base[1] = p.surface; out.base[2] = p.text; out.base[3] = p.accent; out.base[4] = p.border;
    out.token[0] = p.panel; out.token[1] = p.surface; out.token[2] = p.text; out.token[3] = p.textDim;
    out.token[4] = p.accent; out.token[5] = p.scroll; out.token[6] = p.border; out.token[7] = p.error;
    return out;
  }();
  return c;
}

// Indice da paleta em uso. Padrao 0 (Azul escuro); kCustomIndex = personalizada.
inline std::size_t& activeIndex() {
  static std::size_t index = 0;
  return index;
}

// Paleta escolhida (sem transicao). Indice invalido cai no padrao.
inline Palette target() {
  const std::size_t i = activeIndex();
  if (i == kCustomIndex) {
    const Custom& c = custom();
    return Palette{"Custom", c.token[0], c.token[1], c.token[2], c.token[3], c.token[4], c.token[5], c.token[6], c.token[7]};
  }
  return kPresets[i < kCount ? i : 0];
}

// Troca de tema suave: active() mistura a paleta anterior com a nova por ~0,2 s. A mistura e injetavel
// (ui_anim_color.hpp liga OKLab); aqui o padrao e linear, para o teste rodar sem a SpriteUI.
using MixFn = Rgb (*)(const Rgb&, const Rgb&, float);
inline MixFn& mixHook() {
  static MixFn f = &mixRgb;
  return f;
}
struct Fade {
  Palette from{}, to{};
  float t = 1.f;          // 0..1 (progresso linear)
  float duration = 0.2f;
  bool enabled = true;    // false = troca instantanea
  bool init = false;
};
inline Fade& fade() {
  static Fade f;
  return f;
}
inline bool sameRgb(const Rgb& a, const Rgb& b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }
inline bool samePalette(const Palette& a, const Palette& b) {
  return sameRgb(a.panel, b.panel) && sameRgb(a.surface, b.surface) && sameRgb(a.text, b.text) && sameRgb(a.textDim, b.textDim) &&
         sameRgb(a.accent, b.accent) && sameRgb(a.scroll, b.scroll) && sameRgb(a.border, b.border) && sameRgb(a.error, b.error);
}
inline Palette blendPalette(const Palette& a, const Palette& b, float t) {
  const MixFn m = mixHook();
  return Palette{b.name, m(a.panel, b.panel, t), m(a.surface, b.surface, t), m(a.text, b.text, t), m(a.textDim, b.textDim, t),
                 m(a.accent, b.accent, t), m(a.scroll, b.scroll, t), m(a.border, b.border, t), m(a.error, b.error, t)};
}
inline Palette shown() {
  const Fade& f = fade();
  if (f.t >= 1.f) return f.to;
  const float k = 1.f - (1.f - f.t) * (1.f - f.t) * (1.f - f.t);   // ease-out cubica (igual ao EaseOutCubic da SpriteUI)
  return blendPalette(f.from, f.to, k);
}

// Paleta em uso: a escolhida, ou a mistura enquanto a troca anima. Chamada muitas vezes por quadro: so compara e mistura.
inline Palette active() {
  Fade& f = fade();
  const Palette raw = target();
  if (!f.init) {
    f.from = f.to = raw;
    f.t = 1.f;
    f.init = true;
  } else if (!samePalette(raw, f.to)) {
    f.from = shown();   // troca no meio de outra troca: parte da cor que esta na tela
    f.to = raw;
    f.t = f.enabled ? 0.f : 1.f;
  }
  return shown();
}

// Avanca a troca de tema (uma vez por quadro). Devolve true enquanto ainda anima (pede outro quadro).
inline bool tickFade(float dt) {
  Fade& f = fade();
  if (f.t >= 1.f) return false;
  f.t = !f.enabled || f.duration <= 0.f ? 1.f : std::min(1.f, f.t + std::max(0.f, dt) / f.duration);
  return f.t < 1.f;
}

}  // namespace editor::palette
