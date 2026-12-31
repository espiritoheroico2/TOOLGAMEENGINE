# Flow 021 - Blocos da sintaxe intuitiva (Narrative)

Companheiro do [020](020_SINTAXE_INTUITIVA.md). Etapas e ordem: seção 7 do Arch. **Só leitura de código: nada foi compilado nem rodado.** Os testes abaixo ainda não existem.

## Regra de ouro

Para cada bloco, o grafo no Play e o C++ gerado fazem a mesma coisa. Exemplo: a porta abre quando `chaves >= 1`. Um script dá a chave; o bloco Compare tem de ver essa chave nos dois jeitos de rodar.

## O que já existe (conferido)

- 33 blocos (`NarrativeModel::nodeTypes`). Nome na tela: `tipo [id]`, em inglês. **Nenhum bloco novo para timer, delay, colisão ou trigger**: já existem.
- No Inspector, `collision`, `timer` e `input` só mostram o `id`: `event`, `seconds` e `key` só se editam no `.json` (`narrative_panel.hpp`, `propertyRows`).
- O grafo no Play recebe `send`, `Create` e a ferramenta On Collision. **Contato de física vai só para os scripts** (`deliverContacts`), então o bloco `collision` não dispara com batida de verdade; no C++ gerado dispara.
- O C++ gerado ignora o `mode` (oneshot/session): o `trigger` dispara sempre. No Play o padrão dele é uma vez.
- O teste de paridade que existe (`selftest_scripts.hpp`, "narrative parity") roda só o C++ gerado.

## Teste comum (E1 cria, as outras usam)

`paridade(grafo, passos, o_que_ler)` no selftest do editor: roda o grafo no Play, restaura a cena, roda o C++ gerado, compara variáveis e posições. Cada bloco novo ou mudado tem um caso. Em `test_narrative.cpp`, um teste do texto gerado (não precisa de compilador).

## E1 - o C++ gerado lê a variável atual

Nenhum bloco muda de nome, entrada ou saída.

| Bloco | Entradas > saídas | C++ que passa a gerar | Teste que falha hoje |
|---|---|---|---|
| `compare`, `onvar` (BUG-424) | `var`, `op`, `value` > condição / fluxo | `gState.v_x = ctx->varGet(ctx->host, "x", gState.v_x);` antes de comparar | script escreve `chaves = 1`; o grafo tem de abrir a porta nos dois |
| `add`, `damage`, `set`, `getParam` | `var`, `value` > fluxo | a mesma leitura antes de somar ou subtrair | script põe `hp = 50`; `damage 10` dá 40 (hoje o C++ parte da cópia) |
| `emit` (BUG-422) | `event`, `target` > fluxo | sem mudança; **o Play** passa a respeitar `target` | dois objetos; só o alvo recebe |

- `target` hoje só existe no `.json`: o Inspector ganha o campo. Vazio = todos, como hoje.
- `damage` de variável não declarada no grafo vira ação no Play e variável no C++: o caso entra no teste.
- O `mode` ignorado pelo C++ é BUG-427 (BUGCOUT.md:88), corrigido na E1 (decisão 6 do 113), com teste (`oneshot` disparado duas vezes roda uma).

## E4 - colisão com ponto, normal, força e último objeto

Primeiro o que falta (BUG-426, [BUGCOUT](../referencia/BUGCOUT.md)): o contato de física chega ao grafo (`enter:Nome` e `exit:Nome`), como já chega ao script.

| Bloco `collision` | Campo na tela | O que faz |
|---|---|---|
| entrada | `event` | `enter:Moeda` ou `exit:Moeda` (hoje só no `.json`) |
| entrada | `object` (novo) | de quem é a batida; vazio = qualquer um, como na ferramenta hoje |
| saída | fluxo | como hoje |
| saída (nova, opcional) | `force to variable` | grava a força numa variável |
| saída (nova, opcional) | `point to variables` | prefixo `p`: grava `p_x`, `p_y`, `p_z` |
| saída (nova, opcional) | `normal to variables` | idem |

- **Último objeto:** as variáveis do grafo só guardam número. Por isso o nome não vira variável: o campo de alvo das ações aceita `@other` (`destroy @other`). Fora de um fluxo de colisão, avisa e não faz nada.
- **C++ gerado:** `strcmp` do evento como hoje; dados e `@other` lidos pela ABI do `Hit`, na forma que o Arch definir. No C++ a batida é sempre a do dono do script: `object` diferente dele gera aviso ao gerar.
- `trigger` continua sendo "recado com este nome". Zona de física usa o bloco `collision`.
- **Testes:** caixa caindo dispara o bloco uma vez nos dois (hoje o Play não dispara); 2D e 3D; força maior que zero; `destroy @other` apaga o certo; apagar quem encosta dispara `exit:`.
- **Mudança de comportamento:** grafo antigo com `collision` e `event` `enter:X` passa a disparar no Play. É a correção, mas vai para a ajuda e o changelog.

## E6 - recado com número, "Chamar script" e timer

| Bloco | Na tela | Entradas > saídas | Play | C++ gerado |
|---|---|---|---|---|
| **novo** `call` (o "Chamar script" do Arch) | `call [call1]` | `object` (vazio = todos), `event`, `number` ou `variable` > fluxo | reusa a ação `send`, com o número; sem opcode novo | envio com número pela ABI da E6 |
| `trigger` (campo novo) | `number to variable` | o `ev.number` do recado > variável do grafo | grava a variável **antes** de o fluxo começar | lê o número pela ABI e faz `varSet` |

- O número viaja como número, nunca colado no texto do evento (nome de objeto com `|` ou `:` quebraria).
- Campo vazio = nada muda. A ação `send` antiga continua valendo, sem número.
- **Timer:** `timer` (repete) e `delay` (espera) já cobrem `every` e `after`. Não há bloco novo; só ganham o campo `seconds` no Inspector. `cancel` não ganha bloco nesta leva.
- **Testes:** `call` com 10 chega ao `ON_EVENT` com `ev.number == 10`; script manda 7 e o `compare` depois do `trigger` vê 7; `timer` de 0,5 s dispara 4 vezes em 2 s nos dois.

## E8 - catálogo

Nenhum bloco novo. A tabela do catálogo ganha a coluna "bloco do Narrative".

- Cada um dos blocos aparece em uma linha, ou está marcado "sem equivalente em C++". **Teste:** percorre `nodeTypes()` e falha se faltar algum.
- `audio`, `ui`, `camera`, `dialogue`, `quest`, `material` e `particle` têm partes que no Play só escrevem no log (`Editor::narrativeAction`): a linha diz o que faz de verdade, medido pelo teste de paridade, não pelo nome do bloco.
- `script.api` devolve a mesma tabela ao MCP.

## Paleta e ajuda, por etapa

| Etapa | Paleta / painel | Ajuda (`narrative` em `help_windows.hpp`, EN e PT) |
|---|---|---|
| E1 | campo `target` no `emit` | "variável que o script muda, o grafo enxerga", nos dois jeitos |
| E4 | campos do `collision` | exemplo da moeda com `@other` |
| E6 | bloco `call`, campo do `trigger`, `seconds` e `key` | exemplo do cofre; diferença entre `timer` e `delay` |
| E8 | nada | link para a tabela do catálogo |

- Textos novos com `editor::T` entram em `pt-BR.json` e `es.json`.
- **Lei 129:** campo novo passa por `sanitizeIdent` ou `escapeCppString` antes de virar código. Teste: aspas, barra e quebra de linha em `event`, `object` e `variable` geram C++ que compila.
- Códigos `TOOL-Sxxx` dos avisos: reservados por quem abrir a etapa, em `ERROS_SCRIPT.md`.

## Grafos antigos

Campo novo é opcional e tem o comportamento de hoje quando falta. Nenhum tipo é renomeado. A versão do grafo continua 1. **Teste por etapa:** os 30 exemplos de `assets/samples/narrative_flows` compilam e geram C++ (o teste já existe), e o resultado no Play não muda (`narr_30_samples_runtime_effects`). Grafo com `call` não abre em editor antigo: falha com "tipo de nó desconhecido".

## O que NÃO muda

- **Animator:** estados, transições e parâmetros iguais. Nenhuma etapa acima escreve parâmetro pelo Narrative.
- **Shader Nodes:** nenhum nó nem HLSL gerado muda. Material por script usa os parâmetros que já existem.

## Não verificado

As divergências de "O que já existe" foram lidas, não reproduzidas, e BUG-422, 424, 426 e 427 estão no BUGCOUT. A ABI de colisão, número e `@other` é do Arch. O custo de levar contatos ao grafo não foi medido (teste com 500 corpos da E4).

## Decisões de quem coordena (30/12/2026)

- **Bloco `input`:** ganha o campo da tecla ou ação no Inspector na **E6**, com o `timer`. Teste: grafo com a tecla escolhida no Inspector dispara no Play e no C++ gerado.
- **`@other`:** a forma está em `arch/020`, fim da seção 6.4; aviso `TOOL-S045`. Bloco desconhecido em versão antiga: `TOOL-S046`.
- **Contato** é a batida física entre corpos (E4). **Toque** é o dedo na tela e não muda neste plano.
