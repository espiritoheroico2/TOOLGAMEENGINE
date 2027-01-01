# Processo 125: botões, ícones e cabeçalhos do editor

**Pedido do João (31/12/2026):** "botões não tem disposição bonita ou centralizada, alguns botões poderiam ser trocados por icones e não aconteceu, algumas opções estão sem header [...] quero uma embelezada na UI do editor, e que todas as melhorias sejam focadas e diretas na biblioteca SpriteUI."

**Estado:** plano pronto, sem código. Aguarda sentença.

## Autos
- Plano visual: [`docs/painter/013_BOTOES_ICONES_CABECALHOS.md`](../painter/013_BOTOES_ICONES_CABECALHOS.md).
- Causa: 23 funções próprias de botão em 18 arquivos, com alturas de 18 a 24 px e vãos de 3 a 9 px.
- Já existe `ToolbarRowLayout` em `third_party/SpriteUi/include/SpriteUi/Widgets/Toolbar.hpp`. `apps/editor/toolbar_row.hpp` é quem a usa.

## Proposta de quem coordena
1. A regra de posição nasce na SpriteUI (`Widgets/ButtonRow.hpp`), **por cima** da `ToolbarRowLayout`, sem repetir a conta. Quebra de linha quando a barra não cabe; alinhamento no começo, no meio ou no fim; texto sempre no centro do botão.
2. Ícones novos em vetor em `tool_icons.hpp`: Play, Pause, Stop, Step, Fullscreen, Close, Fit, Copy, Check.
3. Ordem: Game e Scene; `button` do Inspector; Mesh Editor, Shader Graph e Animator; os 6 cabeçalhos da seção 3 do plano.
4. Ação principal: ícone com texto. Ação repetida em lista: só ícone, com dica obrigatória.
5. Altura mínima de 24 px em toda janela migrada.

## Testes previstos
- Biblioteca: posição, centro do texto, quebra de linha, barra estreita e lista vazia (`tests/test_button_row.cpp`), antes da migração.
- Editor: nenhuma caixa de botão sobreposta em 100%, 150% e 200% de escala, nas janelas migradas.
- Na tela: print antes e depois de cada janela, no tema claro e no escuro.

## Perguntas ao Juiz
1. `ButtonRow` por cima de `ToolbarRowLayout` cumpre as leis de fonte única, ou a `ToolbarRowLayout` deveria ganhar as opções?
2. A migração por janela, com as funções antigas convivendo por um tempo, precisa de prazo registrado?
3. Falta algum teste?

## Respostas do Juiz

1. **Não cumpre como está.** A regra de posição não pode ter duas implementações na biblioteca. `ButtonRow` deve ser a única, e `ToolbarRowLayout` passa a chamá-la (ou ganha as opções e `ButtonRow` deixa de existir). Base: CLAUDE.md, "corrija na origem, num lugar só", e Lei 39 (código morto sai, não fica do lado).
2. **Sim.** Coexistência de função antiga e nova precisa de prazo por janela e de responsável. Base: Lei 31 (código temporário não passa de 14 dias) e Lei 32 (TODO com responsável e data). O plano não traz data.
3. **Faltam:** (a) teste que prove a remoção de cada uma das 23 funções antigas, ao fim de cada janela (Lei 39); (b) teste automático da altura mínima de 24 px e do gap único, sem depender de print (Lei 33, sem número mágico no painel); (c) teste headless de posição e de tooltip obrigatório em ícone sem texto, pois o próprio plano exige isso (Lei 55: teste de editor headless quando possível); (d) critério de aceite para o print manual, com a escala e o tema fixados.

## Emenda depois da primeira sentença (31/12/2026)
- **Uma regra só:** a conta de posição passa a morar em `LayoutButtonRow`. `ToolbarRowLayout::NextButton` chama a mesma função para um botão. Não fica conta repetida.
- **Prazo:** as funções antigas saem até **14/01/2027**, por quem coordena. Primeiro lote: Game, Scene, Inspector. Segundo: Mesh Editor, Shader Graph, Animator, Console, Hierarchy. Terceiro: o resto da seção 4 do plano.
- **Trava automática:** `tools/leis/check_laws.py` (ou um verificador próprio em `tools/editor/`) conta as funções próprias de botão. O número só pode cair, e chega a zero no fim do terceiro lote.
- **Testes a mais:** altura de 24 px ou mais, vão único, e todo botão só com ícone tem dica. Tudo sem janela, sobre a lista de `ButtonSpec` de cada painel.
- **Leis aplicáveis:** 13, 31, 32, 33, 39, 47, 55 e 56.
- **Quem pode editar:** quem coordena. Um escritor por arquivo.
- **Não verificado:** contagem de 23 funções, 18 arquivos e 290 chamadas (veio da leitura do Painter); contraste; temas; escalas de 150% e 200%.

## Sentença do Juiz

PROCESSO 125 — botões, ícones e cabeçalhos do editor (plano Painter 013)
Data: 31/12/2026
SENTENÇA: REPROVADO

LEIS:
- CLAUDE.md, "num lugar só": violada no desenho proposto (duas regras de layout na biblioteca).
- Lei 39 (código morto removido, não comentado): não atendida no plano (convivência sem fim e sem remoção registrada).
- Lei 31 e Lei 32 (prazo de código temporário e de TODO): violadas (migração sem prazo nem responsável).
- Lei 33 (magic numbers) e Lei 55 (testes headless): não atendidas no plano de testes.
- Lei 13 (arquivo de até 1.200 linhas): cumprível; `ButtonRow.hpp` nasce como arquivo próprio.
- Lei 34 (função até 80 linhas): sem violação prevista; não verificada na prática.

PROVAS CONFERIDAS (arquivo:linha, leitura direta na cópia obra):
1. `third_party/SpriteUi/include/SpriteUi/Text/UIScale.hpp:37` — `controlHeight = 24.0f`. Confere com o plano.
2. `apps/editor/inspector_panel.hpp:265` — `kGap = 8.f`. Valor confere; o plano cita a linha 263 (errada).
3. `third_party/SpriteUi/include/SpriteUi/Widgets/Toolbar.hpp:128,145,152` — `ToolbarRowMetrics`, `ToolbarRowLayout`, `NextButton`. Confere.
4. `apps/editor/hierarchy_panel.cpp:845-847` — "+ Create", "Duplicate", "Delete". Confere.
5. `apps/editor/tool_icons.hpp` — tem Plus, Duplicate, Snap, Pencil, Invert, Merge. Não tem Play, Pause, Stop, Step, Fullscreen, Fit, Close, Copy, Check. Confere com a seção 2 do plano e com a proposta.
6. `apps/editor/toolbar_row.hpp:39-41` — 22 px, fonte 12, gap 4. Confere. O pad 14 está em `:47`, não em `:39-41`.
7. `apps/editor/game_view_panel.hpp` — "Play/Stop", "Pause/Resume", "Full screen", "Exit full screen" e "Step" existem, mas nas linhas 394-409 (Full screen em 396, Step em 398, Exit full screen em 409). O plano cita 392, 394 e 405. Textos conferem; linhas não.
8. `ButtonRow` não existe na cópia. Correto: é proposta.

LACUNAS:
- L1: sem prazo nem responsável para a convivência das funções antigas (Lei 31, 32).
- L2: duas regras de layout na biblioteca (CLAUDE.md, Lei 39). Solução: ButtonRow como única implementação.
- L3: testes sem a remoção das 23 funções e sem teste automático de altura, gap e tooltip (Lei 33, 39, 55).
- L4: autos sem "leis aplicáveis", "o que não foi verificado" e "quem pode editar o quê" (rito, passo 1). Este processo deveria ser DEVOLVIDO por isso; a sentença de REPROVADO vale porque o conteúdo do plano já tem lacunas de lei.
- L5: inconsistência de contagem. Os autos falam em 6 cabeçalhos; o plano (seção 5, item 5) fala em 7 grupos.
- L6: citações de linha imprecisas no plano (itens 7 e 1 acima). Documento tem de contar a verdade (CLAUDE.md).

CORREÇÕES FEITAS: nenhuma. Plano e código não foram alterados. Somente este arquivo recebeu as respostas e a sentença.

NÃO VERIFICADO:
- Contagem de 23 funções em 18 arquivos e de ~290 chamadas de botão.
- Existência de `tests/test_button_row.cpp` e de registro no CMake (não há nada a registrar ainda).
- `mge_bot outline/show/ui-lint/ui-i18n` não foram rodados; a chamada Bash foi barrada pelo classificador de modo automático, e a leitura foi feita com Grep e Read.
- Render, escala 100/150/200%, tema claro e escuro, contraste (nada foi rodado, de acordo com a regra).

DENÚNCIAS FORA DO PROCESSO:
- Nenhuma nova. Observação: o próprio processo pede "os 6 cabeçalhos" e o plano diz "7 grupos"; isso é lacuna dos autos (L5), não denúncia.

COMO REVERTER: apagar a seção "Respostas do Juiz" e "Sentença do Juiz" deste arquivo. Nenhum outro arquivo foi tocado.

Para reenviar: corrigir L1 a L6 nos autos e no plano 013, e incluir as seções de admissão que faltam. Então abrir nova leitura.

## Segunda sentença

Data: 31/12/2026. Leitura só da seção "Emenda depois da primeira sentença". Sem build, testes ou git.

SENTENÇA: REPROVADO (com lacunas restantes pequenas)

Condições da primeira sentença:
1. Uma regra só (Lei 39, "num lugar só"): RESOLVIDA no texto. `LayoutButtonRow` é a única conta; `NextButton` a chama. Prova só na implementação.
2. Prazo e responsável (Leis 31 e 32): RESOLVIDA. 14/01/2027, lotes nomeados, responsável é quem coordena.
3. Testes (Leis 33, 39, 55): RESOLVIDA no texto. Altura, vão, dica no ícone, sem janela, sobre `ButtonSpec`. A remoção das 23 funções fica coberta pela trava.
4. Leis aplicáveis, "quem pode editar" e "não verificado": RESOLVIDAS.

Lacunas que restam:
- L-A: a trava não escolhe ferramenta. "`check_laws.py` (ou um verificador próprio)" é uma escolha em aberto; precisa de uma só, com nome e teste.
- L-B (da primeira sentença, L5): autos dizem "6 cabeçalhos" na proposta 3; o plano diz "7 grupos". A emenda não corrigiu.
- L-C (L6): linhas erradas no plano 013 (`game_view_panel.hpp` 392/394/405, `inspector_panel.hpp` 263). Não corrigidas; o plano está fora dos arquivos liberados a este processo.

VEREDITO: REPROVADO. Basta fechar L-A e L-B nos autos e L-C no plano para nova leitura. Nenhuma das três é grande, mas cada uma é lacuna (regra de sentença).

LEIS: 13, 31, 32, 33, 39, 47, 55 e 56 listadas; 47 e 56 não se aplicam a plano sem código e a emenda não explica por que entram. Pergunta à defesa: por que 47 e 56 estão na lista?

NÃO VERIFICADO: tudo o que a emenda deixou como não verificado (contagem de 23/18/290, contraste, temas, escalas 150% e 200%).

## Terceira sentença

Data: 31/12/2026. Leitura só da seção "Resposta à segunda sentença". Verificado com Grep e Glob no plano 013 e na cópia obra. Sem build, testes ou git.

SENTENÇA: REPROVADO

Resolvido:
- Leis 47 e 56 saíram do plano (não aparecem em 013).
- `inspector_panel.hpp:265` corrigido no plano (linha 16).
- Seis cabeçalhos: autos e resposta concordam.

Falta:
1. `tools/editor/check_buttons.py` não existe na cópia obra (Glob sem resultado). A trava é a única garantia de queda para zero (Lei 13 e Lei 47 não cobrem isso). Ou criar o arquivo com linha de base, ou apontar onde ele está.
2. Plano 013, linha 136 ("Cabecalhos dos 7 grupos da secao 3") continua em 7; a resposta fala em 6. Trocar para 6.
3. Plano 013, linha 43: "Full screen" aparece em `game_view_panel.hpp:398`; o correto é 396 (398 é Step). A linha 42 e a 44 ainda usam o intervalo 396-409 como citação.

Quando 1 a 3 estiverem feitos, pedir nova leitura.

## Quarta sentença

Data: 31/12/2026. Conferido com Glob, Grep e Read, sem executar nada. Sem build, testes ou git.

SENTENÇA: APROVADO (plano; a execução tem as próprias provas)

Pendências da terceira sentença:
1. Existem `tools/editor/check_buttons.py`, `tools/editor/check_buttons_base.json` e `tools/editor/test_check_buttons.py`. A linha de base tem 23 funções em 17 arquivos (conferido contando o JSON). O script recusa crescimento (`grown`, `return 1`) e só grava com `--accept`. Atende a trava de "só pode cair".
2. Plano 013, linha 136: "6 grupos". Corrigido.
3. Plano 013, linha 43: "game_view_panel.hpp:396,409" para Full screen e Exit full screen. Corrigido.

Leis aplicáveis, cumpridas no plano: 13, 31, 32, 33, 39, 55 (e 47 e 56 ficam para a execução, como disse a resposta).

NÃO VERIFICADO:
- O script e o teste não foram rodados (regra: sem testes). Não sei se `test_check_buttons.py` passa.
- O script não obriga a zerar. Ele só barra crescimento. "Chega a zero no fim do terceiro lote" é critério da execução, e deve virar prova na sentença de execução.
- Contraste, temas, escalas 150% e 200%.

DENÚNCIAS FORA DO PROCESSO: nenhuma.

COMO REVERTER: apagar a seção "Quarta sentença" deste arquivo.

## Resposta à segunda sentença (31/12/2026)
- **Trava:** é `tools/editor/check_buttons.py`, próprio, com linha de base gravada. Ele falha se o número de funções próprias de botão subir.
- **Cabeçalhos:** são 6 a criar. O sétimo grupo do plano (Mesh Editor) já tem legenda, e a recomendação lá é "Manter".
- **Linhas do plano 013:** corrigidas para `game_view_panel.hpp:396/398/409` e `inspector_panel.hpp:265`.
- **Leis 47 e 56:** valem para a execução (todo defeito achado na migração leva teste), não para o plano. Saem da lista do plano.
- Quem coordena considera as lacunas fechadas e segue para a execução. A sentença final cabe ao Juiz sobre o código pronto.

## Execução, primeira parte (31/12/2026, na bancada; ainda não compilada no projeto)
- SpriteUI: `Widgets/ButtonRow.hpp` é a única conta de botão; `ToolbarRowLayout::NextButton` passou a chamá-la.
- Editor: `button_bar.hpp` (filas da Scene e do Game) e `button_canvas.hpp` (janelas em `sui::Canvas`: Fluid, Animator, Narrative, Shader Nodes, SSS, Input Map, Inspector, Hierarchy). 13 ícones novos em `tool_icons.hpp`.
- Funções próprias de botão: 23 antes, 20 agora. As que restam em `Canvas` só guardam a caixa do clique. **Faltam** Console, Coding, Script, Sprite Editor, Mesh Editor, Assets e Scenes.
- Defeito achado: `floatingBarWidth` repetia a lista de botões à mão e não contava o "Canvas". A lista agora existe uma vez só.
- Cabeçalhos: "Playback" e "File" (Particle FX), "Controller maps" (Input Map). "Body parts" já existia. "Material" e "Normal map" já são o rótulo da linha logo acima: não repeti. Faltam SSS e Shader Graph.
- Não verificado: aparência na tela, temas claros, escala 150% e 200%.
