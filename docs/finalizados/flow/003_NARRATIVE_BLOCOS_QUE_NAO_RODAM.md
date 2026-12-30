# Flow 003 — Narrative: blocos que o editor oferece e o Play não executa

Aberto em 24/12/2026, a partir do parecer parcial do [001](001_CANVAS_E_NARRATIVE_NO_CODIGO.md). Commit-base `a0d1326` mais as mudanças sem commit. **Vem antes de alinhar código e blocos:** não adianta alinhar com blocos que não rodam.

## 1. Pedido do João

"os blocos e o codigo devem conversar e estarem sempre alinhados." e "quero que o codigo possa conversar com o narrative. receber eventos e disparar eventos para os blocos."

## 2. Defeitos

| # | Defeito | Prova | Conferido por quem coordena |
|---|---|---|---|
| N1 | O Play recusa blocos que o editor oferece (`TOOL-E200 tipo de no desconhecido`) | `narrative.hpp:200`; o editor oferece 34 tipos em `narrative_model.hpp:25` | Sim, lendo a recusa e contando os tipos usados nas amostras |
| N2 | Das 30 amostras, 16 são recusadas e 14 geram 0 instruções | Programa do Flow com o `Compiler` real | Não repetido |
| N3 | O C++ gerado chama `sendEvent` sem o alvo, `destroyObject` sem o atraso e `setPosition` sem o nome | `narrative_codegen.hpp:229`, `:237`, `:240` | Sim, por leitura. Não compila em 12 amostras segundo o Flow |
| N4 | Vários blocos geram só uma linha de log (`action`, `spawn`, `create`) | `narrative_codegen.hpp:230-235` | Sim, por leitura |
| N5 | Clique de botão e `emit` de bloco não chegam a script | `scene_logic.cpp:64`, `editor_state.hpp:3734` | Não conferido |

O teste atual só procura textos no código gerado; por isso passava.

## 3. O que decidir na fase 1 (só leitura)

1. Por que 14 amostras geram 0 instruções: defeito das amostras, do compilador ou do formato salvo pelo editor?
2. Um caminho só: o grafo roda pelo interpretador (`engine/narrative`) ou pelo C++ gerado? Hoje há dois, com comportamentos diferentes. Recomendar um, com custo por quadro e efeito em quem já tem grafo salvo.
3. Tabela dos 34 tipos: executa, só registra log, ou é recusado; e a chamada equivalente em `tool::Object`.
4. Bloco que ainda não executa: some do menu ou aparece marcado? Nunca falha em silêncio.

## 4. Aceite

- Teste que compila **e executa** as 30 amostras e confere o efeito, não o texto. Tem de falhar antes da correção.
- Todo tipo oferecido no menu executa ou avisa com clareza.
- Evento de bloco chega a script e evento de script chega a bloco, com teste.
- Grafo salvo que funciona hoje continua igual.

## 5. Ordem

Depois das etapas 1 a 5 do [002](../../flow/002_OBJETOS_E_COMPONENTES.md), porque os blocos vão usar as mesmas funções.

## 6. Parecer

(a preencher pelo Flow)
