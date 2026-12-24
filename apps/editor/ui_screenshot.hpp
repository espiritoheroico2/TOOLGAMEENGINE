// Captura da janela do editor em arquivo: --screenshot (linha de comando) e view.screenshot (Console e MCP).
// So o laco principal enxerga o quadro pronto: quem quer uma captura deixa o pedido em request() e recebe a resposta por done.
#pragma once

#include "sprite_paint.hpp"   // encodePng
#include "tool/core/types.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace editor::shot {

struct Pixels {
  std::vector<tool::u8> rgba;
  tool::u32 w = 0, h = 0;
};
using Grab = std::function<bool(Pixels&)>;

// Grava PNG (extensao .png) ou PPM (qualquer outra). O alfa da janela nao interessa: sai opaco.
inline bool write(const std::filesystem::path& path, Pixels& px) {
  const std::size_t n = static_cast<std::size_t>(px.w) * px.h;
  if (n == 0 || px.rgba.size() < n * 4) return false;
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  if (path.extension() == ".png") {
    for (std::size_t i = 0; i < n; ++i) px.rgba[i * 4 + 3] = 255;
    const auto png = sprite_paint::encodePng(static_cast<int>(px.w), static_cast<int>(px.h), px.rgba);
    f.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
  } else {
    std::vector<char> rgb(n * 3);
    for (std::size_t i = 0; i < n; ++i) for (std::size_t c = 0; c < 3; ++c) rgb[i * 3 + c] = static_cast<char>(px.rgba[i * 4 + c]);
    f << "P6\n" << px.w << ' ' << px.h << "\n255\n";
    f.write(rgb.data(), static_cast<std::streamsize>(rgb.size()));
  }
  return static_cast<bool>(f);
}

inline bool save(const std::filesystem::path& path, const Grab& grab, Pixels* out = nullptr) {
  Pixels px;
  const bool ok = grab(px) && write(path, px);
  if (out) *out = std::move(px);
  return ok;
}

// Sem GPU na interface: le o alvo do SDL antes do Present.
inline bool readRenderer(SDL_Renderer* renderer, Pixels& px) {
  SDL_Surface* raw = SDL_RenderReadPixels(renderer, nullptr);
  SDL_Surface* img = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
  SDL_DestroySurface(raw);
  if (!img) return false;
  px.w = static_cast<tool::u32>(img->w);
  px.h = static_cast<tool::u32>(img->h);
  const std::size_t row = static_cast<std::size_t>(px.w) * 4;
  px.rgba.resize(row * px.h);
  for (tool::u32 y = 0; y < px.h; ++y)
    SDL_memcpy(px.rgba.data() + y * row, static_cast<const tool::u8*>(img->pixels) + static_cast<std::size_t>(y) * static_cast<std::size_t>(img->pitch), row);
  SDL_DestroySurface(img);
  return true;
}

struct Request {
  std::filesystem::path path;   // vazio = nenhum pedido
  std::function<void(bool ok, tool::u32 w, tool::u32 h)> done;

  // Laco principal, com o quadro desenhado.
  void serve(const Grab& grab) {
    if (path.empty()) return;
    Pixels px;
    const bool ok = save(std::exchange(path, {}), grab, &px);
    if (const auto fn = std::exchange(done, nullptr)) fn(ok, px.w, px.h);
  }
};

inline Request& request() {
  static Request r;
  return r;
}

}  // namespace editor::shot
