#pragma once
// Auxiliares compartilhados pelas janelas SpriteUI de grafo e de simulacao (Shader Graph, Fluid, curvas do SSS).
// Sao so funcoes de texto e de apagar caractere UTF-8, para cada janela nao repetir a mesma conta.

#include <cstdio>
#include <string>

namespace editor::panel_common {

// Numero com ate 6 casas significativas (%g), para mostrar nos campos.
inline std::string numberText(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%g", v);
  return buf;
}

// Apaga o ultimo caractere UTF-8 (inteiro, nao so o ultimo byte).
inline void popUtf8(std::string& s) {
  if (s.empty()) return;
  std::size_t i = s.size() - 1;
  while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) --i;
  s.erase(i);
}

}  // namespace editor::panel_common
