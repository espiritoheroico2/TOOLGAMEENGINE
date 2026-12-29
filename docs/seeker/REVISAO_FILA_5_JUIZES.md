# Checklist de Revisao em Fila — 5 Juizes (13 Bugs)

- **Data:** 2026-12-29
- **Revisor:** Seeker (`Gemini Neon Medium`)
- **Modo:** 100% somente-leitura em C++/HLSL/CMake (sem editar codigo de producao, sem `cmake --build`, sem git de escrita).
- **Escopo (13 bugs):**
  - **Abertos (7 — `BUGCOUT.md` secao 4):** `BUG-384` (P0), `BUG-051` (P1), `BUG-057` (P1), `BUG-288` (P1), `BUG-385` (P1), `BUG-386` (P1), `BUG-387` (P1)
  - **Parciais (4 — `BUGCOUT.md` secao 4):** `BUG-049`, `BUG-050`, `BUG-054`, `BUG-055`
  - **Antigos/reconferir incluidos no lote (2 — `BUGCOUT.md` secao 5):** `BUG-064`, `BUG-068`

---

## 1. Portoes Globais Obrigatorios (conferir em TODOS os 5 Juizes)

1. **Colisao entre os 5 Juizes em paralelo (ODR / assinaturas / ABI):**
   - Nenhuma definicao duplicada (ODR), nenhuma mudanca silenciosa de assinatura publica sem atualizar todos os callers e testes.
   - Conferir se dois Juizes tocaram o mesmo header/struct (ex.: `editor_state.hpp`, `gpu_renderer.hpp`, `scenes_spriteui.hpp`, `rhi_diligent`) e deixaram conflito semantico ou campo desalinhado.
2. **Teto de linhas — Lei 13 (`<= 1.200L`) [BASELINE MEDIDO EM 2026-12-29]:**
   - `apps/editor/editor_state.hpp`: **1.193L** (margem: **7L** — risco CRITICO)
   - `apps/editor/scenes_spriteui.hpp`: **1.171L** (margem: **29L** — risco ALTO)
   - `engine/render/include/tool/render/gpu_renderer.hpp`: **1.133L** (margem: **67L** — risco MEDIO)
   - Nenhum arquivo ja `> 1.200L` pode crescer nem 1 linha.
3. **Leis estruturais criticas:**
   - **Lei 34:** funcoes novas/alteradas `<= 80L`.
   - **Leis 15/16:** `0` includes reversos (`engine/` nunca inclui `apps/editor/`).
   - **Lei 27:** `Diligent::` e `SDL_` estritamente confinados as camadas donas.
   - **Lei 47:** todo bug corrigido exige teste de regressao proporcional; **nunca** aceitar teste afrouxado, tolerancia inflada ou contagem reduzida para mascarar crash/flake.
4. **Compatibilidade `Editor.ScenesView` + `editor_selftest`:**
   - Conferir qualquer impacto em `apps/editor/scenes_spriteui.hpp`, `apps/editor/tests/test_scenes_*`, `editor_state.hpp` e fluxos do `editor_selftest`.
5. **Lacuna headless vs hardware real:**
   - Nunca aceitar verde em `SDL_VIDEODRIVER=dummy` ou mock CPU como prova de flip-model, pacing (`p99`), `Present`, VRAM/RAM Vulkan/D3D12 ou driver real. Sem prova em hardware real, marcar `NAO VERIFICADO` / `INCOMPLETO` para esse trecho.
6. **Shaders / Paridade CPU<->GPU:**
   - Qualquer mudanca em `.hlsl`/`.hlsli`/`.glsl` exige `sizeof`/alinhamento conferido, slots `tN`/`uN`/`bN` intactos e `build_glsl.py --check` verde.

---

## 2. Pontos Exatos de Risco por Bug / Frente

### Frente A — Determinismo, Shaders e Sombras (`BUG-384`, `BUG-064`, `BUG-068`)
- **`BUG-384` [P0]** *(Pixel nao-deterministico `x=786, y=368` na vista `Scene`)*:
  - Exigir causa raiz real (memoria/target nao inicializado, barrier ausente, ordem nao-deterministica de draw/hash, race entre threads/passes, NaN/Inf).
  - Rejeitar "solucoes" cosmeticas ou mascaramento por tolerancia no teste de diff de imagem.
- **`BUG-064`** *(Avisos HLSL `X4000` de variavel possivelmente nao inicializada)*:
  - Conferir que a inicializacao nao esconde branch logico quebrado nem altera cor/normal valida.
  - Exigir `build_glsl.py --check`, `check_bindings.py` e `check_mirror.py` 100% verdes.
- **`BUG-068`** *(Corte de sombras de chunks de blocos em mundos grandes)*:
  - Conferir calculo de bounds/cascades/frustum/bias para chunks distantes e paridade CPU<->GPU.
  - Verificar se nao degrada resolucao/estabilidade de sombra perto da camera nem estoura `gpu_renderer.hpp <= 1.200L`.

### Frente B — Pacing, RAM Vulkan e D3D12 (`BUG-385`, `BUG-386`, `BUG-049`, `BUG-054`)
- **`BUG-385` [P1]** *(Latencia `p99` travada em ~8,3–8,9 ms no Vulkan)* & **`BUG-049`** *(Alternancia 8↔26 ms com limite de FPS)*:
  - **REGRA INEGOCIAVEL (`TOOL-E150`):** `Flush()` pos-`Present` e obrigatorio. Conferir que nao foi removido nem burlado sem prova formal.
  - Verificar logica de frame limiter / sleep / spin-wait / fence wait: nao queimar 100% de CPU nem introduzir drift/stutter em VSync on/off.
- **`BUG-386` [P1]** *(+108 MB RAM no boot vazio em Vulkan vs D3D12)*:
  - **REGRA INEGOCIAVEL:** preservar `TOOL_DYNAMIC_HEAP_MB` (leitura de env var, clamp seguro e comportamento de fallback).
  - Conferir que reducao de heaps/pools *eager* em `engine/rhi_diligent/` nao quebra cenas pesadas (Bistro/estresse) por OOM de descriptor/dynamic heap.
- **`BUG-054`** *(D3D12 precisa de janela oculta ~1,2 ms/quadro para nao vazar descritores)*:
  - Conferir que eliminacao/otimizacao da janela oculta nao reintroduz leak de descritores em D3D12 nem quebra headless/multi-viewport.

### Frente C — Abertura de Vista & Compilacao RT (`BUG-387`, `BUG-050`)
- **`BUG-387` [P1]** *(2o quadro ~655 ms com ~276 ms sem zona de profiler + `Q-162` GPU 2–4x lenta em vista recem-aberta)*:
  - Conferir zonas de profiler adicionadas (sem alocacao/overhead no hot path) e se os ~276 ms cegos agora tem dono mensuravel.
  - Conferir mitigacao de `Q-162` (warmup/lazy init/PSO/reuso de recursos) sem regressao de memoria ou flicker no 1o/2o quadro.
  - Conferir `editor_state.hpp <= 1.200L` e `gpu_renderer.hpp <= 1.200L`.
- **`BUG-050`** *(Editor congelava ao compilar shaders de ray tracing)*:
  - Conferir compilacao assincrona/cache: thread safety no acesso a RHI/device, fallback limpo enquanto shaders nao estao prontos, cancelamento seguro no shutdown/troca de cena (sem UAF/dangling pointer).

### Frente D — Scripts Assincronos no Editor (`BUG-288`)
- **`BUG-288` [P1]** *(Janela de script do objeto e Play com script novo travam editor fora do MCP)*:
  - Conferir reentrancia e corrida: clicar Play 2x, editar script durante compilacao, fechar projeto/trocar cena ou apertar Stop no meio do build assincrono.
  - Conferir integridade de estado do `Editor` (`editor_state.hpp <= 1.200L`), compatibilidade com `Editor.ScenesView` e `editor_selftest`, e que erros de compilacao continuam visiveis ao usuario.

### Frente E — Testes Flaky & Estabilidade ECS/RT (`BUG-051`, `BUG-057`, `BUG-055`)
- **`BUG-051` [P1]** *(Teste de oclusao no Vulkan falhando intermitentemente)*:
  - **PROIBIDO** "corrigir" com `sleep` magico, retry cego ou relaxamento de assert.
  - Exigir sincronizacao/barrier/fence/readback deterministica ou correcao de race real.
- **`BUG-057` [P1]** *(Teste isolado da grade de sondas da Light Prism falhava)*:
  - Conferir se a correcao ataca a causa raiz (geometria/grade/inicializacao/bindings) e mantem o teste isolado rigoroso.
- **`BUG-055`** *(Teste de ECS com muitas esferas derrubava o editor)*:
  - Conferir causa raiz (UAF, overflow de indice/pool, stack overflow, limite de entidades ou sincronizacao EM/GPU).
  - Exigir teste de regressao com carga real de muitas esferas (rejeitar reducao artificial de contagem para "passar").

---

## 3. Os 7 Verificadores Estaticos Obrigatorios (rodar ao final da fila)

Executar na raiz do repositorio assim que os 5 Juizes concluirem (somente-leitura):

1. `python tools/leis/check_laws.py`
2. `python tools/tests/check_engine_invariants.py`
3. `python tools/shaders/check_bindings.py`
4. `python tools/shaders/check_mirror.py`
5. `python tools/shaders/build_glsl.py --check`
6. `python tools/editor/check_include_cycles.py`
7. `python tools/editor/check_translations.py`

*(Adicional de contagem de linhas nos 3 headers criticos: `editor_state.hpp`, `scenes_spriteui.hpp`, `gpu_renderer.hpp`.)*

---

## 4. Fila de Auditoria (status)

| Ordem | Juiz | Bugs cobertos | Relatorio recebido | Revisao linha a linha | Veredito Seeker |
|---:|---|---|---|---|---|
| 1 | Juiz 1 | *(aguardando despacho)* | Nao | Pendente | — |
| 2 | Juiz 2 | *(aguardando despacho)* | Nao | Pendente | — |
| 3 | Juiz 3 | *(aguardando despacho)* | Nao | Pendente | — |
| 4 | Juiz 4 | *(aguardando despacho)* | Nao | Pendente | — |
| 5 | Juiz 5 | *(aguardando despacho)* | Nao | Pendente | — |
