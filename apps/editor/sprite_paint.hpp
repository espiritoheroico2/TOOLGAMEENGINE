#pragma once

// Pintura de pixels do Sprite Editor: pincel, borracha e balde sobre uma copia em memoria da imagem do sprite, e
// gravacao em PNG. A copia vive no Editor (nao no painel); o painel so entrega pontos em pixels da imagem.
//
// Como funciona:
//   begin:   copia os pixels da imagem do projeto (RGBA8) quando o caminho muda ou ainda nao ha copia.
//   apply:   pincel e borracha carimbam um quadrado de `size` pixels por ponto do traco; balde troca a regiao
//            conectada da mesma cor (so no clique, nunca no arraste).
//   savePng: grava o RGBA em PNG sem compressao (blocos "stored" do deflate). Simples e sem dependencia nova.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace editor::sprite_paint {

enum class Tool : std::uint8_t { Brush, Eraser, Fill };

// Estado da pintura. `rgba` e a copia editavel; `path` e o caminho relativo (ou absoluto) da imagem de origem.
struct State {
  bool active = false;           // o modo de pintura esta ligado (botoes Pincel, Borracha e Balde)
  Tool tool = Tool::Brush;
  std::uint8_t color[4] = {255, 255, 255, 255};
  int size = 1;                  // lado do pincel em pixels (1..32)
  std::string path;              // imagem que a copia representa
  int w = 0, h = 0;
  std::vector<std::uint8_t> rgba;
  bool dirty = false;            // a copia foi alterada e ainda nao foi gravada
  int lastX = -1, lastY = -1;    // ultimo ponto do traco em andamento (-1 = sem traco)
};

// Garante uma copia para `path` com as dimensoes dadas. Se a imagem mudou, descarta a copia anterior.
// `src` sao os pixels de origem (RGBA8, w x h). Retorna false se a fonte nao bate com o tamanho.
inline bool begin(State& s, const std::string& path, int w, int h, const std::vector<std::uint8_t>& src) {
  if (s.path == path && s.w == w && s.h == h && !s.rgba.empty()) return true;
  if (w <= 0 || h <= 0 || src.size() != static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4) return false;
  s.path = path; s.w = w; s.h = h; s.rgba = src; s.dirty = false;
  return true;
}

// Escreve a cor do pixel (x, y) respeitando a ferramenta. Fora da imagem nao faz nada.
inline void putPixel(State& s, int x, int y) {
  if (x < 0 || y < 0 || x >= s.w || y >= s.h) return;
  std::uint8_t* p = &s.rgba[(static_cast<std::size_t>(y) * static_cast<std::size_t>(s.w) + static_cast<std::size_t>(x)) * 4];
  if (s.tool == Tool::Eraser) { p[3] = 0; }
  else { p[0] = s.color[0]; p[1] = s.color[1]; p[2] = s.color[2]; p[3] = s.color[3]; }
  s.dirty = true;
}

// Carimba um quadrado de `size` pixels centrado em (x, y).
inline void stamp(State& s, int x, int y) {
  const int r0 = -(s.size - 1) / 2, r1 = s.size / 2;
  for (int dy = r0; dy <= r1; ++dy)
    for (int dx = r0; dx <= r1; ++dx) putPixel(s, x + dx, y + dy);
}

// Segmento entre dois pontos do traco (pontos intermediarios para o arraste nao deixar buracos).
inline void strokeSegment(State& s, int x0, int y0, int x1, int y1) {
  const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
  const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    stamp(s, x0, y0);
    if (x0 == x1 && y0 == y1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

// Balde: troca a regiao conectada de mesma cor (4 vizinhos) pela cor escolhida. Usa pilha explicita.
inline void fill(State& s, int x, int y) {
  if (x < 0 || y < 0 || x >= s.w || y >= s.h) return;
  const std::size_t start = (static_cast<std::size_t>(y) * static_cast<std::size_t>(s.w) + static_cast<std::size_t>(x)) * 4;
  const std::uint8_t target[4] = {s.rgba[start], s.rgba[start + 1], s.rgba[start + 2], s.rgba[start + 3]};
  if (target[0] == s.color[0] && target[1] == s.color[1] && target[2] == s.color[2] && target[3] == s.color[3]) return;
  std::vector<std::pair<int, int>> stack{{x, y}};
  while (!stack.empty()) {
    const auto [cx, cy] = stack.back();
    stack.pop_back();
    if (cx < 0 || cy < 0 || cx >= s.w || cy >= s.h) continue;
    std::uint8_t* p = &s.rgba[(static_cast<std::size_t>(cy) * static_cast<std::size_t>(s.w) + static_cast<std::size_t>(cx)) * 4];
    if (p[0] != target[0] || p[1] != target[1] || p[2] != target[2] || p[3] != target[3]) continue;
    p[0] = s.color[0]; p[1] = s.color[1]; p[2] = s.color[2]; p[3] = s.color[3];
    stack.push_back({cx + 1, cy}); stack.push_back({cx - 1, cy});
    stack.push_back({cx, cy + 1}); stack.push_back({cx, cy - 1});
  }
  s.dirty = true;
}

// CRC-32 (PNG) de um bloco de bytes, encadeavel pelo parametro `crc`.
inline std::uint32_t crc32(const std::uint8_t* d, std::size_t n, std::uint32_t crc = 0) {
  crc = ~crc;
  for (std::size_t i = 0; i < n; ++i) {
    crc ^= d[i];
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

inline void putBe32(std::vector<std::uint8_t>& out, std::uint32_t v) {
  out.push_back(static_cast<std::uint8_t>(v >> 24)); out.push_back(static_cast<std::uint8_t>(v >> 16));
  out.push_back(static_cast<std::uint8_t>(v >> 8));  out.push_back(static_cast<std::uint8_t>(v));
}

// Um pedaco PNG: tamanho, tipo, dados e CRC sobre tipo+dados.
inline void pngChunk(std::vector<std::uint8_t>& out, const char type[4], const std::vector<std::uint8_t>& data) {
  putBe32(out, static_cast<std::uint32_t>(data.size()));
  std::vector<std::uint8_t> body(type, type + 4);
  body.insert(body.end(), data.begin(), data.end());
  out.insert(out.end(), body.begin(), body.end());
  putBe32(out, crc32(body.data(), body.size()));
}

// Codifica RGBA8 (w x h, de cima para baixo) em PNG. Deflate em blocos "stored": arquivo maior, mas sem zlib.
inline std::vector<std::uint8_t> encodePng(int w, int h, const std::vector<std::uint8_t>& rgba) {
  std::vector<std::uint8_t> raw;   // cada linha: filtro 0 + pixels
  raw.reserve(static_cast<std::size_t>(h) * (static_cast<std::size_t>(w) * 4 + 1));
  for (int y = 0; y < h; ++y) {
    raw.push_back(0);
    const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(w) * 4;
    raw.insert(raw.end(), rgba.begin() + static_cast<std::ptrdiff_t>(row), rgba.begin() + static_cast<std::ptrdiff_t>(row + static_cast<std::size_t>(w) * 4));
  }
  // zlib: cabecalho 0x78 0x01, blocos stored de no maximo 65535 bytes, Adler-32 ao final.
  std::vector<std::uint8_t> z{0x78, 0x01};
  std::size_t pos = 0;
  do {
    const std::size_t len = std::min<std::size_t>(65535, raw.size() - pos);
    const bool last = pos + len == raw.size();
    z.push_back(last ? 1 : 0);
    z.push_back(static_cast<std::uint8_t>(len)); z.push_back(static_cast<std::uint8_t>(len >> 8));
    const std::uint16_t nlen = static_cast<std::uint16_t>(~len);
    z.push_back(static_cast<std::uint8_t>(nlen)); z.push_back(static_cast<std::uint8_t>(nlen >> 8));
    z.insert(z.end(), raw.begin() + static_cast<std::ptrdiff_t>(pos), raw.begin() + static_cast<std::ptrdiff_t>(pos + len));
    pos += len;
  } while (pos < raw.size());
  std::uint32_t a = 1, b = 0;
  for (std::uint8_t c : raw) { a = (a + c) % 65521u; b = (b + a) % 65521u; }
  putBe32(z, (b << 16) | a);

  std::vector<std::uint8_t> png{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  std::vector<std::uint8_t> ihdr;
  putBe32(ihdr, static_cast<std::uint32_t>(w)); putBe32(ihdr, static_cast<std::uint32_t>(h));
  ihdr.push_back(8); ihdr.push_back(6); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);   // 8 bits, RGBA
  pngChunk(png, "IHDR", ihdr);
  pngChunk(png, "IDAT", z);
  pngChunk(png, "IEND", {});
  return png;
}

// Grava o PNG no caminho dado. Retorna false se o arquivo nao pode ser aberto ou escrito.
inline bool savePng(const std::string& path, const State& s) {
  if (s.rgba.empty()) return false;
  const std::vector<std::uint8_t> png = encodePng(s.w, s.h, s.rgba);
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
  return static_cast<bool>(f);
}

} // namespace editor::sprite_paint
