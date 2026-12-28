# Processo 078 — RenderGraph/Code Rot (`A5`), `PlanarMirrorComp`/`sspEnabled` no EM (`A7`) e Dirty Tracking Unificado (`B3`)

> **Data:** 28/12/2026 · **Autor:** Seeker-2 · **Status:** **PLANO PRONTO PARA JULGAMENTO DO JUIZ** (somente leitura; zero C++/HLSL/CMake editado durante a build).
> **Objetivo:** Reduzir código morto, eliminar fallback CPU desnecessário no Entity Manager e desenhar a evolução segura do `ChangeTracker` (`world.hpp:44-95`).

---

## 1. `A5` — Ativar RenderGraph Declarativo e Desligar Code Rot (Froxel Fog / ReSTIR / Shadow Atlas)

### Estado real encontrado
- `engine/render/include/tool/render/render_graph.hpp:20` define `class RenderGraph` (compilável e testado em `tests/test_render_graph.cpp`).
- Existem cabeçalhos de biblioteca em `third_party/LightPrism/include/LightPrism/`:
  - `Volumetric/Fog.hpp:21-109` (`FogConfig`, `FogVolume`, `FogSample`)
  - `Rt/Restir.hpp:94` (`RtReservoir`)
  - `Shadow/ShadowAtlas.hpp:15-34` (`ShadowAtlas`)
- **Problema:** nenhum dos três está plugado no fluxo principal do `GpuRenderer` — acumulam *code rot* enquanto só `Fog` CPU/raymarch e `ShadowMap` 4-slots rodam em produção.

### Menor passo seguro (atrás de flag com fallback automático)
**Escolhido: `ShadowAtlas` (`third_party/LightPrism/include/LightPrism/Shadow/ShadowAtlas.hpp:34`)** — menor risco visual e maior retorno (destrava > 4 luzes pontuais/spot com sombra sem criar novo shader de compute):
1. Adicionar flag `bool useShadowAtlas = false;` em `tool::LightingSettings` (default `false` → zero mudança de comportamento).
2. Criar adapter fino `ShadowAtlasAdapter` (`<= 55L`, sem GPU) em `engine/render/include/tool/render/shadow_atlas_adapter.hpp` que traduz `std::vector<ShadowLight>` para `LightPrism::ShadowAtlas::Allocate(requests)` e devolve os retângulos UV normalizados por slot.
3. Registrar o passe `ShadowAtlasPass` no `RenderGraph` (`render_graph.hpp`) atrás de `useShadowAtlas == true`, com fallback automático para os 4 slots atuais (`PointShadowMap0..3`) se o atlas não couber ou falhar.
4. **Teste de regressão (CPU-only, `tests/test_render_lighting.cpp`):** alocar 6 luzes locais no `ShadowAtlasAdapter`, verificar ausência de sobreposição de tiles e fallback determinístico quando `useShadowAtlas == false`.

---

## 2. `A7` — `PlanarMirrorComp` e `sspEnabled` no Entity Manager (EM)

### Estado real encontrado (`apps/editor/em_sync.cpp`)
- `em_sync.cpp:273`: `const bool mirrorNow = cw.hasByIndex<PlanarMirrorComp>(i);`
- `em_sync.cpp:392`: `else if (e == selected || cw.hasByIndex<PlanarMirrorComp>(i) || isSkinned(e)) state = ...` — **objetos espelho caem fora do EM para a lista CPU (`emCpuList_`)**, embora já usem o mesmo `MeshId` e `Mat34`.
- `em_sync.cpp:408`: `pm.sspEnabled = mr.sspEnabled;` (**já existe** o bit 21 em `texInfo.z` no `EntityManager`!), mas em `L420`/`L437` o predicado ainda exclui proxies com `pm.sspEnabled` de batches Deferred EM.

### Passos cirúrgicos (`<= 40L` cada função, Lei 34)
1. **`PlanarMirrorComp`:** manter o passe de reflexão planar (`drawMirror`) na CPU **apenas para o plano de recorte**, mas parar de forçar rebuild completo da assinatura `key` (`em_sync.cpp:163`) quando apenas o `PlanarMirrorComp` de outra entidade for alterado — usar marcação incremental `changedSince<PlanarMirrorComp>` (`L210`, já existente!).
2. **`sspEnabled`:** criar helper `emCanBatchDeferred(const ProxyParams& pm, const Material& mat)` (`<= 15L`) centralizando o critério hoje duplicado em `em_sync.cpp:420` e `:437`, e adicionar flag `TOOL_EM_DEFERRED_SSP=1` (default `0` até conferência visual nas 3 APIs) para testar `sspEnabled` dentro do EM Deferred.
3. **Teste de regressão:** `apps/editor/tests/` verificando `emCanBatchDeferred` para opaco, translúcido, emissivo, `shadowOnly` e `sspEnabled` (com flag `0` vs `1`).

---

## 3. `B3` — Dirty Tracking Unificado no `World` (Desenho + 1º Passo Seguro)

### Estado real encontrado (`engine/ecs/include/tool/ecs/world.hpp:44-95`)
- `ChangeTracker` (`L44-53`) usa `size_t limit = 4096;` (fixo!).
- `L69`: quando `cur.size() >= limit`, seta `saturated.store(true)` e **descarta** todas as mudanças até o próximo `changeMark()`.
- `L87`: `visit(since, fn)` devolve `false` quando saturado → `em_sync.cpp` e `editor_hier.cpp` caem em **varredura total O(N)**!

### Desenho unificado (zero quebra de ABI/API)
- Manter a API pública `epochOf<T>()` e `changedSince<T>(mark, fn)` intacta.
- **1º passo seguro (`<= 25L` em `world.hpp`):**
  1. Tornar `limit` configurável via método `setChangeLimit(size_t maxEntries)` em `World` (default `4096`, permitindo subir proporcionalmente a `liveCount() / 4`, teto `65536`, para cenas com 50k–100k entidades móveis).
  2. Adicionar contador `u64 saturationCount() const noexcept` em `ChangeTracker`/`World` para telemetria em `perf.snapshot` (prova objetiva de quantas vezes a janela saturou por quadro!).
- **Teste de regressão (`tests/test_ecs.cpp`):**
  - `change_tracker_configurable_limit_and_telemetry`: com `limit = 4096`, 8.000 escritas saturam (`visit == false`, `saturationCount() == 1`); com `setChangeLimit(16384)`, as 8.000 escritas são enumeradas integralmente (`visit == true`, `saturationCount() == 0`).

---

## Verificadores Finais e Critérios de Aceite
- `python tools/leis/check_laws.py` (`13: 2`, `pioras: 0`).
- `python tools/editor/check_include_cycles.py` (`0 ciclos`).
- `python tools/tests/check_engine_invariants.py` (`7/7 OK`).
- Funções novas/alteradas `<= 80L` (Lei 34).
- Rollback em 1 revert por item (`A5`, `A7`, `B3` independentes entre si).
