#pragma once

// Canvas: contêiner de UI com posicao por ancora e tamanho que pode acompanhar a tela. Este arquivo so tem dados
// simples (sem alocacao, sem ponteiros, sem funcoes virtuais) e as contas de layout. O componente que guarda um
// Canvas no ECS e o sistema que o atualiza ficam no editor e no runtime; a regra de calculo fica aqui, para ser a
// mesma nos dois.
//
// Dados e calculo:
//   - Layout: ancora (fracao da tela, 0 a 1), deslocamento e tamanho em pixels de referencia.
//   - Resize::Follow: o tamanho em pixels fica fixo; so a posicao acompanha a ancora ao mudar a resolucao.
//   - Resize::Scale: o canvas encolhe ou cresce com a tela (fator = tela / referencia, por eixo).
//   - Scale (escala do elemento): multiplica o tamanho por um fator a partir do centro do retangulo. Fica de fora
//     do modo Resize: serve para animar um elemento crescendo e diminuindo sem mexer na ancora nem no tamanho base.
//   - Cache: guarda o retangulo calculado. Refresh so recalcula quando o layout, a tela ou a referencia mudam,
//     e devolve false quando o retangulo ja estava valido (o custo por quadro de um canvas parado e uma comparacao).
//
// Exemplo: um popup com ancora no centro (0.5, 0.5), deslocamento (10, 0) e 200x100 px de referencia. Na tela de
// 1000x800 (a referencia), o retangulo e x=510, y=400, 200x100. Trocando para 2000x1600 em modo Scale, ele vira
// x=1010, y=800, 400x200; em modo Follow, continua 200x100 em x=1010, y=800. Com scale = 2 na tela de referencia,
// o retangulo vira 400x200 e cresce a partir do centro: x=410, y=350.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tool::canvas {

// Cor empacotada como RGBA de 8 bits (byte baixo = vermelho), igual ao formato usado pelo editor.
using Color = std::uint32_t;
inline constexpr Color Rgba(unsigned r, unsigned g, unsigned b, unsigned a = 255) noexcept {
  return (r & 0xffu) | ((g & 0xffu) << 8) | ((b & 0xffu) << 16) | ((a & 0xffu) << 24);
}
inline constexpr Color kTransparent = 0u;   // fundo transparente: so os filhos aparecem

enum class Resize : std::uint8_t {
  Follow,   // tamanho fixo em pixels; a ancora move a posicao
  Scale,    // encolhe e cresce com a tela
};

struct Screen {
  float w = 1920.f;
  float h = 1080.f;
};

struct Rect {
  float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
};

struct Layout {
  float anchorX = 0.5f, anchorY = 0.5f;   // ancora em fracao da tela (0 a 1)
  float offsetX = 0.f, offsetY = 0.f;     // deslocamento a partir da ancora, em pixels de referencia
  float width = 320.f, height = 240.f;    // tamanho em pixels de referencia
  Resize resize = Resize::Follow;
  float scale = 1.f;                      // escala do elemento, a partir do centro (1 = tamanho normal)
};

struct Style {
  float radius = 0.f;          // cantos arredondados (0 = reto)
  float borderWidth = 0.f;     // espessura da borda (0 = sem borda)
  Color background = kTransparent;
  Color border = Rgba(255, 255, 255);
};

enum class Anchor9 : std::uint8_t {
  TopLeft = 0,
  TopCenter = 1,
  TopRight = 2,
  MiddleLeft = 3,
  MiddleCenter = 4,
  MiddleRight = 5,
  BottomLeft = 6,
  BottomCenter = 7,
  BottomRight = 8
};

inline void anchorFactors(Anchor9 anchor, float& ax, float& ay) noexcept {
  const int idx = std::clamp(static_cast<int>(anchor), 0, 8);
  const int col = idx % 3;
  const int row = idx / 3;
  ax = col == 0 ? 0.f : (col == 1 ? 0.5f : 1.f);
  ay = row == 0 ? 0.f : (row == 1 ? 0.5f : 1.f);
}

// Resolve retangulo ancorado dentro da area util (viewport descontado safeMargin em cada borda) sem deformar elemW/elemH.
[[nodiscard]] inline Rect resolveAnchoredRect(float viewportW, float viewportH, float safeMargin, Anchor9 anchor,
                                              float offsetX, float offsetY, float elemW, float elemH) noexcept {
  const float vw = std::isfinite(viewportW) ? std::max(0.f, viewportW) : 0.f;
  const float vh = std::isfinite(viewportH) ? std::max(0.f, viewportH) : 0.f;
  const float sm = std::isfinite(safeMargin) ? std::max(0.f, safeMargin) : 0.f;
  const float mx = std::min(sm, vw * 0.5f);
  const float my = std::min(sm, vh * 0.5f);
  const float innerW = std::max(0.f, vw - 2.f * mx);
  const float innerH = std::max(0.f, vh - 2.f * my);
  const float ew = std::isfinite(elemW) ? std::max(0.f, elemW) : 0.f;
  const float eh = std::isfinite(elemH) ? std::max(0.f, elemH) : 0.f;
  float ax = 0.f, ay = 0.f;
  anchorFactors(anchor, ax, ay);
  const float ox = std::isfinite(offsetX) ? offsetX : 0.f;
  const float oy = std::isfinite(offsetY) ? offsetY : 0.f;
  return {mx + ax * (innerW - ew) + ox, my + ay * (innerH - eh) + oy, ew, eh};
}

// Fator de escala de um eixo: 1 fora do modo Scale ou com referencia invalida (evita divisao por zero).
[[nodiscard]] inline float ScaleFactor(float screenSize, float refSize, Resize mode) noexcept {
  if (mode != Resize::Scale || refSize <= 0.f) return 1.f;
  return screenSize / refSize;
}

// Retangulo do canvas na tela. ref = resolucao em que o layout foi definido.
[[nodiscard]] inline Rect Compute(const Layout& l, Screen screen, Screen ref) noexcept {
  const float sx = ScaleFactor(screen.w, ref.w, l.resize);
  const float sy = ScaleFactor(screen.h, ref.h, l.resize);
  Rect r;
  const float w = l.width * sx;
  const float h = l.height * sy;
  r.x = l.anchorX * screen.w + l.offsetX * sx;
  r.y = l.anchorY * screen.h + l.offsetY * sy;
  // Escala a partir do centro: o canto sobe e desce na mesma medida em que o tamanho muda.
  const float k = l.scale > 0.f ? l.scale : 1.f;   // escala invalida (zero ou negativa) vira 1
  r.w = w * k;
  r.h = h * k;
  r.x += (w - r.w) * 0.5f;
  r.y += (h - r.h) * 0.5f;
  return r;
}

[[nodiscard]] inline bool SameLayout(const Layout& a, const Layout& b) noexcept {
  return a.anchorX == b.anchorX && a.anchorY == b.anchorY && a.offsetX == b.offsetX && a.offsetY == b.offsetY &&
         a.width == b.width && a.height == b.height && a.resize == b.resize && a.scale == b.scale;
}

[[nodiscard]] inline bool SameScreen(Screen a, Screen b) noexcept { return a.w == b.w && a.h == b.h; }

// Ultimo calculo guardado. valid = false ate o primeiro Refresh.
struct Cache {
  Rect rect{};
  Layout layout{};
  Screen screen{};
  Screen ref{};
  bool valid = false;
};

// Recalcula o retangulo so se a entrada mudou. Devolve true se recalculou (para contar o trabalho feito).
inline bool Refresh(Cache& c, const Layout& l, Screen screen, Screen ref) noexcept {
  if (c.valid && SameLayout(c.layout, l) && SameScreen(c.screen, screen) && SameScreen(c.ref, ref)) return false;
  c.rect = Compute(l, screen, ref);
  c.layout = l;
  c.screen = screen;
  c.ref = ref;
  c.valid = true;
  return true;
}

}  // namespace tool::canvas
