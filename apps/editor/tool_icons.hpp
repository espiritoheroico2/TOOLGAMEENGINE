#pragma once

// Icones vetoriais das janelas de modelagem e de sprite (Mesh Editor e Sprite Editor — plano 53, secao 6.5).
// Cada icone e desenhado com proporcoes opticas balanceadas usando as primitivas de view_shapes.hpp dentro de
// uma caixa quadrada (legivel em 16..28 px), sem depender de imagens externas nem licencas de terceiros.
// Este arquivo continua sendo o ponto unico de troca caso o projeto adote um atlas de icones no futuro.

#include "scene_view_model.hpp"
#include "sui_panel.hpp"
#include "view_shapes.hpp"

#include <algorithm>
#include <cmath>

namespace editor::tool_icons {

namespace view = editor::view;

enum class Icon : unsigned char {
  Vertex,      // vertice: cubo leve com ponto de vertice em destaque
  Edge,        // aresta: segmento inclinado com nos nas pontas
  Face,        // face: losango/quad preenchido com contorno limpo
  Pivot,       // alvo de precisao com mira cruzada
  Alpha,       // tabuleiro 2x2 nitido de transparencia
  Columns,     // tres colunas verticais dentro de moldura
  Rows,        // tres linhas horizontais dentro de moldura
  Plus,        // sinal de soma equilibrado
  Minus,       // sinal de subtracao equilibrado
  Move,        // setas ortogonais nas 4 direcoes
  Extrude,     // base + face elevada + seta de extrusao
  Cut,         // tesoura com laminas cruzadas e aneis
  Undo,        // seta de retorno em arco para a esquerda
  Redo,        // seta de avanco em arco para a direita
  Crop,        // cantos entrelacados de recorte
  Paint,       // pincel artistico com cabo diagonal, virola e ponta
  Collider,    // caixa tracejada de colisao 2D/3D
  Eraser,      // borracha chanfrada em duas secoes + linha base
  Fill,        // balde de tinta inclinado com gota caindo
  Save,        // disquete classico com moldura, aba metalica e etiqueta
  Select,      // ponteiro de seta limpo
  SelectAll,   // moldura com cantos marcados e centro destacado
  SelectNone,  // moldura tracejada com centro vazio (desmarcar)
  Invert,      // circulo/quadrado dividido meio cheio, meio vazio
  Hide,        // olho cortado por diagonal (ocultar)
  Unhide,      // olho aberto com pupila (mostrar tudo)
  Isolate,     // centro destacado dentro de moldura apagada (isolar)
  Rotate,      // arco circular com ponta de seta
  Scale,       // caixa base + seta diagonal para canto expandido
  Grid,        // grade 3x3 regular
  Snap,        // ima em U com polos destacados
  Eyedropper,  // conta-gotas com bulbo, colar e ponta fina
  Pencil,      // lapis chanfrado com ponta afiada
  Layers,      // tres planos isometricos empilhados
  Mirror,      // eixo tracejado com metades espelhadas
  Subdivide,   // quadrado dividido em 4 celulas com no central
  Merge,       // quatro setas convergindo para o ponto central
  Delete,      // lixeira/X limpo de exclusao
  Normals,     // plano base com vetor normal apontando para cima
  Wireframe,   // cubo aramado com arestas frontais e internas
  XRay,        // dois planos sobrepostos em transparencia
  Camera,      // corpo de camera + lente triangular
  UV,          // grade UV 2x2 em xadrez com moldura
  Material,    // esfera com brilho especular deslocado
  Stats,       // grafico de 3 barras crescentes com base
  Duplicate,   // cartao traseiro em contorno + cartao frontal preenchido
  Export,      // bandeja inferior + seta apontando para fora
  ChevronUp,   // seta limpa para cima (expandir)
  ChevronDown, // seta limpa para baixo (recolher)
  Line,        // segmento diagonal com nos nas pontas (ferramenta Linha)
  RectShape,   // retangulo vazado (ferramenta Retangulo)
  Import,      // bandeja inferior + seta entrando (importar imagem)
  Inset,       // quad externo + quad interno (inset de face)
  Bevel,       // canto com chanfro diagonal
  LoopCut,     // quad com laco de corte central e nos nas bordas
  Weld,        // dois nos convergindo para um so
  Dissolve,    // quad com X interno (dissolver sem deixar buraco)
  FillHoles,   // contorno aberto preenchido no centro
  Play,        // triangulo cheio
  Pause,       // duas barras
  Stop,        // quadrado cheio
  Step,        // triangulo com barra (avancar um quadro)
  Fullscreen,  // quatro cantos abertos
  Fit,         // quatro cantos e um quadro no meio (enquadrar)
  Close,       // X
  Copy,        // duas folhas em contorno
  Check,       // sinal de certo
  Gizmos,      // tres eixos saindo de um ponto
  PostFx,      // varinha com brilhos
  ChevronLeft, // seta para a esquerda (anterior)
  ChevronRight,// seta para a direita (proximo)
};

// Desenha um contorno retangular com quatro segmentos nitidos.
inline void strokeRect(view::ShapeList& out, editor::scene_view_model::Pixel a,
                       editor::scene_view_model::Pixel b, float th, view::Color col) {
  out.line({a.x, a.y}, {b.x, a.y}, th, col);
  out.line({b.x, a.y}, {b.x, b.y}, th, col);
  out.line({b.x, b.y}, {a.x, b.y}, th, col);
  out.line({a.x, b.y}, {a.x, a.y}, th, col);
}

// Grossura do traco e pontos relativos ao centro: a mesma conta para todos os icones.
struct IconPen {
  float cx, cy, s, th;
  explicit IconPen(const sui::Box& box)
      : cx(box.x + box.w * 0.5f), cy(box.y + box.h * 0.5f), s(std::min(box.w, box.h) * 0.34f), th(std::max(1.25f, s * 0.2f)) {}
  [[nodiscard]] editor::scene_view_model::Pixel at(float dx, float dy) const { return {cx + dx * s, cy + dy * s}; }
};

// Quatro cantos abertos, com `arm` de comprimento.
inline void drawCorners(view::ShapeList& out, const IconPen& p, float arm, view::Color col) {
  for (const float x : {-1.f, 1.f}) for (const float y : {-1.f, 1.f}) {
    out.line(p.at(x, y), p.at(x * (1.f - arm), y), p.th * 1.1f, col);
    out.line(p.at(x, y), p.at(x, y * (1.f - arm)), p.th * 1.1f, col);
  }
}

// Icones de tocar, janela e lista. Devolve false se `kind` nao e um deles.
inline bool drawControlIcon(view::ShapeList& out, Icon kind, const IconPen& p, view::Color col) {
  const auto line = [&](float ax, float ay, float bx, float by, float w = 1.25f) { out.line(p.at(ax, ay), p.at(bx, by), p.th * w, col); };
  const auto box = [&](float ax, float ay, float bx, float by) { out.rectFilled(p.at(ax, ay), p.at(bx, by), col, 1.f); };
  switch (kind) {
    case Icon::Play: out.triangleFilled(p.at(-0.6f, -0.9f), p.at(0.9f, 0.f), p.at(-0.6f, 0.9f), col); return true;
    case Icon::Pause: box(-0.75f, -0.85f, -0.2f, 0.85f); box(0.2f, -0.85f, 0.75f, 0.85f); return true;
    case Icon::Stop: box(-0.75f, -0.75f, 0.75f, 0.75f); return true;
    case Icon::Step: out.triangleFilled(p.at(-0.8f, -0.85f), p.at(0.4f, 0.f), p.at(-0.8f, 0.85f), col); box(0.5f, -0.85f, 0.85f, 0.85f); return true;
    case Icon::Fullscreen: drawCorners(out, p, 0.6f, col); return true;
    case Icon::Fit: drawCorners(out, p, 0.45f, col); box(-0.35f, -0.35f, 0.35f, 0.35f); return true;
    case Icon::Close: line(-0.7f, -0.7f, 0.7f, 0.7f); line(0.7f, -0.7f, -0.7f, 0.7f); return true;
    case Icon::Copy: strokeRect(out, p.at(-0.85f, -0.85f), p.at(0.35f, 0.35f), p.th, col); strokeRect(out, p.at(-0.35f, -0.35f), p.at(0.85f, 0.85f), p.th, col); return true;
    case Icon::Check: line(-0.85f, 0.05f, -0.25f, 0.65f, 1.5f); line(-0.25f, 0.65f, 0.9f, -0.65f, 1.5f); return true;
    case Icon::Gizmos:
      line(-0.3f, 0.3f, -0.3f, -0.95f); line(-0.3f, 0.3f, 0.95f, 0.3f); line(-0.3f, 0.3f, -0.95f, 0.95f);
      out.circleFilled(p.at(-0.3f, 0.3f), p.s * 0.24f, col);
      return true;
    case Icon::PostFx:
      line(-0.9f, 0.9f, 0.25f, -0.25f, 1.6f);
      line(0.6f, -1.f, 0.6f, -0.4f, 0.9f); line(0.3f, -0.7f, 0.9f, -0.7f, 0.9f);
      line(0.75f, 0.2f, 0.75f, 0.6f, 0.9f); line(0.55f, 0.4f, 0.95f, 0.4f, 0.9f);
      return true;
    case Icon::ChevronLeft: line(0.35f, -0.75f, -0.4f, 0.f); line(-0.4f, 0.f, 0.35f, 0.75f); return true;
    case Icon::ChevronRight: line(-0.35f, -0.75f, 0.4f, 0.f); line(0.4f, 0.f, -0.35f, 0.75f); return true;
    case Icon::FillHoles:
      line(-0.85f, -0.85f, 0.85f, -0.85f, 1.f); line(0.85f, -0.85f, 0.85f, 0.85f, 1.f);
      line(-0.85f, 0.85f, -0.85f, -0.85f, 1.f); line(-0.85f, 0.85f, -0.2f, 0.85f, 1.f);
      out.rectFilled(p.at(-0.45f, -0.45f), p.at(0.5f, 0.5f), col, 1.5f);
      return true;
    default: return false;
  }
}

// Desenha o icone `kind` centrado em `box`, com a cor `col`.
inline void drawIcon(view::ShapeList& out, Icon kind, const sui::Box& box, view::Color col) {
  const IconPen pen(box);   // o icone ocupa ~68% da caixa
  if (drawControlIcon(out, kind, pen, col)) return;
  const float s = pen.s, th = pen.th;
  const auto P = [&](float dx, float dy) { return pen.at(dx, dy); };
  const int cr = static_cast<int>(col & 0xffu), cg = static_cast<int>((col >> 8) & 0xffu);
  const int cb = static_cast<int>((col >> 16) & 0xffu), ca = static_cast<int>((col >> 24) & 0xffu);
  const view::Color soft = view::Rgba(cr, cg, cb, static_cast<int>(ca * 0.45f));

  switch (kind) {
    case Icon::Vertex:
      strokeRect(out, P(-0.75f, -0.75f), P(0.75f, 0.75f), th * 0.85f, soft);
      out.circleFilled(P(-0.75f, -0.75f), s * 0.28f, col);
      out.circleFilled(P(0.75f, -0.75f), s * 0.28f, col);
      out.circleFilled(P(0.75f, 0.75f), s * 0.28f, col);
      out.circleFilled(P(-0.75f, 0.75f), s * 0.28f, col);
      break;
    case Icon::Edge:
      out.line(P(-0.85f, 0.65f), P(0.85f, -0.65f), th * 1.25f, col);
      out.circleFilled(P(-0.85f, 0.65f), s * 0.26f, col);
      out.circleFilled(P(0.85f, -0.65f), s * 0.26f, col);
      break;
    case Icon::Face:
      out.rectFilled(P(-0.72f, -0.72f), P(0.72f, 0.72f), soft, 1.5f);
      strokeRect(out, P(-0.72f, -0.72f), P(0.72f, 0.72f), th * 1.15f, col);
      break;
    case Icon::Pivot:
      out.circle(P(0, 0), s * 0.72f, col, th);
      out.line(P(-1.05f, 0), P(-0.42f, 0), th, col);
      out.line(P(0.42f, 0), P(1.05f, 0), th, col);
      out.line(P(0, -1.05f), P(0, -0.42f), th, col);
      out.line(P(0, 0.42f), P(0, 1.05f), th, col);
      out.circleFilled(P(0, 0), s * 0.24f, col);
      break;
    case Icon::Alpha:
      strokeRect(out, P(-0.9f, -0.9f), P(0.9f, 0.9f), th * 0.85f, soft);
      out.rectFilled(P(-0.9f, -0.9f), P(0, 0), col);
      out.rectFilled(P(0, 0), P(0.9f, 0.9f), col);
      break;
    case Icon::Columns:
      strokeRect(out, P(-0.9f, -0.85f), P(0.9f, 0.85f), th * 0.9f, col);
      out.line(P(-0.3f, -0.85f), P(-0.3f, 0.85f), th, col);
      out.line(P(0.3f, -0.85f), P(0.3f, 0.85f), th, col);
      break;
    case Icon::Rows:
      strokeRect(out, P(-0.85f, -0.9f), P(0.85f, 0.9f), th * 0.9f, col);
      out.line(P(-0.85f, -0.3f), P(0.85f, -0.3f), th, col);
      out.line(P(-0.85f, 0.3f), P(0.85f, 0.3f), th, col);
      break;
    case Icon::Plus:
      out.line(P(-0.75f, 0), P(0.75f, 0), th * 1.2f, col);
      out.line(P(0, -0.75f), P(0, 0.75f), th * 1.2f, col);
      break;
    case Icon::Minus:
      out.line(P(-0.75f, 0), P(0.75f, 0), th * 1.2f, col);
      break;
    case Icon::Move:
      out.line(P(-0.9f, 0), P(0.9f, 0), th, col);
      out.line(P(0, -0.9f), P(0, 0.9f), th, col);
      // Pontas das 4 setas
      out.line(P(0.9f, 0), P(0.55f, -0.32f), th, col);
      out.line(P(0.9f, 0), P(0.55f, 0.32f), th, col);
      out.line(P(-0.9f, 0), P(-0.55f, -0.32f), th, col);
      out.line(P(-0.9f, 0), P(-0.55f, 0.32f), th, col);
      out.line(P(0, -0.9f), P(-0.32f, -0.55f), th, col);
      out.line(P(0, -0.9f), P(0.32f, -0.55f), th, col);
      out.line(P(0, 0.9f), P(-0.32f, 0.55f), th, col);
      out.line(P(0, 0.9f), P(0.32f, 0.55f), th, col);
      break;
    case Icon::Extrude:
      out.rectFilled(P(-0.85f, 0.25f), P(0.85f, 0.92f), soft, 1.f);
      strokeRect(out, P(-0.85f, 0.25f), P(0.85f, 0.92f), th, col);
      out.line(P(0, 0.2f), P(0, -0.9f), th * 1.2f, col);
      out.line(P(0, -0.9f), P(-0.42f, -0.45f), th * 1.1f, col);
      out.line(P(0, -0.9f), P(0.42f, -0.45f), th * 1.1f, col);
      break;
    case Icon::Cut:
      out.circle(P(-0.6f, 0.62f), s * 0.32f, col, th);
      out.circle(P(0.6f, 0.62f), s * 0.32f, col, th);
      out.line(P(-0.35f, 0.35f), P(0.75f, -0.88f), th * 1.1f, col);
      out.line(P(0.35f, 0.35f), P(-0.75f, -0.88f), th * 1.1f, col);
      break;
    case Icon::Undo:
      out.line(P(-0.85f, -0.2f), P(0.35f, -0.2f), th * 1.15f, col);
      out.line(P(0.35f, -0.2f), P(0.75f, 0.15f), th * 1.15f, col);
      out.line(P(0.75f, 0.15f), P(0.75f, 0.55f), th * 1.15f, col);
      out.line(P(0.75f, 0.55f), P(0.15f, 0.8f), th * 1.15f, col);
      out.line(P(-0.85f, -0.2f), P(-0.35f, -0.7f), th * 1.15f, col);
      out.line(P(-0.85f, -0.2f), P(-0.35f, 0.3f), th * 1.15f, col);
      break;
    case Icon::Redo:
      out.line(P(0.85f, -0.2f), P(-0.35f, -0.2f), th * 1.15f, col);
      out.line(P(-0.35f, -0.2f), P(-0.75f, 0.15f), th * 1.15f, col);
      out.line(P(-0.75f, 0.15f), P(-0.75f, 0.55f), th * 1.15f, col);
      out.line(P(-0.75f, 0.55f), P(-0.15f, 0.8f), th * 1.15f, col);
      out.line(P(0.85f, -0.2f), P(0.35f, -0.7f), th * 1.15f, col);
      out.line(P(0.85f, -0.2f), P(0.35f, 0.3f), th * 1.15f, col);
      break;
    case Icon::Crop:
      out.line(P(-0.55f, -0.95f), P(-0.55f, 0.55f), th * 1.1f, col);
      out.line(P(-0.55f, 0.55f), P(0.95f, 0.55f), th * 1.1f, col);
      out.line(P(-0.95f, -0.55f), P(0.55f, -0.55f), th * 1.1f, col);
      out.line(P(0.55f, -0.55f), P(0.55f, 0.95f), th * 1.1f, col);
      break;
    case Icon::Paint:
      // Cabo diagonal + virola + ponta arredondada de cerdas
      out.line(P(0.88f, -0.88f), P(0.05f, -0.05f), th * 1.6f, col);
      out.line(P(-0.1f, 0.1f), P(0.18f, -0.18f), th * 1.9f, soft);
      out.circleFilled(P(-0.38f, 0.38f), s * 0.34f, col);
      out.line(P(-0.38f, 0.38f), P(-0.88f, 0.82f), th * 1.2f, col);
      break;
    case Icon::Collider:
      // Cantos de caixa de colisao + centro circular suave
      out.line(P(-0.9f, -0.9f), P(-0.35f, -0.9f), th * 1.1f, col);
      out.line(P(-0.9f, -0.9f), P(-0.9f, -0.35f), th * 1.1f, col);
      out.line(P(0.9f, -0.9f), P(0.35f, -0.9f), th * 1.1f, col);
      out.line(P(0.9f, -0.9f), P(0.9f, -0.35f), th * 1.1f, col);
      out.line(P(-0.9f, 0.9f), P(-0.35f, 0.9f), th * 1.1f, col);
      out.line(P(-0.9f, 0.9f), P(-0.9f, 0.35f), th * 1.1f, col);
      out.line(P(0.9f, 0.9f), P(0.35f, 0.9f), th * 1.1f, col);
      out.line(P(0.9f, 0.9f), P(0.9f, 0.35f), th * 1.1f, col);
      out.circle(P(0, 0), s * 0.42f, soft, th);
      break;
    case Icon::Eraser:
      out.line(P(-0.8f, 0.45f), P(0.1f, -0.65f), th * 2.2f, col);
      out.line(P(-0.25f, 0.72f), P(0.65f, -0.38f), th * 1.2f, col);
      out.line(P(0.1f, -0.65f), P(0.65f, -0.38f), th * 1.2f, col);
      out.line(P(-0.8f, 0.82f), P(0.9f, 0.82f), th, soft);
      break;
    case Icon::Fill:
      // Balde inclinado + gota a direita
      out.line(P(-0.85f, 0.05f), P(-0.1f, -0.78f), th * 1.2f, col);
      out.line(P(-0.1f, -0.78f), P(0.62f, -0.05f), th * 1.2f, col);
      out.line(P(0.62f, -0.05f), P(-0.12f, 0.78f), th * 1.2f, col);
      out.line(P(-0.12f, 0.78f), P(-0.85f, 0.05f), th * 1.2f, col);
      out.line(P(-0.38f, -0.45f), P(-0.38f, -0.9f), th, soft);
      out.circleFilled(P(0.75f, 0.58f), s * 0.28f, col);
      out.line(P(0.75f, 0.2f), P(0.75f, 0.55f), th, col);
      break;
    case Icon::Save:
      // Moldura de disquete com canto chanfrado, aba superior e etiqueta inferior
      out.line(P(-0.88f, -0.88f), P(0.55f, -0.88f), th * 1.1f, col);
      out.line(P(0.55f, -0.88f), P(0.88f, -0.55f), th * 1.1f, col);
      out.line(P(0.88f, -0.55f), P(0.88f, 0.88f), th * 1.1f, col);
      out.line(P(0.88f, 0.88f), P(-0.88f, 0.88f), th * 1.1f, col);
      out.line(P(-0.88f, 0.88f), P(-0.88f, -0.88f), th * 1.1f, col);
      out.rectFilled(P(-0.48f, -0.85f), P(0.32f, -0.25f), col, 1.f);
      out.rectFilled(P(-0.55f, 0.15f), P(0.55f, 0.82f), soft, 1.f);
      break;
    case Icon::Select:
      out.line(P(-0.58f, -0.92f), P(-0.58f, 0.72f), th * 1.25f, col);
      out.line(P(-0.58f, -0.92f), P(0.72f, 0.2f), th * 1.25f, col);
      out.line(P(-0.58f, 0.72f), P(-0.02f, 0.24f), th * 1.15f, col);
      out.line(P(-0.02f, 0.24f), P(0.72f, 0.2f), th * 1.15f, col);
      out.line(P(0.05f, 0.28f), P(0.42f, 0.92f), th * 1.25f, col);
      break;
    case Icon::SelectAll:
      strokeRect(out, P(-0.9f, -0.9f), P(0.9f, 0.9f), th, soft);
      out.rectFilled(P(-0.48f, -0.48f), P(0.48f, 0.48f), col, 1.5f);
      break;
    case Icon::SelectNone:
      strokeRect(out, P(-0.9f, -0.9f), P(0.9f, 0.9f), th, soft);
      strokeRect(out, P(-0.45f, -0.45f), P(0.45f, 0.45f), th, soft);
      break;
    case Icon::Invert:
      strokeRect(out, P(-0.85f, -0.85f), P(0.85f, 0.85f), th, col);
      out.rectFilled(P(-0.85f, -0.85f), P(0.f, 0.85f), col);
      break;
    case Icon::Hide:
      out.line(P(-0.9f, 0.f), P(-0.35f, -0.48f), th * 1.1f, soft);
      out.line(P(-0.35f, -0.48f), P(0.35f, -0.48f), th * 1.1f, soft);
      out.line(P(0.35f, -0.48f), P(0.9f, 0.f), th * 1.1f, soft);
      out.line(P(-0.9f, 0.f), P(-0.35f, 0.48f), th * 1.1f, soft);
      out.line(P(-0.35f, 0.48f), P(0.35f, 0.48f), th * 1.1f, soft);
      out.line(P(0.35f, 0.48f), P(0.9f, 0.f), th * 1.1f, soft);
      out.circle(P(0.f, 0.f), s * 0.28f, soft, th);
      out.line(P(-0.82f, 0.72f), P(0.82f, -0.72f), th * 1.25f, col);
      break;
    case Icon::Unhide:
      out.line(P(-0.9f, 0.f), P(-0.35f, -0.48f), th * 1.1f, col);
      out.line(P(-0.35f, -0.48f), P(0.35f, -0.48f), th * 1.1f, col);
      out.line(P(0.35f, -0.48f), P(0.9f, 0.f), th * 1.1f, col);
      out.line(P(-0.9f, 0.f), P(-0.35f, 0.48f), th * 1.1f, col);
      out.line(P(-0.35f, 0.48f), P(0.35f, 0.48f), th * 1.1f, col);
      out.line(P(0.35f, 0.48f), P(0.9f, 0.f), th * 1.1f, col);
      out.circleFilled(P(0.f, 0.f), s * 0.28f, col);
      break;
    case Icon::Isolate:
      strokeRect(out, P(-0.9f, -0.9f), P(0.9f, 0.9f), th, soft);
      out.circleFilled(P(0.f, 0.f), s * 0.42f, col);
      break;
    case Icon::Rotate:
      out.circle(P(0, 0), s * 0.78f, col, th * 1.1f);
      out.line(P(0.78f, 0), P(0.45f, -0.42f), th * 1.1f, col);
      out.line(P(0.78f, 0), P(1.05f, -0.35f), th * 1.1f, col);
      break;
    case Icon::Scale:
      strokeRect(out, P(-0.9f, -0.15f), P(0.15f, 0.9f), th, soft);
      out.rectFilled(P(0.18f, -0.9f), P(0.9f, -0.18f), col, 1.f);
      out.line(P(-0.35f, 0.35f), P(0.52f, -0.52f), th * 1.15f, col);
      break;
    case Icon::Grid:
      strokeRect(out, P(-0.85f, -0.85f), P(0.85f, 0.85f), th, col);
      out.line(P(-0.28f, -0.85f), P(-0.28f, 0.85f), th * 0.9f, soft);
      out.line(P(0.28f, -0.85f), P(0.28f, 0.85f), th * 0.9f, soft);
      out.line(P(-0.85f, -0.28f), P(0.85f, -0.28f), th * 0.9f, soft);
      out.line(P(-0.85f, 0.28f), P(0.85f, 0.28f), th * 0.9f, soft);
      break;
    case Icon::Snap:
      // Ima em U com polos destacados no topo
      out.line(P(-0.68f, -0.35f), P(-0.68f, 0.45f), th * 1.45f, col);
      out.line(P(0.68f, -0.35f), P(0.68f, 0.45f), th * 1.45f, col);
      out.line(P(-0.68f, 0.45f), P(-0.3f, 0.82f), th * 1.45f, col);
      out.line(P(-0.3f, 0.82f), P(0.3f, 0.82f), th * 1.45f, col);
      out.line(P(0.3f, 0.82f), P(0.68f, 0.45f), th * 1.45f, col);
      out.rectFilled(P(-0.86f, -0.88f), P(-0.48f, -0.4f), col, 1.f);
      out.rectFilled(P(0.48f, -0.88f), P(0.86f, -0.4f), col, 1.f);
      break;
    case Icon::Eyedropper:
      out.circleFilled(P(0.66f, -0.66f), s * 0.34f, col);
      out.line(P(0.05f, -0.45f), P(0.45f, -0.05f), th * 1.4f, col);
      out.line(P(0.22f, -0.22f), P(-0.68f, 0.68f), th * 1.35f, col);
      out.line(P(-0.68f, 0.68f), P(-0.92f, 0.92f), th, col);
      break;
    case Icon::Pencil:
      out.line(P(-0.55f, 0.55f), P(0.68f, -0.68f), th * 1.5f, col);
      out.line(P(0.48f, -0.88f), P(0.88f, -0.48f), th * 1.1f, soft);
      out.line(P(-0.55f, 0.55f), P(-0.92f, 0.92f), th, col);
      out.circleFilled(P(-0.88f, 0.88f), s * 0.16f, col);
      break;
    case Icon::Layers:
      // Tres planos isometricos empilhados
      for (int i = 0; i < 3; ++i) {
        const float dy = -0.45f + static_cast<float>(i) * 0.45f;
        const view::Color c = i == 0 ? col : soft;
        out.line(P(0, dy - 0.32f), P(0.9f, dy), th * 1.05f, c);
        out.line(P(0.9f, dy), P(0, dy + 0.32f), th * 1.05f, c);
        out.line(P(0, dy + 0.32f), P(-0.9f, dy), th * 1.05f, c);
        out.line(P(-0.9f, dy), P(0, dy - 0.32f), th * 1.05f, c);
      }
      break;
    case Icon::Mirror:
      out.line(P(0, -0.95f), P(0, 0.95f), th, soft);
      out.rectFilled(P(-0.92f, -0.55f), P(-0.22f, 0.55f), col, 1.5f);
      strokeRect(out, P(0.22f, -0.55f), P(0.92f, 0.55f), th, col);
      break;
    case Icon::Subdivide:
      strokeRect(out, P(-0.85f, -0.85f), P(0.85f, 0.85f), th, col);
      out.line(P(0, -0.85f), P(0, 0.85f), th, col);
      out.line(P(-0.85f, 0), P(0.85f, 0), th, col);
      out.circleFilled(P(0, 0), s * 0.22f, col);
      break;
    case Icon::Merge:
      out.line(P(-0.88f, -0.88f), P(-0.22f, -0.22f), th * 1.1f, col);
      out.line(P(0.88f, -0.88f), P(0.22f, -0.22f), th * 1.1f, col);
      out.line(P(-0.88f, 0.88f), P(-0.22f, 0.22f), th * 1.1f, col);
      out.line(P(0.88f, 0.88f), P(0.22f, 0.22f), th * 1.1f, col);
      out.circleFilled(P(0, 0), s * 0.34f, col);
      break;
    case Icon::Delete:
      out.line(P(-0.72f, -0.72f), P(0.72f, 0.72f), th * 1.35f, col);
      out.line(P(0.72f, -0.72f), P(-0.72f, 0.72f), th * 1.35f, col);
      break;
    case Icon::Normals:
      out.line(P(-0.92f, 0.65f), P(0.92f, 0.65f), th * 1.25f, soft);
      out.line(P(0, 0.65f), P(0, -0.88f), th * 1.25f, col);
      out.line(P(0, -0.88f), P(-0.42f, -0.38f), th * 1.15f, col);
      out.line(P(0, -0.88f), P(0.42f, -0.38f), th * 1.15f, col);
      break;
    case Icon::Wireframe:
      strokeRect(out, P(-0.88f, -0.45f), P(0.45f, 0.88f), th, col);
      strokeRect(out, P(-0.45f, -0.88f), P(0.88f, 0.45f), th * 0.9f, soft);
      out.line(P(-0.88f, -0.45f), P(-0.45f, -0.88f), th * 0.9f, col);
      out.line(P(0.45f, -0.45f), P(0.88f, -0.88f), th * 0.9f, col);
      out.line(P(0.45f, 0.88f), P(0.88f, 0.45f), th * 0.9f, col);
      break;
    case Icon::XRay:
      out.rectFilled(P(-0.88f, -0.88f), P(0.32f, 0.32f), soft, 1.5f);
      strokeRect(out, P(-0.88f, -0.88f), P(0.32f, 0.32f), th, col);
      strokeRect(out, P(-0.32f, -0.32f), P(0.88f, 0.88f), th, col);
      break;
    case Icon::Camera:
      out.rectFilled(P(-0.92f, -0.52f), P(0.38f, 0.52f), soft, 2.f);
      strokeRect(out, P(-0.92f, -0.52f), P(0.38f, 0.52f), th, col);
      out.line(P(0.38f, 0), P(0.95f, -0.48f), th * 1.1f, col);
      out.line(P(0.95f, -0.48f), P(0.95f, 0.48f), th * 1.1f, col);
      out.line(P(0.95f, 0.48f), P(0.38f, 0), th * 1.1f, col);
      break;
    case Icon::UV:
      strokeRect(out, P(-0.88f, -0.88f), P(0.88f, 0.88f), th, col);
      out.rectFilled(P(-0.88f, -0.88f), P(0, 0), col);
      out.rectFilled(P(0, 0), P(0.88f, 0.88f), col);
      break;
    case Icon::Material:
      out.circle(P(0, 0), s * 0.86f, col, th * 1.1f);
      out.circleFilled(P(-0.28f, -0.28f), s * 0.28f, col);
      out.circle(P(0, 0), s * 0.52f, soft, th * 0.8f);
      break;
    case Icon::Stats:
      out.line(P(-0.95f, 0.85f), P(0.95f, 0.85f), th, soft);
      out.rectFilled(P(-0.82f, 0.15f), P(-0.36f, 0.82f), col, 1.f);
      out.rectFilled(P(-0.22f, -0.32f), P(0.24f, 0.82f), col, 1.f);
      out.rectFilled(P(0.38f, -0.82f), P(0.84f, 0.82f), col, 1.f);
      break;
    case Icon::Duplicate:
      strokeRect(out, P(-0.88f, -0.88f), P(0.3f, 0.3f), th, soft);
      out.rectFilled(P(-0.28f, -0.28f), P(0.88f, 0.88f), col, 1.5f);
      break;
    case Icon::Export:
      out.line(P(-0.88f, 0.22f), P(-0.88f, 0.88f), th * 1.1f, col);
      out.line(P(-0.88f, 0.88f), P(0.88f, 0.88f), th * 1.1f, col);
      out.line(P(0.88f, 0.88f), P(0.88f, 0.22f), th * 1.1f, col);
      out.line(P(0, 0.45f), P(0, -0.88f), th * 1.2f, col);
      out.line(P(0, -0.88f), P(-0.42f, -0.42f), th * 1.15f, col);
      out.line(P(0, -0.88f), P(0.42f, -0.42f), th * 1.15f, col);
      break;
    case Icon::ChevronUp:
      out.line(P(-0.68f, 0.28f), P(0, -0.38f), th * 1.25f, col);
      out.line(P(0, -0.38f), P(0.68f, 0.28f), th * 1.25f, col);
      break;
    case Icon::ChevronDown:
      out.line(P(-0.68f, -0.28f), P(0, 0.38f), th * 1.25f, col);
      out.line(P(0, 0.38f), P(0.68f, -0.28f), th * 1.25f, col);
      break;
    case Icon::Line:
      out.line(P(-0.72f, 0.72f), P(0.72f, -0.72f), th * 1.3f, col);
      out.rectFilled(P(-0.9f, 0.54f), P(-0.54f, 0.9f), col, 1.f);
      out.rectFilled(P(0.54f, -0.9f), P(0.9f, -0.54f), col, 1.f);
      break;
    case Icon::RectShape:
      strokeRect(out, P(-0.8f, -0.6f), P(0.8f, 0.6f), th * 1.3f, col);
      break;
    case Icon::Import:
      out.line(P(-0.88f, 0.22f), P(-0.88f, 0.88f), th * 1.1f, col);
      out.line(P(-0.88f, 0.88f), P(0.88f, 0.88f), th * 1.1f, col);
      out.line(P(0.88f, 0.88f), P(0.88f, 0.22f), th * 1.1f, col);
      out.line(P(0, -0.88f), P(0, 0.45f), th * 1.2f, col);
      out.line(P(0, 0.45f), P(-0.42f, 0.0f), th * 1.15f, col);
      out.line(P(0, 0.45f), P(0.42f, 0.0f), th * 1.15f, col);
      break;
    case Icon::Inset:
      strokeRect(out, P(-0.9f, -0.9f), P(0.9f, 0.9f), th, col);
      out.rectFilled(P(-0.42f, -0.42f), P(0.42f, 0.42f), soft, 1.f);
      strokeRect(out, P(-0.42f, -0.42f), P(0.42f, 0.42f), th * 0.9f, col);
      break;
    case Icon::Bevel:
      out.line(P(-0.9f, 0.9f), P(-0.9f, -0.25f), th * 1.15f, col);
      out.line(P(-0.9f, -0.25f), P(-0.25f, -0.9f), th * 1.15f, col);
      out.line(P(-0.25f, -0.9f), P(0.9f, -0.9f), th * 1.15f, col);
      out.line(P(-0.9f, 0.9f), P(0.9f, 0.9f), th * 1.15f, soft);
      out.line(P(0.9f, 0.9f), P(0.9f, -0.9f), th * 1.15f, soft);
      break;
    case Icon::LoopCut:
      strokeRect(out, P(-0.9f, -0.9f), P(0.9f, 0.9f), th, soft);
      out.line(P(-0.9f, 0), P(0.9f, 0), th * 1.2f, col);
      out.circleFilled(P(-0.9f, 0), s * 0.24f, col);
      out.circleFilled(P(0.9f, 0), s * 0.24f, col);
      out.line(P(0, -0.9f), P(0, 0.9f), th * 0.8f, soft);
      break;
    case Icon::Weld:
      out.line(P(-0.9f, -0.6f), P(0, 0), th, col);
      out.line(P(-0.9f, 0.6f), P(0, 0), th, col);
      out.circleFilled(P(-0.9f, -0.6f), s * 0.2f, soft);
      out.circleFilled(P(-0.9f, 0.6f), s * 0.2f, soft);
      out.line(P(0, 0), P(0.9f, 0), th * 1.2f, col);
      out.circleFilled(P(0, 0), s * 0.3f, col);
      break;
    case Icon::Dissolve:
      strokeRect(out, P(-0.85f, -0.85f), P(0.85f, 0.85f), th, soft);
      out.line(P(-0.5f, -0.5f), P(0.5f, 0.5f), th * 1.2f, col);
      out.line(P(0.5f, -0.5f), P(-0.5f, 0.5f), th * 1.2f, col);
      break;
    default: break;   // ja desenhado por drawControlIcon
  }
}

} // namespace editor::tool_icons
