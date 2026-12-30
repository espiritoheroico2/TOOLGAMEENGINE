# Editores de sprite: Aseprite, GameMaker, Construct 3

Data: 24/12/2026. Serve ao [plano 001](../../finalizados/painter/001_SPRITE_EDITOR.md). Resumo com palavras do Painter. Nenhum programa foi aberto: so paginas.

| Programa | O que faz | Fonte e como foi lida |
|---|---|---|
| Aseprite | Importa a folha por dialogo: deslocamento, tamanho do quadro, espacamento e ordem de leitura | [doc oficial](https://www.aseprite.org/docs/sprite-sheet/), lida |
| Aseprite | Animacao nomeada ("tag"): marca os quadros e cria pelo menu, botao direito ou F2 | [doc oficial](https://www.aseprite.org/docs/tags/), lida |
| GameMaker | Quadros numa linha do tempo, arrastar reordena, Ctrl+clique marca varios; origem por lista pronta ou clique; "Import Strip" corta a folha | [manual oficial](https://manual.gamemaker.io/monthly/en/The_Asset_Editors/Sprites.htm), lido |
| Construct 3 | "Import sprite strip" pelo botao direito na faixa de quadros: numero de celulas na horizontal e na vertical | so trechos de busca ([tutorial](https://construct.net/en/tutorials/slice-sprite-sheet-construct-2667), [forum](https://construct.net/en/forum/construct-3/how-do-i-8/properly-import-frames-strip-179378)); o manual respondeu 403 |

## Concluido

1. Os tres cortam informando numeros de uma vez. A ToolEngine so tem - e + (10 cliques de 1x1 a 8x4). Ideia futura: campo que se digita. Fora das 5 mudancas.
2. Os tres deixam a animacao junto dos quadros, embaixo. A ToolEngine ja faz (fila de quadros): manter.
3. Marcar quadros e criar animacao com eles (Aseprite, GameMaker) e o que o passo 3.1 entrega. Nao repetir.
4. Nao conferido em nenhum: o comportamento em janela estreita, contraste e teclado completo.
