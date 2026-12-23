// Lado de uma imagem de sprite digitado pelo usuario.
#pragma once
#include "tool/debug/debug.hpp"

#include <algorithm>
#include <charconv>
#include <string>

namespace editor {

// 1 a 8192 pixels. Texto que nao e um inteiro usa o padrao do projeto e avisa (TOOL-W162).
inline int parseSpriteSide(const std::string& text, int fallback) {
  long long v = 0;
  const char* end = text.data() + text.size();
  const auto r = std::from_chars(text.data(), end, v);
  if (r.ec == std::errc{} && r.ptr == end) return static_cast<int>(std::clamp(v, 1LL, 8192LL));
  tool::debug().report("TOOL-W162", tool::Severity::Warning, "Sprite size \"" + text + "\" is not a whole number; using " + std::to_string(fallback));
  return fallback;
}

}  // namespace editor
