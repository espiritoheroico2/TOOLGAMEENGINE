# Processo 109: seleção múltipla de objetos e arquivos

- **Data:** 30/12/2026. **Situação:** plano no Juiz. Nenhum código alterado.
- **Plano:** [Painter 012](../painter/012_SELECAO_MULTIPLA_HIERARCHY_CENA_E_ASSETS.md), escrito pelo Gemini no papel do Painter.
- **Pedido do João:** "não consigo selecionar varios objetos na hierarchy ou na cena, tipo arrastar e soltar".
- **Escopo:** quatro etapas, uma de cada vez, cada uma com build e teste.
- **Leis:** 13, 23, 34, 47, 74, 136.

## Conferido por quem coordena

- `Editor::selected` guarda um objeto só (`apps/editor/editor_state.hpp:166`); os arquivos, um item só (`apps/editor/assets_model.hpp:181`).
- O Mesh Editor já tem o retângulo pronto (`apps/editor/mesh_edit.hpp`, `boxSelectIds`).

## Correções ao plano

- O caminho certo da peça nova na biblioteca é `third_party/SpriteUi/include/SpriteUi/Widgets/`, não `third_party/SpriteUi/Widgets/`.
- O despacho dos pedidos não está em `main.cpp`: está em `editor_main_events.hpp`, `editor_main_frame.hpp` e `editor_main_panels.hpp`.

## Decisões de quem coordena

- Retângulo na cena pega pelo centro do objeto (opção A). Na Hierarchy, arrastar no vazio ou com Alt abre o retângulo (opção A).

## Condições para a etapa 1 (completam o plano)

1. O conjunto guarda a entidade inteira (índice e geração).
2. Escrever em `selected` por fora do conjunto deixa só aquele objeto, mesmo quando ele já era o principal. Para isso a escrita passa por uma função única; os pontos de escrita atuais são trocados, em vez de adivinhar depois pelo valor.
3. Apagar, duplicar, esconder, trancar e mudar de pai agem só no topo da seleção: pai e filho juntos não são copiados nem invertidos duas vezes.
4. Esconder e trancar calculam o valor uma vez e aplicam igual a todos.
5. Apagar pula trancados e o Entity Manager, e avisa quantos pulou (lei 136).
6. O lote inteiro é um passo de desfazer. Desfazer, Play e abrir cena restauram o conjunto: `undo.hpp`, `play_snapshot.hpp`, `editor_play_lifecycle.cpp` e `editor_scene_file.cpp` entram na etapa.
7. Arrastar leva a lista de objetos, não um só.
8. Retângulo e Alt ficam em arquivo novo. `HierarchyPanel::onDown` (121 linhas) é dividida antes.
9. Um teste para cada item de 1 a 7.

A etapa 1 é grande. Fica dividida em 1a (conjunto, clique com Ctrl e Shift, ações em lote, desfazer) e 1b (retângulo e arrastar em grupo).

## Sentença

**REPROVADO em 30/12/2026 (Juiz, Haiku), como plano.** Motivos: duplicação dobrada de pai e filho, esconder que reexibe o filho, trancados sem regra, desfazer e Play fora da lista e arraste de um objeto só. As condições acima respondem a eles; falta nova sentença depois do código.
