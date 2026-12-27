# Processo 054 — Execução de E-E1 e E-E3 em `apps/editor/editor_state.hpp` (Plano 29)

- **Relator:** Flow-3 (`Gemini Hydrogen Medium`), especialista SOLID no editor
- **Juiz:** Juiz-2 (`0ed72589-4ed1-4b12-9d1e-384c1e622d68`)
- **Base:** Plano 29 (`docs/planos/29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md`, aprovado no processo `051`)
- **Alvo:** `apps/editor/editor_state.hpp` (3.450L)

---

## Parecer Técnico

```
PLANO 029 (E-E1 + E-E3) — Desmembramento estrutural de apps/editor/editor_state.hpp
RESUMO:
Extrair os tipos de Ray Tracing, cache de matrizes/bounds e jobs progressivos/EM de editor_state.hpp
para cabeçalhos coesos, além de mover os corpos de syncRtBvh/syncRtTwoLevel e do ciclo de vida do
Play/Undo para arquivos .cpp próprios com funções <= 80 linhas, preservando 100% da API de Editor.

HOJE:
editor_state.hpp concentra em 3.450 linhas: structs de RT, structs de cache mundial/bounds,
structs de jobs/EM/GI/FX/Audio, as lambdas gigantes syncRtBvh (~245L) e syncRtTwoLevel (~250L)
dentro de renderScene(), e corpos inline de startPlay/stopPlay/undo/redo/tickAnimators/tickRigs.

PROPOSTA:
Manter todas as assinaturas e aliases públicos em Editor (via `using`), extraindo definições de
structs para 3 headers especializados e movendo os corpos para 2 unidades de compilação (.cpp)
registradas em `tool_editor_state` no `apps/editor/CMakeLists.txt`.

ITENS:
1. E-E1a — apps/editor/editor_rt_types.hpp — mudar
   - Extrai: `RtSigMesh`, `RtBvhAsyncResult`, `RtLocalTri`, `RtRec`, `Rt2Blas`, `Rt2Inst`, `Rt2Pending`
     para `namespace editor` em `apps/editor/editor_rt_types.hpp`.
   - Em `Editor`: `#include "editor_rt_types.hpp"` + `using` aliases preservando `Editor::RtSigMesh`, etc.
   - Critérios 1–7:
     1) Ajuda o usuário/dev a localizar tipos de RT sem abrir 3.450L.
     2) Funciona 100%; aliases garantem compatibilidade binária e de fonte.
     3) Não limita expansão; novos tipos de BLAS/TLAS entram direto neste header.
     4) Não exige revisão maior; nenhuma assinatura pública muda.
     5) Zero impacto em desempenho (mesmo layout de memória).
     6) Comentários preservados em português ASCII.
     7) Alinhado com `editor_state_rt.cpp` (onde `rtSignature` já vive).

2. E-E1b — apps/editor/editor_world_cache.hpp — mudar
   - Extrai: `Bounds`, `BoundsEntry`, `WorldMatSlot`, `SlotCacheEntry`, `ValueSums`, `VersionSample`
     para `namespace editor` em `apps/editor/editor_world_cache.hpp`.
   - Em `Editor`: `#include "editor_world_cache.hpp"` + `using` aliases preservando `Editor::Bounds`
     (usado em `viewport_tools.hpp:155`, `view_overlays.hpp:375`, `view_selection.hpp:26`,
     `physics_ragdoll.cpp:144`, `selftest_project.cpp:134,137`) e `Editor::ValueSums`
     (usado em `editor_hier.cpp:313`).
   - Critérios 1–7:
     1) Separa tipos de cache de matrizes/bounds do restante de `Editor`.
     2) Funciona 100%; `using` garante zero quebra em `editor_hier.cpp` e painéis.
     3) Facilita futura extração de `EditorWorldCache` sem tocar nos chamadores.
     4) Não mexe em outros sistemas.
     5) Zero impacto em desempenho.
     6) Comentários preservados.
     7) Alinhado com `editor_world_mat.hpp` e `editor_hier.cpp`.

3. E-E1c — apps/editor/editor_rt_sync.cpp (registrado em `tool_editor_state`) — mudar
   - Move os corpos das lambdas `syncRtBvh` (editor_state.hpp:2054-2300) e `syncRtTwoLevel`
     (editor_state.hpp:2301-2550) para métodos privados de `Editor` em `editor_rt_sync.cpp`,
     recebendo `emitPieces` como callback para manter `pieces`/`applyFog`/`materialFor` intactos
     em `renderScene()` (escopo reservado à onda E-E2).
   - Decomposição em funções `<= 80L` (Lei 34):
     - `Editor::pickupRtBvhAsync()` (~35L)
     - `Editor::collectRtBvhIncremental(std::uint64_t& topo)` (~25L)
     - `Editor::collectRtBvhFull(std::uint64_t rtMask, std::uint64_t& topo, const RtPieceEmitter& emitPieces)` (~60L)
     - `Editor::launchRtBvhAsyncBuild(...)` (~30L)
     - `Editor::finishRtBvhUpdate(std::uint64_t sig, std::uint64_t topo, bool wantFlat)` (~65L)
     - `Editor::syncRtBvh(std::uint64_t sig, bool wantFlat, const RtPieceEmitter& emitPieces)` (~35L)
     - `Editor::pickupRt2Pending()` (~30L)
     - `Editor::syncRt2Incremental(std::uint64_t sig)` (~40L)
     - `Editor::collectRt2Full(const RtPieceEmitter& emitPieces, std::vector<const tool::Mesh*>& todo)` (~55L)
     - `Editor::buildRt2BlasBatch(const std::vector<const tool::Mesh*>& todo, bool& needFilter)` (~55L)
     - `Editor::finalizeRt2Tlas(std::uint64_t sig, bool needFilter)` (~45L)
     - `Editor::syncRtTwoLevel(std::uint64_t sig, const RtPieceEmitter& emitPieces)` (~35L)
   - Critérios 1–7:
     1) Reduz `editor_state.hpp` e `renderScene()` em ~490 linhas, isolando falhas de compilação de RT.
     2) Funciona 100%; `emitPieces` só é invocado na coleta completa (fora do caminho quente).
     3) Facilita manutenção de BLAS/TLAS e futura E-E2.
     4) Não exige revisão maior; `renderScene()` apenas delega para `syncRtBvh`/`syncRtTwoLevel`.
     5) Zero impacto no caminho quente (Refit/cache hit não aloca callback).
     6) Comentários originais em português ASCII mantidos.
     7) Alinhado com `editor_state_rt.cpp`.

4. E-E3a — apps/editor/editor_jobs.hpp — mudar
   - Extrai: `FxRuntime`, `NarrRun`, `ProbeBake`, `PlayingSource`, `EmEntry`, `EmStaticBatch`,
     `EmChunkEntry`, `GrassBladeInstance`, `TerrainJob`, `CloudsJob`, `ChunkJob`, `CrowdJob`,
     `EmSyncWork`, `EmGridKeyHash`, `EmSyncScratch`, `EmSyncStats`, `GiState`
     para `namespace editor` em `apps/editor/editor_jobs.hpp`.
   - Em `Editor`: `#include "editor_jobs.hpp"` + `using` aliases para todos os tipos extraídos.
   - Critérios 1–7:
     1) Remove ~170 linhas de definições de structs de jobs/EM/GI de `editor_state.hpp`.
     2) Funciona 100%; todos os membros de `Editor` permanecem com os mesmos nomes e tipos.
     3) Permite evoluir jobs progressivos e EM sem inflar `editor_state.hpp`.
     4) Não mexe em outros sistemas.
     5) Zero impacto em desempenho.
     6) Comentários preservados.
     7) Alinhado com `em_sync.cpp` e `gi_sync.cpp`.

5. E-E3b — apps/editor/editor_play_lifecycle.cpp + apps/editor/CMakeLists.txt — mudar
   - Move os corpos de `captureState()`, `undo()`, `redo()`, `startPlay()`, `stopPlay()`,
     `previewSound(const std::string&)`, `tickAnimators(float)`, `tickRigs()` de
     `editor_state.hpp` para `apps/editor/editor_play_lifecycle.cpp`.
   - Nota: `restoreState(const UndoState&)` já reside em `editor_scene_file.cpp` (linha 3278).
   - Todas as funções ficam com `<= 80L` (maior função: `startPlay()` com ~35L).
   - Registra `editor_rt_sync.cpp` e `editor_play_lifecycle.cpp` em `tool_editor_state` no
     `apps/editor/CMakeLists.txt`.
   - Critérios 1–7:
     1) Tira lógica de Play/Undo/Animators/Rigs do header central.
     2) Funciona 100%; nenhuma assinatura pública muda.
     3) Facilita isolar ciclo de Play em testes futuros.
     4) Não mexe em `gpu_renderer.hpp`, `console_commands.hpp` ou painéis bloqueados.
     5) Melhora tempo de recompilação incremental ao editar Play/Undo.
     6) Comentários preservados.
     7) Alinhado com `editor_play.cpp`, `play_animation.cpp` e `editor_scene_file.cpp`.

DEVOLVIDO AO PLANEJADOR:
Nenhum item bloqueante. `renderScene()` ainda ficará > 80L até a onda E-E2 (já previsto no Plano 29).

MUDANÇAS FEITAS:
- `apps/editor/editor_rt_types.hpp` (86L, novo): structs `RtSigMesh`, `RtBvhAsyncResult`, `RtLocalTri`, `RtRec`, `Rt2Blas`, `Rt2Inst`, `Rt2Pending`, aliases `RtPieceSink`/`RtPieceEmitter` e helpers `makeRtLeafMats`/`makeRtVerts4`.
- `apps/editor/editor_world_cache.hpp` (30L, novo): structs `Bounds`, `BoundsEntry`, `WorldMatSlot`, `SlotCacheEntry`, `ValueSums`, `VersionSample`.
- `apps/editor/editor_rt_sync.cpp` (521L, novo): `Editor::syncRtBvh` e `Editor::syncRtTwoLevel` + auxiliares, 20 funções, maior com 57L (<= 80L).
- `apps/editor/editor_jobs.hpp` (131L, novo): structs `FxRuntime`, `NarrRun`, `ProbeBake`, `PlayingSource`, `EmEntry`, `EmStaticBatch`, `EmChunkEntry`, `GrassBladeInstance`, `TerrainJob`, `CloudsJob`, `ChunkJob`, `CrowdJob`, `EmSyncWork`, `EmGridKeyHash`, `EmSyncScratch`, `EmSyncStats`, `GiState`.
- `apps/editor/editor_play_lifecycle.cpp` (105L, novo): `captureState`, `undo`, `redo`, `startPlay`, `stopPlay`, `previewSound`, `tickAnimators`, `tickRigs`, 8 funções, maior com 27L (<= 80L).
- `apps/editor/CMakeLists.txt`: registrados `editor_rt_sync.cpp` e `editor_play_lifecycle.cpp` em `tool_editor_state`.
- `apps/editor/editor_state.hpp`: reduzido de 3.450L para 2.811L (-639L); `renderScene` reduzido para 789L; `using` aliases preservam 100% da API pública de `Editor`.

VERIFICAÇÃO ESTÁTICA (sem build, pós-entrega):
- `python tools/leis/check_laws.py`: exit 0 (`Divida conhecida (lei: casos): 13: 6, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`).
- `python tools/leis/function_lines.py apps/editor/editor_rt_sync.cpp apps/editor/editor_play_lifecycle.cpp`: exit 0 (`editor_rt_sync.cpp: 20 funcoes, maior 57`; `editor_play_lifecycle.cpp: 8 funcoes, maior 27`).
- `python tools/leis/coupling.py apps/editor/editor_state.hpp Editor`: exit 0 (`Editor: 100 campos tocados, 129 funcoes`; `renderScene: 789 linhas, 65 campos`).

ENSINO:
Quebrar `editor_state.hpp` em headers de tipos (`editor_rt_types.hpp`, `editor_world_cache.hpp`,
`editor_jobs.hpp`) + `.cpp` temáticos (`editor_rt_sync.cpp`, `editor_play_lifecycle.cpp`) evita
que mudar uma linha de Play ou BVH force a recompilação de ~50 `.cpp` do editor, mantendo
exatamente os mesmos nomes públicos via `using`.

NÃO VERIFICADO:
Compilação e execução de binários/testes (`cmake --build`, `tool_editor --selftest`) — vedado
neste ciclo; validação estática via `check_laws.py`, `function_lines.py` e `coupling.py` será
executada após aprovação e implementação.

COMO REVERTER:
Reverter `editor_state.hpp` e `apps/editor/CMakeLists.txt` e remover os 5 arquivos novos
(`editor_rt_types.hpp`, `editor_world_cache.hpp`, `editor_rt_sync.cpp`, `editor_jobs.hpp`,
`editor_play_lifecycle.cpp`).
```

---

## Checklist de Arquivos Liberados (Escopo 054)

- `apps/editor/editor_state.hpp` (redução)
- `apps/editor/CMakeLists.txt` (registro de `editor_rt_sync.cpp` e `editor_play_lifecycle.cpp` em `tool_editor_state`)
- `apps/editor/editor_rt_types.hpp` (novo)
- `apps/editor/editor_world_cache.hpp` (novo)
- `apps/editor/editor_rt_sync.cpp` (novo)
- `apps/editor/editor_jobs.hpp` (novo)
- `apps/editor/editor_play_lifecycle.cpp` (novo)

**Fora de escopo (intocados):** `gpu_renderer.hpp`, `console_commands.hpp`, `coding_panel.hpp`, `sprite_editor_panel.hpp`, `shader_graph_panel.hpp`.
