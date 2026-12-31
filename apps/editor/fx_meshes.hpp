// Particulas que usam uma malha como corpo (cubo, esfera ou modelo do projeto).
#pragma once
#include "editor_state.hpp"

namespace editor {

// Desenha as particulas vivas do objeto e devolve quantas foram pedidas. So no modo 3D.
std::size_t drawFxMeshes(Editor& ed, const FxRuntime& rt, const ParticleFxComp& pc, bool inPrepass);

}  // namespace editor
