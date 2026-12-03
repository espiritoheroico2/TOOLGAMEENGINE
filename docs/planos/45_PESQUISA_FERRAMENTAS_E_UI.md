# 45 - Pesquisa: ferramentas de modelagem, pintura/sprite e interface

> **Atualizado:** as seções 1 e 2 (Mesh Editor e Sprite Editor) foram substituídas pelo plano 53 (100 recursos por editor, layout obrigatório e prompt de implementação). A seção 3 (interface) continua válida.

Pesquisa para os itens A3 (Sprite Editor) e B1 a B9 (Mesh Editor) do plano 43. Cada recurso tem prioridade:
**1.0** (entra na versão 1.0.0), **pós-1.0** (planejado), ou **depois** (fora do escopo atual).

Método e limitações:
- Busca web padrão (`WebSearch`). A skill `insane-search` foi enviada como texto, mas o engine dela não está
  instalado nesta máquina (não há pasta de plugin nem `setup.sh`), então não foi possível usá-la para abrir páginas bloqueadas.
- As imagens de referência não foram inspecionadas visualmente. Os links apontam para os manuais oficiais, que têm capturas
  de tela. Recursos sem fonte marcada vêm de conhecimento de ferramentas padrão, não de uma página consultada.

---

## 1. Modelagem 3D (30 recursos, base Blender)

| # | Recurso | Para que serve | Prioridade | Fonte |
|---|---|---|---|---|
| 1 | Modos vértice, aresta e face | Escolher o tipo de elemento editado | 1.0 (B2) | [Blender beginner guide](https://blog.cgcookie.com/posts/beginner-s-guide-to-3d-modeling-in-blender/) |
| 2 | Seleção por laço e por anel (Alt+clique) | Selecionar uma sequência de arestas de uma vez | 1.0 | [Aztech, Edit Mode basics](https://aztech3d.com/en/guides/blender-beginner-06-edit-mode/) |
| 3 | Extrude (E) | Criar volume a partir de vértices, arestas ou faces | 1.0 (B3) | [Varsity Tutors](https://www.varsitytutors.com/learner/subjects/blender/lessons/use-extrude-inset-bevel-loop-cut-and-knife-tools) |
| 4 | Inset (I) | Criar um anel de faces dentro de uma face | 1.0 (B3) | [Varsity Tutors](https://www.varsitytutors.com/learner/subjects/blender/lessons/use-extrude-inset-bevel-loop-cut-and-knife-tools) |
| 5 | Bevel (Ctrl+B) | Arredondar ou chanfrar arestas | 1.0 (B3) | [Varsity Tutors](https://www.varsitytutors.com/learner/subjects/blender/lessons/use-extrude-inset-bevel-loop-cut-and-knife-tools) |
| 6 | Loop cut com deslize (Ctrl+R) | Inserir uma aresta em anel e ajustar a posição antes de confirmar | 1.0 (B3, "loop cut") | [Varsity Tutors](https://www.varsitytutors.com/learner/subjects/blender/lessons/use-extrude-inset-bevel-loop-cut-and-knife-tools) |
| 7 | Faca (Knife, K) | Cortar a malha em linha livre | pós-1.0 (B3, "tesoura") | [Varsity Tutors](https://www.varsitytutors.com/learner/subjects/blender/lessons/use-extrude-inset-bevel-loop-cut-and-knife-tools) |
| 8 | Bridge | Ligar dois anéis de arestas ou faces, gerando um tubo | pós-1.0 | [Varsity Tutors](https://www.varsitytutors.com/learner/subjects/blender/lessons/use-extrude-inset-bevel-loop-cut-and-knife-tools) |
| 9 | Edge slide (GG) | Deslizar uma aresta ao longo da malha | 1.0 | [Blender beginner guide](https://blog.cgcookie.com/posts/beginner-s-guide-to-3d-modeling-in-blender/) |
| 10 | Vertex connect (J) | Ligar dois vértices selecionados com uma aresta | 1.0 | [Blender beginner guide](https://blog.cgcookie.com/posts/beginner-s-guide-to-3d-modeling-in-blender/) |
| 11 | Criar face (F) | Preencher um contorno de arestas com uma face | 1.0 | [Blender beginner guide](https://blog.cgcookie.com/posts/beginner-s-guide-to-3d-modeling-in-blender/) |
| 12 | Merge (M): no centro, colapsar, por distância | Juntar vértices selecionados | 1.0 | [Blender beginner guide](https://blog.cgcookie.com/posts/beginner-s-guide-to-3d-modeling-in-blender/) |
| 13 | Dissolve (X) | Remover um elemento mantendo a superfície | 1.0 | [Blender beginner guide](https://blog.cgcookie.com/posts/beginner-s-guide-to-3d-modeling-in-blender/) |
| 14 | Deletar por tipo (vértice, aresta, face) | Apagar sem deixar buracos indesejados | 1.0 | Padrão de ferramentas de modelagem |
| 15 | Duplicar e separar | Copiar partes da malha ou separar em objetos | 1.0 | Padrão de ferramentas de modelagem |
| 16 | Ocultar e isolar (H, Alt+H) | Trabalhar em uma parte sem o resto da malha | 1.0 | Padrão de ferramentas de modelagem |
| 17 | Undo e redo com histórico | Desfazer cada operação de modelagem | 1.0 (B6) | Requisito B6 do plano 43 |
| 18 | Gizmo de transformação com snap (grade, vértice, ângulo) | Mover, girar e escalar com precisão | 1.0 (B5) | Requisito B5 do plano 43 |
| 19 | Réguas e medidas de aresta | Ver distância e ângulo entre elementos | pós-1.0 (B5) | Requisito B5 do plano 43 |
| 20 | Modificador Mirror | Criar simetria a partir de metade da malha | 1.0 | [Blender modifiers](https://docs.blender.org/manual/en/3.6/modeling/modifiers/index.html) |
| 21 | Modificador Subdivision Surface | Suavizar a malha subdividindo faces (Catmull-Clark) | pós-1.0 | [Blender modifiers](https://docs.blender.org/manual/en/3.6/modeling/modifiers/index.html) |
| 22 | Modificador Solidify | Dar espessura a uma superfície plana | pós-1.0 | [Blender modifiers](https://docs.blender.org/manual/en/3.6/modeling/modifiers/index.html) |
| 23 | Modificador Array | Repetir a malha em linha, círculo ou curva | pós-1.0 | [Blender modifiers](https://docs.blender.org/manual/en/3.6/modeling/modifiers/index.html) |
| 24 | Modificador Boolean | Unir ou subtrair malhas | depois | [Blender modifiers](https://docs.blender.org/manual/en/3.6/modeling/modifiers/index.html) |
| 25 | Modificador Decimate | Reduzir o número de faces mantendo a forma | 1.0 (desempenho) | [Blender modifiers](https://docs.blender.org/manual/en/3.6/modeling/modifiers/index.html) |
| 26 | Marcar costuras (Mark Seam) | Indicar onde a malha é cortada para o UV | pós-1.0 | [UV unwrapping guide](https://geturna.com/en/guides/uv-unwrapping-blender) |
| 27 | UV automático (Smart UV Project) | Gerar UV por ângulo entre faces | pós-1.0 | [UV unwrapping guide](https://geturna.com/en/guides/uv-unwrapping-blender) |
| 28 | Fixar UV (pin) | Travar vértices do UV ao desdobrar | depois | [UV unwrapping guide](https://geturna.com/en/guides/uv-unwrapping-blender) |
| 29 | Limpeza da malha (remover duplicados, checar não-variedades) | Corrigir malhas importadas com problema | 1.0 | [MeshLab](https://www.meshlab.net/) (limpeza e reparo) |
| 30 | Importar e exportar OBJ e glTF (STL depois) | Trocar malhas com outras ferramentas | 1.0 (B7) | Checklist de ferramentas 2026 (busca web, sem página única) e requisito B7 |

Observações:
- Dos 30, 8 correspondem a pedidos explícitos seus (itens 1, 3, 4, 5, 6, 17, 18 e 30). Os demais são padrão.
- Ordem de modificadores: as fontes divergem sobre a ordem ideal (Mirror antes de Boolean, Subdivision por último,
  ou Subdivision antes de Boolean). Vale tratar como escolha de fluxo, não como regra.

---

## 2. Pintura, sprite e editor de imagem (30 recursos)

| # | Recurso | Para que serve | Prioridade | Fonte |
|---|---|---|---|---|
| 1 | Pincel com dureza, opacidade e espaçamento | Controlar a marca do traço | 1.0 | [Krita, basic concepts](https://docs.krita.org/en/user_manual/getting_started/basic_concepts.html) |
| 2 | Borracha como modo do pincel (tecla E) | Apagar sem trocar de ferramenta | 1.0 | [Krita, tools overview](https://www.virtualcuriosities.com/articles/1411/overview-of-drawing-tools-in-krita) |
| 3 | Carimbo de clonagem (clone stamp) | Copiar uma área para outra | pós-1.0 | [Krita, tools overview](https://www.virtualcuriosities.com/articles/1411/overview-of-drawing-tools-in-krita) |
| 4 | Dodge, burn e blur como pincéis | Clarear, escurecer e suavizar | pós-1.0 | [Krita, tools overview](https://www.virtualcuriosities.com/articles/1411/overview-of-drawing-tools-in-krita) |
| 5 | Seleção retangular, elíptica e laço | Limitar a área de pintura | 1.0 | [Krita, basic concepts](https://docs.krita.org/en/user_manual/getting_started/basic_concepts.html) |
| 6 | Varinha mágica por cor com tolerância | Selecionar regiões de mesma cor | pós-1.0 | Krita não tem; comum em Photoshop e Affinity |
| 7 | Transformar seleção (mover, escalar, girar) | Ajustar o conteúdo selecionado | 1.0 | [Krita, tools overview](https://www.virtualcuriosities.com/articles/1411/overview-of-drawing-tools-in-krita) |
| 8 | Warp e liquify | Deformar a imagem com pincel | depois | [Krita, tools overview](https://www.virtualcuriosities.com/articles/1411/overview-of-drawing-tools-in-krita) |
| 9 | Camadas com ordem, visibilidade e bloqueio | Organizar a imagem em partes | 1.0 | [Krita, basic concepts](https://docs.krita.org/en/user_manual/getting_started/basic_concepts.html) |
| 10 | Modos de mesclagem por camada (Multiply etc.) | Efeitos de sombra e luz | pós-1.0 | [Krita, blend modes](https://imagy.app/how-does-blending-work-in-krita/) |
| 11 | Grupos de camadas | Agrupar partes da imagem | pós-1.0 | [Krita, blend modes](https://imagy.app/how-does-blending-work-in-krita/) |
| 12 | Máscara de camada | Esconder partes sem apagar | depois | [Krita, blend modes](https://imagy.app/how-does-blending-work-in-krita/) |
| 13 | Balde de preenchimento com tolerância | Preencher área contínua de cor | 1.0 | Padrão de editores de imagem |
| 14 | Modo pixel perfect | Linhas sem pixels soltos | pós-1.0 | [Aseprite README](https://github.com/aseprite/aseprite) |
| 15 | Modo de padrão (tiled) | Pintar repetindo a imagem | depois | [Aseprite README](https://github.com/aseprite/aseprite) |
| 16 | Onion skin (quadros vizinhos) | Ver o quadro anterior e o seguinte ao animar | pós-1.0 | [Aseprite README](https://github.com/aseprite/aseprite) |
| 17 | Preview de animação em tempo real | Testar o clip sem sair do editor | pós-1.0 | [Aseprite README](https://github.com/aseprite/aseprite) |
| 18 | Linha do tempo de clips | Montar sequências de quadros | pós-1.0 (escopo 7, fatia 2) | [Aseprite README](https://github.com/aseprite/aseprite) |
| 19 | Paleta de cores e conta-gotas | Reutilizar e copiar cores | 1.0 | Padrão de editores de imagem |
| 20 | Fatiamento por grade (tamanho da célula e número de colunas e linhas) | Dividir folha de sprites | 1.0 (fatia já existe em parte) | [Unity Sprite Editor](https://docs.unity.com/en-us/engine/6000.3/manual/unity2d/sprite/sprite-editor-window-reference/reference) |
| 21 | Fatiamento automático por transparência | Achar sprites isolados sozinhos | 1.0 (já existe, botão Alpha) | [Unity, automatic slicing](https://docs.unity.cn/2021.3/Documentation/Manual/sprite-automatic-slicing.html) |
| 22 | Pivô com 9 posições e ponto livre | Definir o ponto de rotação e escala | 1.0 (A3) | [Unity, Sprite Editor](https://docs.unity3d.com/2019.3/Documentation/Manual/SpriteEditor.html) |
| 23 | 9-slice (bordas fixas) | Escalar painéis e botões sem deformar as bordas | pós-1.0 (A3) | [Unity, 9-slice](https://docs.unity.com/en-us/engine/6000.7/manual/unity2d/sprite/9-slice/set-sprite-9slicing) |
| 24 | Colisor gerado pelo contorno do alpha, com controle de precisão | Criar colisor 2D sem desenhar | pós-1.0 | [Unity, custom physics shape](https://docs.unity3d.com/2019.1/Documentation/Manual/CustomPhysicsShape.html) |
| 25 | Editor de contorno (Custom Outline) | Ajustar o colisor ou a malha à mão | pós-1.0 | [Unity, Sprite Editor](https://docs.unity3d.com/2019.3/Documentation/Manual/SpriteEditor.html) |
| 26 | Deslocamento e espaçamento da grade (offset, padding) | Ajustar a grade a folhas com margem | 1.0 | [Unity, grid slicing](https://docs.unity.cn/2021.1/Documentation/Manual/SpriteEditor.html) |
| 27 | Editor de tilemap e tileset | Montar fases com blocos repetidos | depois | [Aseprite README](https://github.com/aseprite/aseprite) |
| 28 | Recortar e redimensionar imagem | Ajustar o tamanho e a área da imagem | 1.0 | Padrão de editores de imagem |
| 29 | Ajustes de cor (brilho, contraste, matiz, saturação, níveis) | Corrigir a imagem sem sair do editor | pós-1.0 | Padrão de editores de imagem |
| 30 | Contorno automático (outline) e sombra | Destacar a silhueta do sprite | pós-1.0 | [Aseprite README](https://github.com/aseprite/aseprite) |

Observações:
- Itens 20 a 26 cobrem o pedido explícito de "recorte, divisão de sprite, alteração do pivot, editor de colisor".
- O item 21 já está parcialmente implementado (botão Alpha, escopo 7 fatia 1 do CHANGELOG).

---

## 3. Interface: ícones, botões com imagem e headers

Pedido: janelas bonitas com SpriteUI, muitos ícones no lugar de botões só com texto, sempre com header, e suporte a
imagem nos botões.

Referências encontradas:
- Conjuntos de ícones outline para fundo escuro (Lucide, Heroicons) e duotone (Phosphor) funcionam bem em tema escuro.
  Fonte: [allsvgicons, dark mode](https://allsvgicons.com/collections/dark-mode/).
- Ícones brancos que se recolorem pelo motor (tintáveis) permitem usar um único atlas para todos os temas.
  Fonte: [Dark Theme UI, Unity Asset Store](https://assetstore.unity.com/packages/2d/gui/dark-theme-ui-199010), com ícones de 128x128 e painéis em 9-slice.
- Paleta quente para tema escuro de editor (Catppuccin). Fonte: [allsvgicons, dark mode](https://allsvgicons.com/collections/dark-mode/).
- Não encontrei especificação de ícones das interfaces nativas de Unity, Godot ou Blender nesta busca.

Proposta para o SpriteUI (a validar no código antes de implementar):
1. Atlas de ícones tintáveis (branco com alfa), um arquivo por conjunto, com tamanho fixo de 16, 24 e 32 px.
2. Primitiva `IconButton` (ícone, tooltip e estado ativo) e `ImageButton` (imagem livre, com a mesma API).
3. Header padrão em todas as janelas: título, ícones de ação à direita e botão de fechar.
4. Painéis em 9-slice para bordas e fundos de janela.

Verificado no código: o SpriteUI (`third_party/SpriteUi/include/SpriteUi/Elements/Image.hpp`) já tem `Image` e `ImageButton`, com modos de ajuste (Stretch, Contain, Fill), nine-slice e cor de estado. Ou seja, botão com imagem não precisa de mudança na biblioteca; falta usar essas peças no editor.

Decisão pendente: de onde vêm os ícones. Opções: (a) um conjunto de código aberto como Lucide (checar a licença antes de copiar), ou (b) ícones desenhados por nós em um atlas próprio.

---

## 4. O que sai desta pesquisa para a 1.0

- Mesh Editor: itens 1, 3 a 6, 9 a 13, 17, 18, 20, 25, 29 e 30. Cobrem B2 e B3 do plano 43.
- Sprite Editor: itens 1, 5, 7, 9, 13, 19, 20, 21, 22, 26 e 28. Cobrem A3 na parte de grade, alfa e pivô.
- Interface: atlas tintável, `IconButton`, `ImageButton` e header padrão.
- Ficam para depois: os itens marcados como "depois" e os de "pós-1.0" que não são da fila de A3 ou B3.
