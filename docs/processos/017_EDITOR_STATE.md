# Processo 017 — `editor_state.hpp`: aplicar a lei 13

Aberto em 24/12/2026. Commit-base `a06e68c` mais as mudanças locais, sem commit.

## 1. Pedido do João

"tem mais codigos gigantes com mais de 3mil linhas ? se houver, manda pro juiz aplicar a lei"

Antes, ele já tinha dito: "acredito que só diminuir linhas não seja a solução mas separar partes do codigo em outras classes, ou arquivos separados".

## 2. Réu

`apps/editor/editor_state.hpp`, 3.660 linhas. Fora: `gpu_renderer.hpp` (018) e os arquivos entre 1.200 e 3.000 linhas (onda 5 do plano 19).

## 3. Provas

- Contagem de 24/12: 3.660 linhas; o limite é 1.200.
- `renderScene` começa na linha 2091 e tem 1.297 linhas; o limite de função é 80.
- 50 arquivos de código o incluem, então quase todo `.cpp` do editor recompila quando ele muda.

## 4. Acusações

| # | Acusação | Prova |
|---|---|---|
| A1 | Três vezes o limite de linhas | Contagem |
| A2 | `renderScene` tem 16 vezes o limite de função | Linha 2091 |
| A3 | Um objeto só guarda quase todo o estado do editor | Plano 19, seção 5 |

## 5. Leis em jogo

13 (arquivo), 14, 23, 34 (função), 74. A 47 e a 56 saíram: não há defeito a corrigir, e a prova é o comportamento continuar igual.

## 6. Defesa

O arquivo já caiu de 3.753 para 3.660 linhas. A divisão tem plano, mas ficou atrás do jogo 2D na fila.

## 7. Plano (é isto que se julga)

**Dono:** quem coordena. Base: etapas 3 a 5 do [plano 01](../planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) e seção 5 do [plano 19](../planos/19_PLANO_DIVISAO_E_LEIS.md).

| Passo | O que sai | Aceite |
|---|---|---|
| 1a | Câmera da Scene: classe `SceneCamera` em `scene_camera.hpp`, que o `Editor` possui. Leva órbita, navegação livre e `sceneView2D` (é ela que decide a projeção). `applyScene2DProfile` fica no `Editor` e só liga o campo. `mouseDX`, `mouseDY` e `flyChanged` vão junto: são a entrada do voo. A classe não conhece a cena: a distância de desenho entra como parâmetro de `sceneCamera(drawDistance)`, e o foco vira `focusOn(ponto, raio)`. Quem calcula ponto e raio a partir do objeto (`worldMat`, `worldPos`) continua sendo o `Editor` | Teste novo da classe sozinha (órbita, voo, foco, 2D); autoteste igual; nenhum desses campos continua no `Editor` |
| 1b | Criação e cópia: `ObjectFactory`, em `object_factory.hpp/.cpp`. Não tem estado próprio; recebe a cena e o projeto | Duplicar, desfazer e apagar iguais; o autoteste cobre os três |
| 2 | `renderScene`, nas três partes do plano 01 (caminhos de GPU e CPU; BVH de ray tracing; preparo e recorte). As assinaturas de sombra saem aqui, numa classe `ShadowSignatures`, porque dependem do cache que esta função reinicia | `renderScene` até 150 linhas; imagens iguais nas três APIs; tempo do quadro dentro da variação de três medidas |
| 3 | O que sobrar, até o arquivo ficar abaixo de 1.200 linhas | Lei 13 cumprida; tempo de recompilar medido antes e depois |

Regra: mover texto para outro arquivo sem levar o estado junto não conta como divisão.

## 8. Não verificado

- Quem lê e quem escreve cada campo dos grupos do passo 1.
- Se o passo 1 precisa das imagens de referência.

## 9. Quem pode editar

**Passo 1a liberado ao Juiz (24/12/2026)**, com o código do lote 2 parado. Arquivos:

- `apps/editor/editor_state.hpp` (só a câmera), o novo `scene_camera.hpp` e o novo `tests/test_scene_camera.cpp`;
- só as linhas de chamada em: `editor_view_scene.cpp`, `console_commands.hpp`, `console_host_cmds.cpp`, `editor_menu_controller.hpp`, `assets_panel.hpp`, `view_overlays.hpp`, `main.cpp`, `selftest_play.cpp`, `selftest_project.cpp`, `selftest_render.cpp` e qualquer outro que use esses campos, menos os listados abaixo.

Fora do alcance, porque outros subagentes escrevem neles: `sprite_editor_panel.hpp`, `sprite_sheet_overlay.hpp`, `editor_play.cpp`, `physics2d_events.hpp`, `components.hpp` e `CMakeLists.txt` (a coordenação registra o teste).

## 10. Sentença e resposta

**Primeiro julgamento (24/12/2026): REPROVADO.** As assinaturas de sombra estavam no passo errado, faltava a lei 34 e duas leis foram citadas por engano. A coordenação conferiu no código; os três pontos procedem e o plano acima já foi corrigido.

- **Ordem aceita:** 1a (câmera, 13 campos e 6 funções), 1b (criação e cópia, mais de 90 chamadas em cerca de 25 arquivos) e 2.
- **Denúncia recusada:** o Juiz disse que o plano 01 está desatualizado porque `renderScene` começa na linha 2091. O plano fala do fim da função, que vai até perto da 3388.

**Segundo julgamento: REPROVADO** só no passo 1a, por duas lacunas: o destino de três campos e as dependências da cena. As duas foram fechadas no plano. O Juiz retirou a denúncia sobre o plano 01, mantendo que o intervalo escrito lá é impreciso.

**Terceiro julgamento: passo 1a APROVADO.** Não verificado pelo Juiz: a lista de chamadas em `main.cpp` e `editor_view_scene.cpp`, e se o foco mantém o comportamento do voo livre no código real. Os dois entram no teste da classe.

## Execução do passo 1a (24/12/2026)

Feita pelo Juiz. `editor_state.hpp`: 3.660 → 3.612 linhas; a câmera virou `SceneCamera` (`scene_camera.hpp`, 82 linhas), com 34 verificações em `tests/test_scene_camera.cpp`. 115 usos trocados, em 11 arquivos.

A coordenação leu o diff do `editor_state.hpp` e registrou o teste no CMake. O roteiro automático do Juiz apagaria 19 campos que não eram da câmera; a coordenação avisou antes e eles ficaram.

**Não verificado ainda:** build completo e autotestes (vão no build 32).

---

## 11. Plano do Passo 1b (`ObjectFactory`) + Redução de `scenes_spriteui.hpp` (< 1.200L)

**Data:** 26/12/2026 | **Autor:** Painter (Leon) | **Juiz:** Juiz-2 (`f914a5ba-d4c3-47ff-99ef-870ee5b0720b`) | **Base:** `990c90c`

### 11.1 Quick-Win Lei 13 — `apps/editor/scenes_spriteui.hpp` (1.215L -> ~1.161L)
- **Problema:** `apps/editor/scenes_spriteui.hpp` tem `1.215` linhas (15 linhas acima do teto de `1.200L` da Lei 13).
- **Extração SOLID:**
  - Criar `apps/editor/scenes_spriteui_style.hpp` (`<= 80L`, bem abaixo de `120L`), recebendo o bloco coeso de medidas e helpers de cor/estilo das linhas `61-114` de `scenes_spriteui.hpp`:
    - `struct Theme`
    - `using Colors = editor::file_panel_colors::Colors;` e `PaletteColors()`
    - `ClearTint()` e `Srgb(...)`
  - Em `apps/editor/scenes_spriteui.hpp`: incluir `"scenes_spriteui_style.hpp"` e remover as linhas `61-114`.
  - **Resultado esperado:** `scenes_spriteui.hpp` cai de `1.215L` para `~1.161L` (`< 1.200L`), **eliminando 1 monólito inteiro** da dívida conhecida da Lei 13 (de 13 casos para 12).
  - **Funções > 80L em `scenes_spriteui.hpp`:** `Frame` (112L), `handleClick` (82L), `addContent` (168L) — **intactas**.
  - **Teste:** `Editor.ScenesView` (`apps/editor/tests/test_scenes_view.cpp`) continua cobrindo `Theme`, `PaletteColors` e layout sem alteração de comportamento.

### 11.2 Passo 1b — `ObjectFactory` (`apps/editor/object_factory.hpp` / `apps/editor/object_factory.cpp`)
- **Problema:** `apps/editor/editor_state.hpp` tem `3.540L` (Lei 13), misturando estado global do editor com toda a fábrica de criação/cópia de entidades (`:1270-1447`).
- **Extração SOLID (sem estado próprio, funções `<= 80L`, zero mudança de comportamento):**
  - **Novos arquivos:**
    - `apps/editor/object_factory.hpp` (`<= 60L`): declara `struct ObjectFactory` (stateless, recebe `tool::Scene&`, `const Project&`, e `Editor&` apenas onde precisa de `collectSubtree`/`setParent`/`isEntityManager` em `duplicate`).
    - `apps/editor/object_factory.cpp` (`<= 160L`): implementa os métodos (todos `<= 30L <= 80L`):
      - `make(tool::Scene&, const char* name, bool withTransform)`
      - `makeMesh(...)`, `makeSprite(...)`, `makeCamera(...)`, `makeCamera2D(...)`, `makeCanvas(...)`, `makeGlobalLight(...)`, `makePointLight(...)`, `makeAudio(...)`
      - `attachScript(...)`, `cloneScript(...)`, `releaseScript(...)`
      - `duplicate(Editor&, tool::Entity e, bool shareScript)`
  - **Em `apps/editor/editor_state.hpp`:**
    - Inclui `"object_factory.hpp"`.
    - Os métodos `make*`, `attachScript`, `cloneScript`, `releaseScript`, `makeScriptUnique` e `duplicate` permanecem como **encaminhadores de 1 linha** para `ObjectFactory::...` (preservando 100% dos ~90 callers existentes sem risco de regressão).
    - **Redução esperada em `editor_state.hpp`:** de `3.540L` para `~3.435L` (`-105L`).
    - `renderScene` (`:2015`, 1.299L) — **não será tocada** (fica para o Passo 2).
  - **Em `apps/editor/CMakeLists.txt`:**
    - Registrar `object_factory.cpp` em `tool_editor_state` (`:8`) e o novo teste unitário `apps/editor/tests/test_object_factory.cpp` (`Editor.ObjectFactory`).
  - **Fora de escopo (proibido tocar):** `gpu_renderer.hpp`, `diligent_device.cpp`, `soft_renderer.hpp`.

### 11.3 Testes e Verificações Previstas
- `apps/editor/tests/test_object_factory.cpp` (`<= 80L`): testa `ObjectFactory::make`, `makeMesh`, `makeCamera` (criação automática do filho `Audio Listener` + tag `Principal`), `makeCamera2D`, `makeCanvas`, `makeGlobalLight`, `makePointLight`, `makeAudio`.
- Após `SENTENÇA: APROVADO`: rodar `python tools/leis/check_laws.py` e `python tools/leis/function_lines.py` em todos os arquivos criados/editados (sem builds e sem git de escrita).
- **NÃO VERIFICADO (regra do ciclo):** compilação e execução de `ctest` aguardam janela de build do Coordenador.
