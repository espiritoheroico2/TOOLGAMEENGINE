# Processo 056 — Correcao de BUG-300, BUG-301 e BUG-303 (Renomear/Duplicar Assets e Materiais)

**Responsavel:** Professor Flow (Flow-4)  
**Porteiro (Juiz):** Juiz-2 (`0ed72589-4ed1-4b12-9d1e-384c1e622d68`)  
**Status:** Implementado apos `SENTENCA: APROVADO` do Juiz-2; submetido para auditoria pos-entrega.

---

```
PLANO 056 — Correcao de BUG-300, BUG-301 e BUG-303 (Renomear/Duplicar Assets e Materiais)

RESUMO:
Quando o criador renomeia uma imagem, script, animacao, rig, canvas ou material,
ou duplica um arquivo com dois pontos no nome (ex.: Hero.tool.cpp, Hero.anim.json),
o jogo nao pode perder as ligacoes nem estragar a extensao da copia.

HOJE:
1. Renomear arquivo ou material (`apps/editor/assets_panel.hpp:54-76`, `apps/editor/asset_refs.cpp:85-92`):
   - `renameEverywhere` ja atualiza texto JSON (`renameInText`) e `mesh.material` / `meshSlots.materials` (`renameMaterial`),
     e limpa `ed.lib` e `ed.sprites`.
   - POREM `renameEverywhere` NAO invalida `ed.materials` (`apps/editor/editor_state.hpp:367`), deixando o cache de materiais
     com o nome/conteudo antigo em memoria.
   - `renameEverywhere` NAO atualiza `ed.selectedMaterialPath`, `ed.selectedMaterialLoadedPath` nem `ed.selectedMaterialAsset`
     (`apps/editor/editor_state.hpp:250-252`): se o material renomeado ou uma textura dele estiver aberta no Inspector,
     o Inspector limpa a selecao ou sobrescreve o arquivo com o caminho antigo (`apps/editor/editor_workspace_inspector.cpp:94-100`).
   - `applyToDisk` (`apps/editor/asset_refs.cpp:67`) so varre `{"Assets", "Materials", "Scenes", "Effects"}` e ignora
     `"Scripts"`, `"Narrative"`, `"Configs"`, `"Prefabs"` (ex.: `Narrative/*.narrative.json` em `selftest_scripts_...`).
2. Duplicar extensao composta (`apps/editor/asset_refs.hpp:71-78`):
   - `copyName` lista apenas `.tool.cpp`, `.scene.json`, `.narr.json`, `.sprite.json`, `.shadernodes.json`, `.shadergraph.json`.
   - Arquivos `.anim.json`, `.rig.json`, `.canvas.json`, `.narrative.json` e `.tool.js` caem em `file.rfind('.')`,
     virando `Hero.anim_copy.json` em vez de `Hero_copy.anim.json`, quebrando o tipo do asset.
3. Cobertura de testes (`apps/editor/tests/test_asset_refs.cpp:1-34`):
   - Nao ha testes para normal map, script, Animator, Rig, Canvas, texturas dentro de materiais,
     nem para `.anim.json`, `.rig.json`, `.canvas.json`, `.narrative.json`, nem selftest de rename de material entre cenas.

PROPOSTA:
1. Em `apps/editor/asset_refs.hpp:72`: completar `kDouble[]` com `.anim.json`, `.rig.json`, `.canvas.json`, `.narrative.json`, `.tool.js`.
2. Em `apps/editor/asset_refs.cpp`:
   - Criar helper curto `syncSelectedMaterial(Editor& ed, const Change& c)` (<= 20 linhas, Lei 34) para atualizar
     `ed.selectedMaterialPath`, `ed.selectedMaterialLoadedPath` e os campos `name`, `texture`, `normalMap`, `shaderGraph`
     de `ed.selectedMaterialAsset` quando afetados pelo rename.
   - Em `renameEverywhere` (`asset_refs.cpp:85-92`): chamar `syncSelectedMaterial(ed, c)` e `ed.materials.invalidate()`.
   - Em `applyToDisk` (`asset_refs.cpp:67`): incluir `"Scripts"`, `"Narrative"`, `"Configs"`, `"Prefabs"` na varredura.
3. Em `apps/editor/tests/test_asset_refs.cpp`: adicionar testes unitarios cobrindo BUG-300 (normalMap, script, animator, rig, canvas,
   texturas em material), BUG-301 (`mesh.material` e `meshSlots.materials`), e BUG-303 (`copyName` para todas as extensoes compostas).
4. Em `apps/editor/selftest_project.cpp`: adicionar caso de regressao ponta a ponta com `Editor` para rename de material
   (cena aberta + cena secundaria em disco + `MeshSlotsComp`) e rename de textura usada em material e `normalMap`.

ITENS:
- `asset_refs::copyName` (`apps/editor/asset_refs.hpp:71-78`) — mudar —
  1. Ajuda o usuario? Sim, preserva a extensao composta ao duplicar na janela Assets (`editor_workspace_assets.cpp:379` -> `asset_refs::duplicate` -> `copyName`).
  2. Funciona hoje? Parcialmente; falha para `.anim.json`, `.rig.json`, `.canvas.json`, `.narrative.json`, `.tool.js` (`asset_refs.hpp:72`).
  3. Limita expansao? Nao; basta incluir o sufixo em `kDouble[]`.
  4. Exige revisao maior? Nao; mudanca local em `asset_refs.hpp:72`.
  5. Afeta desempenho? Nao; comparacao de poucos `string_view` apenas no clique de Duplicate.
  6. Bem documentada? Sim, comentario em `asset_refs.hpp:70` ja explica o porquee.
  7. Blocos e codigo alinhados? Sim (Narrative `.narrative.json`/`.narr.json`, Animator `.anim.json`, Shader Nodes `.shadernodes.json`).

- `asset_refs::renameEverywhere` e `applyToDisk` (`apps/editor/asset_refs.cpp:67, 85-92`) — mudar —
  1. Ajuda o usuario? Sim, evita perda de referencias em caches/Inspector e em pastas como `Narrative/`, `Configs/`, `Prefabs/`.
  2. Funciona hoje? Parcialmente; `ed.materials` nao e invalidado (`asset_refs.cpp:90` vs `editor_state.hpp:367`), `ed.selectedMaterial*` fica obsoleto (`editor_state.hpp:250-252`), e `applyToDisk` pula `Narrative/` (`asset_refs.cpp:67`).
  3. Limita expansao? Nao; o uso de `renameInText` + `renameMaterial` e generico para qualquer componente novo.
  4. Exige revisao maior? Nao; nao toca em `editor_state.hpp` nem em paineis proibidos.
  5. Afeta desempenho? Nao; `renameEverywhere` so roda no momento em que o usuario renomeia um arquivo.
  6. Bem documentada? Sim; comentarios curtos em portugues ASCII explicando o porquee.
  7. Blocos e codigo alinhados? Sim.

- Testes em `apps/editor/tests/test_asset_refs.cpp` e `apps/editor/selftest_project.cpp` — mudar —
  1. Ajuda o usuario? Sim, garante que BUG-300, BUG-301 e BUG-303 nao voltem.
  2. Funciona hoje? Incompleto (`test_asset_refs.cpp` tem 34 linhas e nao cobre os 3 bugs completos).
  3. Limita expansao? Nao.
  4. Exige revisao maior? Nao.
  5. Afeta desempenho? Nao (apenas suite de testes).
  6. Bem documentada? Sim.
  7. Blocos e codigo alinhados? Sim.

DEVOLVIDO AO PLANEJADOR:
Nenhum item exige revisao maior ou mexe nos arquivos proibidos (`gpu_renderer.hpp`, `editor_state.hpp`, `console_commands.hpp`,
`coding_panel.hpp`, `sprite_editor_panel.hpp`, `shader_graph_panel.hpp`, `main.cpp`, `CMakeLists.txt`).

MUDANCAS FEITAS:
1. `apps/editor/asset_refs.hpp` (linhas 71-76): `kDouble[]` completado com `.tool.js`, `.narrative.json`, `.anim.json`, `.rig.json`, `.canvas.json`.
2. `apps/editor/asset_refs.cpp` (linhas 67, 83-105):
   - `applyToDisk` agora varre tambem `"Scripts"`, `"Narrative"`, `"Configs"`, `"Prefabs"`.
   - Criado `syncSelectedMaterial(Editor& ed, const Change& c)` (11 linhas) para atualizar `ed.selectedMaterialPath`,
     `ed.selectedMaterialLoadedPath` e `ed.selectedMaterialAsset` (`name`, `texture`, `normalMap`, `shaderGraph`).
   - `renameEverywhere` chama `syncSelectedMaterial(ed, c)` e `ed.materials.invalidate()`.
3. `apps/editor/tests/test_asset_refs.cpp` (linhas 10-61): testes unitarios para BUG-300 (`normalMap`, `script`, `animator`,
   `rig`, `canvas`, textura em material), BUG-301 (`mesh.material`, `meshSlots.materials`, `materialOf`) e BUG-303 (`copyName`
   para todas as extensoes compostas).
4. `apps/editor/selftest_project.cpp` (linhas 33, 875-907): adicionado `runAssetRenameRegression(SelfTestContext& t)` (25 linhas)
   cobrindo rename de textura usada em material e rename de material com cena aberta, `MeshSlotsComp`, Inspector e cena em disco.
5. Verificacoes estaticas:
   - `python tools/leis/check_laws.py apps/editor/asset_refs.hpp apps/editor/asset_refs.cpp apps/editor/tests/test_asset_refs.cpp apps/editor/selftest_project.cpp` -> `pioras: 0`.
   - `python tools/leis/function_lines.py apps/editor/asset_refs.hpp apps/editor/asset_refs.cpp apps/editor/tests/test_asset_refs.cpp` -> maior funcao: 16L (`asset_refs.hpp`), 24L (`asset_refs.cpp`), 19L (`test_asset_refs.cpp`).

ENSINO:
Quando voce renomeia `pedra_normal.png` para `rocha_normal.png` ou `Ouro.json` para `OuroVelho.json`, a engine precisa atualizar
tres lugares ao mesmo tempo: a cena aberta na tela, as outras cenas/materiais salvos no disco e os caches na memoria (para o
Inspector e o renderizador nao continuarem lendo o nome antigo). Na hora de duplicar `Hero.anim.json`, a engine precisa olhar
para o sufixo duplo `.anim.json` inteiro, senao o `_copy` cai no meio e vira `Hero.anim_copy.json`.

NAO VERIFICADO:
Compilacao e execucao de binarios (`cmake --build`, `ctest`, `ToolEditor.exe`) — proibidas neste ciclo sem build.

COMO REVERTER:
Reverter as alteracoes pontuais em `apps/editor/asset_refs.hpp`, `apps/editor/asset_refs.cpp`,
`apps/editor/tests/test_asset_refs.cpp` e `apps/editor/selftest_project.cpp`.
```
