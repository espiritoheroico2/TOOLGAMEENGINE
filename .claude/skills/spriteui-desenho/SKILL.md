---
name: spriteui-desenho
description: Desenha interface com a SpriteUI, a biblioteca de UI da ToolEngine. Use sempre que o pedido envolver criar, mudar ou embelezar botões, ícones, barras, painéis, janelas, HUD, retícula, controles de toque, temas ou estilos (moderno, retrô, pixel, neon, glow, binário...), e também quando houver uma imagem, print ou referência visual para copiar em código, mesmo que o pedido não cite a SpriteUI.
---

# Desenhar com a SpriteUI

Toda interface da engine sai desta biblioteca (`third_party/SpriteUi`, namespace `ToolEngine::SpriteUi`). Peça que serve a mais de uma janela nasce nela; o editor só chama. Isso evita que cada janela invente a sua conta e fique torta de um jeito diferente.

## 1. Escolha a camada certa

Vá da mais pronta para a mais crua. Só desça se a de cima não resolve.

| Preciso de | Uso |
|---|---|
| Fila de botões | `Widgets/ButtonRow.hpp`; no editor, `button_bar.hpp` |
| Um botão numa caixa pronta | `PlaceInBox`; no editor, `button_canvas.hpp` |
| Botão ou controle com estilo | `DrawControlSkin` (`Widgets/ControlSkin.hpp`) |
| Ícone | `tool_icons.hpp` (`drawIcon`): vetorial, sem arquivo |
| Mira de jogo | `ReticleSet` e `DrawReticle` (`Elements/Reticle.hpp`) |
| Toque no celular | `DrawStick`, `DrawPad`, `DrawTouchButton` (`Elements/TouchControls.hpp`) |
| Lista, tabela, árvore, menu, aba, cor, dica | `Widgets/` e `Elements/` |
| Desenho livre | `ShapeList` (`Rendering/ShapeList.hpp`) |
| Moldura de imagem que estica | `NineSlice` |
| Movimento | `Animation/`; no editor, `ui_anim.hpp` |

A lista completa, com assinaturas e exemplos, está em `references/formas.md`. Leia antes de escrever uma forma nova.

## 2. Regras de aparência

- Grade de 4 px. Coisas iguais têm medidas iguais. Botão com 24 px de altura no editor; no toque, 48 px ou mais.
- Vão de 4 px dentro do grupo e 12 px entre grupos. Quem calcula é a `ButtonRow`.
- Texto e ícone no meio exato da caixa. Não some deslocamento à mão.
- Cor vem do tema (`theme_colors::Active()`), nunca fixa. Exceção: identidade, como os eixos do gizmo.
- Ligado não pode depender só da cor: use também o traço embaixo ou outra marca.
- Ação universal (tocar, pausar, mover, apagar) vira ícone. Botão só com ícone precisa de dica.
- Grupo de opções tem título curto.
- Texto novo passa por `T("...")` e entra em `assets/lang/pt-BR.json` e `es.json`. O português é mais longo: deixe a largura sair da medida do texto.

## 3. Copiar uma imagem

1. **Olhe a imagem** com a ferramenta Read e descreva as partes: fundo, caixas, texto, ícones, brilhos. Diga o que cada uma faz.
2. **Meça, não chute.** Os números saem do script:
   ```
   python -B .claude/skills/spriteui-desenho/scripts/imagem.py cores  ref.png
   python -B .claude/skills/spriteui-desenho/scripts/imagem.py caixas ref.png
   python -B .claude/skills/spriteui-desenho/scripts/imagem.py pixel  ref.png 120 40
   ```
   `caixas` dá posição, tamanho e cor de cada área lisa. Print com escala de 150% tem de ser dividido por 1,5.
3. **Traduza cada parte** para a camada mais alta da tabela da seção 1. Muitas referências são um `ControlSkin` com outras cores.
4. **Desenhe de trás para a frente:** brilho e sombra, fundo, borda, conteúdo, marca de ligado.
5. **Compare** o print do resultado com a referência, no mesmo tamanho:
   ```
   python -B .claude/skills/spriteui-desenho/scripts/imagem.py compara ref.png meu.png
   ```
   Corrija primeiro posição, depois tamanho, depois cor. Pare quando a diferença que resta é de suavização de borda.

Limites que você deve dizer ao usuário: a SpriteUI não desfoca o fundo nem desenha gradiente livre. Brilho é feito com camadas transparentes. Foto e ilustração entram como imagem, não como formas. Logotipo e arte de terceiros só com direito de uso.

## 4. Estilo novo

Um estilo é uma função em `ControlSkin.hpp`: recebe a caneta (`Pen`), desenha e devolve onde fica o texto. Acrescente o valor no `enum`, o nome na lista de nomes e a função na tabela. Os quatro estados (normal, mouse em cima, apertado, desligado) precisam ser diferentes entre si. O teste `tests/test_game_hud.cpp` percorre todos.

## 5. Antes de entregar

- Teste sem janela para a conta (largura, centro, quebra de linha), no estilo de `tests/test_button_row.cpp`.
- `python tools/editor/check_buttons.py`: função própria de botão num painel é recusada.
- `python tools/editor/check_translations.py`.
- Veja na tela, no tema claro e no escuro e com a escala em 150%. Se não viu, diga que não viu.
