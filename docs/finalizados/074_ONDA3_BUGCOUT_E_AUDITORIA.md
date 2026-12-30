# Processo 074 — Plano Cirúrgico Onda 3 (`BUGCOUT` Lotes 3/4 + Quick Wins `968dc0f`)

- **Data:** 28/12/2026
- **Autor:** Seeker-1 (somente planejamento; zero edição em C++/HLSL/CMake)
- **Destino:** Execução pelo **Juiz** logo após o verde da build Release C++23 atual.
- **Restrições obrigatórias:** `check_laws.py` = `pioras: 0`, funções novas `<= 80L` (Lei 34), nenhum arquivo de produção `> 1.200L` (Lei 13), `DILIGENT_NO_ARCHIVER=ON` mantido.

---

## 1. BUGCOUT Lote 3 (`072`)

### 1.1 `BUG-288` [P1] — Compilação de script trava UI fora do MCP
- **Arquivos:** `apps/editor/script_compiler.hpp` (`compileCppToDll`, `compileMany`) e `apps/editor/editor_scripts.cpp`.
- **Plano cirúrgico:** manter o cache de `vcvars64` e reusar o mecanismo existente `scriptHost.pollBackgroundBuild` (job assíncrono em background com polling leve por quadro), exibindo status `"Compiling..."` na janela de script do objeto sem congelar o loop da UI.
- **Teste unitário:** estender `apps/editor/tests/test_script_compiler.cpp` validando que o disparo retorna imediatamente e que o cache hit de DLL permanece válido com `TOOL_CXX23_ENABLED`.

### 1.2 `BUG-039` [Parcial → Corrigir] — Textura que falhou nunca é recarregada pelo watcher
- **Arquivos:** `apps/editor/project.hpp:213, 294, 302, 309, 316, 349, 370, 381, 387, 426, 522`.
- **Causa raiz:** uma vez inserida em `failedTex_` (`L316, 370, 426`), `textureFor` (`L309`) e `ensureTextures` (`L213, 349`) pulam a textura para sempre até `clearFailedTexture(rel)` (`L381`) ser chamado manualmente.
- **Plano cirúrgico:** ligar o evento de modificação/criação de arquivo do watcher de projeto diretamente em `clearFailedTexture(rel)` (ou `reloadTexture(rel)` em `L294`, que já faz `failedTex_.erase(rel); dropTexJob(rel);`).
- **Teste unitário:** criar teste em `apps/editor/tests/` (ou caso em `selftest_project.cpp`) falhando ao carregar textura ausente → gravar PNG válido no mesmo caminho → disparar `clearFailedTexture(rel)` → confirmar recarga com sucesso.

### 1.3 `BUG-047` [Parcial → Corrigir] — Barra de progresso / cancelamento na exportação
- **Arquivos:** `apps/editor/export_panel.hpp:101` (`std::async`) e `apps/editor/export.hpp`.
- **Plano cirúrgico:** a exportação já roda em `std::async` (`export_panel.hpp:101`); adicionar `std::atomic<bool> cancelRequested` + contador de arquivos/total (`std::atomic<size_t>`) em `xp::exportGame` (checando cancelamento entre arquivos em `copyTree` e limpando pasta parcial com `export.json` ausente) + botão `"Cancel"` no painel.
- **Teste unitário:** teste CPU-only em `apps/editor/tests/` (ou `selftest_project.cpp`) validando retorno `r.ok == false` e mensagem de cancelamento quando `cancelRequested == true`.

### 1.4 `BUG-053` [Parcial → Corrigir] — Voxel chunk sem malha não selecionável por clique
- **Arquivos:** `apps/editor/editor_render_helpers.cpp` / picking em `apps/editor/scene_view_panel.cpp` (onde o ray-cast ignora `VoxelChunk` quando `mesh == nullptr` ou vazia).
- **Plano cirúrgico:** no ray-pick da `Scene`, quando a entidade tiver `VoxelChunk` sem malha construída, testar interseção raio-AABB usando a caixa do chunk (`origin`, `cell * kChunkSize`).
- **Teste unitário:** caso de regressão em `selftest_world.cpp` criando `VoxelChunk` vazio e verificando seleção por clique/raio.

---

## 2. BUGCOUT Lote 4 (`072`)

### 2.1 `BUG-035` [P2] — Debug visual `"Irradiance"` e `"Probe State"` com cor fixa
- **Arquivos:** `apps/editor/gi_sync.cpp:74-95` (`Editor::drawGiDebugProbes`).
- **Causa raiz:** L86-87 usa cor fixa (`{0.10, 0.85, 0.25}` para `mode == 2` e `{0.35, 0.75, 0.95}` para `mode == 1`) porque os dados de cada sonda vivem na GPU.
- **Plano cirúrgico:** opção mínima honesta — ou implementar readback sob demanda (somente quando `mode != 0` e throttled, ex.: 4 Hz) para colorir por estado/luminância real da sonda, ou marcar explicitamente na UI/legenda que a visualização atual é `"Probe Positions (grid)"` quando o backend estiver sem readback.
- **Teste unitário:** caso em `selftest_light.cpp` verificando troca de `probeGiDebugMode` (`0 -> 1 -> 2 -> 0`) sem erro RHI.

### 2.2 `BUG-051` [P1] — Teste de oclusão Vulkan intermitente
- **Arquivos:** `apps/gpu_test/` (teste de oclusão Hi-Z Vulkan) e `engine/render/src/gpu_renderer_passes_aux.cpp`.
- **Plano cirúrgico:** rodar o teste 20x seguidas em Vulkan para capturar a causa (barreira/sincronização de readback ou timeout de `gpuZone`), adicionar espera explícita pela fence antes do readback no teste e garantir ordem determinística de submissão.
- **Teste:** `ctest -R gpu_test_vulkan --repeat until-fail:20` verde.

### 2.3 `BUG-057` [P1] — Teste isolado da grade de sondas da Light Prism (`TestProbeGrid`)
- **Arquivos:** `third_party/LightPrism/tests/test_phase6.cpp:554-575`.
- **Plano cirúrgico:** inspecionar exatamente qual `CHECK(...)` falha em `TestProbeGrid()` (compilar/rodar `lp_probe_grid_tests`), verificar se a divergência vem de mudança intencional na energia do céu/multi-bounce ou de erro real no `ProbeGrid`, e corrigir na origem (nunca afrouxar o teste!).
- **Teste:** `lp_probe_grid_tests` 100% verde no `ctest`.

---

## 3. Auditoria `968dc0f` — Quick Wins `P1`/`P2`

### 3.1 `A13` — Ocultar opção desabilitada de *Frame Generation* em Settings
- **Arquivos:** `apps/editor/editor_settings_rows.cpp:92,103` (`const bool fgOk = ed.frameGenSupported(); rows.push_back(Toggle(kOptFrameGen, T("Frame generation (FSR 3.1)"), r.frameGen, fgOk));`).
- **Verificação realizada em 28/12:** `selftest_light.cpp` e `settings_model.hpp` **não** referenciam `frameGen` (nenhum teste exige a linha visível quando `fgOk == false`).
- **Plano cirúrgico:** envolver L103 em `if (fgOk)` para não expor controle morto/desabilitado ao usuário quando o backend não suportar FSR 3.1 FG. (Alinha também com a **Lei 5**.)
- **Teste:** `Editor.SettingsPanel` verde.

### 3.2 `C3` — Adicionar `structSize` em `ToolScriptCtx` (bump para ABI 10)
- **Arquivos:** `engine/core/include/tool/core/native_script_api.hpp:7,20-86` e `apps/editor/script_host.hpp`.
- **Verificação corrigida (Juiz):** `native_script_api.hpp:7,20` **já possui** `TOOL_SCRIPT_API_VERSION` e `apiVersion`; falta apenas `structSize`.
- **Plano cirúrgico:**
  1. Adicionar `uint32_t structSize;` logo após `apiVersion` em `ToolScriptCtx` e elevar `TOOL_SCRIPT_API_VERSION` para **10** (ABI 10).
  2. Como `script_compiler.hpp:216` já faz hash de `native_script_api.hpp` em `keyText`, scripts no cache são recompilados automaticamente ao mudar o header.
  3. Em `script_host.hpp`, validar `apiVersion` e `structSize` na carga da DLL (recusando com `TOOL-E004`/mensagem acionável se divergir — impede crash silencioso em DLL antiga).
- **Teste unitário:** caso em `apps/editor/tests/test_script_compiler.cpp` validando rejeição limpa de ABI/`structSize` incompatível.

### 3.3 `E1` — Workflow `.github/workflows/ci.yml` leve (CPU-only headless)
- **Arquivo novo:** `.github/workflows/ci.yml`.
- **Plano cirúrgico:** disparar em `push` e `pull_request`, rodando:
  1. Job `checks` (Linux/Python 3, rápido ~10 s): `python3 tools/leis/check_laws.py`, `python3 tools/tests/check_engine_invariants.py`, `python3 tools/shaders/check_bindings.py`, `python3 tools/shaders/build_glsl.py --check`, `python3 tools/editor/check_include_cycles.py`, `python3 tools/editor/check_translations.py`.
  2. Job `build-ctest-cpu` (Windows ou Linux, preset `test`/`dev` CPU-only sem GPU): configure, `cmake --build --parallel 4`, `ctest --output-on-failure`.
- **Critério de aceite:** zero segredos necessários, executável em runner padrão do GitHub Actions e sem afetar presets locais.
