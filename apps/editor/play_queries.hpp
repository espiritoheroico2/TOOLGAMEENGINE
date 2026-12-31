// Consultas de fisica pedidas por scripts durante o Play e o desenho das que usam .debug().
#pragma once
#include "editor_state.hpp"
#include "view_overlays.hpp"

namespace editor {

// Responde a consulta no mundo 3D ou 2D do Play, sem acertar `self` nem gatilhos. Falso = nada no caminho.
bool castPhysics(Editor& ed, tool::Entity self, const ToolCastQuery& q, ToolCastHit& hit);

namespace view_overlays {
// Caminho, volume no fim, ponto e normal de cada consulta: vermelho se acertou, verde se passou livre.
void buildCastTraces(const Editor& ed, const vm::Projection& proj, view::ShapeList& out);
}

}  // namespace editor
