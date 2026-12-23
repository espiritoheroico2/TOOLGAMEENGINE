// ToolEngine Editor - escape de texto para JSON (uma fonte so, usada pelo console, pelo MCP e pelo Sprite Editor).
// Header-only, so biblioteca padrao: sem SDL e sem editor, para qualquer modulo poder incluir.
#pragma once

#include <string>
#include <string_view>

namespace editor::json_text {

// Escapa conteudo para string JSON, sem aspas em volta. Cobre aspas, barra, controles < 0x20 (\n, \r, \t e \u00xx).
inline std::string jsonEscape(std::string_view s) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  out.reserve(s.size());
  for (char ch : s) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    switch (uc) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (uc < 0x20) {
          out += "\\u00";
          out.push_back(kHex[(uc >> 4) & 0x0f]);
          out.push_back(kHex[uc & 0x0f]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  return out;
}

}  // namespace editor::json_text
