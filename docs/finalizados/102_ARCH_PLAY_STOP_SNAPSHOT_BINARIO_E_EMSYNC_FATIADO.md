# Processo 102 — Architech: Snapshot Binário em Play/Stop e Fatiamento de `Editor::emSyncScene()` (644L)

- **Status:** `CONCLUÍDO` (2026-12-30 — arquivado em `docs/finalizados/`)
- **Evidências de fechamento (C++23 Release):** `ctest` **207 / 207 (100%)** (`Editor.PlaySnapshot` `0.55s`, `editor_selftest` `1.651/1.651` em `67.54s`, `window_api_switch`, 18/18 GPU tests verdes).
- **Prioridade:** `P1` (Latência de Play/Stop/Undo — Limiar de Doherty `< 400 ms` + Lei 34)
- **Origem:** `docs/arch/ANALISE_ARQUITETURA_EDITOR_E_SPRITEUI.md` (Seções 3.3, 3.4, 4.2, 7, 8 — Etapas E3 e E5) e `docs/arch/ANALISE_ARQUITETURA_COMPLETA_ENGINE.md` (Seção 7)

---

## 1. Objetivo e Ganho Mensurável

Atacar dois gargalos críticos acoplados ao ciclo de cena do Editor:
1. **Play/Stop com JSON dump integral em RAM:** `Editor::startPlay()` chama `captureState()` → `saveAllEntities(scene).dump()`, serializando toda a cena para texto JSON; `stopPlay()` faz parse completo do JSON e destrói/recria todo o `World`, invalidando `EntityManager` e caches.
2. **Maior violação da Lei 34 em produção:** `Editor::emSyncScene()` possui **644 linhas** (`apps/editor/em_sync.cpp:153-796`), concentrando preparação, candidatos incrementais, varredura de `MeshRenderer`, `VoxelChunk`, static batches, `Grass`/`Crowd` e estatísticas em um único corpo monolítico.

**Ganho esperado mensurável:**
- **5× a 20× menos tempo** no clique de `Play` e `Stop` em cenas com milhares de entidades (mantendo `< 400 ms`, Limiar de Doherty — Trilogia UI/UX Livro 2 Cap. 2).
- `Editor::emSyncScene()` reduzida de **644L → `<= 80L`** (6 helpers coesos `<= 80L`), com **0 regressão** no caminho `O(1)` de cena parada e no modo incremental.

---

## 2. Provas no Código (`arquivo:linha`)

- `apps/editor/editor_play_lifecycle.cpp:10-18` — `Editor::captureState()` executa `saveAllEntities(scene).dump()` (alocação e formatação JSON de 100% das entidades não-transientes).
- `apps/editor/editor_play_lifecycle.cpp:42-48` — `Editor::startPlay()` grava `play.snapshot = st.data;` e passa para `scriptWatchdog->start(...)`.
- `apps/editor/editor_play_lifecycle.cpp:83` — `Editor::stopPlay()` chama `restoreState(UndoState{play.snapshot, play.snapshotSel})`.
- `apps/editor/em_sync.cpp:153-796` — `Editor::emSyncScene()` (644 linhas contínuas; Lei 34 exige `<= 80L`).

---

## 3. Receita Passo a Passo (Etapas Pequenas, `<= 80L`/função — Leis 13, 15, 16, 34)

### Etapa 1 — Fatiamento Cirúrgico de `Editor::emSyncScene()` (`apps/editor/em_sync.cpp`)
Extrair struct local `EmSyncCtx` e 6 funções livres/membros privados `<= 80L` sem alterar lógica nem assinaturas públicas:
1. `emSyncCheckKeyAndReset(EmSyncCtx&)` — assinatura de 13 chaves, retorno `O(1)` e reset em `assetsChanged`.
2. `emSyncCollectCandidates(EmSyncCtx&)` — coleta incremental via `cw.changedSince<...>(emChangeMark_)`.
3. `emSyncMeshRenderers(EmSyncCtx&)` — atualização de proxies `MeshRenderer` + multi-partes.
4. `emSyncVoxelChunks(EmSyncCtx&)` — sincronização de chunks de voxel.
5. `emSyncStaticBatches(EmSyncCtx&)` — agrupamento e rebuild de static batches (`emStaticDirty_`).
6. `emSyncFinalize(EmSyncCtx&)` — `syncGrassToEm()`, limpeza de entradas removidas e contadores `emSync_`.

### Etapa 2 — Snapshot Binário Compacto para Play/Stop (`apps/editor/play_snapshot.hpp`, `<= 250L`)
1. Criar `PlayWorldSnapshot` que captura os storages densos de componentes mutáveis (ou buffer binário versionado sem formatação decimal/UTF-8) para `startPlay()` / `stopPlay()`, **preservando exatamente a mesma semântica de `WbTransient` e seleção**.
2. Manter o JSON `sceneFileText(...)` apenas quando `scriptWatchdog` estiver ativo (ou serializado em background/sob demanda para o arquivo `.recovery`), sem bloquear o `stopPlay()` com parse JSON.
3. Adicionar flag `TOOL_PLAY_JSON_SNAPSHOT=1` para comparação A/B direta e fallback imediato.

---

## 4. Testes Automatizados e Validação

1. **Estáticos:** `python tools/leis/check_laws.py` (confirmar queda da violação `emSyncScene` 644L → 0) e `python tools/tests/check_engine_invariants.py`.
2. **Testes unitários CPU:**
   - Novo teste comparando round-trip `PlayWorldSnapshot` vs `captureState()/restoreState()` JSON em cena mista (entidades com `Transform`, `MeshRenderer`, `Parent`, `PhysicsComp`, `AudioSource`, `WbTransient`) garantindo igualdade bit-a-bit / JSON idêntico após restauração.
   - `selftest_play.cpp` completo (Play → simula → Stop → estado restaurado).
3. **Benchmark A/B:** Medir `play:snapshot` + `stopPlay` em cena com 5.000 entidades (`TOOL_PLAY_JSON_SNAPSHOT=1` vs `0`), exigindo redução `>= 5×`.

## 5. Rollback

- `TOOL_PLAY_JSON_SNAPSHOT=1` reativa o caminho JSON original em runtime; o fatiamento de `emSyncScene()` é puramente estrutural e reversível em 1 commit.
