// Procura variavel `static` que muda em um script C++. Dois objetos com o mesmo arquivo dividem essa variavel.
#pragma once
#include <string>
#include <string_view>

namespace editor {

// Nome da primeira `static` que nao e constante nem funcao; vazio se nao ha. `line` recebe a linha (a partir de 1).
inline std::string sharedStatic(std::string_view src, int& line) {
  constexpr std::string_view kBlank = " \t\r";
  line = 0;
  for (std::size_t at = 0; at < src.size();) {
    std::size_t nl = src.find('\n', at);
    if (nl == std::string_view::npos) nl = src.size();
    std::string_view l = src.substr(at, nl - at);
    at = nl + 1;
    ++line;
    const std::size_t first = l.find_first_not_of(kBlank);
    if (first == std::string_view::npos) continue;
    l.remove_prefix(first);
    if (l.rfind("static ", 0) != 0) continue;
    l = l.substr(0, l.find("//"));
    const std::size_t end = l.find_first_of("=;[{(");
    if (end == std::string_view::npos || l[end] == '(') continue;   // funcao, ou declaracao em varias linhas
    std::string_view decl = l.substr(7, end - 7);
    if (decl.find("const") != std::string_view::npos) continue;   // const e constexpr
    const std::size_t last = decl.find_last_not_of(kBlank);
    if (last == std::string_view::npos) continue;
    decl = decl.substr(0, last + 1);
    const std::size_t name = decl.find_last_of(" \t*&>");
    return std::string(name == std::string_view::npos ? decl : decl.substr(name + 1));
  }
  line = 0;
  return {};
}

}  // namespace editor
