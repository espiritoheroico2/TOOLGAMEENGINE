#pragma once

// Icones vetoriais das janelas de modelagem e de sprite (Mesh Editor e Sprite Editor). Cada icone e desenhado
// com as primitivas de view_shapes.hpp dentro de uma caixa quadrada, entao nao depende de imagens externas nem
// de licenca de terceiros. A decisao sobre um atlas de icones (plano 45, secao 3) continua pendente; quando ela
// for tomada, este arquivo vira o ponto unico de troca.
//
// Como funciona: drawIcon(out, kind, box, color) acrescenta os traços do icone na lista de formas `out`.
// O icone e centrado na caixa e ocupa cerca de 60% do lado menor, para sobrar margem no botao.

#include "scene_view_model.hpp"
#include "sui_panel.hpp"
#include "view_shapes.hpp"

#include <algorithm>

namespace editor::tool_icons {

namespace view = editor::view;

// Icones usados nas barras. Os de "em breve" ficam na barra desligados (ver mesh_editor_panel.hpp).
enum class Icon : unsigned char {
  Vertex,   // ponto: modo vertice
  Edge,     // segmento com dois extremos: modo aresta
  Face,     // triangulo: modo face
  Pivot,    // alvo: pivo do sprite
  Alpha,    // tabuleiro: regioes por alfa
  Columns,  // grade vertical: colunas
  Rows,     // grade horizontal: linhas
  Plus,     // mais
  Minus,    // menos
  Move,     // setas cruzadas: mover (em breve)
  Extrude,  // quadrado com seta para cima: extrudar
  Cut,      // tesoura simplificada: cortar (em breve)
  Undo,     // seta para a esquerda: desfazer
  Redo,     // seta para a direita: refazer
  Crop,     // cantos de recorte: recortar sprite (em breve)
  Paint,    // pincel: pintar (em breve)
  Collider, // retangulo tracejado: colisor (em breve)
  Eraser,   // bloco inclinado: borracha
  Fill,     // balde: triangulo com gota
  Save,     // disquete simplificado: gravar
};

// Desenha o icone `kind` centrado em `box`, com a cor `col`.
inline void drawIcon(view::ShapeList& out, Icon kind, const sui::Box& box, view::Color col) {
  const float cx = box.x + box.w * 0.5f, cy = box.y + box.h * 0.5f;
  const float s = std::min(box.w, box.h) * 0.3f;   // meio tamanho do icone
  auto P = [&](float dx, float dy) { return editor::scene_view_model::Pixel{cx + dx * s, cy + dy * s}; };
  const float th = std::max(1.f, s * 0.22f);
  switch (kind) {
    case Icon::Vertex:
      out.circleFilled(P(0, 0), s * 0.55f, col);
      break;
    case Icon::Edge:
      out.line(P(-1, 0.6f), P(1, -0.6f), th, col);
      out.circleFilled(P(-1, 0.6f), s * 0.3f, col);
      out.circleFilled(P(1, -0.6f), s * 0.3f, col);
      break;
    case Icon::Face:
      out.line(P(-1, 0.8f), P(1, 0.8f), th, col);
      out.line(P(1, 0.8f), P(0, -1), th, col);
      out.line(P(0, -1), P(-1, 0.8f), th, col);
      break;
    case Icon::Pivot:
      out.circle(P(0, 0), s * 0.95f, col, th);
      out.circleFilled(P(0, 0), s * 0.3f, col);
      break;
    case Icon::Alpha:
      out.rectFilled(P(-1, -1), P(0, 0), col);
      out.rectFilled(P(0, 0), P(1, 1), col);
      out.rectFilled(P(-1, -1), P(-0.5f, -0.5f), col);
      break;
    case Icon::Columns:
      for (int i = -1; i <= 1; ++i) out.line(P(static_cast<float>(i) * 0.5f, -1), P(static_cast<float>(i) * 0.5f, 1), th, col);
      break;
    case Icon::Rows:
      for (int i = -1; i <= 1; ++i) out.line(P(-1, static_cast<float>(i) * 0.5f), P(1, static_cast<float>(i) * 0.5f), th, col);
      break;
    case Icon::Plus:
      out.line(P(-1, 0), P(1, 0), th, col);
      out.line(P(0, -1), P(0, 1), th, col);
      break;
    case Icon::Minus:
      out.line(P(-1, 0), P(1, 0), th, col);
      break;
    case Icon::Move:
      out.line(P(-1, 0), P(1, 0), th, col);
      out.line(P(0, -1), P(0, 1), th, col);
      out.circleFilled(P(1, 0), s * 0.25f, col);
      out.circleFilled(P(0, -1), s * 0.25f, col);
      break;
    case Icon::Extrude:
      out.rectFilled(P(-1, 0.2f), P(1, 1), col);
      out.line(P(0, -1), P(0, -0.2f), th, col);
      break;
    case Icon::Cut:
      out.line(P(-1, -1), P(1, 1), th, col);
      out.line(P(-1, 1), P(1, -1), th, col);
      break;
    case Icon::Undo:
      out.line(P(-1, 0), P(1, 0), th, col);
      out.line(P(-1, 0), P(-0.4f, -0.6f), th, col);
      out.line(P(-1, 0), P(-0.4f, 0.6f), th, col);
      break;
    case Icon::Redo:
      out.line(P(-1, 0), P(1, 0), th, col);
      out.line(P(1, 0), P(0.4f, -0.6f), th, col);
      out.line(P(1, 0), P(0.4f, 0.6f), th, col);
      break;
    case Icon::Crop:
      out.line(P(-1, -0.4f), P(-0.4f, -0.4f), th, col);
      out.line(P(-0.4f, -0.4f), P(-0.4f, -1), th, col);
      out.line(P(0.4f, 0.4f), P(1, 0.4f), th, col);
      out.line(P(0.4f, 0.4f), P(0.4f, 1), th, col);
      break;
    case Icon::Paint:
      out.line(P(-1, 1), P(0.2f, -0.2f), th * 1.5f, col);
      out.circleFilled(P(0.6f, -0.6f), s * 0.4f, col);
      break;
    case Icon::Collider:
      out.circle(P(0, 0), s * 0.95f, col, th);
      break;
    case Icon::Eraser:
      out.line(P(-1, 0.6f), P(0.2f, -0.6f), th * 2.f, col);
      out.line(P(-0.2f, 1), P(1, 1), th, col);
      break;
    case Icon::Fill:
      out.line(P(-1, 0), P(0, -1), th, col);
      out.line(P(0, -1), P(1, 0), th, col);
      out.line(P(1, 0), P(0, 1), th, col);
      out.line(P(0, 1), P(-1, 0), th, col);
      out.circleFilled(P(1, 1), s * 0.35f, col);
      break;
    case Icon::Save:
      out.rectFilled(P(-1, -1), P(1, 1), col);
      out.rectFilled(P(-0.5f, -1), P(0.5f, -0.2f), col);
      break;
  }
}

} // namespace editor::tool_icons
