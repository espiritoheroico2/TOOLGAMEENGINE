PLANO 007 — Inspector Drag-and-Drop (BUG-305) e Mesh Editor (BUG-036, BUG-037, BUG-044)
Base: commit 990c90c | Data: 2026-12-26 | Autor: Painter (Leon)

RESUMO:
1. No Inspector (BUG-305), a maioria dos campos de asset ja aceita arrastar e soltar (textura, normal map, material, slots, shader graph, modelo, som, animador, rig e sprite), mas dois campos de imagem ficaram sem `dropZone`: textura por parte de modelo importado e imagem de elemento de UI (`Script -> File` fica fora do escopo por ser somente-leitura sem `"asset-script"`).
2. No Mesh Editor, o desfazer do Apply Transform (BUG-044) ja esta corrigido e testado; o UV Checker (BUG-036) so acende o botao sem trocar a textura na vista 3D; e o pivo Cursor 3D (BUG-037) usa sempre `{0,0,0}` porque nao ha estado `meshCursor3D` nem acoes para move-lo.

USO:
- Inspector: usuario arrasta uma imagem da janela Assets para a textura de uma parte de modelo (`node >= 0`) ou para `Image` de um elemento de UI, mas o campo nao destaca nem aceita o drop.
- Mesh Editor: usuario liga `UV Checker` esperando ver o quadriculado de UVs na malha, ou escolhe `Pivot: Cursor 3D` esperando girar/escalar em torno de um ponto posicionavel.

O QUE JA ESTA BOM:
- BUG-305 (ja tem `dropZone` via `InspectorPanel::tryDrop` em `apps/editor/inspector_panel.cpp:281-302` e `apps/editor/main.cpp:1004`):
  - `MeshRenderer -> Material` (`apps/editor/inspector_panel_object.cpp:68`)
  - `MeshRenderer -> Normal map` (`apps/editor/inspector_panel_object.cpp:99`)
  - `MeshRenderer -> Model file` (`apps/editor/inspector_panel_object.cpp:232`)
  - `MeshRenderer -> Texture` (`apps/editor/inspector_panel_object.cpp:238`)
  - `MeshRenderer -> Slot 1..N material` (`apps/editor/inspector_panel_object.cpp:372`)
  - `MaterialAsset -> Texture` e `Normal map` (`apps/editor/inspector_panel_object.cpp:153-154`)
  - `MaterialAsset -> Shader Nodes` (`apps/editor/inspector_panel_object.cpp:198`)
  - `SpriteRenderer -> Image` e `Sprite file` (`apps/editor/inspector_panel_object.cpp:697,704`)
  - `AudioSource -> Sound file` (`apps/editor/inspector_panel_components.cpp:1076`)
  - `Animator -> Controller` (`apps/editor/inspector_panel_components.cpp:1055`), `Rig -> Rig file` (`:1067`), `ScriptVar::Ref` (`apps/editor/inspector_panel.hpp:661`).
- BUG-044 (Apply Transform undo/redo — JA CORRIGIDO E TESTADO):
  - `apps/editor/editor_view_mesh.cpp:630-639`, `apps/editor/mesh_poly.hpp:833-847`, `apps/editor/mesh_edit_session.hpp:417-422` e teste em `apps/editor/tests/test_mesh_poly.cpp:315-321`.

ACHADOS:
1. BUG-305 (partes do modelo e UI Image) — gravidade: atrapalha — `apps/editor/inspector_panel_object.cpp:435-450` (`partTextureRow`) e `apps/editor/inspector_panel_components.cpp:527-545` (`uiImageRow`) usam `drop()` sem `dropZone`.
2. BUG-305 (`Script -> File`) — fora do escopo atual — `apps/editor/inspector_panel_components.cpp:735-738` exibe `ctx_.scriptPath` apenas como texto; nao ha `"asset-script"` nem `assignScript` (evita trocar script com `ScriptVars` incompativeis).
3. BUG-036 (Mesh Editor UV Checker) — gravidade: atrapalha — `apps/editor/editor_view_mesh.cpp:269,580` so alterna o botao; `apps/editor/mesh_edit.hpp:685` (`generateUvCheckerRgba`) nao e chamado; `apps/editor/editor_state.hpp:2071-2122` (`renderScene`) ignora `meshStudioView && meshUvChecker`.
4. BUG-037 (Mesh Editor Cursor 3D) — gravidade: atrapalha — `apps/editor/editor_state.hpp:290` nao tem `meshCursor3D`; as 4 chamadas a `computePivot` (`apps/editor/editor_view_mesh.cpp:139,509,517` e `apps/editor/mesh_edit_session.hpp:447`) omitem `cursor3D`; `apps/editor/mesh_editor_panel.hpp:840-844` nao tem acao para posicionar o cursor.

PROPOSTA:
- Inspector (`partTextureRow` / `uiImageRow`): registrar `dropZone(..., "asset-image", ...)` na linha do dropdown.
- Mesh Editor (`UV Checker`): aplicar `mesh_edit::applyUvChecker(meshStudioView && meshUvChecker, m)` nos materiais durante `renderScene`.
- Mesh Editor (`Cursor 3D`): adicionar `meshCursor3D` em `Editor`, passar nas 4 chamadas a `computePivot` e expor `Cursor -> Sel` (mantem o cursor intacto se nao houver selecao) e `Cursor -> 0` na secao `Transform & Pivot`.

PLANO PEQUENO:
1. BUG-305 (`partTextureRow` e `uiImageRow`):
   - `apps/editor/inspector_panel_object.cpp:435-450` (`partTextureRow`, ~20L <= 80L): adicionar `dropZone` `"asset-image"` chamando `hooks_.setPartTexture(part, rel)`.
   - `apps/editor/inspector_panel_components.cpp:527-545` (`uiImageRow`, ~22L <= 80L): adicionar `dropZone` `"asset-image"` gravando em `buf`.
   - Teste: `apps/editor/tests/test_inspector_model.cpp` validando `tryDrop` com `"asset-image"` em `partTextureRow` e `uiImageRow`.
   - Custo: zero. Reverter: remover as 2 chamadas `dropZone`.
2. BUG-036 (UV Checker na vista do Mesh Editor — Lei 13 e Lei 34):
   - `apps/editor/mesh_edit.hpp` (1.025L <= 1.200L): adicionar `uvCheckerTexture()` (`<= 20L`) e `applyUvChecker(bool on, tool::Material& m)` (`<= 10L`) gerando 1 vez `tool::Texture` 64x64 RGBA via `generateUvCheckerRgba(64, 8)`.
   - `apps/editor/editor_state.hpp` (3.540L — **Lei 13: saldo -5L <= 0**; `renderScene` 1.299L — **Lei 34: saldo -3L <= 0**):
     - Em `:285-290`: compactar `meshSnapOn`, `meshWireframe`, `meshXRay`, `meshUvChecker` em 1 linha (`-3L`) e remover comentarios redundantes em `:294` e `:298-302` (`-2L`), abrindo espaco para `tool::Vec3 meshCursor3D{};` (`+1L`).
     - Em `renderScene` (`:2071-2078`, 8L): remover o lambda intermediario `applyLocalSss` (`-3L`), unificar `material` com `applyLocalSssToMaterial(e, mr, m); editor::mesh_edit::applyUvChecker(meshStudioView && meshUvChecker, m);` (`4L`), e adicionar 1 linha `editor::mesh_edit::applyUvChecker(meshStudioView && meshUvChecker, m);` em `pieces` (`:2106`), resultando em **-3L em `renderScene`** (de 1.299L para 1.296L).
   - Teste: `apps/editor/tests/test_mesh_editor_10.cpp` validando `uvCheckerTexture()` e `applyUvChecker(true, m)`.
   - Custo: 16 KB unicos (lazy). Reverter: remover helpers e chamadas.
3. BUG-037 (Cursor 3D no Mesh Editor — Lei 34 `<= 80L` em todas as funcoes alteradas):
   - `apps/editor/mesh_edit.hpp`: adicionar `cursorToSelection(const tool::Mesh& m, const std::vector<std::uint8_t>& vmask, tool::Vec3& cursor3D)` (`<= 15L`) — se houver vertice selecionado, move `cursor3D` para a mediana; se nao houver selecao, mantem `cursor3D` intacto.
   - `apps/editor/editor_view_mesh.cpp:139,509,517` e `apps/editor/mesh_edit_session.hpp:447`: passar `ed.meshCursor3D` em `computePivot(...)`.
   - `apps/editor/editor_view_mesh.cpp`: dividir `applyMeshRequests` (237L) em 4 helpers `<= 80L` (`applyMeshSelAction` ~35L, `applyMeshTransformAction` ~45L, `applyMeshPolyAction` ~45L, `applyMeshViewMatAction` ~55L), reduzindo `applyMeshRequests` para **~45L (`<= 80L`)**.
   - `apps/editor/mesh_editor_panel.hpp`: adicionar `kActCursorToSel` e `kActCursorToOrigin`; dividir `buildRightPanel` (182L) em 3 helpers `<= 80L` (`buildRightPropsTab` ~65L, `buildRightModTab` ~30L, `buildRightMatStatsTab` ~50L), reduzindo `buildRightPanel` para **~40L (`<= 80L`)**.
   - Teste: `apps/editor/tests/test_mesh_editor_10.cpp` validando `computePivot` com `Cursor3D` fora da origem e `cursorToSelection` com e sem selecao ativa.
   - Custo: 12 bytes em `Editor`. Reverter: remover `meshCursor3D`, os 2 botoes e o 4o argumento.

ACESSIBILIDADE:
- Alvos: `dropZone` herda `Metrics::kRowH` (24 px >= 24 px); botoes do Cursor 3D mantem `22 px` de altura dos demais `smallButton` do painel direito do Mesh Editor.
- Contraste: `dropZone` usa `theme_.accent`; botoes usam `pf_.colors` existentes.

CUSTO:
- Estatico: +16 KB unicos (lazy) para textura checker; +12 bytes em `Editor`.
- Medicao em runtime: NAO VERIFICADO (build Release em andamento).

PERGUNTAS AO JOAO:
1. No componente `Script` (`inspector_panel_components.cpp:735`), `File` fica fora do escopo do BUG-305 (somente-leitura). Deseja abrir escopo futuro para arrastar `.lua`/`.js` (`"asset-script"`)?
   - Opcao A: manter somente-leitura (recomendada).
   - Opcao B: criar `"asset-script"` em ciclo futuro.

NAO VERIFICADO:
- Compilacao e execucao de testes/binario (`cmake --build`, `ctest`, `ToolEditor.exe`) por restricao de build Release em andamento.

ENTREGA:
- Aguardando `SENTENCA: APROVADO` do Juiz-2 e liberacao do Coordenador apos o fim do build Release.
