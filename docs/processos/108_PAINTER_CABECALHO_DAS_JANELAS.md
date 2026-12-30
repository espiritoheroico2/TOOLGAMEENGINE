# Processo 108: cabeçalho das janelas e barras

- **Data:** 30/12/2026. **Situação:** código escrito e revisado; falta o Juiz.
- **Plano:** [Painter 011](../painter/011_CABECALHO_DAS_JANELAS_E_ACABAMENTO.md), escrito pelo Gemini no papel do Painter.
- **Pedido do João:** "o botão de help nas janelas ainda está torto".
- **Escopo deste processo:** etapas 1 a 4 do plano. As cinco ações das ondas 1 e 2 da trilogia ficam fora e pedem processo próprio.
- **Leis:** 13, 23, 34, 47, 74.

## Conferido por quem coordena

- O print de 30/12 mostra dois círculos desencontrados em Hierarchy, Scenes, Inspector e Settings, e nenhum círculo visível nos grupos com abas.
- Os dois desenhos existem em lugares diferentes: a moldura da SpriteUI e cada painel.

## Decisões de quem coordena

- Barra da Scene estreita: duas linhas (opção A). "?" nas abas: círculo neutro visível (opção A). O João pode mudar depois, pelo print.
- O resultado se prova na tela: print antes e depois, além dos testes do plano.

## Solução adotada (substitui a etapa 1 do plano)

O segundo disco nasce num lugar só: `BuildWindowFrameItems`, da biblioteca, que pinta um círculo sem o símbolo e na posição padrão (8), enquanto a janela pinta o dela em 18.

1. `WindowFrameMetrics` ganha `helpLeftInset` (padrão 8) e `paintHelpBubble` (padrão verdadeiro, preserva quem já usa a biblioteca).
2. Desenho, área de clique (`WindowFramePartAt`), título e `WindowChromeHost::HelpRect` passam a usar `helpLeftInset`. Uma fonte só.
3. O editor liga `helpLeftInset = 18` e `paintHelpBubble = false`. Sobrevive o disco da janela, que tem o destaque ao passar o mouse. As nove janelas não perdem código.
4. `window_help_icon.hpp` (já existe) ganha uma função que centra o "?" pela tinta do símbolo, usada por todas as janelas, `assets_spriteui.cpp` e `dock_host.hpp`. O tamanho passa a ser 22 em todas.
5. O contraste se corrige em `helpBubble`, no tema (`ThemePalette.hpp`), não em `window_palette.hpp`.
6. Fica a engrenagem de `scenes_spriteui.hpp:1019`, que usa a mesma função de círculo e não é ajuda.

**Testes que falham antes:** com as medidas do editor, `BuildWindowFrameItems` não pinta disco; `WindowFramePartAt` no centro do disco da janela (inset 18) devolve ajuda; contraste do disco sobre o cabeçalho de pelo menos 3:1 nos quatro temas. Inspector e Settings usam `framed_window.hpp`: conferir no print.

As etapas 2 a 4 do plano seguem como estão, estendendo `window_help_icon.hpp` em vez de criá-lo.

## Sentença

**REPROVADO em 30/12/2026 (Juiz, Haiku).** Motivos: lista de janelas incompleta (`assets_spriteui.cpp:771`), área de clique fora do plano, dois testes que já passavam (lei 47), contraste corrigido no arquivo errado e nenhuma escolha de qual disco fica. Quem coordena conferiu os pontos no código e concordou. A solução acima responde a eles; falta nova sentença depois do código.

## Código (30/12)

Programado pelo Gemini, etapas 1 a 4, e conferido no diff por quem coordena.

- **Corrigido na revisão:** a conta que decide se a barra da Scene vai para duas linhas esquecia os 26 px da alça de arraste. Numa faixa de 26 px de largura a barra ficaria cortada. O teste ganhou esse limite exato.
- A dica de navegação da Scene, que ficava no "?" pontilhado, passou para o "?" da janela.
- **Fora:** alinhamento vertical único dos títulos (resto da etapa 2).
