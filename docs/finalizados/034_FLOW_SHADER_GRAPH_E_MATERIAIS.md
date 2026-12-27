# PROCESSO 034 — FLOW: Shader Graph -> Material -> Objeto

**Autor:** Professor Flow  
**Juiz:** Juiz-2 (Carbon)  
**Parecer de referência:** `docs/flow/009_SHADER_GRAPH_E_MATERIAIS.md`  
**Status:** REAPRESENTADO PARA JULGAMENTO

---

## 1. Pedido Literal do João
> "não consigo criar um material com o shader graph e colocar em um objeto na cena, parece que o shader não salva e não consigo fazer essa ligação."

---

## 2. Réu (Arquivos e Linhas Envolvidos)
- `apps/editor/main.cpp` (2208 linhas — **> 1.200, Lei 13**): linhas 712-720, 1213-1218, 1616.
- `apps/editor/material_asset.hpp` (226 linhas): linhas 184-191, 208-224.
- `apps/editor/drag_ref.hpp` (51 linhas): linhas 44-49.
- `apps/editor/asset_refs.hpp` (84 linhas): linhas 59-68 (e chamadas em `apps/editor/asset_refs.cpp:80-88, 94, 122`).
- `apps/editor/assets_spriteui.cpp` (974 linhas): linhas 150-153, 186-188.
- `apps/editor/editor_workspace_assets.cpp` (418 linhas): linhas 189-198, 235-246.
- `apps/editor/editor_workspace_panels.cpp` (141 linhas): linhas 4-21.
- `apps/editor/editor_workspace_internal.hpp`: declarações internas.
- `apps/editor/inspector_panel.hpp`: estrutura `Hooks`.
- `apps/editor/inspector_panel_object.cpp` (771 linhas): linhas 68-71, 133-216 (`materialAssetSection` = 85L).
- `apps/editor/editor_workspace_inspector.cpp` (790 linhas): linhas 310-801 (`inspectorHooks` = 492L).
- `apps/editor/selftest_content.cpp`: testes de regressão.

*(Nota: `apps/editor/shader_graph_panel.hpp` [1755L] foi removido da lista de edição: `pointerDown` em `1111-1112` já executa `commitFocus()` antes de `buttonAction(hit->key)`.)*

---

## 3. Provas Coletadas
1. **Colisão `Materials/*.json` vs `.shadernodes.json` (e destruição do grafo ao clicar/duplicar/renomear):**
   - `shader_graph_panel.hpp:1744`: caminho padrão é `"Materials/shader_nodes.shadernodes.json"`.
   - `material_asset.hpp:211`: `listNames()` aceita qualquer `lowerExt(it->path()) == ".json"` em `Materials/`, listando o grafo no dropdown `Material` do objeto.
   - `material_asset.hpp:184`: `load()` lê qualquer objeto JSON com valores padrão; `remove()` (`219`) aceita qualquer `.json` em `Materials/`.
   - `drag_ref.hpp:45`: `materialNameOf()` aceita qualquer `Materials/*.json`, retornando `"shader_nodes.shadernodes"`.
   - `assets_spriteui.cpp:150-153`: testa `!dragref::materialNameOf(it.rel).empty()` **antes** de testar `.shadernodes.json`, emitindo payload `"asset-material"` em vez de `"asset-shadergraph"`; e `186-188` (`View::itemTipId`) exibe `"itemMaterial"`.
   - `editor_workspace_assets.cpp:190-196`: `isMatFile` retorna `true` para `Materials/*.json`; clicar 1x no `.shadernodes.json` no Assets abre o arquivo no Inspector como `MaterialAsset`, `main.cpp:1616` gera uma miniatura falsa de esfera PBR cinza, e qualquer clique/tecla no Inspector (`main.cpp:1213-1218`) salva um JSON de `MaterialAsset` **por cima do `.shadernodes.json`**, destruindo os nós!
   - `asset_refs.hpp:59-68`: `materialOf("Materials/foo.shadernodes.json")` retorna `"foo.shadernodes"`, fazendo duplicar/renomear (`asset_refs.cpp:80-88, 94, 122`) gravar `"name": "foo_copy.shadernodes"` dentro do JSON do grafo; e `copyName` (`68`) não inclui `".shadergraph.json"`.
2. **Duplo clique abre texto JSON em vez do Shader Nodes:**
   - `editor_workspace_assets.cpp:244`: `AM::Open::EditText` abre o `.shadernodes.json` no editor de texto simples.
3. **Dropdown `Shader Nodes` do `MaterialAsset` ignora `Materials/`:**
   - `inspector_panel_object.cpp:173`: usa `hooks_.assets(editor::AssetKind::Text)`.
   - `editor_workspace_panels.cpp:7-14`: `assetsOfKind()` varre apenas `ed.project.assetsDir()` (`Assets/`), nunca `Materials/`.
4. **Salvar no `ShaderGraphPanel` não atualiza Assets:**
   - `main.cpp:712-720`: `onSaved` invalida `ed.shaderBakeCache` e chama `ed.requestViews()`, sem chamar `editor::touchAssets()`.
5. **Objeto (`MeshRenderer`) não aceita arraste de `.shadernodes.json`:**
   - `inspector_panel_object.cpp:68`: `dropZone` aceita apenas `"asset-material"`.

---

## 4. Leis Aplicáveis
- **Lei 13:** `apps/editor/main.cpp` (2208L) ultrapassa 1.200 linhas e **não pode crescer** (`<= 2208` linhas).
- **Lei 34:** Toda função nova ou modificada deve ter `<= 80` linhas. `materialAssetSection` (85L) e `inspectorHooks` (492L) devem ser quebradas/reduzidas ao serem tocadas.
- **Lei 47 e Lei 113:** Preservar integridade de arquivos do projeto e cobertura contra corrupção ao ler/salvar/duplicar/renomear `.shadernodes.json` / `.shadergraph.json` em `Materials/`.
- **Lei 97:** Documentação/ajuda embutida (`editor_info_model.hpp`) **fica explicitamente fora deste processo** (será tratada em processo próprio após a correção de fluxo).
- **Idioma/Estilo:** Comentários em português, ASCII, curtos, explicando o porquê. Preservar fim de linha dos arquivos.

---

## 5. Plano de Correção (Arquivos Liberados após `APROVADO`)

1. `apps/editor/material_asset.hpp`
   - Adicionar `inline bool isShaderGraphFile(const std::string& p)` (sufixo `.shadernodes.json` ou `.shadergraph.json`) e `inline std::string shaderGraphStem(const std::string& rel)` (remove pasta e o sufixo completo `.shadernodes.json` / `.shadergraph.json`, nunca `path::stem()`).
   - Em `listNames()`, `load()` e `remove()`: rejeitar/pular quando `isShaderGraphFile(...)` for verdadeiro.
2. `apps/editor/drag_ref.hpp`
   - Em `materialNameOf(const std::string& rel)`: retornar `{}` se `rel` terminar com `.shadernodes.json` ou `.shadergraph.json`.
3. `apps/editor/asset_refs.hpp`
   - Em `materialOf(const std::string& rel)`: retornar `{}` se terminar com `.shadernodes.json` ou `.shadergraph.json`.
   - Em `copyName(...)`: adicionar `".shadergraph.json"` em `kDouble`.
4. `apps/editor/assets_spriteui.cpp`
   - Em `View::itemTipId` (`186-188`): excluir `.shadernodes.json` / `.shadergraph.json` de `isMat` para não exibir `"itemMaterial"`.
5. `apps/editor/editor_workspace_assets.cpp`
   - Em `isMatFile` (`190`): retornar `false` se for `.shadernodes.json` ou `.shadergraph.json`.
   - Em `openAssetItem()` (`244`): se `it.kind == AssetKind::Text` e for arquivo de shader graph, setar `ed.shaderGraphEditRequest = it.rel; ed.showShaderGraph = true;` em vez de `openAssetText(...)`.
6. `apps/editor/editor_workspace_panels.cpp` e `apps/editor/editor_workspace_internal.hpp`
   - Adicionar helper curto (`<= 25 linhas`) `std::vector<std::string> shaderGraphAssets(const Editor& ed)` coletando `.shadernodes.json` e `.shadergraph.json` de `Assets/` e `Materials/`.
7. `apps/editor/inspector_panel.hpp` e `apps/editor/inspector_panel_object.cpp` (Lei 34)
   - Adicionar em `InspectorPanel::Hooks`: `shaderGraphAssets` e `assignShaderGraphToObject`.
   - Extrair o bloco `Shader Nodes` de `materialAssetSection()` (`169-216`) para método privado `materialShaderGraphRows(...)` (`<= 50L`), reduzindo `materialAssetSection()` de 85L para `~45L` (`<= 80L`) e usando `hooks_.shaderGraphAssets()`.
   - Em `materialRows(MeshRenderer& m)` (`68`): aceitar `"asset-material asset-shadergraph"` no `dropZone` e, se o payload for shader graph, chamar `hooks_.assignShaderGraphToObject(rel)`.
8. `apps/editor/editor_workspace_inspector.cpp` (Lei 34)
   - Criar função livre `assignShaderGraphToObject(Editor& ed, const std::string& rel)` (`<= 40L`): calcula `stem = material_asset::shaderGraphStem(rel)`, recusa se `isShaderGraphFile(destRel)`, carrega `Materials/<stem>.json` via `material_asset::load` se existir (preservando `roughness`/`blend`/`bakeRes`), seta `a.shaderGraph = rel`, salva via `material_asset::save`, chama `editor::touchAssets()`, `ed.materials.invalidate()`, atribui ao `MeshRenderer` do objeto selecionado e chama `ed.requestViews()`.
   - Extrair um sub-bloco de `inspectorHooks` (`492L`) para função auxiliar `bindMaterialHooks(Editor& ed, InspectorPanel::Hooks& h)` (`<= 60L`) de modo que `inspectorHooks` **diminua** de tamanho.
9. `apps/editor/main.cpp` (**0 linhas adicionadas — Lei 13**)
   - Linha 719: juntar `ed.requestViews(); editor::touchAssets();` na mesma linha (mantendo `<= 2208L`).
   - Linha 1616: opcionalmente pular miniatura PBR se for shader graph sem aumentar contagem de linhas (ou garantido já pelo `material_asset::load` rejeitando `isShaderGraphFile`).
10. `apps/editor/selftest_content.cpp` (testes de regressão)
    - Testar:
      - `material_asset::listNames` ignora `.shadernodes.json` em `Materials/`;
      - `material_asset::load` retorna `false` para `.shadernodes.json`;
      - `dragref::materialNameOf` e `asset_refs::materialOf` retornam vazio para `Materials/foo.shadernodes.json`;
      - `asset_refs::copyName("Materials/foo.shadergraph.json", 1, false)` gera `"Materials/foo_copy.shadergraph.json"`;
      - `shaderGraphStem("Materials/porta.shadernodes.json") == "porta"` e criação/atualização de `Materials/porta.json` preserva `roughness` existente sem sobrescrever o grafo.

---

## 6. Critérios de Aceite
1. `main.cpp <= 2208` linhas (Lei 13); `shader_graph_panel.hpp` intocado.
2. `materialAssetSection <= 80L` e toda função nova/alterada `<= 80L`; `inspectorHooks` reduzida (Lei 34).
3. `.shadernodes.json` / `.shadergraph.json` em `Materials/` nunca é listado, carregado, apagado, duplicado ou renomeado como `MaterialAsset`, não gera miniatura PBR falsa e emite `"asset-shadergraph"` ao arrastar.
4. Dropdown `Shader Nodes` do `MaterialAsset` lista grafos de `Materials/` e `Assets/`.
5. Arrastar `.shadernodes.json` no campo `Material` do objeto cria/atualiza `Materials/<stem>.json` (sem sobrescrever o grafo) e aplica no objeto.

---

## 7. NÃO VERIFICADO
- Compilação (`cmake --build`) e execução do editor/testes (proibido antes do `APROVADO` e pelas regras sem build).

---

## 8. COMO REVERTER
- Nenhuma edição de código foi feita até este momento. Após execução futura, reverter via `git checkout -- <arquivos da seção 5>`.
