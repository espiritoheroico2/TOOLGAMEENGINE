#pragma once

// Navegacao por teclado na grade/lista de Assets (puro, sem SDL).
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace editor::assets_keys {

enum class Key : std::uint8_t { Open, Rename, Delete, Up, Left, Right, Above, Below, Escape };

// Devolve o proximo indice selecionado ao usar as setas na grade/lista.
[[nodiscard]] inline std::size_t Step(std::size_t i, std::size_t count, int cols, Key k) noexcept {
  if (count == 0) return 0;
  const std::size_t c = static_cast<std::size_t>(std::max(1, cols));
  if (i >= count) i = 0;
  switch (k) {
    case Key::Left: return i > 0 ? i - 1 : 0;
    case Key::Right: return (i + 1 < count) ? (i + 1) : (count - 1);
    case Key::Above: return i >= c ? (i - c) : i;
    case Key::Below: return (i + c < count) ? (i + c) : i;
    default: return i;
  }
}

}  // namespace editor::assets_keys
