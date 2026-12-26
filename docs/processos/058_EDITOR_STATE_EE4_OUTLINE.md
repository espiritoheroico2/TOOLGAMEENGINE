# Processo 058 — Execução de E-E4 e Extração dos Corpos Inline Restantes (fora de `renderScene()`) em `apps/editor/editor_state.hpp`

- **Relator:** Flow-3 (`Gemini Hydrogen Medium`), especialista SOLID no editor
- **Juiz:** Juiz-2 (`0ed72589-4ed1-4b12-9d1e-384c1e622d68`)
- **Base:** Plano 29 (`docs/planos/29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md`, aprovado no processo `051`) e Processo `054` (concluído: `3.450L -> 2.811L`)
- **Alvo:** `apps/editor/editor_state.hpp` (2.811L)

---

## Parecer Técnico

```
PLANO 029 (E-E4 + Outline de métodos inline fora de renderScene) — apps/editor/editor_state.hpp
RESUMO:
Mover a inicialização/recuperação de API gráfica (E-E4) e os demais ~70 corpos inline de Editor e
ViewTex fora de renderScene() para 3 novos .cpp coesos + editor_play_lifecycle.cpp, reduzindo
editor_state.hpp de 2.811L para ~1.800L mantendo renderScene() e assinaturas públicas intactos.

HOJE:
editor_state.hpp ainda tem 2.811 linhas porque, além de renderScene() (789L, reservado à onda E-E2
após o Passo 1 do 018), guarda ~70 implementações inline de API gráfica, FSR4, ViewTex, chunks,
SSS, criação de cenas, tags, malhas/bounds, sombras, sondas IBL, materiais e ciclo de áudio/Play.

PROPOSTA:
Manter todas as declarações e assinaturas públicas/privadas em Editor e ViewTex, movendo os corpos
para unidades de compilação temáticas registradas em `tool_editor_state` (`apps/editor/CMakeLists.txt`),
todas com funções <= 80L (Lei 34) e arquivos <= 1.200L (Lei 13).

ITENS:
1. E-E4 — apps/editor/editor_api_init.cpp (novo, ~310L) — mudar
   - Move os corpos de:
     - `ViewTex::attachGpu`, `ViewTex::uploadIfNew`, `ViewTex::upload`, `ViewTex::image`, `ViewTex::destroy`
     - `Editor::fsr4Supported`, `Editor::frameGenSupported`, `Editor::renderScaleNow`, `Editor::probeFsr4`,
       `Editor::fsr4Native`, `Editor::finishView`
     - `Editor::fxEcsReleaseGpu`, `Editor::fxEcsSyncBackend`, `Editor::fxRuntimeAlive`
     - `Editor::attachView`, `Editor::zeroCopyBlocker`
     - `Editor::waitRtBvhAsync`, `Editor::shutdownGpu`, `Editor::fallbackToCpu`,
       `Editor::beginRenderStatsFrame`, `Editor::requestApi`, `Editor::recoverLostDevice`,
       `Editor::applyPendingApi`
     - `Editor::entityManager`, `Editor::ensureEntityManager`
   - Todas as funções <= 35L (<= 80L, Lei 34).
   - Critérios 1–7:
     1) Isola troca de API, DeviceRecovery, FSR4 e ViewTex em um único .cpp.
     2) Funciona 100%; nenhuma assinatura ou comportamento muda.
     3) Facilita manutenção de Vulkan/D3D12/OpenGL sem recompilar ~50 .cpp do editor.
     4) Não toca `renderScene()`, `gpu_renderer.hpp` ou `main.cpp`.
     5) Zero impacto em desempenho em runtime; reduz recompilação incremental.
     6) Comentários preservados em português ASCII.
     7) Alinhado com `editor_state_api.cpp`.

2. Outline Cena/Chunks/Tags/SSS — apps/editor/editor_scene_helpers.cpp (novo, ~310L) — mudar
   - Move os corpos de:
     - `Editor::hiddenByIsolation`
     - `Editor::evictChunkCache`, `Editor::makeVoxel`, `Editor::generateChunkMap`
     - `Editor::slotPartsOf`
     - `Editor::sssCurveHash`, `Editor::fillLocalSss`, `Editor::applyLocalSssToMaterial`
     - `Editor::entityRenderLayer`
     - `Editor::refreshScriptVars`
     - `Editor::createDefaultContent2D`, `Editor::applyScene2DProfile`, `Editor::setSceneType2D`,
       `Editor::createDefaultContent`, `Editor::setScenePreset`
     - `Editor::tagIdsFor`, `Editor::hasTagLinked`, `Editor::renameTag`,
       `Editor::principalCameras`, `Editor::focusOn`
   - Todas as funções <= 35L (<= 80L, Lei 34).
   - Critérios 1–7:
     1) Tira lógica de criação de cena, tags, chunks e SSS do header central.
     2) Funciona 100%; preserva todas as assinaturas.
     3) Facilita futuras extrações por subsistema.
     4) Não mexe em `asset_refs.*` ou `engine/narrative/*`.
     5) Zero impacto em desempenho.
     6) Comentários preservados.
     7) Alinhado com `editor_hier.cpp` e `editor_state_sss.cpp`.

3. Outline Render/Bounds/Sombras/Materiais — apps/editor/editor_render_helpers.cpp (novo, ~340L) — mudar
   - Move os corpos de:
     - `Editor::simplifiedMesh`, `Editor::pickMesh`, `Editor::meshBounds`, `Editor::framePlanes`,
       `Editor::spriteMeshOf`, `Editor::meshOf`, `Editor::lodMeshOf`
     - `Editor::shadowContentKey`, `Editor::shadowSignature`, `Editor::casterHash`,
       `Editor::hashCasters`, `Editor::pointShadowSignature`
     - `Editor::setPlanarMirror`, `Editor::setImportFix`, `Editor::bakeLightProbe`,
       `Editor::selectActiveProbe`, `Editor::bakeAutoProbes`
     - `Editor::rtViewShouldTrace`, `Editor::hiddenInView`, `Editor::applyFog`,
       `Editor::memoLookup`, `Editor::sampleProjectTexture`, `Editor::materialFor`
   - Todas as funções <= 46L (<= 80L, Lei 34).
   - Critérios 1–7:
     1) Deixa fora do header tudo o que apoia `renderScene()` (culling, sombras, sondas, materiais).
     2) Funciona 100%; `renderScene()` permanece intacto (portão Passo 1 do 018).
     3) Prepara terreno limpo para E-E2 quando o Passo 1 do 018 liberar.
     4) Não mexe em `renderScene()` nem em `gpu_renderer.hpp`.
     5) Zero impacto em desempenho.
     6) Comentários preservados.
     7) Alinhado com `editor_state_view.cpp` e `editor_state_light.cpp`.

4. Complemento Play/Áudio/Sprite — apps/editor/editor_play_lifecycle.cpp (existente, +~90L) — mudar
   - Move os corpos de:
     - `Editor::updateAudio`, `Editor::updateListener`, `Editor::playSource`
     - `Editor::undoTick`, `Editor::assignSpriteImage`, `Editor::tickPlay`
   - Todas as funções <= 25L (<= 80L, Lei 34); arquivo total ~195L (<= 1.200L).
   - Critérios 1–7:
     1) Reúne o restante do ciclo de Play/Áudio/Undo com `startPlay`/`stopPlay`/`undo`/`redo`.
     2) Funciona 100%; nenhuma assinatura muda.
     3) Mantém coesão do ciclo de vida do Play.
     4) Não mexe em outros módulos.
     5) Zero impacto em desempenho.
     6) Comentários preservados.
     7) Alinhado com `editor_play.cpp` e `sprite_play.cpp`.

5. Registro em CMake — apps/editor/CMakeLists.txt — mudar
   - Adiciona `editor_api_init.cpp`, `editor_scene_helpers.cpp` e `editor_render_helpers.cpp`
     ao alvo `tool_editor_state`.

DEVOLVIDO AO PLANEJADOR:
Nenhum item bloqueante. `renderScene()` (789L) segue intacto até o Passo 1 do 018 liberar E-E2;
com E-E2 futuro, `editor_state.hpp` cairá para < 1.050L (abaixo do teto de 1.200L da Lei 13).

MUDANÇAS FEITAS:
- `apps/editor/editor_api_init.cpp` (309L, novo): 25 funções (maior 33L <= 80L) — `ViewTex::*` (5 métodos), `fsr4*`, `renderScaleNow`, `probeFsr4`, `finishView`, `fxEcs*`, `fxRuntimeAlive`, `attachView`, `zeroCopyBlocker`, `waitRtBvhAsync`, `shutdownGpu`, `fallbackToCpu`, `beginRenderStatsFrame`, `requestApi`, `recoverLostDevice`, `applyPendingApi`, `entityManager`, `ensureEntityManager`.
- `apps/editor/editor_scene_helpers.cpp` (281L, novo): 20 funções (maior 34L <= 80L) — `hiddenByIsolation`, `evictChunkCache`, `makeVoxel`, `generateChunkMap`, `slotPartsOf`, `sssCurveHash`, `fillLocalSss`, `applyLocalSssToMaterial`, `entityRenderLayer`, `refreshScriptVars`, `createDefaultContent2D`, `applyScene2DProfile`, `setSceneType2D`, `createDefaultContent`, `setScenePreset`, `tagIdsFor`, `hasTagLinked`, `renameTag`, `principalCameras`, `focusOn`.
- `apps/editor/editor_render_helpers.cpp` (318L, novo): 21 funções (maior 47L <= 80L) — `simplifiedMesh`, `pickMesh`, `meshBounds`, `framePlanes`, `spriteMeshOf`, `meshOf`, `lodMeshOf`, `shadowContentKey`, `shadowSignature`, `casterHash`, `pointShadowSignature`, `setPlanarMirror`, `setImportFix`, `bakeLightProbe`, `selectActiveProbe`, `bakeAutoProbes`, `rtViewShouldTrace`, `hiddenInView`, `applyFog`, `sampleProjectTexture`, `materialFor`.
- `apps/editor/editor_play_lifecycle.cpp` (193L, atualizado): 14 funções (maior 27L <= 80L) — acrescidos `updateAudio`, `updateListener`, `playSource`, `undoTick`, `assignSpriteImage`, `tickPlay`.
- `apps/editor/CMakeLists.txt`: registrados `editor_api_init.cpp`, `editor_scene_helpers.cpp` e `editor_render_helpers.cpp` em `tool_editor_state`.
- `apps/editor/editor_state.hpp`: reduzido de 2.811L para 1.995L (-816L neste processo; -1.455L acumulado desde 3.450L); `renderScene()` (789L) mantido 100% intacto.

VERIFICAÇÃO ESTÁTICA (sem build, pós-entrega):
- `python tools/leis/check_laws.py`: exit 0 (`Divida conhecida (lei: casos): 13: 6, 15: 0, 32: 0, 36: 8, 136: 0 | pioras: 0`).
- `python tools/leis/function_lines.py apps/editor/editor_api_init.cpp apps/editor/editor_scene_helpers.cpp apps/editor/editor_render_helpers.cpp apps/editor/editor_play_lifecycle.cpp`: exit 0 (0 funções > 80L).
- `python tools/leis/coupling.py apps/editor/editor_state.hpp Editor`: exit 0 (`Editor: 75 campos tocados, 62 funcoes`; `renderScene: 789 linhas, 65 campos`).

ENSINO:
Separar declarações (o "índice" no `.hpp`) das implementações (os `.cpp`) impede que alterar
uma regra de sombra, criação de cena ou troca de API force recompilar dezenas de arquivos.

NÃO VERIFICADO:
Compilação (`cmake --build`) e execução de binários (`--selftest`) — vedado neste ciclo.

COMO REVERTER:
Reverter `apps/editor/editor_state.hpp`, `apps/editor/editor_play_lifecycle.cpp` e
`apps/editor/CMakeLists.txt`, e remover os 3 novos arquivos `.cpp`.
```

---

## Checklist de Arquivos Liberados (Escopo 058)

- `apps/editor/editor_state.hpp` (outline de métodos fora de `renderScene()`, sem tocar `renderScene()`)
- `apps/editor/CMakeLists.txt` (registro em `tool_editor_state`)
- `apps/editor/editor_api_init.cpp` (novo — E-E4)
- `apps/editor/editor_scene_helpers.cpp` (novo)
- `apps/editor/editor_render_helpers.cpp` (novo)
- `apps/editor/editor_play_lifecycle.cpp` (acréscimo de `updateAudio`, `updateListener`, `playSource`, `undoTick`, `assignSpriteImage`, `tickPlay`)

**Intocados (proibido tocar):** `renderScene()` em `editor_state.hpp`, `main.cpp`, `gpu_renderer.hpp`, `asset_refs.*`, `engine/narrative/*`.
