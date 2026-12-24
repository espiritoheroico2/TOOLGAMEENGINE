#pragma once

// Como a Scene mostra o objeto selecionado: contorno da forma, caixa ou nada. Guardado em editor_settings.json.

#include <string>

namespace editor {

enum class SelectionStyle : unsigned char { Outline = 0, Box = 1, None = 2 };

inline constexpr const char* kSelectionStyleIds[3] = {"outline", "box", "none"};              // no arquivo
inline constexpr const char* kSelectionStyleNames[3] = {"Outline", "Box", "Nothing"};        // na tela (T)

[[nodiscard]] constexpr SelectionStyle nextStyle(SelectionStyle s) { return static_cast<SelectionStyle>((static_cast<int>(s) + 1) % 3); }
[[nodiscard]] constexpr SelectionStyle styleAt(int i) { return i >= 0 && i < 3 ? static_cast<SelectionStyle>(i) : SelectionStyle::Outline; }

// Texto do arquivo. Vazio ou desconhecido: vale a opcao antiga (showSelectionOutline; desligada = nada).
[[nodiscard]] inline SelectionStyle styleFrom(const std::string& id, bool oldShown = true) {
  for (int i = 0; i < 3; ++i) if (id == kSelectionStyleIds[i]) return static_cast<SelectionStyle>(i);
  return oldShown ? SelectionStyle::Outline : SelectionStyle::None;
}

}  // namespace editor
