# Receitas Cirurgicas — Bugs Finais (`BUG-384`, `BUG-057`, `BUG-052`, `BUG-019`)

**Data:** 2026-12-28
**Runtime:** Gemini/Hydrogen (Medium)
**Modo:** 100% somente leitura de codigo C++/HLSL/CMake (zero edicao em producao).

---

## 1. `BUG-384` (`[P0]` — `A12` / `968dc0f`: Pixel nao-deterministico `x=786, y=368` na `Scene`)

- **Sintoma:** 1 pixel (`x=786, y=368`, proximo ao centro/horizonte em 1280x720) diverge entre execucoes identicas da vista `Scene`.
- **Provas encontradas no codigo:**
  1. `apps/editor/editor_state_view.cpp:36`: `if (!probeBaking_ && !probeStepDone_) { probeStepDone_ = true; bakeAutoProbes(); captureProbeFace(); }` — captura assincrona/progressiva de 1 face de sonda por quadro antes de `renderScene()`.
  2. `assets/shaders/hlsl/motion_cull.hlsl:34,75`: `TimeInfo.x` entra no deslocamento por tempo (`(TimeInfo.x + m.w) * m.y + m.z`).
  3. `apps/editor/editor_state_view.cpp:39`: `gpu.setRtViewActive(rtViewShouldTrace(vi))` + `ddgi2WarmingUp()` / acumulacao temporal (`rtTemporal_`).
  4. `bloom.hlsl:29,89` (`IgnNoise`) e `gtao.hlsl:87` (`bayer`) usam ruido espacial puro (deterministico para mesmo viewport).
- **Hipotese principal (a medir em runtime):** na janela/snapshot da `Scene`, um de tres fatores varia entre execucoes: (a) `TimeInfo.x` / `elapsed` ligado a relogio real (`steady_clock`) em modo interativo, (b) convergencia temporal de `DDGI` / `RT` / `probeStepDone_` em numero fixo de quadros, ou (c) `NaN`/variavel nao inicializada em pixel de silhueta em `pbr.hlsl`/`rt_lightprism.hlsl`.
- **Receita cirurgica (`<= 35L`, apos isolar com dump RGBA por passe em `(786, 368)`):**
  1. Criar teste CPU/GPU `scene_determinism_same_frame` (renderizar 2x a mesma cena apos reset de `resetMotionHistory()` + `TimeInfo.x = 0` + `setAsyncTextures(false)` + `finishTextures()`).
  2. Zerar `TimeInfo.x` e fixar semente/frameIndex em modo snapshot/deterministico, e inicializar explicitamente acumuladores no `PixelShader` / `ComputeShader` onde houver leitura condicional.

---

## 2. `BUG-057` (`[P1]` — Teste isolado da grade de sondas da Light Prism falhava)

- **Provas encontradas (`arquivo:linha`):**
  - `third_party/LightPrism/tests/test_probe_grid.cpp:286,290`: `lp_probe_grid_tests` falha no cenario `"canto com caixa"` (`min 0.00, max 181451.27x, degrau 33365.96x`, segundo `docs/processos/007_LIGHT_PRISM.md:20,22`).
  - `docs/processos/007_LIGHT_PRISM.md:33,64,129`: `ProbeGrid` (`third_party/LightPrism/src/Rt/ProbeGrid.cpp`, `745L`) foi **substituido pelo DDGI 2.0** e removido da engine em 23/12/2026; apenas 3 testes legados em `tests/test_render.cpp:898,1014,1072` ainda o referenciam.
- **Causa raiz:** `ref` muito pequeno perto do canto (`CHECK(ref > 0.005f)`) dividido por `std::max(ref, 1e-6f)` ou vazamento de sonda na quina onde 3 paredes se encontram no `ProbeGrid` legado (ja substituido pelo `Ddgi2` na engine).
- **Receita cirurgica (decisao do Joao ja pendente no Processo 007 A3):**
  - **Opcao A (se `ProbeGrid` for arquivado):** remover `lp_probe_grid_tests` do `ctest` padrao (ou mover `ProbeGrid` para legado) e migrar `tests/test_render.cpp:898,1014,1072` para `DdgiVolume`.
  - **Opcao B (se `ProbeGrid` ficar como referencia):** investigar em `ProbeGrid.cpp` por que o recuo `Seen(g2, p, n, eye)` no canto `{4.0, 0.0, -5.0}` cai em celula externa iluminada pelo sol (`4.0f` de irradiancia) e ajustar o offset pela soma das normais das 3 faces.

---

## 3. `BUG-052` (Parcial — Cilindro, cone, capsula e prismas virando caixa)

- **Provas encontradas (`arquivo:linha`):**
  - `apps/editor/editor_play.cpp:36-62`: **o modo `Auto (from mesh)` (`kind == 0`) JA resolve quase tudo!**
    - `m->shape == 4` (Cilindro) -> `Newtoon::ShapeType::Cylinder` (`:38-43`).
    - `m->shape == 5 || 6 || 8 || 9` (Cone, Capsula, Prismas) -> `Newtoon::ShapeType::CustomConvex` via `Newtoon::GlobalHullCache()` (`:44-61`).
  - **O que ainda falta (por isso esta "Parcial"):**
    1. `apps/editor/inspector_panel_components.cpp:11,62`: o dropdown `"Collider"` em `PhysicsComp` e `SolidBodyComp` so oferece `{"Auto (from mesh)", "Box", "Sphere"}` (clamped em `0..2`), impedindo escolha manual de `Cylinder` / `Capsule` / `Hull`.
    2. `apps/editor/editor_play.cpp:44-61`: Capsula usa `CustomConvex` (malha) em vez de `Newtoon::ShapeType::Capsule` analitico quando disponivel.
- **Receita cirurgica (`<= 25L`):**
  1. Em `apps/editor/inspector_panel_components.cpp:11,62`, ampliar o dropdown para `{"Auto (from mesh)", "Box", "Sphere", "Cylinder", "Capsule"}` (com i18n em `assets/lang/*.json`) e ajustar `std::clamp(..., 0, 4)`.
  2. Em `apps/editor/editor_play.cpp:31-36`, mapear `kind == 3` -> `Cylinder` e `kind == 4` -> `Capsule` (ou `CustomConvex` se Newtoon nao tiver `ShapeType::Capsule`), mantendo `kind == 0` automatico intacto.

---

## 4. `BUG-019` (`[P1]` — Objetos com o mesmo `.tool.cpp` dividem variaveis `static`)

- **Provas encontradas (`arquivo:linha`):**
  - `apps/editor/script_host.hpp:157-179`: `ScriptHost::add()` faz cache da DLL por `codeHash = scriptSourceHash(en.path + '\n' + en.source)` e compartilha o mesmo `std::shared_ptr<DllModule>` (`LoadLibraryW` unico) entre **todas** as entidades que usam aquele `.tool.cpp`.
  - Consequencia em C++: qualquer variavel `static` global ou `static` dentro de `ToolScript_Update` na DLL reside no segmento `.data`/`.bss` unico da DLL carregada, sendo compartilhada por todas as entidades.
- **Receita cirurgica (`<= 35L`, sem quebrar scripts existentes que usam `tool::state<T>(ctx)`):**
  1. Em `apps/editor/script_compiler.hpp` (logo antes de `compileCppToDll`, `:200`), adicionar um detector leve de `static` mutavel fora de `const`/`constexpr`/`thread_local` no texto do `.tool.cpp` (ignorando strings e comentarios) e emitir aviso claro **`TOOL-W019`** no `Console` / `ed.statusLine`: `"script '<name>' uses static variable; prefer tool::state<T>(ctx) for per-object state"`.
  2. Documentar/reforcar nos templates gerados em `script_compiler.hpp` o uso de `tool::state<State>(ctx)` (que ja isola estado por `(entityIndex, entityGen)`). *(Nota: instanciar 1 `LoadLibrary` por entidade seria caro e quebraria `spawnCopy`/limites de handles no Windows; o diagnostico + `tool::state<T>(ctx)` e a solucao limpa de engine.)*
