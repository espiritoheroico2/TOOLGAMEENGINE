#pragma once

// Quais Canvas aparecem na janela Scene. Vale so para a edicao: o jogo e a janela Game nao olham para isto.
//   Canvas selecionado: so ele, para editar sem os outros por cima (mesmo com "ocultar todos").
//   Nenhum selecionado: todos, ou nenhum se o botao da barra estiver ligado.

#include "components.hpp"
#include "tool/scene/scene.hpp"

namespace editor {

struct CanvasSceneView {
  bool hideAll = false;   // botao Canvas da barra da Scene

  bool shows(const tool::World& w, tool::Entity canvas, tool::Entity selected) const {
    const CanvasComp* c = w.get<CanvasComp>(canvas);
    if (!c || !c->showInScene || w.has<Inactive>(canvas)) return false;
    if (w.alive(selected) && w.has<CanvasComp>(selected)) return selected == canvas;
    return !hideAll;
  }
};

}  // namespace editor
