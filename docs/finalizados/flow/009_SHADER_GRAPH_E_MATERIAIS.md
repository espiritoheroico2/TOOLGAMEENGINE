# PLANO 009 — Shader Graph -> Material -> Objeto

## RESUMO
Hoje, quando você cria um shader no **Shader Nodes** e salva, ele vai para a pasta `Materials/` com um nome `.shadernodes.json`, mas o editor confunde esse arquivo com um material comum (chegando a sobrescrever e destruir o grafo ao clicar nele), não mostra ele na lista de shaders do Material e não deixa ligar direto em um objeto da cena.
O plano corrige todas as colisões entre `.shadernodes.json` e materiais, faz o botão **Save** atualizar a aba Assets na hora e cria uma ligação direta para aplicar o shader em um objeto sem perder o ritmo.

---

## HOJE
Cenário real: você quer fazer uma **porta mágica brilhante** usando o Shader Nodes e colocar no cubo da cena.

1. Você abre **Shader Nodes**, monta os nós e clica em **Save**.
   - O `ShaderGraphPanel::pointerDown` (`apps/editor/shader_graph_panel.hpp:1111-1112`) já confirma o campo digitado (`commitFocus()`) antes de chamar `buttonAction("save")` -> `saveFile()`. O arquivo é gravado em `Materials/shader_nodes.shadernodes.json` (`shader_graph_panel.hpp:1744`).
   - **Quebra 1 (Assets não fica sabendo):** `main.cpp:712-720` (`onSaved`) invalida o cache de bake e pede redraw, mas **não** chama `editor::touchAssets()`. Se a pasta `Materials/` acabou de nascer ou o arquivo é novo, a aba Assets não atualiza sozinha.
2. Você vai na aba **Assets -> Materials** e vê `shader_nodes.shadernodes.json`:
   - **Quebra 2 (confusão fatal — grafo tratado como Material e sobrescrito ao clicar!):**
     - `material_asset::listNames` (`apps/editor/material_asset.hpp:208-216`) lista **qualquer `.json`** em `Materials/` como material. Então `shader_nodes.shadernodes` aparece no dropdown `Material` do objeto!
     - `dragref::materialNameOf` (`apps/editor/drag_ref.hpp:44-49`) retorna `"shader_nodes.shadernodes"` para `Materials/shader_nodes.shadernodes.json`.
     - Por isso, `assets_spriteui.cpp:150-153` classifica o arraste como `"asset-material"` (linha 150) **antes** de testar `".shadernodes.json"` (linha 151)! E `assets_spriteui.cpp:186-188` (`View::itemTipId`) exibe a dica `"itemMaterial"`.
     - `editor_workspace_assets.cpp:190-196` (`isMatFile`) trata qualquer `Materials/*.json` como material: ao clicar 1x no `.shadernodes.json` no Assets, o Inspector abre **Material Asset** apontando para o arquivo do grafo (`material_asset::load` em `material_asset.hpp:184` aceita qualquer objeto JSON com valores padrão, e `main.cpp:1616` gera uma miniatura falsa de esfera PBR cinza). Qualquer clique/tecla no Inspector (`main.cpp:1213-1218`) salva um JSON de `MaterialAsset` **por cima do `.shadernodes.json`**, destruindo os nós — por isso parecia que o shader não salvava!
     - `asset_refs::materialOf` (`apps/editor/asset_refs.hpp:59-64`) também retorna `"foo.shadernodes"`, fazendo duplicar/renomear no Assets corromper o JSON do grafo ao gravar `"name": "foo_copy.shadernodes"` (`asset_refs.cpp:80-88, 94, 122`), além de `copyName` (`asset_refs.hpp:68`) não listar `".shadergraph.json"`.
   - **Quebra 3 (duplo clique abre texto bruto):** `editor_workspace_assets.cpp:244` (`AM::Open::EditText`) abre o `.shadernodes.json` como arquivo de texto JSON em vez de abrir na janela **Shader Nodes**.
3. Você cria um material de verdade (`New material` -> `Materials/NewMaterial.json`) e tenta escolher o seu grafo no campo **Shader Nodes**:
   - **Quebra 4 (lista do dropdown vazia):** `inspector_panel_object.cpp:173` busca os grafos via `hooks_.assets(editor::AssetKind::Text)`, que chama `assetsOfKind` (`apps/editor/editor_workspace_panels.cpp:4-21`). Só que `assetsOfKind` varre **apenas `Assets/`** (`ed.project.assetsDir()`), nunca `Materials/`! Logo, o grafo salvo no caminho padrão **nunca aparece** no dropdown.
4. Você tenta colocar o Shader Nodes direto no **Objeto** da cena:
   - **Quebra 5 (sem caminho direto no Objeto):** `InspectorPanel::materialRows` (`apps/editor/inspector_panel_object.cpp:53-90`) só aceita `"asset-material"` no `dropZone` (linha 68) e não oferece opção para aplicar/criar material a partir de um `.shadernodes.json`.

---

## PROPOSTA
Fluxo que o usuário espera ao criar a porta mágica:

1. No **Shader Nodes**, você digita `Materials/porta_magica.shadernodes.json` e clica **Save**: o arquivo grava com segurança e o Assets atualiza na hora.
2. Na aba **Assets -> Materials**:
   - Clicar 1x apenas seleciona o arquivo (sem abrir como Material Asset falso, sem miniatura PBR falsa e sem risco de sobrescrever).
   - Clicar 2x abre direto no **Shader Nodes**.
   - Duplicar/renomear preserva a extensão dupla `.shadernodes.json` / `.shadergraph.json` sem corromper o JSON.
   - Arrastar gera `"asset-shadergraph"`.
3. Para ligar ao objeto (2 jeitos, ambos óbvios):
   - **Jeito A (arraste direto no objeto):** você arrasta `porta_magica.shadernodes.json` para o campo **Material** do objeto no Inspector -> o editor usa `shaderGraphStem(rel)` (`"porta_magica"`), carrega `Materials/porta_magica.json` se já existir (preservando `roughness`/`blend`/`bakeRes`) ou cria um novo, define `shaderGraph = rel`, salva (recusando destino se for `isShaderGraphFile`), invalida caches e atribui ao objeto.
   - **Jeito B (pelo Material Asset):** no `Material Asset`, o dropdown **Shader Nodes** lista os `.shadernodes.json` e `.shadergraph.json` tanto de `Materials/` quanto de `Assets/`.

---

## ITENS

1. **`isShaderGraphFile` + filtro em `material_asset` (`listNames`, `load`, `remove`), `dragref::materialNameOf`, `asset_refs`, `assets_spriteui` e `editor_workspace_assets`** — **mudar**
   - *Critério 1 (Ajuda?):* Sim, elimina a armadilha onde o grafo era confundido com material, recebia miniatura falsa e era destruído ao clicar/duplicar/renomear.
   - *Critério 2 (Funciona? Prova):* Hoje quebra em `material_asset.hpp:184, 211, 219`, `drag_ref.hpp:45`, `asset_refs.hpp:59-68`, `assets_spriteui.cpp:150-153, 186-188`, `editor_workspace_assets.cpp:190` e `main.cpp:1616`.
   - *Critério 3 (Limita expansão?):* Não; centraliza a regra de extensão (`.shadernodes.json` / `.shadergraph.json`).
   - *Critério 4 (Mexe em outros sistemas?):* Apenas camada de editor/assets/inspector. Não altera runtime de render nem formato JSON.
   - *Critério 5 (Desempenho?):* Custo O(1) por nome de arquivo (comparação de sufixo). Irrelevante.
   - *Critério 6 (Documentado/testado?):* Testes de regressão em `selftest_content.cpp` para `listNames`, `load`, `materialNameOf` e `asset_refs::materialOf`.
   - *Critério 7 (Blocos x Código):* Alinhado. Os arquivos `.shadernodes.json` continuam sendo a única fonte do grafo.

2. **Duplo clique em `.shadernodes.json` no Assets abre o Shader Nodes** — **mudar**
   - *Critério 1:* Sim; o usuário espera abrir o editor visual de nós, não texto JSON.
   - *Critério 2 (Prova):* Hoje `apps/editor/editor_workspace_assets.cpp:244` cai em `AM::Open::EditText`.
   - *Critério 3:* Não limita; segue o mesmo padrão de `.scene.json` (`OpenScene`) e `.toolsprite` (`OpenSprite`).
   - *Critério 4:* Só `editor_workspace_assets.cpp`.
   - *Critério 5:* Zero impacto em runtime.
   - *Critério 6:* Atualização do texto de ajuda fica fora deste processo (processo futuro dedicado).
   - *Critério 7:* Alinhado.

3. **Dropdown `Shader Nodes` no `Material Asset` listar `Materials/` + `Assets/` (respeitando Lei 34)** — **mudar**
   - *Critério 1:* Sim; é onde o caminho padrão (`Materials/shader_nodes.shadernodes.json`) salva.
   - *Critério 2 (Prova):* Hoje `apps/editor/inspector_panel_object.cpp:173` usa `hooks_.assets(AssetKind::Text)`, que em `apps/editor/editor_workspace_panels.cpp:7-14` só varre `Assets/`.
   - *Critério 3:* Não limita; helper dedicado `shaderGraphAssets` lista `Materials/` e `Assets/` sem poluir `assetsOfKind(AssetKind::Text)`.
   - *Critério 4:* `inspector_panel.hpp`, `inspector_panel_object.cpp` (extraindo bloco Shader Nodes de `materialAssetSection` para método privado `<= 50L`, deixando `materialAssetSection` com `~45L <= 80L` pela Lei 34), `editor_workspace_inspector.cpp`, `editor_workspace_panels.cpp`.
   - *Critério 5:* Varredura com cache ou sob abertura do Inspector, mesmo custo já usado em `assetsOfKind`.
   - *Critério 6:* Teste de regressão listando grafo em `Materials/` e `Assets/`.
   - *Critério 7:* Alinhado.

4. **Atualizar Assets no `onSaved` do `ShaderGraphPanel` (sem editar `shader_graph_panel.hpp`)** — **mudar**
   - *Critério 1:* Sim; faz o arquivo salvo aparecer no Assets na hora.
   - *Critério 2 (Prova):* `apps/editor/main.cpp:712-720` não chama `editor::touchAssets()`.
   - *Critério 3:* Não limita.
   - *Critério 4:* **Lei 13:** `main.cpp` (2208 linhas) é > 1.200 linhas e **não pode crescer** (juntar `ed.requestViews(); editor::touchAssets();` na mesma linha). `shader_graph_panel.hpp` (1755L) não é tocado.
   - *Critério 5:* `touchAssets()` apenas incrementa um contador.
   - *Critério 6:* Verificar estaticamente a contagem de linhas antes/depois.
   - *Critério 7:* Alinhado.

5. **Arrastar `.shadernodes.json` direto para o campo `Material` do Objeto (`MeshRenderer`)** — **mudar**
   - *Critério 1:* Sim, resolve diretamente "colocar em um objeto na cena" em 1 gesto.
   - *Critério 2 (Prova):* Hoje `apps/editor/inspector_panel_object.cpp:68` só aceita `"asset-material"`.
   - *Critério 3:* Não limita; reutiliza `material_asset::load/save` e `MeshRenderer::setMaterialName`.
   - *Critério 4:* `inspector_panel.hpp`, `inspector_panel_object.cpp`, `editor_workspace_inspector.cpp` (extraindo `assignShaderGraphToObject` livre `<= 40L` e sub-bloco `bindMaterialHooks` para reduzir `inspectorHooks` de 492L — Lei 34).
   - *Critério 5:* Só roda no evento de drop do mouse.
   - *Critério 6:* Teste em `selftest_content.cpp` cobrindo `shaderGraphStem`, preservação de material existente e proteção contra sobrescrever o grafo.
   - *Critério 7:* Alinhado (o objeto continua usando um `Material` normal que referencia o `shaderGraph`).

---

## DEVOLVIDO AO PLANEJADOR
- **Lei 13:** `apps/editor/main.cpp` (2208L) está acima de 1.200 linhas e manterá `<= 2208` linhas. `apps/editor/shader_graph_panel.hpp` (1755L) não será editado.
- **Lei 34:** `materialAssetSection` (85L) será reduzida para `~45L` extraindo método auxiliar `<= 50L`; `inspectorHooks` (492L) será reduzida extraindo `assignShaderGraphToObject` livre (`<= 40L`) e `bindMaterialHooks`.
- **Lei 97 (Ajuda):** A atualização do texto de ajuda (`editor_info_model.hpp`) fica explicitamente **fora** deste processo para manter o escopo enxuto.
- **Fora do escopo (denúncia para processo futuro):** `apps/editor/inspector_panel_object.cpp:368` (`meshSlotRows`, multimaterial por faces) também aceita apenas `"asset-material"`.

---

## MUDANÇAS FEITAS
Nenhuma nesta rodada (aguardando `SENTENÇA: APROVADO` do Juiz-2 nos autos `docs/processos/034_FLOW_SHADER_GRAPH_E_MATERIAIS.md`).

---

## ENSINO
Fluxo curto para ensinar ao usuário após a correção:
1. Abra **Shader Nodes**, monte o grafo e clique **Save** (padrão: `Materials/<nome>.shadernodes.json`).
2. Arraste o arquivo `.shadernodes.json` da pasta **Assets -> Materials** direto para o campo **Material** do objeto (ou selecione no campo **Shader Nodes** de um Material existente).
3. Dê duplo clique no `.shadernodes.json` no Assets para reabrir no **Shader Nodes**.
*(Atualização do texto de ajuda embutido no editor será tratada em processo separado após esta entrega.)*

---

## NÃO VERIFICADO
- Compilação (`cmake --build`) e execução do `ToolEditor.exe` / `selftest` (proibidos nesta rodada pelas regras sem build).
- Comportamento visual em tempo de execução após as correções propostas.

---

## COMO REVERTER
- Como nenhuma alteração de código C++/runtime foi feita ainda, nada precisa ser revertido no código. Após a execução futura, `git checkout -- <arquivos da seção 5 dos autos 034>` reverte integralmente.
