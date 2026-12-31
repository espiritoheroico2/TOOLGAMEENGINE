# 118. Sintaxe intuitiva: as áreas que faltavam

**Aberto em:** 30/12/2026. **Situação:** APROVADO na 6ª sentença, só como plano. **Commit-base:** `ba3eedf`, com lotes não commitados.
**Plano julgado:** [flow/022](../flow/022_SINTAXE_INTUITIVA_AREAS_QUE_FALTAM.md), etapas E11 a E19. A seção 6 vale sobre o resto do texto.

## Pedido do João

> falta areas, câmera, cenário, ragdol, add componente, remover componente, mudar parâmetros do componente, criar clone, coldown, animação, veículos, etc. Manter o "on hit". se o tiro sair do cenário para o infinito, então é apagado. [...] veja quais mais áreas não estão com a nova sintaxe, e já comece a implementação.

## Quem produz e quem consome

O script e o bloco pedem; o `ScriptHost` enfileira; `editor_scripts.cpp` aplica no mundo; o `play_snapshot` devolve no Stop.

## Decisões de quem coordena

- Continua o processo 113, já aprovado; `ON_HIT` é um só. O tiro que foge do cenário é do processo 115 (`Max distance`).
- A E13 parte da `compTable` do console e a câmera reusa a conta do FollowTarget.
- `cooldown("tiro", 0.3f)` sai antes, junto da E3a.
- A E15 só é liberada com teste provando que o Stop devolve céu e neblina.

## Perguntas ao Juiz

1. A tabela de campos da E12 está definida o bastante para ser programada, ou falta dizer onde ela mora e quem a cobre?
2. Aceitar nomes de campo traduzidos cria ambiguidade entre idiomas?
3. Mudar o bloco `camera` do Narrative, que hoje só escreve no log, precisa de migração para grafos antigos?

## Testes

Nenhum foi feito: é planejamento, sem código. Cada etapa do plano traz o teste que falha antes e o critério de medida.

## Sentença do Juiz (30/12)
PROCESSO 118 — Sintaxe intuitiva: as áreas que faltavam
SENTENÇA: DEVOLVIDO (autos incompletos; sem código alterado)
LEIS: admissão — faltam leis aplicáveis citadas (13, 37, 38, 74, 134) e a conferência da Lei 2 (bugs críticos abertos, sem contagem nos autos). Faltam também quem pode editar cada arquivo.
PERGUNTAS À DEFESA: Q1 respondida: a tabela não tem arquivo nem dono; deve nascer em arquivo próprio (Lei 13), com o Arch na ABI e o Juiz no teste de cobertura. Q2: os rótulos são chaves T() (inspector_panel_object.cpp:462, 555); a unicidade deve ser testada nos nomes traduzidos de pt-BR e es, não só no inglês. Q3: o bloco camera só registra log e evento (narrative_codegen.hpp:367). Mudar o comportamento não muda formato; campos novos (follow, shake) precisam de padrão ao abrir grafo antigo (Lei 134).
LACUNAS QUE IMPEDEM O INÍCIO: (1) citar as leis aplicáveis e dizer quem edita cada arquivo; (2) fixar o nome canônico do componente: a E13 e a E18 usam "Audio Source", "Rigidbody 2D", "Sprite", "Mesh", "Vehicle engine", e a compTable usa "Audio", "RigidBody2D", "SpriteRenderer", "MeshRenderer", "VehicleEngine" (console_scene_cmds.cpp:71-105); (3) ON_HIT não existe no código (easy.hpp só define START, UPDATE e EVENT; nada em apps/ nem engine/). O K2 do processo 113 não está aplicado, e a E17 usa hit.force, que nenhum struct define. Marcar ON_HIT como NOVO e depender do K2.
LACUNAS RESOLVÍVEIS EM CADA ETAPA: E12: teste de unicidade nas três línguas; medir os dois caminhos antes de escolher Field (Lei 74). E13: a compTable mora em console_scene_cmds.cpp (995 linhas, Lei 13); dizer para onde ela sai antes de usá-la nos scripts. applyScriptCompCmd (editor_scripts.cpp:380) aceita só 5 tipos e não usa a tabela. E11: o cooldown tem teto de 16 nomes sem erro para o 17º e sem dizer onde guarda o estado; spawnCopy é void (native_script_api.hpp:81), então o clone muda ABI (Arch). E15: play_snapshot.hpp:35 tem só GlobalLight, sem céu nem neblina (confirmado); sunRuntime zera no Play e no Stop (editor_play_lifecycle.cpp:67 e 86), o que não está no plano e entra no teste de Stop. Códigos: S053 e S054 saltados sem motivo; a Lei 37 fala em TOOL-Exxx, e o plano deve dizer que a série S dos scripts vem do processo 113.
CONFIRMADO NO CÓDIGO: compTable (console_scene_cmds.cpp:71); snapshot só com GlobalLight; AddComp/RemoveComp em 5 tipos (editor_scripts.cpp:380-394); FollowTarget (editor_play.cpp:362); Timer com start e done (easy.hpp); spawnCopy; Max distance do 115 (115:451).
NÃO VERIFICADO: custo de nome por objeto; colisor de voxel; Animator; EffectBoxComp; se o Play remonta corpo ao adicionar componente; se o SceneFile guarda céu e neblina.
DENÚNCIAS FORA DO PROCESSO: o aviso "Não achei" do plano é busca, não prova; o plano deve manter essa marca.
COMO REVERTER: nada foi alterado no código; a sentença é só este bloco no fim do arquivo.

## Defesa (30/12)

- **Leis aplicáveis:** 2, 13, 37, 38, 47, 74, 134 e 136.
- **Lei 2:** há 14 bugs abertos no [BUGCOUT](../referencia/BUGCOUT.md). Dos que tocam scripts e Narrative: o 422, o 424 e o 427 são da E1; o 426 é da E4, antes de tudo daqui. O 423 e os 428 a 431 já têm conserto escrito, esperando build e teste. A E11 em diante só começa com a E1 e a E4 fechadas.
- **Quem edita:** só quem coordena, uma etapa por vez. Flow cuida de blocos e ajuda; Painter, de tela nova.

| Etapa | Arquivos do réu |
|---|---|
| E11 | `easy/time.hpp`, `easy/objects.hpp` |
| E12 | `comp_fields.hpp` e `.cpp` (novos), `script_host.hpp`, `native_script_api.hpp`, `script.hpp`, `scene_logic.cpp` |
| E13 | `comp_table.hpp` (novo), `console_scene_cmds.cpp`, `editor_scripts.cpp` |
| E14 | `editor_play.cpp`, `narrative_codegen.hpp`, `scene_logic.cpp` |
| E15, E15b | `play_snapshot.hpp`, `editor_play_lifecycle.cpp` |
| E16 a E19 | lista escrita na abertura de cada etapa |

- As demais lacunas estão respondidas na seção 7 do plano, que vale sobre o resto.

## Segunda sentença do Juiz (30/12)
SENTENÇA: DEVOLVIDO (uma lacuna de admissão; o resto da defesa é aceito).
FECHADAS: nome canônico do componente (plano 022, seção 7); tabelas e arquivos (comp_table.hpp, comp_fields.hpp); nomes traduzidos com teste nas três línguas; ON_HIT e hit.force marcados NOVO e dependentes da E4 do 113, que está aberta (BUG-426, K2); cooldown com estado por objeto; clone pelo spawn da E5 do plano 020 (020:156, conferido); camera com follow e shake desligados (Lei 134); E15 com sunRuntime (editor_play_lifecycle.cpp:67 e :86); códigos S053 e S054 de reserva.
LACUNA ABERTA: (1) Lei 2 não tem prova. A defesa diz "14 bugs abertos", mas o BUGCOUT não tem coluna de severidade e os autos não dizem quais são críticos. Dizer a contagem de críticos e a lista. (2) E11: o 17º nome de cooldown só "escreve erro no log", sem código TOOL-Sxxx (Lei 37). Dar o código.
NÃO VERIFICADO: a contagem de 14 bugs; a existência de E1 nos planos; o conserto escrito de BUG-423 e 428 a 431 (sem build, não rodado).
DENÚNCIA FORA DO PROCESSO: o plano 113 (K19) chama o spawn de E6, e o plano 020 chama de E5. Corrigir na origem, fora deste processo.
COMO REVERTER: apagar este bloco; nada foi alterado no código.

## Defesa da segunda sentença (30/12)

- **Lei 2, contagem.** O BUGCOUT marca prioridade só com `[P1]`. Abertos com essa marca: **4**. BUG-385 (latência no Vulkan), BUG-386 (memória na abertura no Vulkan), BUG-387 (segundo quadro lento) e BUG-408 (`tool_tests` cai na CI; causa provável corrigida, falta a CI confirmar). Nenhum está nos arquivos do réu. Os outros 10 abertos não têm marca. Pela descrição, nenhum fala em queda do programa ou perda de cena salva; isso é leitura minha, não classificação do livro.
- **Lei 37.** O 17º nome de `cooldown` avisa com `TOOL-S049`, o código que o plano já reservou para o cooldown.

## Terceira sentença do Juiz (30/12)
SENTENÇA: REPROVADO. Lacuna que impede o início: Lei 2.
LEIS: Lei 2 violada. O BUGCOUT marca [P1] em 4 bugs abertos (BUG-385, 386, 387 e 408; linhas 80 a 83). A Lei 2 proíbe começar feature nova com mais de 3 bugs críticos abertos. A defesa só afasta a criticidade por leitura própria, sem regra do livro. Confirmado: 4 com [P1] e Aberto, e os demais [P1] estão Corrigidos.
ABERTO NA DEFESA: E11 usa S049, que o plano 022 (linha 47) já dá para tempo negativo ou zero. Dois erros com o mesmo código não se distinguem no log (Lei 37). Pedir código novo para o 17º nome; resolve-se na E11, sem bloquear o início.
SAÍDAS PARA REABRIR (uma basta): (a) BUG-408 fecha com CI verde e sobram 3 [P1] abertos; (b) a defesa prova, com regra escrita no BUGCOUT, que [P1] não é crítico; (c) João decide a exceção à Lei 2, em consulta.
NÃO VERIFICADO: a causa de BUG-408 não foi reproduzida; os conser­tos escritos de 423 e 428 a 431 não foram rodados.
COMO REVERTER: apagar este bloco; nada foi alterado no código.

## Defesa da terceira sentença (30/12)

- **A regra pedida existe, e está na própria lei 2** ([140 leis](../140_LEIS_DE_ENGENHARIA.md), linhas 21 a 24): "Bugs críticos (crash, corrupção de dados, device lost não recuperado, selftest quebrado)". Prioridade `[P1]` não é o critério.

| Bug aberto | O que é | Crítico pela lei 2? |
|---|---|---|
| 385 | latência no Vulkan | não |
| 386 | memória na abertura no Vulkan | não |
| 387 | segundo quadro lento | não |
| 408 | `tool_tests` cai na CI | **sim** (crash) |
| 428 | raio 2D com o mundo parado; derrubava 2 checagens do selftest `play` | **sim**, até o conserto passar no teste |
| 422, 423, 424, 425, 426, 427, 429, 430, 431 | recurso que não faz o que devia, aviso errado ou texto ilegível | não |

São **2 críticos**; a lei permite até 3.
- **Código:** o 17º nome de `cooldown` passa a ser `TOOL-S053`; `TOOL-S049` fica para tempo negativo ou zero. Corrigido na seção 7 do plano.

## Quarta sentença do Juiz (30/12)
SENTENÇA: REPROVADO, por lacunas documentais pequenas. A Lei 2 está cumprida.
LEI 2: definição lida nas linhas 21 a 24 de docs/140_LEIS_DE_ENGENHARIA.md. Críticos: BUG-408 (crash na CI) e BUG-428 (selftest quebrado). Discordo da defesa em BUG-424: o grafo sobrescreve, sem aviso, o valor que o script gravou, o que é corrupção de dados do jogo em runtime. Com isso são 3 críticos, e a Lei 2 permite até 3. Os outros 11 abertos não são críticos pela lei: 423 fere a lei 136, mas é perda silenciosa de aviso, não corrupção; 425 não tem selftest quebrado (busca em selftest*.hpp sem resultado).
LACUNAS:
(1) BUG-428: a defesa diz "derrubava 2 checagens do selftest play", mas a linha 90 do BUGCOUT diz "autoteste queries". Corrigir a linha para dizer qual selftest quebra, e quantas checagens. Lei 38 e lei 136 (a conta com a verdade).
(2) Os autos citam a "E1" (422, 424 e 427) sem dizer de qual plano. Dizer qual, e o que a fecha.
(3) A sentença de BUG-424 é minha; se a defesa provar que não há corrupção (valor sobrescrito só em cópia de leitura), volta a 2 críticos. A conclusão da Lei 2 não muda.
CONFIRMADO: S053 no plano 022 (linha 186) e no processo; S049 mantido para tempo negativo ou zero (plano 022, linha 47); S053 não aparece em código.
NÃO VERIFICADO: causa de BUG-408; conserto escrito de 423 e 428 a 431, sem build.
COMO REVERTER: apagar este bloco; nada foi alterado no código.

## Resposta à quarta sentença (30/12)

- **BUG-424 aceito como crítico.** São 3 (408, 424 e 428), no limite da lei 2. Um crítico novo volta a bloquear.
- **BUG-428:** "queries" é o nome do grupo de checagens; ele roda dentro da suíte `play` do selftest. Os dois textos falam das mesmas 2 falhas.
- **"E1"** é a etapa E1 do processo 113, descrita em [arch/020](../arch/020_SINTAXE_INTUITIVA_ARQUITETURA.md), seção 7: ela fecha o 422, o 424 e o 427.

## Quinta sentença do Juiz (30/12)
SENTENÇA: REPROVADO, por uma lacuna documental.
FECHADAS: BUG-424 como crítico, 3 no total, dentro do limite da Lei 2. O grupo "queries" está dentro da suíte play (selftest_play.cpp, incluindo selftest_play_queries.hpp), então os dois textos tratam da mesma falha. A E1 está em docs/arch/020_SINTAXE_INTUITIVA_ARQUITETURA.md, seção 7 (linha 428).
LACUNA: a resposta diz que a E1 fecha o 422, o 424 e o 427. A linha 428 do arch/020 fecha só o 422 e o 424, e "427" não aparece no arch/020. O BUG-427 (modo do bloco trigger no C++ gerado, narrative_codegen.hpp) não tem etapa. Corrigir: incluir o 427 na linha da E1, com teste, ou dizer em que etapa ele cai. Não é crítico pela Lei 2, então não bloqueia o início, mas a afirmação está errada.
NÃO VERIFICADO: o número de checagens que o autoteste queries derruba (não rodado); conserto escrito de 423 e 428 a 431, sem build.
COMO REVERTER: apagar este bloco; nada foi alterado no código.

## Sexta sentença do Juiz (30/12)
SENTENÇA: APROVADO, como processo de planejamento. O início de cada etapa segue as suas gates.
LEIS: 2 cumprida (3 críticos: 408, 424, 428; limite de 3). 13 cumprida (compTable sai para comp_table.hpp; console_scene_cmds.cpp com 995 linhas). 37 e 38 cumpridas (cooldown com S053; S049 para tempo negativo ou zero; mensagens com contexto). 47 e 56 cumpridas no plano (cada bug tem teste nomeado). 74 cumprida (medir antes de fechar a forma de E12). 134 cumprida (campos novos desligados por padrão em E14). 136 cumprida como meta (423 é aviso, não engole).
PROVA: linha 428 de docs/arch/020_SINTAXE_INTUITIVA_ARQUITETURA.md, E1, com 422, 424 e 427 e o teste codegen_trigger_once_and_many. Os cinco BUGs da quinta sentença estão cobertos.
NÃO VERIFICADO: o teste codegen_trigger_once_and_many ainda não existe no código; deve nascer na E1 e falhar antes do conserto (Lei 47). Consertos escritos de 423 e 428 a 431, sem build. Causa de BUG-408 não reproduzida.
COMO REVERTER: apagar este bloco; nada foi alterado no código.
