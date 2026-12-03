# 53 - Plano de ferramentas: Mesh Editor e Sprite Editor (100 recursos cada)

Este plano substitui as seções 1 e 2 do plano 45 como lista de trabalho. O plano 45 continua valendo para a
pesquisa de interface (seção 3). Cada linha abaixo diz **o que o recurso faz**, **em que prioridade entra** e **de onde
veio a referência**.

- **1.0**: entra na versão 1.0.0.
- **pós-1.0**: planejado, sem data.
- **depois**: fora do escopo atual; fica registrado para não ser esquecido.
- **= 45.N**: já listado no plano 45 (item N da seção indicada). Conta como um dos 100, não como extra.

---

## 0. Layout obrigatório (vale para os dois editores)

Pedido do dono: as ferramentas de manipulação ficam à esquerda, as de configuração à direita, a barra superior tem
arquivo e gizmos, e a parte de baixo tem pintura e textura. O Sprite Editor segue o mesmo padrão, com as próprias
ferramentas.

```
+-----------------------------------------------------------------------------------+
| BARRA SUPERIOR: Arquivo (novo, abrir, salvar, importar, exportar)  Desfazer/Refazer|
|                 Gizmos (mover, girar, escalar; espaço local/global; snap)          |
+------+------------------------------------------------------------------+---------+
| ESQ. | VIEWPORT (área de trabalho)                                       | DIREITA |
| Manip| - vistas, grade, câmera, seleção                                  | Config  |
| ulaç.| - sprite/malha e pivô                                             | Propri- |
| ão   |                                                                   | edades, |
|      |                                                                   | modifi- |
|      |                                                                   | cadores,|
|      |                                                                   | UV,     |
|      |                                                                   | fatias  |
+------+------------------------------------------------------------------+---------+
| INFERIOR: Pintura e textura (pincéis, cores, camadas de textura, máscara)         |
+-----------------------------------------------------------------------------------+
```

Regras de posição:
1. **Esquerda: manipulação.** Só ferramentas que mudam a geometria ou a seleção (selecionar, mover, extrudar, cortar).
   Cada ferramenta tem um ícone; o atalho aparece no tooltip.
2. **Direita: configuração.** Campos numéricos, listas, abas (propriedades, modificadores, materiais, UV). Nada aqui
   altera a malha sozinho: só muda parâmetros da ferramenta ou da seleção.
3. **Topo: arquivo e gizmos.** Operações de arquivo (salvar, importar, exportar) e controles globais do gizmo (modo,
   espaço, snap). Undo e redo ficam aqui também.
4. **Embaixo: pintura e textura.** Pincéis e as operações que escrevem em cor, máscara ou textura. Abre como painel
   recolhível, para não tirar espaço da viewport quando não estiver em uso.
5. **Viewport: no centro.** Sem botões fixos sobre a cena. Informações (estatísticas, dicas) ficam no canto e podem
   ser desligadas.

Padrão visual: todos os painéis com header (título, ícones de ação, fechar), botões com ícone e tooltip (ver plano 45,
seção 3), e barras de rolagem da lib única `ui_scrollbar.hpp`.

---

## 1. Mesh Editor (100 recursos)

### 1.1 Seleção (8) - lado esquerdo

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 1 | Selecionar tudo, nada e inverter | Seleciona ou inverte todos os elementos da malha | 1.0 | [BL] Mesh > Select |
| 2 | Seleção por material | Seleciona as faces que usam um material | 1.0 | [BL] Select by Material |
| 3 | Selecionar elementos conectados | Expande a seleção pela malha conectada ao cursor | 1.0 | [BL] Select Linked |
| 4 | Selecionar similares | Seleciona faces de mesma normal, área ou ângulo | pós-1.0 | [BL] Select Similar |
| 5 | Crescer e encolher seleção | Adiciona ou tira os vizinhos da borda da seleção | 1.0 | [BL] Select More/Less |
| 6 | Selecionar contorno (borda aberta) | Seleciona só as arestas de borda de um buraco | pós-1.0 | [BL] Select Boundary Loop |
| 7 | Seleção por anel e laço | Alt+clique para anel, laço para contorno livre | 1.0 | = 45.2 |
| 8 | Ocultar e isolar seleção | Esconde a seleção (H) ou mostra só ela (Alt+H, isolar) | 1.0 | = 45.16 |

### 1.2 Transformação (8) - lado esquerdo

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 9 | Mover, girar e escalar com gizmo | Transformação pelos eixos, no espaço local ou global (topo) | 1.0 | [BL] Transform |
| 10 | Entrada numérica | Digita o valor exato do deslocamento, ângulo ou fator | 1.0 | [BL] Transform (N panel) |
| 11 | Pivô: mediana, cursor 3D, origens individuais | Escolhe o centro da transformação | 1.0 | [BL] Transform Pivot Point |
| 12 | Snap por grade, incremento e vértice | Trava o movimento em passos fixos ou em vértices | 1.0 | [BL] Snapping |
| 13 | Edição proporcional com queda | Move vizinhos junto, com influência que cai com a distância | pós-1.0 | [BL] Proportional Editing |
| 14 | Alinhar à normal | Gira a seleção para que o eixo Z siga a normal da face | pós-1.0 | [BL] Align to Normal |
| 15 | Achatar sobre um plano | Projeta os vértices num plano escolhido | pós-1.0 | [BL] Flatten |
| 16 | Espelhar a transformação por eixo | Ao mover um lado, o outro lado se move igual | 1.0 | = 45.20 (Mirror) |

### 1.3 Topologia (14) - lado esquerdo

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 17 | Extrudar região (E) | Cria volume a partir da seleção conectada | 1.0 | = 45.3 |
| 18 | Extrudar individual | Extrude cada face separada, na sua normal | pós-1.0 | [BL] Extrude Individual |
| 19 | Inset (I) | Cria anel interno de faces, com espessura e profundidade | 1.0 | = 45.4 |
| 20 | Bevel (Ctrl+B) com segmentos | Chanfro com número de segmentos e limite por ângulo | 1.0 | = 45.5 |
| 21 | Loop cut com deslize (Ctrl+R) | Insere anel de arestas e ajusta a posição antes de confirmar | 1.0 | = 45.6 |
| 22 | Faca (K) | Corta a malha em linha livre | pós-1.0 | = 45.7 |
| 23 | Bisseccionar | Corta a malha com um plano e cria arestas na linha | pós-1.0 | [BL] Bisect |
| 24 | Subdividir | Divide arestas e faces ao meio, com suavização opcional | 1.0 | [BL] Subdivide |
| 25 | Triangular e formar quads | Converte quads em triângulos, ou pares de triângulos em quads | pós-1.0 | [BL] Triangulate / Tris to Quads |
| 26 | Preencher buraco | Cria faces dentro de um contorno de arestas abertas | 1.0 | [BL] Fill Holes |
| 27 | Ponte (Bridge) | Liga dois anéis de arestas ou faces, gerando um tubo | pós-1.0 | = 45.8 |
| 28 | Girar em torno de eixo (Spin) | Gera malha de revolução a partir de um perfil | pós-1.0 | [BL] Spin |
| 29 | Parafuso (Screw) | Gera hélice a partir de um perfil com passo e voltas | depois | [BL] Screw |
| 30 | Deslizar aresta e vértice | Move a aresta ou vértice ao longo da malha, sem sair da superfície | 1.0 | = 45.9 |

### 1.4 Mescla e limpeza (9) - lado esquerdo

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 31 | Mesclar: no centro, no último, colapsar | Junta vértices selecionados em um ponto | 1.0 | = 45.12 |
| 32 | Remover duplicados por distância | Une vértices a menos de uma tolerância | 1.0 | [BL] Remove Doubles |
| 33 | Dissolver vértice, aresta e face | Remove o elemento e mantém a superfície | 1.0 | = 45.13 |
| 34 | Deletar por tipo | Apaga vértices, arestas, faces, ou só faces sem fechar buraco | 1.0 | = 45.14 |
| 35 | Recalcular normais | Faz as normais apontarem para fora (ou para dentro) de forma consistente | 1.0 | [BL] Recalculate Normals |
| 36 | Inverter normais | Inverte a direção das faces selecionadas | 1.0 | [BL] Flip Normals |
| 37 | Sombreamento liso e plano por face | Alterna a suavização das normais por face | 1.0 | [BL] Shade Smooth / Flat |
| 38 | Suavização automática por ângulo | Suaviza só arestas abaixo de um ângulo | pós-1.0 | [BL] Auto Smooth |
| 39 | Remover geometria solta | Apaga vértices e arestas sem face | 1.0 | [BL] Delete Loose |

### 1.5 Modificadores não destrutivos (12) - painel direito, aba Modificadores

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 40 | Mirror | Espelha metade da malha em um ou mais eixos | 1.0 | = 45.20 |
| 41 | Subdivision Surface | Suaviza a malha subdividindo as faces (Catmull-Clark) | pós-1.0 | = 45.21 |
| 42 | Solidify | Dá espessura a uma superfície aberta | pós-1.0 | = 45.22 |
| 43 | Array | Repete a malha em linha, com deslocamento e contagem | pós-1.0 | = 45.23 |
| 44 | Bevel (modificador) | Chanfro aplicado sem editar a malha, com limite de ângulo | depois | [BL] Bevel Modifier |
| 45 | Decimate | Reduz as faces mantendo a forma | 1.0 | = 45.25 |
| 46 | Weld | Une vértices próximos, como o Remove Doubles, sem alterar a malha | pós-1.0 | [BL] Weld Modifier |
| 47 | Triangulate | Converte tudo em triângulos (exportação para a engine) | 1.0 | [BL] Triangulate Modifier |
| 48 | Deformação simples (dobrar, torcer, afunilar) | Curva a malha em torno de um eixo | pós-1.0 | [BL] Simple Deform |
| 49 | Lattice | Deforma a malha com uma grade de controle | depois | [BL] Lattice Modifier |
| 50 | Displace por imagem | Desloca vértices pela cor de uma textura (altura) | depois | [BL] Displace Modifier |
| 51 | Shrinkwrap | Encaixa a malha na superfície de outra | depois | [BL] Shrinkwrap |

### 1.6 Medição e referência (6) - painel direito e viewport

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 52 | Régua entre dois pontos | Mostra a distância entre dois vértices | pós-1.0 | = 45.19 |
| 53 | Medir comprimento de aresta | Mostra o comprimento das arestas selecionadas | 1.0 | [BL] Edge Length |
| 54 | Medir ângulo | Mostra o ângulo entre duas arestas | pós-1.0 | [BL] Measure Angle |
| 55 | Área e volume da seleção | Mostra a área e o volume das faces selecionadas | pós-1.0 | [BL] Statistics overlay |
| 56 | Caixa delimitadora | Mostra a caixa em volta da seleção, com tamanho em metros | 1.0 | [BL] Dimensions |
| 57 | Imagem de referência por vista | Carrega imagem de fundo para modelar sobre ela (frente, lado, topo) | pós-1.0 | [BL] Background Images |

### 1.7 Vistas e câmera (6) - barra superior e viewport

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 58 | Vistas ortográficas (frente, lado, topo) | Alinha a câmera aos eixos para modelar com precisão | 1.0 | [BL] Viewpoint |
| 59 | Raio-X (x-ray) | Mostra arestas atrás da malha | 1.0 | [BL] X-Ray |
| 60 | Sobreposição de wireframe | Desenha arestas por cima do sombreado | 1.0 | [BL] Overlays |
| 61 | Vista local | Mostra só a seleção ou o objeto em foco | pós-1.0 | [BL] Local View |
| 62 | Enquadrar seleção | Centraliza a câmera na seleção (tecla de atalho) | 1.0 | [BL] Frame Selected |
| 63 | Marcadores de câmera | Salva posições de câmera e volta para elas | depois | [BL] Camera Bookmarks |

### 1.8 UV e desdobramento (12) - painel direito, aba UV

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 64 | Marcar costura | Indica onde a malha é cortada para o UV | pós-1.0 | = 45.26 |
| 65 | Limpar costura | Remove costuras marcadas da seleção | pós-1.0 | [BL] Clear Seam |
| 66 | Desdobrar por ângulo | Gera UV separando faces por ângulo entre elas | pós-1.0 | = 45.27 |
| 67 | Desdobrar com costura marcada | Gera UV respeitando as costuras | pós-1.0 | [BL] Unwrap |
| 68 | Projeção inteligente (Smart UV) | Gera UV automático sem costura manual | pós-1.0 | [BL] Smart UV Project |
| 69 | Empacotar ilhas | Organiza as ilhas UV dentro de 0 a 1 sem sobreposição | pós-1.0 | [BL] Pack Islands |
| 70 | Costurar vértices UV | Une vértices UV separados que estão juntos na malha | depois | [BL] Stitch |
| 71 | Fixar e soltar UV (pin) | Trava vértices UV ao desdobrar | depois | = 45.28 |
| 72 | Alinhar UV em eixo | Endireita ilhas ou arestas UV | depois | [BL] Align UVs |
| 73 | Normalizar UV | Ajusta a escala das ilhas para densidade de texel igual | pós-1.0 | [BL] Normalize Islands |
| 74 | Xadrez de checagem | Textura de teste para ver distorção do UV | 1.0 | [BL] UV Checker |
| 75 | Densidade de texel | Mostra o tamanho de texel por face em pixels por metro | pós-1.0 | [BL] Texel Density |
| 76 | Editor UV com seleção e transformação | Mover, girar, escalar vértices UV no painel direito | 1.0 | [BL] UV Editor |

### 1.9 Materiais (6) - painel direito, aba Materiais

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 77 | Lista de slots de material | Cada slot aponta para um material do projeto | 1.0 | [BL] Material Slots |
| 78 | Atribuir material à seleção | Põe o slot escolhido nas faces selecionadas | 1.0 | [BL] Assign |
| 79 | Selecionar por slot | Seleciona as faces de um slot | 1.0 | [BL] Select |
| 80 | Pré-visualização de cor do material | Mostra a cor base do material na viewport | 1.0 | [BL] Viewport Display |
| 81 | Reordenar slots | Muda a ordem dos slots (afeta o índice salvo) | pós-1.0 | [BL] Material Slots |
| 82 | Ligação com o material da engine | Abre o material do projeto (PBR, Light Prism) a partir do slot | 1.0 | Requisito do plano 43 (B-materiais) |

### 1.10 Pintura e textura (10) - painel inferior

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 83 | Pintura de cor por vértice | Pinta cor direto nos vértices, com pincel e intensidade | pós-1.0 | [BL] Vertex Paint |
| 84 | Pintura de peso (weight paint) | Define a influência de ossos, para animação futura | depois | [BL] Weight Paint |
| 85 | Pintura de textura com pincel | Pinta na textura UV, com camada e pressão | pós-1.0 | [SP] Texture Painting |
| 86 | Máscara de pintura | Limita a pintura a uma área, sem apagar | pós-1.0 | [SP] Masks |
| 87 | Preencher com cor ou gradiente | Preenche a textura ou a seleção com cor ou gradiente | pós-1.0 | [SP] Fill Layer |
| 88 | Suavizar e borrar textura | Pincel que mistura cores vizinhas | pós-1.0 | [KR] Smudge brush |
| 89 | Clonar dentro da malha | Copia um trecho da textura para outro | depois | [KR] Clone brush |
| 90 | Projeção de textura pela vista | Projeta a imagem da câmera na malha | depois | [SP] Projection |
| 91 | Camadas de textura com ordem e opacidade | Empilha pinturas, com opacidade e modo de mistura | pós-1.0 | [KR] Layers |
| 92 | Pré-visualização de textura no viewport | Mostra a textura pintada no objeto em tempo real | 1.0 | [SP] Viewport |

### 1.11 Importação e exportação (5) - barra superior, Arquivo

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 93 | Importar e exportar OBJ | Troca malhas com outras ferramentas | 1.0 | = 45.30 |
| 94 | Importar e exportar glTF | Formato padrão da engine para cenas e modelos | 1.0 | = 45.30 |
| 95 | Exportar só a seleção | Salva apenas as faces selecionadas | pós-1.0 | [BL] Selected Only |
| 96 | Exportar com transformação aplicada | Salva a malha já com escala e rotação aplicadas | 1.0 | [BL] Apply Transform |
| 97 | Importar STL e PLY | Formatos de impressão e de nuvem de pontos | depois | [ML] Supported formats |

### 1.12 Diagnóstico (3) - painel direito, aba Estatísticas

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 98 | Contagem de vértices, arestas e faces | Mostra a contagem total e a da seleção | 1.0 | [BL] Statistics |
| 99 | Avisos de malha (não-variedade, faces degeneradas, n-gons) | Marca problemas que quebram exportação ou sombreamento | 1.0 | [ML] Cleaning filters |
| 100 | Geração de LOD (níveis de detalhe) | Cria versões mais leves para longe da câmera | pós-1.0 | [ML] Simplification |

---

## 2. Sprite Editor (100 recursos)

O Sprite Editor usa o mesmo layout (topo: arquivo e gizmos; esquerda: manipulação; direita: configuração; embaixo:
pintura). As ferramentas são de imagem 2D, não de malha.

### 2.1 Seleção (8) - lado esquerdo

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 1 | Selecionar sprite na folha | Clique seleciona um recorte; a seleção aparece na lista | 1.0 | [UN] Sprite Editor |
| 2 | Seleção múltipla (Shift e Ctrl) | Seleciona vários recortes para mover ou apagar juntos | 1.0 | [UN] Sprite Editor |
| 3 | Selecionar por região de alfa | Seleciona todos os recortes dentro de um retângulo | 1.0 | [UN] Sprite Editor |
| 4 | Selecionar todos os recortes | Seleciona todos de uma vez | 1.0 | [UN] Sprite Editor |
| 5 | Inverter seleção | Troca o que está e o que não está selecionado | pós-1.0 | [UN] Sprite Editor |
| 6 | Mover grupo de recortes | Desloca vários recortes ao mesmo tempo | 1.0 | [UN] Sprite Editor |
| 7 | Travar recorte | Impede edição acidental de um recorte | pós-1.0 | [UN] Sprite Editor |
| 8 | Ocultar recorte | Esconde um recorte da lista sem apagá-lo | pós-1.0 | [UN] Sprite Editor |

### 2.2 Fatiamento (12) - lado esquerdo (ferramentas) e direito (parâmetros)

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 9 | Fatiar por grade | Divide a folha em células de tamanho fixo | 1.0 | = 45.20 (Unity: Grid by Cell Size) |
| 10 | Fatiar por número de colunas e linhas | Divide a folha em N colunas e M linhas | 1.0 | [UN] Grid by Cell Count |
| 11 | Desvio e espaçamento da grade | Ajusta início (offset) e espaço entre células (padding) | 1.0 | = 45.26 |
| 12 | Fatiar por transparência | Acha recortes isolados pelo alfa | 1.0 | = 45.21 (botão Alpha) |
| 13 | Fatiar por componentes conectados | Separa partes da imagem que se tocam por pixels opacos | pós-1.0 | [UN] Automatic slicing |
| 14 | Retângulo manual | Desenha um recorte com o mouse | 1.0 | [UN] Sprite Editor |
| 15 | Dividir recorte | Corta um recorte em dois ao meio ou por linha | pós-1.0 | [UN] Sprite Editor |
| 16 | Mesclar recortes | Une dois recortes em um retângulo | pós-1.0 | [UN] Sprite Editor |
| 17 | Duplicar recorte | Copia um recorte com o mesmo tamanho | 1.0 | [UN] Sprite Editor |
| 18 | Encaixar no pixel | Arredonda as bordas para o pixel inteiro | 1.0 | [AS] Snap |
| 19 | Aparar borda transparente | Diminui o recorte até achar o primeiro pixel opaco | pós-1.0 | [TP] Trim |
| 20 | Nomear e numerar recortes | Dá nomes por padrão (ex.: walk_01) e renomeia em lote | 1.0 | [UN] Sprite Editor |

### 2.3 Pivô (8) - parâmetros à direita

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 21 | Pivô em 9 posições | Centro, cantos e bordas do recorte | 1.0 | = 45.22 |
| 22 | Pivô livre por clique | Define o ponto de rotação em qualquer lugar | 1.0 | [UN] Custom Pivot |
| 23 | Pivô encaixado no pixel | Arredonda o pivô para um pixel inteiro | 1.0 | [AS] Snap |
| 24 | Pivô por quadro | Cada quadro de animação tem o seu pivô | pós-1.0 | [UN] Sprite Editor |
| 25 | Copiar pivô para todos | Aplica o mesmo pivô a todos os recortes da seleção | 1.0 | [UN] Sprite Editor |
| 26 | Pivô em pixels ou normalizado | Mostra a posição em pixels ou em 0 a 1 | 1.0 | [UN] Pivot |
| 27 | Mostrar o pivô na folha | Desenha a cruz do pivô sobre o recorte | 1.0 | [UN] Sprite Editor |
| 28 | Âncora para UI | Pivô com âncora de canto para interface | pós-1.0 | [GD] Anchors |

### 2.4 Malha e colisão 2D (11) - direita (aba Colisor) e esquerda (vértices)

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 29 | Colisor por contorno do alfa | Gera polígono a partir da silhueta do recorte | pós-1.0 | = 45.24 |
| 30 | Tolerância do contorno | Controla o quanto o polígono segue a borda | pós-1.0 | [UN] Custom Physics Shape |
| 31 | Editar vértices do polígono | Move, adiciona e apaga vértices do colisor | pós-1.0 | = 45.25 |
| 32 | Simplificar polígono | Reduz vértices por Douglas-Peucker, mantendo a forma | pós-1.0 | algoritmo clássico (Douglas-Peucker) |
| 33 | Casco convexo | Gera o polígono convexo mais simples | pós-1.0 | [GD] Convex Polygon Shape |
| 34 | Colisor em caixa ou círculo | Ajusta uma forma simples ao recorte | 1.0 | [UN] Physics 2D |
| 35 | Vários colisores por sprite | Monta a forma com mais de uma parte | pós-1.0 | [UN] Physics 2D |
| 36 | Deslocamento do colisor | Move o colisor sem mover o sprite | 1.0 | [UN] Physics 2D |
| 37 | Malha justa (tight mesh) | Gera malha 2D cobrindo só o pixel opaco, com menos fragmentos | pós-1.0 | [UN] Sprite Mesh Type |
| 38 | Pré-visualização da forma física | Desenha o colisor sobre o sprite em tempo real | 1.0 | [UN] Physics 2D |
| 39 | Exportar colisor no formato da engine | Salva a forma no JSON do sprite | 1.0 | requisito do plano 43 (A3) |
| 40 | Validar colisor | Avisa polígono com lado zero, lado cruzado ou vértice duplicado | pós-1.0 | [UN] Physics 2D |

### 2.5 9-slice (8) - direita

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 41 | Editor de bordas 9-slice | Arrasta as quatro linhas para definir as bordas fixas | pós-1.0 | = 45.23 |
| 42 | Pré-visualização em tamanhos diferentes | Mostra o sprite esticado com as bordas preservadas | pós-1.0 | [UN] 9-Slice |
| 43 | Modo esticar ou repetir por região | Cada borda pode esticar ou repetir a textura | pós-1.0 | [UN] 9-Slice Tiling |
| 44 | Tamanho mínimo | Avisa quando as bordas somadas passam do tamanho do recorte | pós-1.0 | [UN] 9-Slice |
| 45 | Guias de borda | Linhas guia que ajudam a alinhar as bordas | pós-1.0 | [UN] 9-Slice |
| 46 | Repetir só o centro | Mantém bordas e repete o miolo | pós-1.0 | [UN] 9-Slice Tiling |
| 47 | Bordas por recorte | Cada sprite guarda as próprias bordas | pós-1.0 | [UN] 9-Slice |
| 48 | Exportar bordas no JSON | Salva as bordas para a engine usar na UI | pós-1.0 | requisito do plano 45, seção 3 |

### 2.6 Animação (12) - inferior (linha do tempo) e direita (propriedades do clipe)

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 49 | Linha do tempo de quadros | Ordena os recortes como quadros de um clipe | pós-1.0 | = 45.18 |
| 50 | Criar clipe a partir de recortes | Agrupa os recortes selecionados num clipe | pós-1.0 | [AS] Timeline |
| 51 | Duração por quadro | Cada quadro tem tempo próprio, em milissegundos | pós-1.0 | [AS] Frame duration |
| 52 | Modo de repetição | Loop, uma vez, ida e volta (ping-pong) | pós-1.0 | [AS] Animation Direction |
| 53 | Pré-visualização em tempo real | Toca o clipe dentro do editor | pós-1.0 | = 45.17 |
| 54 | Papel de cebola (onion skin) | Mostra quadros vizinhos esmaecidos | pós-1.0 | = 45.16 (plano 45, seção 2) |
| 55 | Tags de animação | Marca faixas do clipe (idle, walk, attack) | pós-1.0 | [AS] Tags |
| 56 | Reordenar quadros | Arrasta um quadro para outra posição | pós-1.0 | [AS] Timeline |
| 57 | Copiar e colar quadros | Duplica quadros entre clipes | pós-1.0 | [AS] Timeline |
| 58 | Quadro-chave de pivô e posição | Muda o pivô ou o deslocamento em instantes da animação | depois | [AS] Keyframes |
| 59 | Exportar clipe em JSON | Salva os quadros, tempos e tags para a engine | pós-1.0 | requisito do plano 43 (A3) |
| 60 | Importar sequência de imagens | Cria clipe a partir de PNG numerados | pós-1.0 | [AS] Import |

### 2.7 Paleta e cor (6) - inferior e direita

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 61 | Seletor de cor com alfa | Escolhe cor com canal de transparência (pedido do dono) | 1.0 | [PS] Color Picker |
| 62 | Paleta da imagem | Lista as cores usadas na imagem | pós-1.0 | [AS] Palette |
| 63 | Salvar e carregar paleta | Guarda a paleta em arquivo | pós-1.0 | [AS] Palette |
| 64 | Conta-gotas | Copia a cor de um pixel da imagem | 1.0 | = 45.19 |
| 65 | Trocar matiz da seleção | Gira o matiz dos pixels selecionados | pós-1.0 | [PS] Hue/Saturation |
| 66 | Substituir cor | Troca uma cor por outra em toda a imagem | pós-1.0 | [AS] Replace Color |

### 2.8 Pintura (10) - inferior

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 67 | Lápis de pixel | Pinta um pixel por vez, sem antialias | 1.0 | [AS] Pencil |
| 68 | Pincel com tamanho e forma | Pincel redondo ou quadrado, com tamanho ajustável | 1.0 | = 45.1 |
| 69 | Borracha | Apaga para transparente | 1.0 | = 45.2 |
| 70 | Balde com tolerância | Preenche área de mesma cor | 1.0 | = 45.13 |
| 71 | Linha, retângulo e elipse | Desenha formas de contorno ou preenchidas | pós-1.0 | [AS] Shapes |
| 72 | Dithering | Preenche com padrão de pontos para dar tom | pós-1.0 | [AS] Dithering |
| 73 | Pintura limitada à seleção | Pinta só dentro de uma área selecionada | pós-1.0 | = 45.5 |
| 74 | Espelhamento de pintura | Pinta igual nos dois lados de um eixo | pós-1.0 | [AS] Symmetry |
| 75 | Modo pixel perfect | Evita pixels soltos em linhas diagonais | pós-1.0 | = 45.14 |
| 76 | Sombreamento por clique | Clareia ou escurece pixels existentes | pós-1.0 | = 45.4 |

### 2.9 Camadas (6) - direita (lista de camadas) e inferior

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 77 | Camadas com ordem e visibilidade | Empilha partes da imagem | 1.0 | = 45.9 |
| 78 | Opacidade por camada | Deixa a camada transparente em porcentagem | 1.0 | [KR] Layers |
| 79 | Modo de mistura por camada | Multiply, screen e outros modos | pós-1.0 | = 45.10 |
| 80 | Bloquear alfa da camada | Pinta só onde já há pixel opaco | pós-1.0 | [PS] Lock Transparent Pixels |
| 81 | Mesclar camadas | Junta duas camadas em uma | 1.0 | [KR] Merge |
| 82 | Achatar imagem | Junta todas as camadas em uma | 1.0 | [KR] Flatten |

### 2.10 Ajustes de imagem (6) - direita

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 83 | Recortar imagem | Diminui a área da folha, ajustando os recortes | 1.0 | = 45.28 |
| 84 | Redimensionar com vizinho mais próximo | Escala sem suavizar, mantendo pixel art | 1.0 | [AS] Resize |
| 85 | Brilho e contraste | Ajuste simples de tom | pós-1.0 | = 45.29 |
| 86 | Matiz e saturação | Ajuste de cor da imagem toda | pós-1.0 | = 45.29 |
| 87 | Inverter cores | Inverte as cores da imagem ou da seleção | pós-1.0 | [AS] Invert |
| 88 | Contorno automático | Desenha borda ao redor da silhueta | pós-1.0 | = 45.30 |

### 2.11 Atlas (5) - barra superior (Exportar) e direita

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 89 | Empacotar sprites em atlas | Junta vários recortes numa única textura | pós-1.0 | [TP] Packing |
| 90 | Espaçamento e margem do atlas | Evita sangramento entre sprites | pós-1.0 | [TP] Padding |
| 91 | Potência de dois | Força a textura a ter tamanho 2^n | pós-1.0 | [TP] Power of 2 |
| 92 | Girar recorte no atlas | Gira o sprite dentro do atlas para caber melhor | depois | [TP] Allow Rotation |
| 93 | Mapa do atlas em JSON | Salva a posição de cada recorte no atlas | pós-1.0 | [TP] Data format |

### 2.12 Importação e exportação (4) - barra superior, Arquivo

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 94 | Importar PNG | Abre imagem para fatiar | 1.0 | [AS] Import |
| 95 | Exportar folha em PNG | Salva a folha com os recortes | 1.0 | [AS] Export |
| 96 | Exportar cada sprite como PNG | Salva um arquivo por recorte | pós-1.0 | [AS] Export sprites |
| 97 | Exportar dados do sprite para a engine | Salva recortes, pivôs e colisores no JSON | 1.0 | requisito do plano 43 (A3) |

### 2.13 Validação (3) - direita, aba Avisos

| # | Recurso | O que faz | Prioridade | Fonte |
|---|---|---|---|---|
| 98 | Aviso de recortes sobrepostos | Marca dois recortes que se cruzam | 1.0 | [UN] Sprite Editor |
| 99 | Aviso de recorte vazio | Marca recorte sem nenhum pixel opaco | 1.0 | [TP] Trim |
| 100 | Aviso de tamanho de textura | Avisa quando a folha passa de 4096 px (limite comum de GPU) | pós-1.0 | [GD] Import limits |

---

## 3. Mapa de entrega (1.0 x pós-1.0 x depois)

| Editor | 1.0 | pós-1.0 | depois | Total |
|---|---|---|---|---|
| Mesh Editor | 48 | 39 | 13 | 100 |
| Sprite Editor | 40 | 58 | 2 | 100 |

Contagem feita sobre as tabelas deste documento. Se uma prioridade mudar, atualize esta tabela.

---

## 4. Prompt para quem vai implementar

> Você vai implementar as ferramentas do Mesh Editor (seção 1 do plano 53) e do Sprite Editor (seção 2). Siga esta ordem:
>
> 1. **Casca de layout.** Monte o layout da seção 0 (topo, esquerda, direita, inferior) com SpriteUI e o header
>    padrão. Não implemente ferramentas antes da casca estar pronta e testada.
> 2. **Registro de ferramentas por dados.** Crie uma única lista de ferramentas com: id, lado (esquerda, direita,
>    topo, inferior), grupo, ícone, atalho, ação e tipo (manipulação, configuração, pintura). Menu, atalhos e painéis
>    leem essa lista. Não duplique a lista em cada painel.
> 3. **Uma ferramenta por vez, com undo.** Cada operação que muda a malha ou a imagem entra no histórico de undo
>    (Ctrl+Z e Ctrl+Y) antes de ser considerada pronta.
> 4. **Ordem de entrega.** Primeiro os itens 1.0 do Sprite Editor (fatiamento, pivô, cor com alfa, pintura de pixel),
>    depois os 1.0 do Mesh Editor (topologia, seleção, materiais). Os pós-1.0 entram depois da versão 1.0.
> 5. **Testes.** Cada ferramenta ganha um teste no `apps/editor/selftest.hpp` com o mesmo estilo dos testes do
>    Narrative Controller: uma operação, uma verificação do resultado e uma verificação do undo.
> 6. **Código comentado.** Todo código novo tem comentário em português. Comentários dizem o porquê, não repetem o
>    código.
> 7. **Não faça commit nem push** sem pedido explícito do dono. Não mexa em `Projeto Final/Scenes/Main.scene.json`.
> 8. **Relatório por entrega.** Ao fim de cada bloco, diga quais itens ficaram prontos, quais foram adiados e por quê.

---

## 5. Fontes

Os links abaixo são os índices oficiais das documentações citadas. Para cada recurso, a sigla na coluna "Fonte" aponta
para um destes índices. Os itens marcados "algoritmo clássico" ou "requisito do plano 43" não têm página de manual.

- [BL] Blender Manual: https://docs.blender.org/manual/en/latest/
- [KR] Krita Manual: https://docs.krita.org/en/user_manual/
- [AS] Aseprite Documentation: https://www.aseprite.org/docs/
- [UN] Unity Manual (2D, Sprite Editor e Physics 2D): https://docs.unity3d.com/Manual/
- [GD] Godot Documentation: https://docs.godotengine.org/en/stable/
- [ML] MeshLab: https://www.meshlab.net/
- [PS] Adobe Photoshop Help: https://helpx.adobe.com/photoshop/
- [SP] Adobe Substance 3D Painter Help: https://helpx.adobe.com/substance-3d-painter/
- [TP] TexturePacker Documentation: https://www.codeandweb.com/texturepacker/documentation

Limitação: os índices foram listados, não cada página foi aberta item por item nesta versão. Antes de implementar um
recurso, confirme a página específica no índice indicado.

---

## 6. Refinamento Arquitetural, Rotas de Utilização e Escopos Atômicos (System-auto-Builder)

Esta seção traduz as 88 entregas `1.0` (40 do Sprite Editor + 48 do Mesh Editor) em arquitetura executável em 3 camadas,
com rotas de utilização, critérios de fechamento e escopos atômicos (3–5 arquivos por escopo), preservando 100% das
regras das seções 0 a 4.

### 6.1 Arquitetura em 3 Camadas (Reuso Primeiro)

1. **Camada 1 — Fundação Compartilhada (`tool_editor_shell.hpp` + `tool_icons.hpp` + `ui_scrollbar.hpp`)**
   - `ShellLayout`: calcula as 5 regiões da Seção 0 (`top`, `left`, `viewport`, `right`, `bottom` recolhível) em geometria pura sem SDL.
   - `ToolSpec` + `ToolRegistry`: lista única por editor (`id`, `side`, `group`, `label`, `icon`, `shortcut`, `kind`, `implemented`) lida por barra, painel lateral, painel inferior, tooltips e roteamento de atalhos.
   - `UndoStack<T>`: pilha genérica de Undo/Redo (`Ctrl+Z` / `Ctrl+Y`, teto 64 passos) usada por pintura, camadas, fatiamento, pivô, colisores e operações de malha.
2. **Camada 2 — Núcleos Puros Testáveis (sem SDL, sem UI)**
   - `apps/editor/sprite_slicing.hpp`: documento da folha (`SpriteSlice`, `Collider2D`, `SpriteSheetDoc`), fatiamento (grade, cols/rows, offset/padding, alfa, retângulo manual), seleção múltipla/região, pivô 9-posições/snap/px-norm, colisor caixa/círculo + offset, validações (sobreposição, vazio) e exportação JSON.
   - `apps/editor/sprite_paint.hpp`: camadas com visibilidade/opacidade/mesclar/achatar, lápis 1 px, pincel quadrado/redondo, borracha, balde com tolerância, conta-gotas, seletor de cor RGBA com alfa, recorte (crop), redimensionamento vizinho mais próximo, PNG e Undo/Redo por traço/operação.
   - `apps/editor/mesh_edit.hpp`: seleção (`all/none/invert/linked/more/less/loop/material/hide/isolate`), transformação (`translate/rotate/scale/pivot/snap/mirror`), topologia (`extrude/inset/bevel/loopCut/subdivide/fillHoles/slideVertex`), limpeza (`merge/removeDoubles/dissolve/deleteByType/recalcNormals/flipNormals/shadeSmoothFlat/deleteLoose`), modificadores não destrutivos (`Mirror`, `Decimate` via `tool::render::SimplifyMesh`, `Triangulate`), medição (comprimento, AABB), UV (`checker`, `transformUvs`), materiais (slots + `faceMaterial`), diagnóstico (estatísticas + não-variedade/degeneradas/soltos) e IO (`OBJ` ler/gravar + `glTF 2.0` exportar + aplicar transformação).
3. **Camada 3 — Painéis SpriteUI Sem Estado Persistente + Integração no Editor**
   - `apps/editor/sprite_editor_panel.hpp` e `apps/editor/mesh_editor_panel.hpp` consomem `ShellLayout`, `ToolRegistry` e `ui_scrollbar.hpp`, expondo apenas `Values -> Requests` para `apps/editor/main.cpp` / `apps/editor/editor_state.hpp`.

### 6.2 Decisões Arquiteturais
- **Malha 1.0 em `tool::Mesh` triangulada:** evita duplicar estrutura de dados e mantém compatibilidade direta com `EntityManager` e `SimplifyMesh`. Estruturas half-edge/BMesh ficam reservadas para `pós-1.0` (Catmull-Clark, Knife livre, Bridge).
- **Undo/Redo obrigatório antes de fechar ferramenta:** cada operação altera um snapshot/documento e registra passo de undo antes de ser considerada concluída; testes validam `operação -> estado esperado -> undo -> estado inicial -> redo`.
- **Intocáveis:** não mexer em `Projeto Final/Scenes/Main.scene.json`; sem commit/push sem pedido explícito.

### 6.3 Rotas de Utilização (1.0)
- **Rota 53.1 (Casca + Registro):** `Abrir editor -> Calcular ShellLayout (topo/esq/centro/dir/baixo recolhível) -> Ler ToolSpec por zona -> Disparo por clique ou atalho -> Tooltip com atalho -> Recolher/expandir painel inferior`.
- **Rota 53.2 (Sprite Fatiamento/Pivô/Colisor/Validação):** `Abrir folha PNG -> Fatiar (grade/cols-rows/offset-padding/alfa/manual) -> Selecionar (simples/múltipla/região/todos) + mover/duplicar/nomear -> Ajustar pivô (9 posições/livre/snap/copiar) -> Configurar colisor (caixa/círculo/offset/preview) -> Validar (sobreposição/vazio) -> Desfazer/Refazer -> Exportar JSON`.
- **Rota 53.3 (Sprite Pintura/Camadas/Ajustes):** `Expandir painel inferior -> Escolher cor RGBA com alfa (ou conta-gotas) -> Criar/reordenar/ocultar/ajustar opacidade de camadas -> Pintar (lápis/pincel quadrado ou redondo/borracha/balde com tolerância) -> Mesclar/achatar ou recortar/redimensionar (nearest) -> Desfazer/Refazer -> Salvar PNG`.
- **Rota 53.4 (Mesh Seleção/Transformação/Vistas/Diagnóstico):** `Selecionar malha -> Alternar vistas (Frente/Lado/Topo/Persp, X-Ray, Wireframe, Enquadrar) -> Selecionar (tudo/nada/inverter/conectados/crescer-encolher/anel/material/ocultar-isolar) -> Transformar (mover/girar/escalar + pivô + snap + espelho + numérico) -> Consultar estatísticas, comprimento, AABB e avisos -> Desfazer/Refazer`.
- **Rota 53.5 (Mesh Topologia/Limpeza/Modificadores/UV/Materiais/IO):** `Aplicar topologia (extrude/inset/bevel/loop cut/subdividir/preencher buraco/deslizar) ou limpeza (mesclar/remove doubles/dissolver/deletar/normais/smooth-flat/soltos) -> Empilhar modificadores não destrutivos (Mirror/Decimate/Triangulate) -> Checar UV (xadrez + transformar) e slots de material -> Desfazer/Refazer -> Importar/Exportar OBJ e glTF com transformação aplicada`.

### 6.4 Quebra em Escopos Atômicos e Network Graph

```mermaid
flowchart LR
  S1["53.1 Casca 4-Zonas + ToolRegistry + UndoStack<br/>tool_editor_shell.hpp, tool_icons.hpp"]
  S2["53.2 Sprite Núcleo 1.0<br/>sprite_slicing.hpp, sprite_paint.hpp"]
  S3["53.3 Sprite Panel 4-Zonas + Host<br/>sprite_editor_panel.hpp, editor_state.hpp, main.cpp"]
  S4["53.4 Mesh Núcleo 1.0<br/>mesh_edit.hpp"]
  S5["53.5 Mesh Panel 4-Zonas + Host<br/>mesh_editor_panel.hpp, editor_state.hpp, main.cpp"]
  S6["53.6 Testes + Selftest + Book<br/>tests/test_tool_editor_shell.cpp, test_sprite_editor_10.cpp, test_mesh_editor_10.cpp, selftest.hpp, BOOK.md"]

  S1 --> S2 --> S3 --> S6
  S1 --> S4 --> S5 --> S6
```

| Escopo | Arquivos principais (máx. 5) | Cobertura Plano 53 (`1.0`) | Validação |
|---|---|---|---|
| **53.1** | `tool_editor_shell.hpp`, `tool_icons.hpp` | Seção 0 + Registro único por dados + `UndoStack` | `Editor.ToolEditorShell` (CTest) |
| **53.2** | `sprite_slicing.hpp`, `sprite_paint.hpp` | Todos os 40 itens `1.0` do Sprite Editor (núcleo puro + undo) | `Editor.SpriteSlicing` + `Editor.SpriteEditor10` |
| **53.3** | `sprite_editor_panel.hpp`, `editor_state.hpp`, `main.cpp` | Layout 4-zonas + painéis/abas + atalhos + undo/redo no Sprite Editor | `tool_editor --selftest` |
| **53.4** | `mesh_edit.hpp` | Todos os 48 itens `1.0` do Mesh Editor (núcleo puro + modificadores + IO) | `Editor.MeshEditor10` |
| **53.5** | `mesh_editor_panel.hpp`, `editor_state.hpp`, `main.cpp` | Layout 4-zonas + abas (Props/Mod/UV/Mat/Stats) + atalhos + undo/redo | `Editor.MeshOverlay` + `tool_editor --selftest` |
| **53.6** | `apps/editor/CMakeLists.txt`, `selftest.hpp`, `BOOK.md` | Testes unitários + selftest com verificação de undo + rastreabilidade `#ID` | `ctest` + `--selftest` |

### 6.5 Melhoria de Interface (UI/UX) e Ícones das Janelas Edit Sprite e Edit Mesh

Pedido explícito do dono: revisar a aparência e a praticidade das janelas **Edit Sprite** e **Edit Mesh** (layout atual feio e pouco prático) e elevar a qualidade visual dos ícones.

1. **Hierarquia visual de superfícies (4 zonas bem separadas):**
   - **Viewport central mais escura** (contraste imediato com a folha 2D ou malha 3D) cercada por barras levemente elevadas e divisórias finas (`1 px`).
   - **Barra superior limpa (`34 px`):** apenas Arquivo (`Save`, `Export`), Histórico (`Undo`/`Redo`), Gizmos/Snap e resumo discreto de estado — sem misturar controles de configuração no topo.
   - **Trilho esquerdo de manipulação (`42 px`):** botões quadrados confortáveis (`28×28 px`) com grupos separados, estado **hover** visível, indicador lateral de ferramenta ativa (`accent`) e tooltip em pílula com nome + atalho.
   - **Painel direito prático (`228 px`):** abas em barra segmentada com indicador ativo, cards/seções agrupadas com títulos curtos, controles de `24 px` de altura (alvos fáceis de clicar) e barra de rolagem única (`ui_scrollbar.hpp`).
   - **Painel inferior recolhível (`26 px` recolhido / `96 px` aberto):** cabeçalho com faixa de status e seta clara; aberto traz pintura à esquerda e seletor RGBA (com xadrez de transparência e swatches) à direita, sem poluir a viewport.
2. **Reforma completa dos ícones vetoriais (`apps/editor/tool_icons.hpp`):**
   - Substituir traços simples/crus por ícones geométricos proporcionais e legíveis em `16–24 px`: disquete completo (`Save`), pincel com cabo e ponta (`Paint`), conta-gotas com colar (`Eyedropper`), borracha chanfrada em 2 blocos (`Eraser`), balde inclinado com gota (`Fill`), tesoura com anéis (`Cut`), camadas em losangos empilhados (`Layers`), ímã com polos (`Snap`), cubo/wireframe limpo, setas de `Undo`/`Redo` com haste e ponta bem proporcionadas, e ícones de vista/olho/duplicar/exportar coerentes entre si.
   - Manter `tool_icons.hpp` como ponto único de troca para eventual atlas SVG/PNG futuro (plano 45, seção 3).
