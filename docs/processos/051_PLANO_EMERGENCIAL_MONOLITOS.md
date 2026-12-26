# PROCESSO 051 — Plano Emergencial: Redução > 60% de `gpu_renderer.hpp` e `editor_state.hpp` (Plano 29)

- **Data:** 2026-12-26
- **Autor / Relator:** Coordenação (com base em pesquisa de boas práticas C++/Game Engine e mapeamento real de linhas)
- **Juiz designado:** Juiz-1 (`Gemini Hydrogen Medium`)
- **Plano vinculado:** `docs/planos/29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md`
- **Status:** REAPRESENTADO PARA JULGAMENTO (v2 — 3 lacunas fechadas; PLANO APENAS — NENHUM C++ EDITADO)

## 1. Pedido do João
> "o monolito gpu renderer e o editor state são os mais preocupantes, crie planos emergenciais para cuidar desses dois, não é possivel que não da pra reduzir ainda mais o tamanho deles de forma segura para mais da metade, seja criando outros codigos para absorver parte do trabalho, etc. pesquise na internet sobre como lidar com os monolitos, talvez venham boas ideias"

## 2. Réu (arquivos e provas reais)
- `engine/render/include/tool/render/gpu_renderer.hpp`: **4.884 linhas**, `end()` com **891L**, 508 campos / 214 funções (`coupling.py`).
- `apps/editor/editor_state.hpp`: **3.450 linhas**, `renderScene()` com **1.299L**, 124 campos / 136 funções, incluído por ~50 `.cpp` do editor.

## 3. Leis aplicáveis
3, 4, 13, 14, 23, 34, 47, 48, 56, 74.

## 4. Plano (v2 — ondas em `docs/planos/29_PLANO_EMERGENCIAL_MONOLITOS_GPU_E_EDITOR.md`)
- **Frente A (`gpu_renderer.hpp`, 4.884L → ~815L, -83%, 508 → ~168 campos):** G-E1 (`gpu_renderer_types.hpp`) → G-E2 (`gpu_pipeline_store.hpp` `-80c` + `gpu_renderer_init.cpp` em `tool_render_passes` linkando `tool_core`, `tool_sprite`, `tool_particles_ecs` — Lei 15) → [PORTÃO PASSO 1 DO 018] → G-E3 (`rt_accel_scene.*` + `gpu_renderer_rt.cpp` `-60c`) → G-E4 (`gpu_shadow_pass.*` + `gpu_cull_system.*` `-110c`) → G-E5 (`gpu_frame_pass.*` `-90c`, quebrando `end()` de 891L para `<= 80L`).
- **Frente B (`editor_state.hpp`, 3.450L → ~950L, -72%, 124 → ~52 campos):** E-E1 (`editor_rt_sync.*` + `editor_world_cache.*` `-36c`) → E-E3 (`editor_jobs.hpp` + `editor_play_lifecycle.cpp` `-16c`) → [PORTÃO PASSO 1 DO 018] → E-E2 (`editor_render_scene.cpp` `-12c`, quebrando `renderScene()` de 1.299L para `<= 80L`) → E-E4 (`editor_api_init.cpp` `-8c`).
- **Protocolo de medição (Lei 74):** medir tempo de recompilação incremental de `tool_editor` antes e depois de `G-E2` e `E-E2`.

## 5. Quem pode editar nesta rodada
**Ninguém** (julgamento exclusivo do plano; cada onda de execução terá autos próprios de arquivos liberados antes de tocar C++).

## 6. Critérios de aceite
- Redução > 60% em ambos os monólitos, levando ambos abaixo de 1.200 linhas (saída definitiva da Lei 13).
- `end()` e `renderScene()` abaixo de 80 linhas (Lei 34).
- Redução mensurável de campos diretos em `GpuRenderer` e `Editor` (`coupling.py`) e de tempo de recompilação incremental (Lei 74).
- Zero regressão em `ctest` (195/195), `editor_selftest` (1.632/1.632) e imagens de referência nas 3 APIs.

## 7. NÃO VERIFICADO
- Execução das ondas, tempos de compilação antes/depois e imagens de referência do Passo 1 do 018 (serão medidos na execução).

## 8. COMO REVERTER
- Apenas documentos `.md` criados nesta rodada.
