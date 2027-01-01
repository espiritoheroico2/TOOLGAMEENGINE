# Formas de desenhar

Caminhos relativos a `third_party/SpriteUi/include/SpriteUi/`. Confira a assinatura no arquivo antes de usar.

## ShapeList (`Rendering/ShapeList.hpp`)
Lista de formas na ordem de pintura: a última fica por cima. No editor existe a irmã `view_shapes.hpp`, com os mesmos nomes em minúscula inicial.

| Função | Para |
|---|---|
| `RectFilled(a, b, cor, raio)` | caixa cheia, cantos redondos |
| `RectFilledTop` | só os cantos de cima redondos (abas) |
| `Panel(a, b, raio, fundo, borda, espessura)` | caixa com borda |
| `Line(a, b, espessura, cor)` | linha |
| `Circle`, `CircleFilled` | anel e disco |
| `TriangleFilled` | seta, ponteiro |
| `Text`, `TextMiddle`, `TextAligned`, `TextWrapped` | texto solto, centrado na altura, alinhado, com quebra |
| `Image(a, b, caminho, tinta, ajustar)` | imagem do projeto |
| `PushClip`, `PopClip` | recorte (sempre em par) |
| `Append`, `FadeFrom` | juntar listas; apagar tudo desde um índice |

## Fila de botões (`Widgets/ButtonRow.hpp`)
```cpp
std::vector<ButtonSpec> row(2);
row[0].label = "Save"; row[0].icon = 0;
row[1].label = "Cancel"; row[1].newGroup = true;
for (const ButtonPlacement& p : LayoutButtonRow(bar, row, {}, measure)) { /* p.box, p.icon, p.text, p.key */ }
```
`ButtonRowMetrics::wrap` desce o que não cabe. `RowAlign` alinha no início, no meio ou no fim. `ButtonRowWidth` e `ButtonRowHeight` medem sem desenhar.

No editor:
```cpp
button_bar::Row row;
row.icon(id, tool_icons::Icon::Play, T("Play"), playing);
row.group().text(id2, T("Local (Q)"), local);     // "(Q)" vira tecla desenhada
```

## Estilos de controle (`Widgets/ControlSkin.hpp`)
`DrawControlSkin(lista, estilo, caixa, entrada)`. Estilos: Modern, Outline, Glass, Retro, Pixel, Neon, Glow, Binary, Cartoon, Metal, Flat. `SkinInput` leva a cor de base e o estado; a função devolve posição e cor do texto (`SkinText`).

## Retícula (`Elements/Reticle.hpp`)
`ReticleSet` guarda uma lista de miras: `Add`, `Remove`, `Current`. Cada `ReticleSpec` tem forma (13 padrões), medidas, cor, contorno, abertura ao mover e ao atirar. Um elemento no Canvas atende todas as armas; tela dividida usa um Canvas por câmera.

## Toque (`Elements/TouchControls.hpp`)
`DrawStick`, `DrawPad`, `DrawTouchButton`, com `TouchLook` para as cores. A leitura dos dedos fica em `Input/`.

## Peças prontas
- `Elements/`: Button, Checkbox, Dropdown, Graph, Image, Label, ListBox, MenuBar, Panel, RadioButton, Slider, Splitter, TabBar, TextField, Toggle.
- `Widgets/`: ColorPicker, DragDrop, Menu, Modal, Popup, ProgressBar, ScrollBar, Table, TextArea, Tooltip, TreeView, VirtualList, WindowFrame.
- `Layout/`: `GridLayout`, `LayoutTree` e padrões. Use para dividir a janela; não calcule colunas à mão.
- `Core/`: `ColorMix` (mistura de cor), `ColorContrast` (texto legível), `ThemePalette`.

## Efeitos
- **Brilho:** 3 a 5 caixas cada vez maiores e mais transparentes atrás da forma (`Pen::Halo`).
- **Relevo:** faixa clara em cima e escura embaixo, 1 px cada.
- **Pixel:** degraus de tamanho fixo no canto, sem raio.
- **Vidro:** fundo com transparência alta e uma linha clara em cima. Não há desfoque.
