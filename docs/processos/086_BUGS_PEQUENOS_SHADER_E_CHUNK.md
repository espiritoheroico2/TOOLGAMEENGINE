# Processo 086 — [P1] Shaders (`BUG-064`), Sombras CSM de Chunks (`BUG-068`) e `ProbeGrid` (`BUG-057`)

- **Prioridade:** **P1** (Render, Shaders, Sombras CSM e Light Prism)
- **Data:** 28/12/2026 (consolidado 29/12/2026 pelo Flow; absorve antigo `097`) · **Autor:** Seeker / Flow
- **Status:** **`086-A` (`BUG-064` + `BUG-068`) APROVADO / PRONTO PÓS-BUILD**; **`086-B` (`BUG-057`) BLOQUEADO** aguardando decisão **A3 do João** (Processo `007`).
- **Bugs cobertos:**
  - `BUG-064` (`Reconferir`, Render) — Avisos `X4000` de parâmetro `out` possivelmente não inicializado em shaders HLSL.
  - `BUG-068` (`Reconferir`, Light Prism e RT) — Mapa de sombra/frustum corta chunks de blocos quando escalados.
  - `BUG-057` (`Aberto`, `[P1]`, Testes e build) — Teste isolado da grade de sondas (`ProbeGrid`) da Light Prism falhando.
- **Quem edita (`086-A`):** `assets/shaders/hlsl/ssr.hlsl`, `Projeto Final/assets/shaders/hlsl/ssr.hlsl`, GLSL regenerado por `build_glsl.py`, `tools/tests/check_engine_invariants.py`, `apps/editor/chunk_cull_radius.hpp` (novo, pequeno), `apps/editor/editor_render_scene.cpp` (sem crescer, Lei 13) e teste CPU em `tests/`.

---

## 1. Causa raiz comprovada (`arquivo:linha`)

### 1.1 `BUG-064` — `X4000` (`out` não inicializado)
- **Único defeito confirmado:** `assets/shaders/hlsl/ssr.hlsl:69-71` — `Probe(..., out hp, out rayD, out sd)` faz `return false` em `:71` **antes** de atribuir `hp`, `rayD` e `sd` (`:72-74`).
- **Auditados e confirmados corretos (lidos integralmente):**
  - `occlusion_common.hlsl:16` (zera `c`/`radius`);
  - `rt_lightprism.hlsl:87-91` (`BuildBasis`), `:147-152` (`InstTransformRay`), `:157` (`BvhIntersect`);
  - `ddgi_sample.hlsl:68` (zera `outIrradiance`);
  - `assets/shaders/hlsl/particles.hlsl:153-165` (`GetLighting`: ambos ramos `if`/`else` atribuem `sunDir`, `sunInt`, `sunCol`, `ambCol`);
  - `assets/shaders/hlsl/particles.hlsl:178-259` (`EvalBillboard`: ramos `mode == 1u` `:192-201`, `mode == 2u` `:203-227` e `mode == 0` `:229-259` atribuem `outCol` e `outAlpha` antes de todo `return`).

### 1.2 `BUG-068` — Chunk voxel cortado / CSM
- `apps/editor/editor_render_scene.cpp:129-136`: `skipCulled` escala o raio da malha por `sc = max(hypot(linhas de wm))`.
- `apps/editor/editor_render_scene.cpp:174-184`: chunk voxel calcula `half = vc.cell * kChunkSize * 0.5f`, `r = half * 1.7321f` (`:181`) e centro `wm.transformPoint` (`:182`), mas **não escala o raio `r` por `wm`**. Com escala `> 1`, o chunk/sombra é cortado na borda do frustum.

### 1.3 `BUG-057` — `lp_probe_grid_tests` (Decisão A3 do João pendente)
- `third_party/LightPrism/tests/CMakeLists.txt:28`: `lp_add_test(lp_probe_grid_tests test_probe_grid.cpp)`.
- `third_party/LightPrism/CMakeLists.txt:25`: `src/Rt/ProbeGrid.cpp`.
- `tests/test_render.cpp:5`: único vestígio no editor é `#include "LightPrism/Rt/ProbeGrid.hpp"` (`grep ProbeGrid` = 1 achado).

---

## 2. Plano passo a passo cirúrgico (`<= 80L`/função — Leis 5, 13, 28, 34)

### Etapa `086-A` (APROVADA pelo Juiz)
1. **`BUG-064` (<= 10L):** em `assets/shaders/hlsl/ssr.hlsl:70`, inserir `hp = int2(0, 0); rayD = 0.0; sd = 0.0;` antes do `return false`. Espelhar nos **2 destinos reais**: `assets/shaders/hlsl/ssr.hlsl` e `Projeto Final/assets/shaders/hlsl/ssr.hlsl` (`check_mirror.py:8-9` só cobre `lightprism`). Conferir **identidade por hash** (`Get-FileHash` / `fc`) e regenerar GLSL (`python tools/shaders/build_glsl.py` + `--check`).
2. **Checagem Python (`tools/tests/check_engine_invariants.py`):** adicionar `check_out_params_initialized(root)` (registrada em `run_all :161` e testada em `run_self_test :182`). **Teste negativo obrigatório (Lei 5):** incluir o corpo do `Probe` antigo (sem zerar) e exigir falha; allowlist documentada `// out-init: ok`.
3. **`BUG-068` (<= 12L):** criar helper puro `chunkCullRadius(const Mat4&, float cell)` em `apps/editor/chunk_cull_radius.hpp` (mesmo `sc` de `editor_render_scene.cpp:135-136`) e chamar em `:181` (**sem crescer `editor_render_scene.cpp`**, Lei 13).

### Etapa `086-B` — `BUG-057` (BLOQUEADA — aguarda decisão A3 do João)
- **Opção A (aposentar `ProbeGrid` legado):** somente após "A" explícito do João e aprovação do Juiz — remover `lp_probe_grid_tests` do CMake, remover `#include` de `tests/test_render.cpp:5`, retirar `ProbeGrid.cpp` do CMake e encerrar `BUG-057` por descontinuação.
- **Opção B (corrigir sonda `{4,0,-5}`):** isolar caso mínimo em teste CPU-only e corrigir índice/interpolação sem afrouxar tolerância.

---

## 3. Testes objetivos (CPU/Python vs GPU)
| Teste | Tipo | O que prova |
|---|---|---|
| `check_engine_invariants.py` (`run_self_test` + `run_all`) | Python (sem build) | `Probe` antigo falha; `Probe` corrigido passa |
| `build_glsl.py --check`, `check_mirror.py`, `check_bindings.py`, `Get-FileHash` | Python/Shell | 2 espelhos idênticos, GLSL sincronizado, bindings ok |
| `chunkCullRadius` (escala 1, escala 3, escala `(1,4,2)`) | CPU-only (`tests/`, `ctest`) | Raio escala pelo maior eixo de `wm` |
| Compilação de shaders no build | Build | Zero avisos `X4000` |

## 4. Critérios de aceite mensuráveis
- `086-A`: `build_glsl.py --check` = 0, `check_bindings.py` = 0, hashes dos 2 `ssr.hlsl` iguais, teste negativo Python vermelho para `Probe` antigo e verde para o novo, teste CPU de `chunkCullRadius` verde, `editor_render_scene.cpp` sem crescimento (Lei 13), `check_laws.py` = 0.
- `086-B`: executado somente após decisão A3 do João.

## 5. Riscos e Rollback
- **Riscos:** falso positivo da heurística Python (coberto por `// out-init: ok`); esquecer de atualizar o espelho `Projeto Final` (coberto por `Get-FileHash`).
- **Rollback:** reverter por arquivo (`ssr.hlsl` + espelho + GLSL, `check_engine_invariants.py`, `chunk_cull_radius.hpp`, `editor_render_scene.cpp`). Sem migração de dados.

## 6. Parecer do Juiz preservado (28/12/2026)
- `086-A` **APROVADO** (`BUG-064` + `BUG-068`); `BUG-057` fora deste lote até decisão A3 do João. `GetLighting`/`EvalBillboard` lidos integralmente em 29/12/2026 e confirmados ok.
