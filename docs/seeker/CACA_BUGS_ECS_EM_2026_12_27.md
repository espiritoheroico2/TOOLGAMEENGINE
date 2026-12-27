# Caça a Bugs Reais — ECS, Scene e Entity Manager

- **Data:** 27/12/2026
- **Agente:** Seeker-1 (modo 100% read-only em código; `BUGCOUT.md` intocado; sem build)
- **Alvos:** `engine/core/include/tool/core/handle.hpp`, `engine/ecs/include/tool/ecs/world.hpp`, `engine/render/include/tool/render/entity_manager.hpp`, `apps/editor/em_sync.cpp`.

---

## Resumo Quantitativo
| Subsistema | Bugs encontrados | P0 | P1 | P2 |
|---|---:|---:|---:|---:|
| ECS (`engine/ecs/include/tool/ecs/world.hpp`) | 2 | 0 | 2 | 0 |
| Entity Manager (`entity_manager.hpp`, `em_sync.cpp`) | 4 | 1 | 1 | 2 |
| **Total** | **6** | **1** | **3** | **2** |

*(Nota: `HandleAllocator` em `engine/core/include/tool/core/handle.hpp` protege corretamente contra wraparound de `UINT32_MAX` aposentando o slot em `destroy()` e retornando `kNullHandle` em `renew()` — nenhum bug real encontrado nele.)*

---

## 1. ECS (`engine/ecs/include/tool/ecs/world.hpp`)

### `CB-ECS-01` [P1] — `forEachDense` / `parallelEachDense` leem fora dos limites se o callback remover componente / destruir entidade
- **Local:** `engine/ecs/include/tool/ecs/world.hpp:252-274` (`forEachDense` e `parallelEachDense`)
- **Mecanismo:** ambos capturam `const size_t n = st->data.size();` **antes** do loop e iteram diretamente sobre `st->denseIdx[p]` e `st->data[p]`. Se o callback chamar `destroy(e)` ou `remove<T>(e)`, `Storage::remove` faz swap-and-pop (`data.pop_back()` / `denseIdx.pop_back()`), e as iterações finais `p >= st->data.size()` executam **out-of-bounds read** em `denseIdx`/`data` (crash ou corrupção).
- **Correção sugerida:** documentar explicitamente o contrato "proibido mutar estrutura" **e** adicionar guarda `TOOL_DEBUG_LEVEL >= 2` (assert de que `st->data.size() == n` após a varredura, ou flag `iterating_`).
- **Teste sugerido:** em `tests/test_ecs.cpp`, testar `destroy()` dentro de `each()` (deve funcionar via `L.v`) e validar o contrato em `forEachDense`.

### `CB-ECS-02` [P1] — `eachRead` e `parallelEach` iteram `smallestIndices(st...)` por referência direta
- **Local:** `engine/ecs/include/tool/ecs/world.hpp:243-250` (`eachRead`) e `276-291` (`parallelEach`)
- **Mecanismo:** diferente de `each()` (que copia para `L.v`), `eachRead` e `parallelEach` seguram `const auto& idx = smallestIndices(st...);` direto no `denseIdx` do menor storage. Se qualquer chamador remover um componente do tipo menor durante `eachRead`, o swap-and-pop desloca um elemento para um índice já visitado (**entidade silenciosamente pulada**). Em `parallelEach`, há risco de data race se houver escrita estrutural.
- **Correção sugerida:** manter contrato explícito read-only estrutural com assert de debug (`size()` inalterado / `structuralEpoch()` inalterado).
- **Teste sugerido:** em `tests/test_ecs.cpp`, verificar preservação de `structuralEpoch()` em `eachRead`/`parallelEach` sob debug.

---

## 2. Entity Manager (`entity_manager.hpp` e `apps/editor/em_sync.cpp`)

### `CB-EM-01` [P0] — `emSyncScene()` destrói `emStore_` sem chamar `gpu.setEntityManager(nullptr)` nem limpar `emPrevSelected_` no caminho `assetsChanged`
- **Local:** `apps/editor/em_sync.cpp:173-179`
- **Mecanismo:**
  ```cpp
  if (assetsChanged) {
    ...
    emStore_ = std::make_unique<tool::render::EntityManager>();
    emStore_->setAsyncLods(true);
    emEntry_.clear(); emMultiParts_.clear(); emChunks_.clear(); emGrass_.clear(); emGrassStoreUid_ = 0; emCpuList_.clear(); emShadowList_.clear();
  }
  ```
  Ao substituir `emStore_`, o `EntityManager` anterior é imediatamente destruído **enquanto `gpu.em_` ainda aponta para ele** (dangling pointer até o final de `emSyncScene`, ao contrário de `emReset()` nas linhas `124-137` que chama `gpu.setEntityManager(nullptr)` e limpa `emPrevSelected_ = {}`). Qualquer retorno antecipado, exceção ou acesso antes da reatribuição resulta em **use-after-free**.
- **Correção sugerida:** chamar `gpu.setEntityManager(nullptr);` antes de recriar `emStore_` e limpar `emPrevSelected_ = {};` (exatamente como `emReset()`).
- **Teste sugerido:** teste de regressão em `selftest_render.cpp` trocando um asset com `emStore_` ativo e verificando que `gpu` nunca segura ponteiro velho.

### `CB-EM-02` [P1] — `EntityManager::remove()` não invalida entrada antiga em `movedList_` quando o slot `d` já estava na lista
- **Local:** `engine/render/include/tool/render/entity_manager.hpp:395-398`
- **Mecanismo:** quando `motion_` está ativo e o proxy no índice denso `d` (que já tinha sido empurrado para `movedList_` neste quadro) é removido, o proxy `last` é movido para `d`. Se `last` **não** se moveu neste quadro (`movedAt_[last] != motionTick_`), a entrada antiga de `d` continua em `movedList_` e passa a apontar para o novo morador de `d` (o próprio comentário em L493 admite que `movedList_` pode ficar velho/duplicado).
- **Correção sugerida:** garantir que quem consome `movedList_` sempre cheque `d < movedAt_.size() && movedAt_[d] == motionTick_` (já documentado) **ou** filtrar na origem/reset.
- **Teste sugerido:** em `tests/test_entity_manager.cpp`, mover proxy A, manter proxy B parado, remover A (B vem para slot de A) e confirmar que `movedThisFrame(B)` é `false`.

### `CB-EM-03` [P2] — `isAffineFinite()` aceita matriz com escala zero (singular)
- **Local:** `engine/render/include/tool/render/entity_manager.hpp:80-84`
- **Mecanismo:** `isAffineFinite()` verifica apenas finitude da soma e última linha `(0,0,0,1)`. Matrizes com escala zero em um eixo (`scale = (0, 1, 1)`) passam e vão para o Entity Manager GPU, onde o cálculo da matriz normal pode degenerar.
- **Correção sugerida:** checar também se as 3 colunas superiores não são todas degeneradas (ou documentar proteção no shader `pbr.hlsl`).
- **Teste sugerido:** em `tests/test_entity_manager.cpp`, validar comportamento com escala `(0, 1, 1)`.

### `CB-EM-04` [P2] — `updateRegionStreaming()` ignora movimento de entidades quando a câmera permanece na mesma célula
- **Local:** `apps/editor/em_sync.cpp:80-82`
- **Mecanismo:** a assinatura de cache `sig` usa apenas `mv.n`, `cv.n`, `sv.n`, `rSize`, `loadR` e `unloadR` — não inclui `epochOf<Transform>()`. Se uma entidade sair de `unloadRadius` ou entrar em `loadRadius` enquanto o foco `(frx, frz)` fica na mesma célula, o early-return `if (emStreamWasOn_ && frx == ... && sig == emStreamSig_) return;` pula a reavaliação e a entidade nunca carrega/descarrega.
- **Correção sugerida:** incluir `w.epochOf<Transform>()` (ou flag de movimento) em `sig`, mantendo fast-path quando nada se moveu.
- **Teste sugerido:** teste unitário/selftest movendo um objeto além de `unloadRadius` com câmera parada e verificando `dormant == true`.
