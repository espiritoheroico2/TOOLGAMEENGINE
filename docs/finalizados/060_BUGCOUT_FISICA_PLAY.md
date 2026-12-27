# Processo 060 — Correcao de BUG-041, BUG-042 e BUG-043 (Fisica no Play)

**Responsavel:** Professor Flow (Flow-4)  
**Porteiro (Juiz):** Juiz-2 (`0ed72589-4ed1-4b12-9d1e-384c1e622d68`)  
**Status:** Implementado apos `SENTENCA: APROVADO` do Juiz-2; submetido para auditoria pos-entrega.

---

```
PLANO 060 — Correcao de BUG-041, BUG-042 e BUG-043 (Fisica no Play)

RESUMO:
Durante o Play, se o script mudar o tamanho de um objeto (incluindo blocos de voxel),
clonar um objeto com fisica ou mover um chunk de voxel, o mundo fisico precisa atualizar
o colisor e a arvore de colisao na hora, sem esperar o proximo passo ou deixar a copia sem corpo.

HOJE:
1. BUG-041 (escala no Play):
   - `scriptCall` (`apps/editor/editor_scripts.cpp:253-255`) chama `resizeBody(*this, e)` quando `scale` muda.
   - POREM em `resizeBody` (`apps/editor/play_body_active.cpp:102-107`), quando a entidade e um `VoxelChunk`,
     ele desabilita as colunas antigas e chama `ed.pushVoxelChunkPhysics`, que da `push_back` em `play.ents/tf/rb/col`,
     mas NAO chama `play.world.Rebuild(...)`: a BVH4 do mundo fisico fica sem as novas colunas ate o proximo `Simulate`.
   - Em `stepPlayTools` (`apps/editor/editor_play.cpp:373-376`), se uma Tool muda `nt.scale`, o `Transform` e gravado
     sem chamar `resizeBody(ed, e)`.
2. BUG-042 (copia no Play):
   - `Editor::spawnCopy` (`apps/editor/editor_scripts.cpp:278-296`) cria a copia `c` e remove `Inactive`, mas NAO chama
     `syncPlayBodies(*this)` quando `playing` e `true`. Se outro script ou comando (`SetPos`, `SetRot`, `resizeBody`, `Raycast`)
     agir na copia no mesmo quadro, o corpo ainda nao existe.
   - Em `joinPhysics` (`apps/editor/physics_links.cpp:139-140`), `play.world.Rebuild` so roda quando `!play.built`.
     Se o mundo ja estava construido (ex.: havia chao), corpos recem-nascidos por copia nao entram na BVH4 imediatamente.
   - O mesmo ocorre em `addVoxels` (`apps/editor/play_body_active.cpp:49-51`): se `play.built` ja era `true`, um `VoxelChunk`
     clonado no Play nao chama `Rebuild`.
3. BUG-043 (voxel movido por script):
   - `moveBody` (`apps/editor/play_body_sync.cpp:48-53`) move cada coluna do `VoxelChunk` via `placeBody` -> `NotifyBodyDirty`.
   - Quando um `VoxelChunk` e clonado durante o Play (`addVoxels`) ou redimensionado (`resizeBody`), a falta do `Rebuild`
     imediato deixa o `staticBvh_` dessincronizado com `play.tf`/`play.col`.

PROPOSTA:
1. `apps/editor/play_body_active.cpp`:
   - Em `addVoxels` (linhas 41-52): quando `any && !ed.play.ents.empty()`, chamar `ed.play.world.Rebuild(ed.play.tf, ed.play.rb, ed.play.col); ed.play.built = true;`
     (independentemente de `ed.play.built` ja ser `true`).
   - Em `resizeBody` (linhas 102-107): apos `ed.pushVoxelChunkPhysics(e, *chunk, *t)`, chamar `play.world.Rebuild(play.tf, play.rb, play.col)`.
2. `apps/editor/physics_links.cpp`:
   - Em `joinPhysics` (linhas 139-140): quando `!born.empty()` adicionou corpos e `!play.ents.empty()`, chamar
     `play.world.Rebuild(play.tf, play.rb, play.col); play.built = true;`.
3. `apps/editor/editor_scripts.cpp`:
   - Em `Editor::spawnCopy` (linhas 290-296): se `playing`, chamar `syncPlayBodies(*this)` para a copia ja nascer com corpo
     (3D, 2D ou VoxelChunk) no mesmo quadro.
4. `apps/editor/editor_play.cpp`:
   - Em `stepPlayTools` (linhas 373-376): se `nt.scale` mudou em relacao a `ct0->scale`, chamar `resizeBody(ed, e)` apos gravar `*t = nt`.
5. `apps/editor/selftest_physics_bodies.hpp`:
   - Adicionar `checkPlayScaleCloneAndVoxelMoves` (<= 45 linhas, Lei 34) e chama-la de `selftest_play.cpp`?
     NOTA: `selftest_physics_bodies.hpp` e incluido em `selftest_play.cpp`; vamos verificar onde `checkBodySizeAndVoxels` e chamada
     para chamar `checkPlayScaleCloneAndVoxelMoves` sem tocar em arquivos fora do escopo (ou chamar dentro de `checkBodySizeAndVoxels`
     mantendo-a <= 80 linhas).

ITENS:
- `addVoxels` e `resizeBody` (`apps/editor/play_body_active.cpp:41-52, 102-107`) — mudar —
  1. Ajuda o usuario? Sim, garante colisor atualizado na hora para voxel redimensionado ou clonado no Play.
  2. Funciona hoje? Parcialmente; falta `Rebuild` quando `play.built` ja e `true` (`play_body_active.cpp:49-51, 105`).
  3. Limita expansao? Nao.
  4. Exige revisao maior? Nao; usa o `Rebuild` ja existente em `Newtoon::PhysicsWorld`.
  5. Afeta desempenho? Nao; so roda no quadro em que um voxel e criado ou redimensionado.
  6. Bem documentada? Sim.
  7. Blocos e codigo alinhados? Sim.

- `joinPhysics` (`apps/editor/physics_links.cpp:139-140`) — mudar —
  1. Ajuda o usuario? Sim, garante que objeto clonado/ativado no Play colida e responda a raycast no mesmo quadro.
  2. Funciona hoje? Parcialmente; pula `Rebuild` se `play.built` ja for `true` (`physics_links.cpp:140`).
  3. Limita expansao? Nao.
  4. Exige revisao maior? Nao.
  5. Afeta desempenho? Nao; so roda quando ha entidades recem-nascidas em `born`.
  6. Bem documentada? Sim.
  7. Blocos e codigo alinhados? Sim.

- `Editor::spawnCopy` (`apps/editor/editor_scripts.cpp:278-296`) e `stepPlayTools` (`apps/editor/editor_play.cpp:373-376`) — mudar —
  1. Ajuda o usuario? Sim, a copia ja nasce com corpo fisico no mesmo instante e Tools que mudam escala atualizam o colisor.
  2. Funciona hoje? Parcialmente; `spawnCopy` deixava para `stepPlayTools` e `stepPlayTools` nao chamava `resizeBody`.
  3. Limita expansao? Nao.
  4. Exige revisao maior? Nao.
  5. Afeta desempenho? Nao (`syncPlayBodies` so roda em `spawnCopy` e usa `sourcesOf(w)`).
  6. Bem documentada? Sim.
  7. Blocos e codigo alinhados? Sim.

DEVOLVIDO AO PLANEJADOR:
Nenhum item exige revisao maior ou toca em arquivos proibidos (`editor_state.hpp`, `main.cpp`, `gpu_renderer.hpp`,
`CMakeLists.txt`, `engine/narrative/*`).

MUDANCAS FEITAS:
1. `apps/editor/play_body_active.cpp` (linhas 49-52, 105-107): `addVoxels` e `resizeBody` (ramo `VoxelChunk`) agora chamam
   `play.world.Rebuild(play.tf, play.rb, play.col)` imediatamente, mesmo quando `play.built` ja era `true`.
2. `apps/editor/physics_links.cpp` (linhas 139-141): `joinPhysics` chama `play.world.Rebuild(play.tf, play.rb, play.col); play.built = true;`
   sempre que novos corpos entram em `play.ents`.
3. `apps/editor/editor_scripts.cpp` (linhas 290-294): `Editor::spawnCopy` chama `syncPlayBodies(*this)` quando `playing` e `true`.
4. `apps/editor/editor_play.cpp` (linhas 373-378): `stepPlayTools` chama `resizeBody(ed, e)` quando `nt.scale` muda.
5. `apps/editor/selftest_physics_bodies.hpp` (linhas 72-93, 114): adicionada `checkVoxelScaleAndImmediateClone` (21L)
   chamada por `checkBodySizeAndVoxels` para regressao de BUG-041, BUG-042 e BUG-043.
6. Verificacoes estaticas:
   - `python tools/leis/check_laws.py apps/editor/play_body_active.cpp apps/editor/physics_links.cpp apps/editor/editor_scripts.cpp apps/editor/editor_play.cpp apps/editor/selftest_physics_bodies.hpp` -> `pioras: 0`.
   - `python tools/leis/function_lines.py apps/editor/play_body_active.cpp apps/editor/physics_links.cpp apps/editor/selftest_physics_bodies.hpp` -> maior funcao: 37L (`play_body_active.cpp`), 31L (`physics_links.cpp`), 64L (`selftest_physics_bodies.hpp`).

ENSINO:
A fisica guarda um mapa rapido de caixas (BVH) para achar colisoes sem testar tudo contra tudo. Quando voce clona um objeto
ou muda o tamanho de um bloco de voxels durante o jogo, nao basta colocar o objeto na lista: e preciso avisar o mapa rapido
na mesma hora para a nova caixa ja existir no quadro atual.

NAO VERIFICADO:
Compilacao e execucao de binarios (`cmake --build`, `ctest`, `ToolEditor.exe`) — proibidas neste ciclo sem build.

COMO REVERTER:
Reverter as alteracoes pontuais em `apps/editor/play_body_active.cpp`, `apps/editor/physics_links.cpp`,
`apps/editor/editor_scripts.cpp`, `apps/editor/editor_play.cpp` e `apps/editor/selftest_physics_bodies.hpp`.
```
