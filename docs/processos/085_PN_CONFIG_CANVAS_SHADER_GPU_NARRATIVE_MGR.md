# Processo 085 — Plano Cirúrgico Etapa 1: `PN-16` (Config Canvas), `PN-19` (Shader Graph GPU) e `PN-20` (Narrative Manager)

- **Data:** 28/12/2026
- **Autor:** Seeker-1 · **Status:** **EXECUTADO E ENTREGUE (Juiz)** — aguarda build/ctest (`7/7` verificadores estáticos verdes).
- **Escopo:** **Etapa 1 estrutural** dos 3 épicos finais do `PRESENTE_DE_NATAL.md` — fatiada para manter todas as funções `<= 80L` (Lei 34), baixo risco e testável em CPU sem quebrar cenas existentes (Leis 17/134).
- **Regras:** `check_laws.py` = `pioras: 0`, `check_bindings.py` exit 0, `check_translations.py` = `0 sem traducao`, `check_include_cycles.py` = `0 ciclos`.

---

## 1. `PN-16` — `Configuration Canvas` automático em toda cena nova
- **Objetivo:** toda cena nova nasce com um objeto `Configuration Canvas` na Hierarchy (**visível**, **desativado por padrão**), pronto para virar o menu de opções do jogo (Gráficos / Som / Acessibilidade / Efeitos + rodapé Salvar / Resetar / Fechar).
- **Arquivos:**
  - `apps/editor/object_factory.cpp` / `editor_scene_file.cpp`: helper `createDefaultConfigCanvas(Scene&)` (`<= 55L`) chamado apenas na criação de cena nova (**nunca** modifica cena antiga ao abrir).
  - `apps/editor/components.hpp`: flag leve `bool isConfigCanvas = false;` em `CanvasComp` (padrão `false`, serializada com compatibilidade backward).
  - `apps/editor/view_overlays.hpp`: renderizar as 4 abas (`Graphics`, `Audio`, `Accessibility`, `Effects`) + rodapé (`Save`, `Reset`, `Close`) quando o `Configuration Canvas` estiver ativo, ligando os controles aos perfis/settings do processo `083`.
  - Chaves i18n em `assets/lang/{en,pt-BR,es}.json`.
- **Teste CPU-only:** em `apps/editor/tests/test_canvas_widgets.cpp`, validar criação de `Configuration Canvas` (presente, `isConfigCanvas == true`, inativo por padrão), 4 abas + 3 botões no rodapé e ida/volta de serialização JSON.

---

## 2. `PN-19` (Etapa 1) — `Shader Graph` com parâmetros destravados + uniforme `time` real na GPU
- **Objetivo da Etapa 1:**
  1. Remover o bloqueio indevido dos sliders/propriedades do material (ex.: roughness, metallic, emission, tint) quando um `.shadernodes.json` estiver vinculado ao objeto.
  2. Expor uniforme `time` real (em segundos contínuos do relógio da cena/Play) no código HLSL/GLSL gerado por `apps/editor/shader_graph.hpp`, permitindo animações procedurais reais na GPU.
  3. **Fallback seguro:** manter o bake em CPU (`shader_bake.hpp`) quando o backend gráfico não suportar compilação/execução do shader customizado (Lei 28).
- **Arquivos:**
  - `apps/editor/inspector_panel_components.cpp` (onde os campos do material são desabilitados por `hasShaderGraph`): liberar edição e propagar parâmetros ao material/uniform buffer.
  - `apps/editor/shader_graph.hpp`: adicionar nó/entrada `Time` e declarar `gTime` no codegen HLSL e GLSL (mantendo `sgSafeNormalize` e clamp seguro da Onda 1B).
  - `engine/render/src/gpu_renderer_end.cpp` (ou `prepareMainFrameAndCull`): alimentar `fc.time` (se já existir campo reservado no `FrameCB` sem quebrar layout de 16 B) — conferir `check_bindings.py`.
- **Testes:**
  - `apps/editor/tests/test_shader_graph.cpp`: confirmar que o nó `Time` gera código HLSL e GLSL válidos e que `sg::evaluate(g, pl, ctx)` com `ctx.time = 1.5f` altera a saída.
  - `python tools/shaders/check_bindings.py` + `python tools/shaders/build_glsl.py --check`.

---

## 3. `PN-20` (Etapa 1) — Objeto `Narrative Manager` na Hierarchy + 4 blocos padrão + variáveis globais
- **Objetivo da Etapa 1:**
  1. Novo tipo lógico `Narrative Manager` na Hierarchy: **sem `Transform`**, **sem ícone/gizmo 3D na `Scene`**, com seletor de arquivo `.narrative.json` e parâmetros no Inspector.
  2. Todo grafo narrativo novo nasce com os **4 blocos base**: `Create`, `Start`, `Update`, `Save`.
  3. Tabela persistente de **variáveis globais entre cenas** (`NarrativeGlobals`), acessível pelo runtime/codegen C++ e limpa apenas em `New Game` / `Stop`.
- **Arquivos:**
  - `apps/editor/components.hpp`: `NarrativeManagerComp` (sem exigir `Transform`, campo `std::string graphPath;`, `bool persistGlobals = true;`).
  - `apps/editor/narrative_model.hpp`: ao criar novo grafo, popular automaticamente os 4 blocos fixos/base `Create`, `Start`, `Update`, `Save` (preservando abertura de grafos antigos sem alterá-los!).
  - `engine/narrative/include/tool/narrative/narrative.hpp`: adicionar tabela `std::map<std::string, double> globals` (ou `FlatMap`) com `getGlobal`/`setGlobal`/`clearGlobals`.
  - `apps/editor/inspector_panel_components.cpp` + `apps/editor/editor_render_scene.cpp`: exibir painel do `Narrative Manager` no Inspector e garantir zero desenho de gizmo/ícone 3D na `Scene`.
- **Testes CPU-only:**
  - `apps/editor/tests/test_narrative_model.cpp`: validar que novo grafo contém `Create`, `Start`, `Update`, `Save` e compila limpo sem erro.
  - `tests/test_narrative.cpp`: validar persistência de `NarrativeGlobals` entre duas instâncias de `Runtime` (simulando troca de cena) e limpeza explícita em `clearGlobals()`.

---

## Verificadores finais e critérios de aceite
1. `python tools/leis/check_laws.py` → `pioras: 0`.
2. `python tools/shaders/check_bindings.py` + `python tools/shaders/build_glsl.py --check` → `exit 0`.
3. `python tools/editor/check_translations.py` → `0 sem traducao`.
4. `python tools/editor/check_include_cycles.py` → `0 ciclos`.
5. `python tools/tests/check_engine_invariants.py` → `exit 0`.
6. Testes `Editor.CanvasWidgets`, `Editor.ShaderGraph`, `Editor.NarrativeModel` e `tool_tests` verdes no `ctest`.
