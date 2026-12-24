# Processo 004 — SpriteUI: código sem uso e fronteira com o editor

Aberto em 23/12/2026. Commit-base `a0d1326`; nenhum arquivo do réu tem mudança local.

## 1. Pedido do João

"Verifique se ainda existem monólitos. Mande o juiz analisar o newtoon e o spriteui."

## 2. Réu

Pasta `third_party/SpriteUi`, só esta parte:

- Cabeçalhos sem uso aparente: `Behavior/UxPrimitives.hpp` (569 linhas), `Fluent/UIBuilder.hpp` (474), `Animation/Transitions.hpp` (300), `Widgets/WindowChrome.hpp` (132), `Widgets/Portal.hpp` (127), `Text/TextLayoutCache.hpp` (123), `Input/PointerSession.hpp` (109), `Text/MsdfAtlas.hpp` (100), `Rendering/RetainedGpuBuffer.hpp` (99), todos em `include/SpriteUi/`.
- `src/Text/TextLayout.cpp` (568): `LayoutText`.
- `src/Input/InputRouter.cpp` (310): `UIEventRouter::Process`.
- `src/Platform/SDL3InputAdapter.cpp` (341): `ProcessEvent`.
- `tests/test_main.cpp` (1.637) e `tests/Visual/ElementCaptures.cpp` (1.504).
- `README.md`.

Fora do processo: o resto da biblioteca e os painéis do editor.

## 3. Acusações

| # | Acusação | Prova |
|---|---|---|
| B1 | Nenhum arquivo de produção passa de 1.200 linhas, mas dois de teste passam | `python tools/leis/check_laws.py`; `tools/leis/baseline.json`, lei 13 |
| B2 | Nove cabeçalhos (2.033 linhas) sem inclusão no editor, na engine, em `src/`, `include/` ou `adapters/` | `git grep -l "SpriteUi/<nome>"`; podem entrar por um cabeçalho geral, e isso precisa ser conferido |
| B3 | Funções longas | `ProcessEvent` 163 linhas (`SDL3InputAdapter.cpp:50`), `Process` 162 (`InputRouter.cpp:131`), `LayoutText` 160 (`TextLayout.cpp:220`), `EmitNode` 160 (`UIBuilder.hpp:302`) |
| B4 | O README anuncia como implementado o que está em B2 | Seção "Evolução SpriteUI (Etapas 1 a 5)" |
| B5 | O glifo de 1 pixel some se o hospedeiro pedir um tamanho diferente do atlas. O editor corrigiu do lado dele (`apps/editor/text_atlas_set.hpp`, `layoutSize`); a biblioteca não avisa ninguém | `SnapToDevicePixels` e `MakeQuad` em `TextLayout.cpp:52-84`: a posição é alinhada ao pixel, o tamanho não |

## 4. Leis em jogo

1 e 7, 13, 14 e 34, 30, 39 (código morto), 47 e 55, 136. O Juiz pode acrescentar outras.

## 5. Defesa

A SpriteUI é biblioteca à parte: um cabeçalho sem uso no editor pode ser API pública com teste próprio. Os testes grandes são dívida congelada.

## 6. Plano proposto para a correção (é isto que se julga)

1. Classificar cada cabeçalho de B2: tem teste que prova o comportamento e utilidade concreta, fica e o README diz "sem uso no editor"; senão, vai para `C:\Notused`, com aceite do João.
2. Dividir os dois testes grandes por assunto, sem apagar nenhuma verificação.
3. B5: documentar a regra em `TextLayoutConfig::fontSize` e cobrir com um teste da biblioteca.
4. Funções de B3: extrair só quando o arquivo for mexido.

## 7. Critérios de aceite do plano

Nenhum arquivo acima de 1.200 linhas; mesma contagem de verificações antes e depois; nenhum cabeçalho sem dono; README conferido item a item.

## 8. Não verificado

Se os testes próprios da SpriteUI passam hoje (o `ctest` da engine não os inclui); qualidade dos testes dos nove cabeçalhos.

## 9. Quem pode editar

**Ninguém nesta sessão de julgamento.** O Juiz só julga. Não compila.

## 10. Perguntas ao Juiz

1. As acusações B1 a B5 procedem? Para cada um dos nove cabeçalhos: quem inclui, qual teste, veredito.
2. Há defeito de comportamento no réu? Só com prova.
3. O plano da seção 6 tem lacuna?

## 11. Sentença (23/12/2026) e conferência

**Réu: REPROVADO. Plano da seção 6: REPROVADO.** Quem coordena conferiu os pontos abaixo.

| # | Veredito | Conferência |
|---|---|---|
| B1 | Procede | Dois arquivos de teste passam de 1.200 linhas. Nenhum arquivo de produção passa |
| B2 | Procede como fato; não quebra lei | Os nove cabeçalhos não são usados no editor, mas têm teste. A exceção é `PortalManager` (`Portal.hpp`), sem teste nenhum |
| B3 | Procede, e faltavam duas | `LayoutBridge::Extract` (`LayoutBridge.cpp:71`) e `ArrangeImpl` (`Layout.cpp:372`) também passam de 80 linhas |
| B4 | Procede em parte | O README não mentia, omitia. Agora diz o que o editor não usa. O CHANGELOG e o BOOK, sim, estavam errados: diziam que `UIBuilder` e `Portal` eram usados em `statusbar_panel.hpp`. Corrigidos |
| B5 | Suspeita, sem prova | Falta um teste da biblioteca que mostre o glifo sumindo. O editor já está protegido |

**Defeito de comportamento:** nenhum provado.

**Erro dos autos (seção 8):** o `ctest` da engine inclui, sim, testes da SpriteUI: camadas e entrada, etapas de evolução, custo de quadro, divisor, guias de encaixe e escala (`apps/editor/CMakeLists.txt:683`). O que fica de fora é `test_main.cpp`, com as capturas, porque `SPRITEUI_BUILD_TESTS` é desligado em `cmake/Dependencies.cmake:133`.

**Erro do Juiz, sem efeito na sentença:** disse que os autos citam a lei 56; eles citam 47 e 55.

## 12. Plano, segunda versão (ainda não julgada; não entra em produção)

1. **Rodar antes:** compilar a SpriteUI à parte com `SPRITEUI_BUILD_TESTS=ON`, anotar o resultado e a contagem de verificações por executável. Sem isso, nada muda.
2. **B5:** escrever o teste: atlas de 10 px, texto pedido em 9,5, hífen de 0,95 px. O glifo tem de cobrir pelo menos um pixel. Se falhar, corrigir em `MakeQuad`; se passar, encerrar o item.
3. **`PortalManager`:** escrever teste de abrir, fechar e ordem de camadas.
4. **Testes grandes:** dividir por assunto, registrar cada arquivo novo em `third_party/SpriteUi/CMakeLists.txt`; a contagem de verificações não pode cair.
5. **Funções longas (seis):** quebrar uma por vez, com os testes do passo 1 iguais. `ProcessEvent` e `Process` primeiro, porque toda entrada passa por elas.
6. **Nove cabeçalhos:** manter. Têm teste e são parte pública da biblioteca. Remover só se o João pedir.
