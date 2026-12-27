#pragma once
// Estilo da interface que o usuario escolhe em Configuracoes > Appearance: raio dos botoes, raio das janelas e escala
// do texto. Sao valores globais, lidos a cada quadro pelas molduras e pelos paineis SpriteUI. Os padroes sao o visual
// de antes (raio 6 nos botoes, 8 nas janelas, texto 100%). Persistidos em editor_settings.json.
#include "SpriteUi/Text/UIScale.hpp"
#include "settings_model.hpp"

namespace editor::ui_style {

[[nodiscard]] inline float& buttonRadius() {
  static float value = 6.f;
  return value;
}
// Raio padrao unico das janelas (px): ui_style, settings_model, leitura do arquivo e Settings usam este valor.
inline constexpr float kDefaultWindowRadius = 8.f;
[[nodiscard]] inline float& windowRadius() {
  static float value = kDefaultWindowRadius;
  return value;
}
// Escala que a SpriteUI le a cada quadro: texto do usuario x escala da interface (UI scale). Atualizada por refreshScale().
[[nodiscard]] inline float& textScale() {
  static float value = 1.f;
  return value;
}
// Tamanho de texto escolhido em Appearance > Interface text size (sem a escala da interface).
[[nodiscard]] inline float& textSetting() {
  static float value = 1.f;
  return value;
}
// Fator da escala da interface (UI scale / padrao 125%): 1 no padrao, maior aumenta os elementos.
[[nodiscard]] inline float& interfaceFactor() {
  static float value = 1.f;
  return value;
}
inline void refreshScale() {
  textScale() = ToolEngine::SpriteUi::Text::ComposedUIScale(textSetting(), interfaceFactor());
}

// Tamanho de fonte da interface: o tamanho base vezes a escala do texto.
[[nodiscard]] inline float uiFont(float base) { return base * textScale(); }
// Altura da barra de menu e da barra de status (SpriteUI).
[[nodiscard]] inline float barHeight() { return 32.f * textScale(); }

}  // namespace editor::ui_style

// Q-198: escala tipografica e grade de 4 px do editor inteiro, derivada de SpriteUi::Text::UITypographyMetrics.
namespace editor::ui_type {
inline constexpr ToolEngine::SpriteUi::Text::UITypographyMetrics kMetrics{};
inline constexpr float kCaption = kMetrics.caption;     // legendas, teclas de atalho, notas
inline constexpr float kBody = kMetrics.body;           // rotulos, linhas, botoes, abas
inline constexpr float kTitle = kMetrics.title;         // titulos de janela e de secao (negrito)
inline constexpr float kRow = kMetrics.rowHeight;       // linha de lista
inline constexpr float kControlH = kMetrics.controlHeight; // botao de barra, campo
inline constexpr float kBarH = kMetrics.barHeight;      // barra de ferramentas
inline constexpr float kGapIn = kMetrics.gapInner;      // espaco dentro de um grupo
inline constexpr float kGapOut = kMetrics.gapOuter;     // espaco entre grupos
inline constexpr float kBold = kMetrics.boldOffset;     // deslocamento da segunda passada do negrito
}  // namespace editor::ui_type
