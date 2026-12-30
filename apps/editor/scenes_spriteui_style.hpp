#pragma once

// Medidas e cores da janela Scenes (separados de scenes_spriteui.hpp para manter o arquivo abaixo da Lei 13).
#include "file_panel_colors.hpp"
#include "ui_style.hpp"

#include "SpriteUi/Rendering/DrawList.hpp"
#include "SpriteUi/Rendering/SpriteInstanceGPU.hpp"

#include <cstddef>

namespace editor::scenesui {

namespace SU = ToolEngine::SpriteUi;
namespace SR = ToolEngine::SpriteUi::Rendering;

// Medidas fixas da janela Scenes (margens, alturas de linha e botao, limites de linhas e assets).
struct Theme {
  static constexpr float kPanelWidth = 680.f;
  // Q-198: tudo na grade de 4 px; dentro de um grupo (botoes da barra) 4, entre grupos (linhas do painel) 8.
  static constexpr float kPadding = 12.f;
  static constexpr float kGap = 8.f;              // entre grupos (linhas do painel)
  static constexpr float kGapIn = 4.f;            // dentro de um grupo (botoes da mesma barra)
  static constexpr float kLabelHeight = 20.f;
  static constexpr float kFieldHeight = 32.f;
  static constexpr float kButtonHeight = editor::ui_type::kBarH;
  static constexpr float kButtonWidth = 96.f;     // largura unica dos botoes da barra (nao esticam: todos iguais)
  static constexpr float kEditButtonWidth = 96.f;   // Confirmar e Cancelar, ao lado do campo de nome
  static constexpr float kAssignWidth = 120.f;      // Assign asset, na linha do titulo dos assets
  static constexpr float kRowHeight = editor::ui_type::kRow;   // mesma linha da Hierarchy e do Assets
  static constexpr std::size_t kMaxRows = 6;      // cenas visiveis na janela solta (o resto rola depois); acoplada, a lista preenche
  static constexpr std::size_t kPoolRows = 48;    // Q-211: linhas criadas; so as que cabem na lista ficam visiveis
  static constexpr std::size_t kMinRows = 3;      // a lista nunca fica menor que isto (a janela rola abaixo disso)
  static constexpr std::size_t kMaxAssets = 4;    // assets visiveis
  static constexpr float kRemoveWidth = 28.f;
  static constexpr float kAssetNameWidth = 596.f;
  static constexpr float kFontSize = 12.f;
  static constexpr float kLabelSize = 12.f;
  static constexpr float kTitleSize = editor::ui_type::kTitle;   // titulo da moldura: mesmo tamanho das outras janelas
  static constexpr float kFieldInset = 8.f;
  static constexpr float kGripWidth = 14.f;   // mesmo valor de UIWindowComponent::gripWidth
  static constexpr float kHelpSize = 22.f;    // diametro do "?" (padrao unico do editor)
  static constexpr float kHelpGap = 4.f;      // entre grip, "?" e titulo
  static constexpr float kGearSize = 18.f;    // lado do icone de engrenagem ao lado do nome da cena
  static constexpr float kPopupWidth = 380.f; // largura da janelinha de config da cena
  static constexpr std::size_t kPopupMaxPresets = 5;  // configs visiveis na janelinha (alem de "Padrao do jogo")
  // Filhos do painel: barra do nome (com Rename), barra de acoes, linha do campo de nome (com Confirmar e Cancelar),
  // status, lista de cenas, linha do titulo dos assets (com Assign) e os assets.
  static constexpr std::size_t kChildren = 6 + kMaxAssets;
  static constexpr float kFixedHeight =   // tudo que nao e lista, mais os intervalos
      2.f * kPadding + 4.f * kButtonHeight + kLabelHeight + static_cast<float>(kMaxAssets) * kRowHeight +
      static_cast<float>(kChildren - 1) * kGap;
  static constexpr float kPanelHeight = kFixedHeight + static_cast<float>(kMaxRows) * kRowHeight;   // janela solta
  static constexpr float kMinPanelHeight = kFixedHeight + static_cast<float>(kMinRows) * kRowHeight;
};

using Colors = editor::file_panel_colors::Colors;
inline Colors PaletteColors() { return editor::file_panel_colors::FromPalette(); }

// Fundo "sem cor" dos grupos e rotulos: o visual padrao da SpriteUI e BRANCO opaco; transparente deixa ver o fundo.
inline SU::Vec4 ClearTint() { return SU::Vec4{0.f, 0.f, 0.f, 0.f}; }

// Cor sRGB comum -> linear pre-multiplicado do renderizador SpriteUI.
inline SU::Vec4 Srgb(float r, float g, float b, float a = 1.f) {
  return SR::SrgbStraightToLinearPremultiplied({r, g, b, a});
}

}  // namespace editor::scenesui
