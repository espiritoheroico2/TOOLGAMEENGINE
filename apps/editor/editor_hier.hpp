// ToolEngine Editor - hierarquia pai/filho dos objetos.
//
// REGRAS
//   - O Transform de um objeto COM `Parent` e local (relativo ao pai); sem `Parent` e o proprio mundo.
//   - Matriz de mundo = matriz do pai * matriz local (recursivo, no maximo 32 niveis: ciclos sao cortados).
//   - Mover/girar/escalar o pai move os filhos. Apagar o pai apaga a subarvore.
//   - Ao reparentar com keepWorld, o objeto nao "pula": o local e recalculado (inversa da matriz do pai).
//   - Fisica: ao dar Play, objetos com Parent e corpo fisico sao soltos do pai mantendo o mundo (o Play e restaurado ao parar).
// Custo: objetos sem pai nao pagam nada alem de um teste `has<Parent>`.
// Corpos em editor_hier.cpp; as matrizes usadas por objeto a cada quadro ficam em editor_world_mat.hpp (inline).
#pragma once
#include "editor_state.hpp"

namespace editor {

// Decompoe uma matriz afim T*Ry*Rx*Rz*S em posicao / rotacao (graus, ordem do editor) / escala.
void decomposeTRS(const tool::Mat4& m, float pos[3], float rot[3], float scale[3]);
// Inversa de uma matriz afim (3x3 + translacao) por cofatores.
tool::Mat4 inverseAffine(const tool::Mat4& a);

} // namespace editor
