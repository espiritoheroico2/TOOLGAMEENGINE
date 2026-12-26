# Processo 028 — O Painter e o primeiro plano dele

Aberto em 24/12/2026.

## 1. Pedido do João

Criar o Painter, focado em visual, UI e UX, que "só recebe e executa os planos se o juiz estiver de acordo". Depois: "mande ele analisar e revisar as janelas do editor, uma de cada. começando pelo sprite editor".

## 2. O que se julga

- **A.** A ficha [`.claude/agents/painter.md`](../../.claude/agents/painter.md).
- **B.** A fase 1 (só análise) do plano [001](../painter/001_SPRITE_EDITOR.md). A fase 2 terá julgamento próprio.

Provas, aceite, riscos e quem edita o quê estão nos dois documentos.

## 3. Sentenças

**Primeiro julgamento (24/12/2026): A e B REPROVADOS.**

- **A:** a regra de build brigava com a de testes; a aprovação não tinha lugar definido; faltavam o formato de entrega do CLAUDE.md, a lista de arquivos nas melhorias do SpriteUI e o dono dos textos de ajuda.
- **B:** faltavam riscos, tamanho, pasta de trabalho, nomes dos temas e a identidade dos arquivos lidos.

Todos os pontos foram aceitos e corrigidos. Sobre a brecha apontada (a ficha não bloqueia ferramentas, só proíbe): a defesa é a conferência do diff por quem coordena, igual à do Flow.

**Segundo julgamento: A e B APROVADOS.** Condição: a coordenação confere o diff de cada entrega do Painter e anota no livro dele. Não verificado pelo Juiz: o painel, o SpriteUI e o contraste dos temas.

## 4. Conferência da fase 1 (coordenação)

O Painter escreveu só em `docs/painter/` e na pasta temporária. O desenho em 1280x720 foi visto pela coordenação: "Fit" e o fundo claro ou escuro, do passo 3.1, de fato não aparecem.

## 5. O que se julga agora: fase 2 do plano 001

Tabela "Plano pequeno" do [parecer](../painter/001_SPRITE_EDITOR.md), com as respostas da coordenação às três perguntas:

| Mudança | Pedido ao Juiz |
|---|---|
| 1. Barra de cima que não se sobrepõe | Julgar. Janela estreita: botões só com ícone. É conserto de botões que somem |
| 2. Contraste com o mouse em cima | Julgar |
| 3. Faixa de cor recolhida | **Espera o João**: muda um hábito |
| 4. Textos traduzidos | Julgar. A regra do projeto já manda traduzir texto novo; "Sprite" e "FPS" ficam |
| 5. Lista da direita sem invadir | Julgar |

E os dois itens de [`MELHORIAS_SPRITEUI.md`](../painter/MELHORIAS_SPRITEUI.md): (1) barra de ferramentas que sabe o que fazer quando falta espaço; (2) conta de contraste na biblioteca. João pediu que melhorias boas para todos entrem no código do SpriteUI, com avaliação do Juiz. Pergunta: as mudanças 1 e 2 do plano devem nascer já na biblioteca, com o editor só usando?

Arquivos liberados, se aprovado: `sprite_editor_panel.hpp`, `sprite_editor_topbar.hpp` (novo), `panel_frame.hpp`, `toolbar_row.hpp`, `theme_colors.hpp`, `tests/test_sprite_editor_layout.cpp` (novo), `CMakeLists.txt` do editor, os dois arquivos de idioma, e no SpriteUI só o cabeçalho e o teste de cada melhoria aprovada.

**Primeiro julgamento da fase 2: REPROVADA.** Faltavam a medida do "antes", a API nova da barra, os tipos da conta de contraste e a lista completa de traduções. O Juiz confirmou que a barra e o contraste devem nascer no SpriteUI. Todos os pontos foram aceitos; o plano voltou ao Painter. As contas de contraste não foram refeitas pelo Juiz.

## 6. Segundo julgamento da fase 2 (autos de 25/12)

O complemento está na [seção 11 do plano 001](../painter/001_SPRITE_EDITOR.md): medida do antes, API da barra e do contraste, regra da faixa recolhida, traduções, tamanhos e ordem. João respondeu à mudança 3 em 24/12 ("Sigo a sua recomendação"): a faixa nasce recolhida.

Lista de arquivos liberados, corrigida: a da seção 5, menos `toolbar_row.hpp`, mais `third_party/SpriteUi/src/Widgets/Toolbar.cpp`, o `CMakeLists.txt` do SpriteUI, `tests/test_toolbar.cpp` e `tests/test_color_contrast.cpp` da biblioteca, `apps/editor/sprite_editor_warn_tab.hpp` (novo) e `apps/editor/tests/test_theme_colors.cpp`.

Conferido pela coordenação: a condição que some com a fila de quadros (`sprite_editor_panel.hpp:486`) é real e fica fora deste plano. Os tempos e a prova das dez paletas não foram repetidos.

**Terceiro julgamento da fase 2 (25/12/2026): REPROVADA.**

Lacunas do julgamento anterior: medida do antes (seção 11.1), API da barra (11.2), tipos do contraste (11.3) e lista de traduções (11.5) foram fechadas. Não fechada: a prova do contraste (abaixo) e o tamanho de `buildRightPanel` (lei 34).

- **Mudança 1, barra de cima: APROVADA.** Usa o `LayoutToolbar` da biblioteca, tem testes nomeados e medida do antes. Condição da execução: teste antes da correção.
- **Mudança 2, contraste no mouse em cima: REPROVADA.** Lacuna: a faixa "8,5 a 13:1" não tem conta por paleta. O aceite da fase 1 exige cálculo com o par de cores. Resolve: tabela das 10 paletas, com cada par, na seção 11.3 do plano.
- **Mudança 3, faixa recolhida: APROVADA.** Regra por momento, testes nomeados e reversão. A resposta do João está registrada pela coordenação.
- **Mudança 4, textos: REPROVADA.** Lacuna: o plano desloca a linha (Round +14 px, o resto da linha; Play +16 px), e o parecer diz "nada muda de lugar". A ficha, princípio 2, exige justificar. Resolve: corrigir o parecer para registrar o deslocamento e a razão (texto cortado).
- **Mudança 5, lista da direita: REPROVADA.** Lacuna, lei 34: `buildRightPanel` tem 292 linhas, e o corte previsto deixa cerca de 275, sem quebrar nem justificar. Resolve: dividir em uma função por aba, cada uma com até 80 linhas, ou justificativa escrita aprovada.
- **Item 1 do SpriteUI, barra com prioridade: APROVADO.** Nasce na biblioteca, com padrão desligado, API e testes nomeados.
- **Item 2 do SpriteUI, conta de contraste: REPROVADO.** Lacuna: a prova dos 1.000 pares não diz arquivo nem comando. Lei de prova reproduzível. Resolve: registrar no plano o caminho do protótipo e o comando que o roda.

Conferido no código: as chaves "Undo", "Redo", "Fit", "Divs", "Light bg", "Dark bg" e "Sprite Editor" existem em pt-BR; "Fit" e "Play" existem em es. Nenhum código do projeto foi lido além disso. Build em andamento: nada foi compilado.

## 7. Quarto julgamento da fase 2: o que mudou

As quatro lacunas foram fechadas na [seção 12 do plano 001](../painter/001_SPRITE_EDITOR.md): tabela das dez paletas, prova dentro do projeto, deslocamento registrado e uma função por aba. Julgar só as mudanças 2, 4 e 5 e o item 2 do SpriteUI. Arquivo novo na lista: `sprite_editor_right_tabs.hpp`, no lugar de `sprite_editor_warn_tab.hpp`.

**Quarto julgamento da fase 2 (25/12/2026):**

- **Mudança 2, contraste no mouse em cima: APROVADA.** A conta por paleta foi refeita à mão: Dark, texto #E6E8ED sobre #3F3F44, 8,54 (tabela 8,52); Light, #1A1C21 sobre #DDDDE0, 12,56 (tabela 12,58). Diferença de 0,02, arredondamento meu. Condição: `sprite_hover_text_contrast` escrito antes e verde.
- **Mudança 4, textos: APROVADA.** Deslocamento registrado (Round +14 px, Play +16 px) e razão dada. A prova de caber é o teste `sprite_labels_are_translated`, que roda no programa, não o número avulso. Condição: o teste escrito antes.
- **Mudança 5, lista da direita, e tamanho das abas (lei 34): APROVADA.** Conferido em `apps/editor/sprite_editor_panel.hpp`: Slice 842 a 902 (61 linhas), Pivot 903 a 957 (55), Col 958 a 980 (23), Lay 981 a 1012 (32), Anim 1013 a 1077 (65), Warn 1078 a 1095 (18). Todas até 80. `buildRightPanel` (817 a 1108) tem 292 linhas hoje; a conta do resto (cerca de 45) não foi refeita.
- **Item 2 do SpriteUI, conta de contraste: REPROVADO.** Lacuna: o comando da seção 12.2, `ctest --test-dir out -C Release -R editor_theme_colors`, não seleciona teste nenhum. O alvo está em `apps/editor/CMakeLists.txt:592` e o teste se chama `Editor.ThemeColors` (linha 594). O regex do `-R` não casa com esse nome, e a prova fica vazia. Resolve: trocar o comando por `ctest --test-dir out -C Release -R Editor.ThemeColors` e exigir na saída ao menos um teste rodado e aprovado.
- Limites de linha das seis abas: conferidos, todos abaixo de 80 (lei 34).

NÃO VERIFICADO: o `btnHover` (superfície misturada a 14%) não foi rederivado; as larguras dos rótulos em pixel (Quadrado 50, Reproducir 54) não foram medidas; a fila de quadros; Round e Play fora da aba (não li o painel inferior); os testes ainda não escritos.

**Conferência da coordenação:** o comando do item 2 foi corrigido na seção 12.2 do plano, como o Juiz indicou. Era a única lacuna do item. A execução pode começar depois do build 32; o Juiz confere o item 2 junto com a entrega.
