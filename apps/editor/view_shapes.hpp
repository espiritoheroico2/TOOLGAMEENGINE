#pragma once

// Formas da Scene e do Jogo antes de desenhar. Quem monta a vista (grade, gizmo, particulas, objetos cortados,
// formas de fisica, UI do jogo) so grava formas numa ShapeList, em pixels da janela. O painel (view_painter.hpp) le a lista e desenha tudo em um lote por textura. A ordem de gravacao e a
// ordem de pintura: o que e gravado depois fica por cima.
//
// Exemplo: o eixo vermelho do objeto Caixa azul selecionado e uma linha de (300, 200) a (340, 200), grossa de 2 px.
// Uma Caixa azul com a UI "Vida" por cima e gravada depois, entao o texto "Vida" aparece sobre o retangulo.
// Um painel (fundo de janela flutuante ou de menu) e gravado com panel(): o que vem depois dele fica por cima.
//
// Cores: RGBA empacotado no mesmo formato de IM_COL32 (byte baixo = vermelho), para as contas de cor antigas
// continuarem valendo sem mudanca.

#include "scene_view_model.hpp"   // Pixel
#include "SpriteUi/Rendering/ShapeList.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace editor::view {

using Pixel = scene_view_model::Pixel;
using Area = scene_view_model::Area;

using Color = ToolEngine::SpriteUi::Rendering::ShapeColor;

inline constexpr Color Rgba(int r, int g, int b, int a = 255) {
  return ToolEngine::SpriteUi::Rendering::PackRgba(
      static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g),
      static_cast<std::uint8_t>(b), static_cast<std::uint8_t>(a));
}

// Cor a partir de canais 0..1 (valores fora da faixa sao presos), delegada ao nativo.
inline Color rgbaF(float r, float g, float b, float a) {
  return ToolEngine::SpriteUi::Rendering::PackRgbaF(r, g, b, a);
}

enum class ShapeKind : std::uint8_t { Line, RoundRect, CircleFilled, Ring, Triangle, Text, Panel, Image, RoundRectTop, PushClip, PopClip };

// Uma forma. Campos sem uso no tipo ficam zerados: a/b = pontos, c = terceiro ponto (triangulo), r = raio, espessura
// ou largura maxima do texto, radius = cantos (retangulo e painel), size = fonte (texto), centered = texto centrado
// em a, edge = cor da borda (painel). text fica por ultimo: as formas que nao sao texto o deixam vazio.
struct Shape {
  ShapeKind kind = ShapeKind::Line;
  Pixel a{}, b{}, c{};
  float r = 0.f;
  float thickness = 1.f;
  float radius = 0.f;
  float size = 14.f;
  bool centered = false;
  Color color = 0;
  std::string text;
  Color edge = 0;
  bool middle = false;   // texto: a/y e o centro vertical da linha (a altura medida da fonte), nao o topo
  float wrap = 0.f;      // texto: largura de quebra de linha em pixels (0 = sem quebra); linhas nascem no pintor
  // Image: a/b = retangulo, text = caminho absoluto do arquivo, color = tinta (branco = imagem como esta).
  float alignX = 0.f, alignY = 0.f;   // texto: fracao da largura e da altura medidas que fica antes de `a` (0.5 = meio, 1 = fim)
  bool fit = false;      // Image: true = mantem a proporcao da imagem dentro do retangulo (centrada, sobra nas bordas)
};

// Retangulo de encaixe de uma imagem iw x ih numa caixa bw x bh, mantendo a proporcao e centrado (letterbox).
// Medidas invalidas (<= 0) devolvem a caixa inteira. Exemplo: imagem 200x100 em caixa 100x100 -> 100x50 em y = 25.
struct FitRect { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; };
inline FitRect fitAspect(float bw, float bh, float iw, float ih) {
  const auto r = ToolEngine::SpriteUi::Rendering::FitAspectRect({{0.f, 0.f}, {bw, bh}}, {iw, ih});
  return {r.position.x, r.position.y, r.size.x, r.size.y};
}

class ShapeList {
public:
  void line(Pixel a, Pixel b, float thickness, Color col) { add({ShapeKind::Line, a, b, {}, 0.f, thickness, 0.f, 0.f, false, col, {}}); }
  // Retangulo cheio (cantos arredondados se radius > 0).
  void rectFilled(Pixel a, Pixel b, Color col, float radius = 0.f) {
    add({ShapeKind::RoundRect, a, b, {}, 0.f, 0.f, radius, 0.f, false, col, {}});
  }
  // Retangulo cheio com apenas os dois cantos superiores arredondados (cabecalho de Window).
  void rectFilledTop(Pixel a, Pixel b, Color col, float radius = 0.f) {
    add({ShapeKind::RoundRectTop, a, b, {}, 0.f, 0.f, radius, 0.f, false, col, {}});
  }
  // Empilha um recorte (intersecao com o recorte atual) para conter elementos filhos; parear com popClip().
  void pushClip(Pixel a, Pixel b) { add({ShapeKind::PushClip, a, b, {}}); }
  void popClip() { add({ShapeKind::PopClip, {}, {}, {}}); }
  // Fundo de painel com borda (Elements::Panel da SpriteUI). Os textos gravados antes dele ficam embaixo dele.
  // thickness: espessura da borda em pixels (1 por padrao, como o painel da SpriteUi).
  void panel(Pixel a, Pixel b, float radius, Color fill, Color edge, float thickness = 1.f) {
    add({ShapeKind::Panel, a, b, {}, 0.f, thickness, radius, 0.f, false, fill, {}, edge});
  }
  void circleFilled(Pixel center, float r, Color col) { add({ShapeKind::CircleFilled, center, {}, {}, r, 0.f, 0.f, 0.f, false, col, {}}); }
  void circle(Pixel center, float r, Color col, float thickness) { add({ShapeKind::Ring, center, {}, {}, r, thickness, 0.f, 0.f, false, col, {}}); }
  void triangleFilled(Pixel a, Pixel b, Pixel c, Color col) { add({ShapeKind::Triangle, a, b, c, 0.f, 0.f, 0.f, 0.f, false, col, {}}); }
  // Texto com a fonte `size`. maxWidth > 0 corta o texto com "..." para caber (pixels).
  void text(Pixel at, std::string s, float size, Color col, bool centered = false, float maxWidth = 0.f) {
    add({ShapeKind::Text, at, {}, {}, maxWidth, 0.f, 0.f, size, centered, col, std::move(s)});
  }
  // Texto com o centro vertical em at.y: a linha fica centrada na altura medida, qualquer que seja a fonte.
  // Texto com quebra de linha por palavras em `wrap` pixels (wrap <= 0 = sem quebra). Cada linha sobe a altura da fonte.
  void textWrapped(Pixel at, std::string s, float size, Color col, float wrap, bool centered = false) {
    add({ShapeKind::Text, at, {}, {}, 0.f, 0.f, 0.f, size, centered, col, std::move(s), 0, false, wrap});
  }
  // Texto ancorado por fracao da medida (ver canvas_text_place.hpp). maxWidth corta com "..."; wrap quebra em linhas.
  void textAligned(Pixel at, std::string s, float size, Color col, float ax, float ay, float maxWidth, float wrap) {
    Shape t{ShapeKind::Text, at, {}, {}, maxWidth, 0.f, 0.f, size, false, col, std::move(s), 0, false, wrap};
    t.alignX = ax; t.alignY = ay;
    add(std::move(t));
  }
  // Imagem do projeto esticada em (a, b); `path` e o caminho absoluto do arquivo PNG/JPEG, tint multiplica a cor.
  // fit = true: o pintor encaixa a imagem no retangulo mantendo a proporcao (sem esticar).
  void image(Pixel a, Pixel b, std::string path, Color tint = 0xffffffffu, bool fit = false) {
    Shape s{ShapeKind::Image, a, b, {}, 0.f, 0.f, 0.f, 0.f, false, tint, std::move(path)};
    s.fit = fit;
    add(std::move(s));
  }
  void textMiddle(Pixel at, std::string s, float size, Color col, bool centered = false, float maxWidth = 0.f) {
    add({ShapeKind::Text, at, {}, {}, maxWidth, 0.f, 0.f, size, centered, col, std::move(s), 0, true});
  }

  // Acrescenta as formas de outra lista, no fim (ordem de pintura preservada).
  void append(const ShapeList& other) { shapes_.insert(shapes_.end(), other.shapes_.begin(), other.shapes_.end()); }
  // Formas desenhadas por um elemento da SpriteUI (reticula, estilos, toque), na mesma ordem.
  void append(const ToolEngine::SpriteUi::Rendering::ShapeList& other) {
    using From = ToolEngine::SpriteUi::Rendering::ShapeKind;
    const auto kind = [](From k) {
      switch (k) {
        case From::Line: return ShapeKind::Line;
        case From::RoundRect: return ShapeKind::RoundRect;
        case From::RoundRectTop: return ShapeKind::RoundRectTop;
        case From::CircleFilled: return ShapeKind::CircleFilled;
        case From::Ring: return ShapeKind::Ring;
        case From::Triangle: return ShapeKind::Triangle;
        case From::Text: return ShapeKind::Text;
        case From::Panel: return ShapeKind::Panel;
        case From::Image: return ShapeKind::Image;
        case From::PushClip: return ShapeKind::PushClip;
        case From::PopClip: break;
      }
      return ShapeKind::PopClip;
    };
    for (const auto& s : other.Shapes()) {
      Shape t{kind(s.kind), {s.a.x, s.a.y}, {s.b.x, s.b.y}, {s.c.x, s.c.y}, s.r, s.thickness, s.radius, s.size, s.centered, s.color, s.text, s.edge, s.middle, s.wrap};
      t.alignX = s.alignX; t.alignY = s.alignY; t.fit = s.fit;
      add(std::move(t));
    }
  }
  // Multiplica a opacidade das formas a partir de `first`.
  void fadeFrom(std::size_t first, float f) {
    const auto dim = [f](Color c) { return (c & 0x00FFFFFFu) | (static_cast<Color>(static_cast<float>(c >> 24) * f + 0.5f) << 24); };
    for (std::size_t i = first; i < shapes_.size(); ++i) { shapes_[i].color = dim(shapes_[i].color); shapes_[i].edge = dim(shapes_[i].edge); }
  }
  [[nodiscard]] const std::vector<Shape>& shapes() const { return shapes_; }
  // Esvazia mantendo a capacidade (lista reaproveitada entre quadros).
  void clear() { shapes_.clear(); }

private:
  void add(Shape s) { shapes_.push_back(std::move(s)); }
  std::vector<Shape> shapes_;
};

}  // namespace editor::view
