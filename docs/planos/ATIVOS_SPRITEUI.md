# Ativos: SPRITEUI (janelas do editor e biblioteca)

> Gerado pelo Arch em 2026-12-31 a partir de `docs/painter`, `docs/processos`, `docs/planos` e `docs/flow`. Só pendências reais. Cada item cita a origem, que continua valendo até ser arquivada. Melhoria que serve a todos vai para o código do SpriteUI, com o Juiz de acordo (CLAUDE.md, seção Subagentes).
>
> **Pedido do João (31/12):** UI mais bonita e centralizada, botões trocados por ícones quando couber, cabeçalho em todas as janelas, e presets de estilo no SpriteUI (moderno, retro, pixel, neon, glow, binário). Os presets e o editor de UI ainda não têm plano próprio: ver o item S7.

## 1. Pendências reais

| # | Pendência | Origem | Arquivos | Critério de pronto |
|---|---|---|---|---|
| S1 | **Teste de traço fino de texto** (`C5`): atlas de 10 px, texto pedido em 9,5, traço de 0,95 px. Corrigir a letra larga do SpriteUI | 006 (passo 1, A2 de 14) | `tests/test_text_layout.cpp` | Teste falha antes e passa depois; Juiz aprova a correção |
| S2 | **Cabeçalho e acabamento das janelas**: lista de janelas incompleta (`assets_spriteui.cpp:771`), área de clique fora do plano. Reprovado. Refazer e programar | 108 (reprovado), 011 (absorvido) | `apps/editor/assets_spriteui.cpp` e janelas listadas no 108 | Juiz aprova; todas as janelas com cabeçalho; teste de layout |
| S3 | **Seleção múltipla** (Hierarchy, Scene, Assets, Inspector): duplicação dobrada pai e filho, esconder que reexibe o filho, travados sem regra, desfazer. Reprovado como plano | 109 (reprovado), 012 (absorvido) | Hierarchy, Scene, Assets e Inspector | Juiz aprova o plano revisado; teste de pai e filho |
| S4 | **Selecionar e visibilidade no Mesh Editor**: código pronto e revisado, falta o Juiz. Parecer do Juiz feito pelo mesmo autor do plano (não é independente) | 106 | `apps/editor/` (listados no 106) | Juiz independente aprova; lacunas 1 a n do 106 fechadas |
| S5 | **Painter: Inspector e controles de toque**: ver MOBILE (M2). Não duplicar aqui | 063 | — | — |
| S6 | **Quatro itens da melhoria 1 e 2 do Painter**: (1) `LayoutToolbar` com largura fixa por item (`Toolbar.hpp:43`), sem tratamento de falta de espaço; (2) contraste calculado só no editor (`ContrastRatio`, `EnsureContrast` em `apps/editor/theme_colors.hpp`), não na biblioteca | MELHORIAS_SPRITEUI (absorvido aqui) | `third_party/SpriteUi/include/SpriteUi/Widgets/Toolbar.hpp`, `apps/editor/theme_colors.hpp` | Item 1 com `extent` e teste; item 2 na biblioteca, com teste de contraste WCAG |
| S7 | **Presets de estilo na biblioteca** (moderno, retro, pixel, neon, glow, binário): não há plano nem símbolo para o pedido. Precisa de plano do Painter antes de código | pedido do João (31/12), `PLANO_REVISAO_ARTISTICA_UI_TRILOGIA` (ondas) | `third_party/SpriteUi/` | Plano aprovado pelo Juiz, com ondas e medição de contraste (`ui-contrast`) e de alvos (`ui-lint`) |
| S11 | **Botões, ícones e cabeçalhos do editor** (plano 013 do Painter, só análise): 23 funções de botão em 18 arquivos, cada uma com altura e espaço próprios (botão "Play" com 22 px num painel e 24 px em outro; espaço entre botões de 3 a 9 px). Proposta: uma função única na biblioteca, chamada por todos os paineis. Trocar texto por ícone onde couber; cabeçalho em grupos de opções | painter/013 (criado em 31/12 na bancada; não está no projeto), pedido do João | `apps/editor/inspector_panel_rows.cpp:266-270`, `apps/editor/inspector_panel_object.cpp:78,81,103,213,384`, `third_party/SpriteUi/include/SpriteUi/Text/UIScale.hpp:37` (altura 24 px) | Juiz aprova o plano; altura e espaço iguais em todas as janelas; `ui-lint` sem alvo menor que 24 px; ícones com rótulo acessível |
| S8 | **Jogos 2D, Canvas e camadas na Hierarchy**: lotes 1 a 3 no código e com teste. Falta conferir na tela, medir FPS e fazer o lote 4 | planos/21 | Canvas, Hierarchy | Visto na tela; FPS medido; lote 4 testado |
| S9 | **Sprite Editor**: pintura não salva já está pronta. Falta ver o aviso ao sair, e o restante do editor (recortes e animações passaram para o 21) | planos/09 | sprite editor | Aviso visto na tela; restante por lote |
| S10 | **Revisão artística da trilogia UI/UX** (18 pranchas em `docs/LIVROS UI E UX com imagens/`): só entra em execução depois de zerar os bugs de GPU e de um processo aprovado | `PLANO_REVISAO_ARTISTICA_UI_TRILOGIA` | — | Ondas aprovadas uma a uma |

## 2. Origens classificadas

| Documento | Classe | Nota |
|---|---|---|
| processos/006 | ATIVO | Reprovado; S1 |
| processos/106 | QUASE | S4 |
| processos/108 | ATIVO | Reprovado; S2 |
| processos/109 | ATIVO | Reprovado como plano; S3 |
| processos/002 (Mesh Editor, fluxo) | QUASE | Autos incompletos, nunca julgado. Área de FERRAMENTAS, citada aqui por causa da UI |
| planos/09 | QUASE | S9 |
| planos/21 | QUASE | S8 |
| painter/004 | ENCERRADO | Entregue em 26/12. Movido para `docs/finalizados/painter/004_VARREDURA_UI_EDITOR.md` |
| painter/010 | SUPERADO | Absorvido pelo processo 063 (MOBILE). Vai para ARQUIVAR.txt |
| painter/011 | ATIVO | Absorvido por S2 (inclui numerais tabulares no `TextLayout`) |
| painter/012 | ATIVO | Absorvido por S3 |
| painter/013 | ATIVO | S11. Criado em 31/12, aguarda Juiz |
| painter/MELHORIAS_SPRITEUI | SUPERADO | Absorvido por S6. Vai para ARQUIVAR.txt |
| painter/PLANO_REVISAO_ARTISTICA_UI_TRILOGIA | ATIVO | S10 |
| painter/GUIA_TRILOGIA_UI_UX | ATIVO (referência) | Guia de absorção, não move |
| painter/MAPA_DA_UI | ATIVO (referência) | Não verificado se está atual com as janelas de hoje |
| painter/PREFERENCIAS_DO_JOAO | ATIVO (referência) | Preferências do João; não move |
| painter/LIVRO_DO_PAINTER | ATIVO (índice) | Atualizado só nos links |

## 3. Não verificado

- Que as janelas do item S2 são só as citadas no processo 108; a lista de janelas foi lida, não recontada no código.
- Presets de estilo (S7): não há símbolo no código para o pedido; o item é só o pedido.
