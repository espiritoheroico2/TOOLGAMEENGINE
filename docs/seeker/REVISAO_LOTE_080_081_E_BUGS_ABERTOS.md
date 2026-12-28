# Revisao Pos-Juiz (080, 081) e Receitas Cirurgicas de Bugs Abertos

**Data:** 2026-12-28
**Runtime:** Gemini/Hydrogen (Medium)
**Modo:** 100% somente leitura de codigo C++/HLSL/CMake (zero edicao em producao).

---

## Parte 1 — Auditoria Pos-Juiz do Processo 080 (`PN-03` e `PN-07`)

- **Assets e ICO:**
  - `assets/icons/malus_icon.ico`: validado header binario real (`11.856` bytes, `hdr=(0, 1, 4)` = ICO tipo 1 com 4 resolucoes).
  - `assets/branding/malus_logo_dark.png`: presente no repositorio (`Test-Path == True`).
  - `apps/editor/tool_editor.rc:5`: `IDI_ICON1 ICON "../../assets/icons/malus_icon.ico"` registrado corretamente.
- **Splash (`apps/editor/splash_state.hpp`, `editor_main_boot.hpp`, `editor_main_frame.hpp`):**
  - `SplashState` (`<= 39L`/func): `FadeIn` (0.45s), `Hold` (0.90s), `FadeOut` (0.45s), `kMaxTotalSec = 3.0f`, `advance()` ignora `NaN`/`Inf`/`<= 0`.
  - Bypass confirmado em `apps/editor/editor_main_boot.hpp:88-89`: desativado em `--selftest`, `--headless`, `--bench-scene` e `SDL_VIDEODRIVER=dummy`.
  - Render/avanco em `apps/editor/editor_main_frame.hpp:567-568, 733-734`.
- **Export Nome e ICO (`apps/editor/export.hpp`):**
  - `isSafeRelIconPath` (`:102-110`): rejeita caminho vazio, `>160`, `/`, `\`, `:`, `..`, absoluto.
  - `embedWindowsIco` (`:114-145`): valida `type == 1 && count > 0`, valida bounds `imgOff + bytesInRes <= data.size()`, atualiza `RT_ICON` (`3`) e `RT_GROUP_ICON` (`14`) via `BeginUpdateResourceW`/`EndUpdateResourceW` e, em falha, apenas emite `TOOL-W080` sem corromper o `.exe`.
  - `resolvedExeBaseName` (`:97-99`): usa `exeName` se preenchido ou cai para `projectName`, sanitizado por `baseName()`.
- **Testes:** `Editor.SplashAndExportName` (`apps/editor/tests/test_splash_and_export_name.cpp`, maior funcao `37L`) registrado em `apps/editor/CMakeLists.txt:256`.
- **Veredito 080:** **APTO** (nenhum bug novo encontrado).

---

## Parte 2 — Auditoria Pos-Juiz do Processo 081 (`PN-08` e `PN-10`)

- **Ordem de Cenas (`apps/editor/scenes_model.hpp`, `scenes_drag_helper.hpp`, `scenes_spriteui.hpp`, `editor_main_boot.hpp`):**
  - `scenes_model.hpp` (`184L`, maior `19L`): `reorderSceneList`, `applySceneOrder` (coloca `"Main"` primeiro na migracao sem `sceneOrder`), `computeSceneDropIndex`, `Rows(..., sceneOrder, current)`.
  - `scenes_drag_helper.hpp` (`89L`, maior `32L`): `SceneDragState` com limiar de 5 px e linha brilhante de 2 px.
  - `scenes_spriteui.hpp` (`1169L` < `1.200L` Lei 13): mantem 3 funcoes pre-existentes `> 80L` (`Frame` 116L, `handleClick` 82L, `addContent` 169L) — divida de Lei 34 pre-existente.
  - `apps/editor/editor_main_boot.hpp:282-284`: `bootFirst = !ed.projSettings.sceneOrder.empty() ? ed.projSettings.sceneOrder.front() : ...`.
    - **Observacao menor:** se `sceneOrder.front()` apontar para uma cena deletada fora do editor, `openFirstScene` precisa fazer fallback para `sceneList.front()` (nao causa crash, apenas vale confirmar em runtime).
- **9 Ancoras (`engine/canvas/include/tool/canvas/canvas_layout.hpp`, `inspector_panel_components.cpp`):**
  - `Anchor9` e `resolveAnchoredRect` (`<= 17L`/func): integra `safeMargin` com clamp `min(sm, vw * 0.5f)` (zero largura negativa/NaN) e preserva `elemW`/`elemH` sem deformar.
- **Testes:** `Editor.ScenesModel` (`apps/editor/tests/test_scenes_model.cpp`, maior `75L`) registrado em `apps/editor/CMakeLists.txt:198`.
- **Veredito 081:** **APTO COM DIVIDA** (3 funcoes `> 80L` pre-existentes em `scenes_spriteui.hpp`).

---

## Parte 3 — Receitas Cirurgicas para Bugs Abertos (`BUGCOUT.md`)

1. **`BUG-035` (Debug DDGI `"Irradiance"` e `"Probe State"` com cor fixa):**
   - **Arquivo/linha:** `apps/editor/gi_sync.cpp:76-107` (`Editor::drawGiDebugProbes`).
   - **Causa raiz:** `col` e fixado em `{0.10, 0.85, 0.25}` (mode 2) e `{0.35, 0.75, 0.95}` (mode 1) para todas as sondas sem consultar dados reais da grade/irradiancia.
   - **Receita (`<= 35L`):** expor na `Ddgi2Pass` / `GpuRenderer` uma leitura leve de estado/irradiancia amostrada (ou flags por sonda em cache CPU atualizado no `readback` de debug) e mapear `Probe State` (ativa = verde, inativa/ocluida = vermelho/amarelo) e `Irradiance` (cor L0 media clampada em `[0.05, 1.0]`) por indice `(x, y, z)`.

2. **`BUG-039` (File watcher nao recarrega textura que falhou inicialmente):**
   - **Arquivo/linha:** `apps/editor/editor_main_events.hpp:433` + `apps/editor/project.hpp:381` (`clearFailedTexture`).
   - **Causa raiz:** quando `projectWatch.poll(ed.project.root)` detecta alteracao de arquivo, chama `editor::touchAssets(); ed.requestFrame();`, mas nao limpa `failedTex_` em `ed.lib`.
   - **Receita (`<= 15L`):** adicionar `void clearFailedTextures()` em `AssetLibrary` (`project.hpp:381`, iterando copia de `failedTex_` e chamando `reloadTexture(rel)`) e chama-la dentro de `if (projectWatch.poll(ed.project.root))` em `editor_main_events.hpp:433`.

3. **`BUG-053` (Pedaco de voxel sem malha nao selecionavel com clique):**
   - **Arquivo/linha:** `apps/editor/viewport_tools.hpp:155-190` (`pickObject`).
   - **Causa raiz:** `pickObject` itera apenas entidades com `MeshRenderer`, ignorando `VoxelChunk` quando nao possui `MeshRenderer`.
   - **Receita (`<= 25L`):** apos o loop de `MeshRenderer` em `pickObject`, iterar `w.eachRead<VoxelChunk, Transform>(...)`, calcular AABB local `[0, dim * voxelSize]` transformada para mundo (ou raio no espaco local via inversa rigida) e testar `rayBox(lr, lo, hi)` mantendo o menor `bestT`.

4. **`BUG-047` (Exportacao assincrona sem barra/Cancelar cooperativo):**
   - **Arquivo/linha:** `apps/editor/export_panel.hpp:87-102` (`startExport` com `std::async`).
   - **Causa raiz:** `exportGame` roda em `std::async`, mas nao recebe token de cancelamento nem contador atomico de progresso (`filesDone / filesTotal`).
   - **Receita (`<= 35L`):** criar `struct ExportProgress { std::atomic<bool> cancel{false}; std::atomic<std::size_t> done{0}, total{0}; };` passado por `std::shared_ptr` para `xp::exportGame`, checar `cancel.load()` no loop de copia e renderizar barra `done/total` + botao `"Cancel"` em `export_panel.hpp` enquanto o `future` estiver ativo.

5. **`BUG-288` (Compilacao de `.tool.cpp` trava UI fora do MCP):**
   - **Arquivo/linha:** `apps/editor/script_host.hpp:138-150` (`ScriptHost::open` chama `compileMany` sincrono) + `apps/editor/script_host.hpp:341` (`launchBackgroundBuild`).
   - **Causa raiz:** no Play normal (`startPlay` -> `scriptHost.open`) e na edicao fora do MCP, a compilacao roda sincrona na thread principal.
   - **Receita (`<= 40L`):** no salvamento pela UI, usar `launchBackgroundBuild` (ja existente na `:341`); no `startPlay`, exibir estado `"Compiling scripts..."` enquanto `compileMany` roda em `std::async` ou usar `pollBackgroundBuild` antes de entrar no loop de `tickScripts`.
