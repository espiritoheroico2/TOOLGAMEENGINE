# 028 - Exportacao do jogo para PC: GamePlayer.exe

2026-12-31. PLANO: nada implementado, compilado ou medido.

## 1. Corda

Hoje `xp::exportGame` (export.hpp) copia `ToolEditor.exe`, as DLLs, `assets/` e o projeto; `--player` desvia o editor.

```mermaid
flowchart LR
  M[main] --> W[CLI, janela SDL] --> H[UiGpuBackend + API grafica] --> L[projeto, openFirstScene] --> S[startPlay]
  S --> E[eventos: GamePanel, toque, gamepad] --> T[tick: tickPlay, updateAudio, updateFx]
  T --> D[drawGameSui: renderView, buildUi, scene_flow] --> P[presentMainFrame]
  P --> E
```

O jogo usa: SDL, UiGpuBackend/SDL renderer, PresentWindow, `tool_editor_state` (cena, Play, fisica, render, som, `scene_loader`, `scene_flow`, ScriptHost), celulas de camera, ponteiros/toque, `screenInput`, HUD, ProjectSettings, InputMap, FPS, spinner. So do editor: start screen, splash, dock, menu, paineis, gizmos, undo, importacao, ProjectWatch, `loadSettings`, temas, `assets/lang`, console/MCP, selftest, bench, compilador.

O que obriga o jogo a levar paineis:

1. `main.cpp` inclui todos e `MainRuntime` (editor_main_state.hpp) tem `MainPanelSet` como membro; boot, eventos e quadro recebem o tipo inteiro.
2. `drawGameSui`, `buildGameCell`, `updateGameTexture` vivem em `editor_view_panels.cpp`, com os globais de Scene, Mesh e Sprite.
3. A tela do jogo e `game_view_panel::GamePanel`, que mistura corpo/ponteiros com moldura e barra.
4. `apps/editor/CMakeLists.txt:25-28` poe os 11 `settings_panel*`/`inspector_panel*` em `tool_editor_state`, dentro de `if(TOOL_WITH_SPRITEUI)`. Conferido: nenhum arquivo do estado inclui `settings_panel.hpp` ou `inspector_panel.hpp` (so o editor, por `editor_workspace_panels.hpp` e `editor_settings_controller.hpp`). Biblioteca estatica so leva o objeto que alguem referencia; a etapa 2 e de fronteira e de lei 13, nao de link.
5. O compilador e inline em `script_compiler.hpp`, chamado por `script_host.hpp` (136, 182, 932, 944; conferido por grep) e `scene_loader.cpp:47`.

## 2. Alvo novo

**Decisao:** separar um runtime comum e ligar dois executaveis a ele. Sem `#ifdef` de editor, sem laco copiado.

Ligacoes: `tool_game_runtime` usa `tool_editor_state` (sem paineis); `tool_player` e `tool_editor` ligam o runtime; so o editor liga `tool_editor_panels` e `script_compiler.cpp`.

Arquivos novos (cada um < 1.200 linhas, funcoes <= 80):

| Arquivo | Recebe |
|---|---|
| `game_runtime.hpp/.cpp` | `struct GameRuntime` (janela, renderizadores, uiGpu, presentWindow, `Editor ed`, fonte, pacing, quit), mantendo a ordem de destruicao; `MainRuntime : GameRuntime` so acrescenta paineis e bench |
| `game_boot.cpp` | janela, `installUiGpuHook`, `applyStartGraphicsApi`, `drawLoadSpinner`, `loadInitialProjectContent`, logger |
| `game_loop.cpp` | gamepad, `applyMouseMode`, tick + fx, `presentMainFrame`, limitador de FPS, shutdown comum |
| `game_screen.hpp` | de `GamePanel`: `Values`, `Cell`, fila de ponteiros, `touch`, desenho das celulas, area segura. `GamePanel` passa a herdar/compor e fica com moldura e barra |
| `game_screen_draw.cpp` | `updateGameTexture`, `buildGameCell`, montagem dos `Values`, `applyGameScreenRequests` (cliques, `screenInput.feed`) |
| `player_main.cpp` | boot e chamadas as funcoes acima, sem corpo de laco proprio: o quadro vem de `game_loop.cpp`, usado pelos dois executaveis; `--frames N`, `--screenshot`, `--api`, `--scene` |

Saem de `tool_editor_state`: os 11 `.cpp` de Settings/Inspector, para um `tool_editor_panels` STATIC ligado ao editor e a `editor_inspector_tags_tests`. `console_*.cpp` e `ecs_test.cpp` podem ficar nesta fase: biblioteca estatica so entrega o objeto referenciado. Se o teste de simbolos achar `ConsoleHost` no player, mover para uma biblioteca do editor (ciclo conhecido: `ecs_test.cpp` usa o console).

De `view_overlays.hpp` o player usa so `buildUi`/`buildParticles`; se o link acusar gizmo, extrair para `game_overlays.hpp`.

**Dependencia invertida (scripts):** o runtime define uma interface `ScriptLibraries { resolve(entry) -> dll; warmUp; }`, que o `ScriptHost` recebe por injecao. O editor injeta o compilador (movido para `script_compiler.cpp`, fora do runtime, junto com `packScripts`); o player injeta a leitura de `Data/Scripts`. A compilacao antecipada (`scene_loader.cpp`, `compileMany`) passa pela mesma interface.

## 3. Dados do jogo

**Problema central:** `Editor::scriptEntryFor` le o `.tool.cpp`, aplica `ScriptVars`, e `shippedName` faz o hash do texto. Apagar a fonte hoje quebra todos os scripts. Solucao: `packScripts` grava `Data/Scripts/manifest.json` com chave `(caminho do script, vars em forma canonica) -> nome da DLL/.so`; o player resolve pela chave, sem fonte. `sceneScriptSources` passa a devolver `{chave, texto}`. O modelo intocado do Entity Manager fica fora, como hoje. Entrada ausente: TOOL-E302 com objeto e caminho.

Copiar:
- `GamePlayer.exe` renomeado e as DLLs de execucao;
- `assets/shaders/` inteiro (ha compilacao em execucao) e `assets/fonts/Xmind-Regular.ttf`;
- o projeto, por lista de exclusao em `export_filter.hpp`: `*.tool.cpp`, `*.js`, ocultos, `*.bak`, arquivos de estado do editor.

Nao copiar: `assets/lang`, `themes`, `samples`, `icons`, `branding`. Se uma cena citar `assets/samples/...`, a exportacao copia o arquivo citado ou falha com TOOL-E303. "So o que o jogo usa" dentro do projeto (grafo de referencias) fica para depois: script pode carregar por nome.

**Arquivo unico: etapa posterior** (recomendado). As leituras usam `std::filesystem`/`fopen` direto; empacotar exige leitor virtual em todas. Avaliar `tool::pack` depois.

## 4. Exportador

- `export_panel.hpp`: `editorExeName()` vira `playerExeName()` (`GamePlayer.exe` / `GamePlayer`); o parametro de `exportGame` vira `playerExe`.
- **Validar antes de apagar:** hoje `exportGame` faz `remove_all` da exportacao anterior e so depois confere o executavel. Todas as checagens passam para antes.
- Erros (prefixo E3xx sem uso em `apps/` e `engine/`): TOOL-E300 `GamePlayer.exe` ausente em `<pasta>` (compile o alvo `tool_player`); E301 falha ao copiar; E302 script sem biblioteca; E303 recurso citado fora do pacote. Sem voltar a copiar o editor.
- Nome: arquivo = `resolvedExeBaseName`; titulo da janela = `projectName`. Metadados de versao do .exe continuam genericos (etapa posterior).
- Icone: `tool_player.rc` proprio. Atencao: `tool_editor.rc` usa o nome `IDI_ICON1` e `embedWindowsIco` grava o grupo de ID 1; o Windows enumera nomeados antes de numericos, entao o icone do jogo provavelmente nao aparece. Nao testado. O `.rc` do player deve usar ID numerico 1 e o mesmo idioma gravado.
- `Play.bat`/`play.sh`: sem `--player`. O player usa a propria pasta como base (`Data/Project`), sem argumento.
- CMake: `tool_player` com `OUTPUT_NAME GamePlayer` em `TOOL_FINAL_DIR`, `/STACK:8388608`, subsistema WINDOWS com log em arquivo.

## 5. Etapas (cada uma comeca por um teste vermelho)

| # | Mudanca | Teste que falha antes |
|---|---|---|
| 1 | Checagens antes do `remove_all`; E300 | exportar sem player preserva a exportacao anterior (selftest_project.cpp ~842) |
| 2 | Paineis fora de `tool_editor_state` | `tools/leis`: fontes da biblioteca sem `*_panel*` |
| 3 | `ScriptLibraries` + manifesto | exportar, apagar fontes, resolver e rodar um script com var `[visible]` alterada; dois objetos com o mesmo script e valores diferentes rodam cada um com o seu valor (sem isso a chave por valores nao e provada) |
| 4 | `game_screen` extraido (editor igual) | unidade: clique e toque em celula sem moldura; imagem do Game igual antes/depois |
| 5 | `GameRuntime` comum | suite atual do editor sem afrouxar |
| 6 | `tool_player` | existe e `--frames 120` sai com 0; mapa de link/dumpbin sem `inspector_panel`, `settings_panel`, `hierarchy_panel`, `ConsoleHost`, `compiler()`; busca de textos de painel no binario; `C:\Users\` e `ToolEditor` ausentes do binario (`/PDBALTPATH` e `/d1trimfile` ou `/pathmap`, conforme 029 secao 1) |
| 7 | Exportador usa o player; `export_filter` | pacote sem `.tool.cpp`, `.pdb`, `.cpp`, `.hpp`, `.log`, `.ilk`, `.obj`, `.bak`, `ToolEditor`, `lang`, `themes`; jogo exportado roda N quadros e sai com 0 |
| 8 | Remover `--player` do editor (7 arquivos) e das notas em `ui_contract.hpp` | grep sem `playerMode`; mesma cena, API, tamanho e `--bench-dt`: imagem do editor == do jogo (hash; tolerancia so se justificada) |

Medir antes e depois (lei 74): tamanho do pacote, abertura ate o 1o quadro, tempo de quadro. Nenhum foi medido; so sei que o editor tem ~21 MB.

## 6. Riscos, reversao e Android

- Chave do manifesto divergir (vars, barras, fim de linha): uma unica funcao de chave.
- Script anexado em execucao: conferido, nao existe. `attach` e `detach` recusam com Play ativo (`console_script_cmds.cpp:55,83`). As copias de Play (`editor_scripts.cpp:345-358`) herdam `ScriptComp` e `ScriptVars` do molde, que esta numa cena, entao a chave da exportacao o cobre. Molde de Projectile com script nao roda (`play_projectiles.cpp:38`, TOOL-S052). Teste: copia em Play roda com o valor do molde.
- Jogo depender de preparo do laco do editor (`updateFx`, `requestFrame`, `viewPolicyViews`): revisar as chamadas e comparar imagem.
- Include de cabecalho puxar painel: teste de link da etapa 6.
- Player hoje le `loadSettings` do editor: passa a usar so ProjectSettings e padroes.

`editor_state.hpp` esta em 1.200 linhas: nao pode crescer. Reversao: ate a etapa 6 o editor `--player` segue intacto; a 7 e um commit so (volta o nome copiado); a 8 so depois de validar em maquina sem o projeto de origem.

**Android:** o mesmo alvo vira `add_library(tool_player SHARED)` com `OUTPUT_NAME main`, com o ramo `SDL_main` em `player_main.cpp`; `tool_editor` sai do build Android. Ajustar `tools/android/build_apk.py` (alvo, arquivos incluidos, nomes `.so` e manifesto com a mesma funcao de chave) e conferir `GameActivity.java`. Sem argumentos: a base de dados segue o caminho atual do APK. Fazer depois da etapa 7 e testar no aparelho.

## Nao conferido

`build_apk.py` e Java; conteudo de um projeto real; corpo de `script_host.hpp`; referencias de link; DLLs de `Projeto Final` (vazia na copia).
