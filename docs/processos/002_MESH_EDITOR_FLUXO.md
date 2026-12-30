# Processo 002 — Mesh Editor: tela e fluxo de trabalho

**Estado: autos em montagem; ainda não entregue ao Juiz.** Falta a conferência na tela (seção 5). Depende do [processo 001](../finalizados/001_MESH_EDITOR.md).

## 1. Pedido do João

"Eu pedi recursos bem estabelecidos e fluxo de trabalho decente, parece que não foi entregue corretamente." O plano 05, seção 2.1 (P3b), lista o que foi prometido.

## 2. Réu

`apps/editor/mesh_editor_panel.hpp` (1.165 linhas; o limite é 1.200, então código novo vai para outro arquivo), `apps/editor/editor_view_mesh.cpp`, `apps/editor/mesh_edit_session.hpp` e `apps/editor/mesh_poly_select.hpp`.

## 3. Provas (lidas no código em 23/12)

| # | Defeito | Onde |
|---|---|---|
| F1 | `kActHideSel`, `kActUnhideAll` e `kActIsolateSel` existem, mas nenhum código responde a eles | `mesh_editor_panel.hpp:81-83` |
| F2 | Select None responde, mas não tem botão nem atalho. O plano prometia `Alt+A` | `mesh_editor_panel.hpp:76` |
| F3 | Modificadores só agem ao clicar em Apply; não há prévia na malha | `mesh_edit_session.hpp`, `meshModifiersApply` |
| F4 | Desfazer Apply Transform devolve a malha, mas não o Transform do objeto | `editor_view_mesh.cpp`, `kActApplyTransform` |
| F5 | Arrasto modal lento em malha densa: cerca de 13 ms por quadro com 9 mil triângulos e 52 ms com 40 mil, medido fora do editor, só na CPU | `polyShowMesh` |
| F6 | Hoje, no modo Face, não se sabe pela tela onde estão os quads: sem contorno, a face só mostra um ponto no meio | a conferir na tela |

## 4. Leis em jogo

1 e 7 (pronto de verdade), 13 (tamanho), 39 (ação morta), 47 e 55 (testes), 74 (medir), 112 e 120 (interface), 136 (falha clara).

## 5. O que falta para entregar os autos

1. Conferir na tela, no Mesh Editor e em "editar malha na cena": Bevel e Loop Cut por arrasto e por valor digitado, cancelar com Esc, seleção depois de cada operação, F6 e qualquer defeito novo.
2. Decidir com o João se Hide/Isolate valem só para a edição (recomendação) ou também para a cena.
3. Escrever o plano por partes e os critérios de aceite.

## Conferência na tela em 23/12, à noite

Feita com capturas do próprio editor e um roteiro de cliques (`--script`), no cubo da cena `Main`, em Vulkan.

| O que foi feito | Resultado |
|---|---|
| Clicar no meio de uma face | **Errado.** Só valia a até 8 px do marcador central; no resto da face, nada acontecia. Corrigido: vale a face inteira, também em "editar malha na cena" (`mesh_face_pick.hpp`) |
| Barra lateral numa janela de 900 px | **Errado.** "Tris to Quads" e "Delete" ficavam fora da tela. Corrigido: os botões encolhem até caber (também no Sprite Editor) |
| Bevel e Subdivide na face de cima | Certo: a malha muda e a seleção acompanha |
| Extrude, Inset, Delete e Tris to Quads | Certo |
| Loop Cut em aresta, aplicado com Enter; desfazer; `Esc` no Extrude | Certo |
| Loop Cut no modo Face | Não corta, e a barra de status diz para escolher uma aresta. É o comportamento previsto |

**Não testado na tela:** valor digitado, salvar e malhas que não sejam um cubo. O teste da barra e o do clique na face passam; nenhum dos dois foi executado contra o código antigo. O clique na face foi visto falhar no editor antigo.
