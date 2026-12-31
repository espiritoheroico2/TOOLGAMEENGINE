# 117. Limites de RAM, CPU e VRAM, vazamento e escala até 1 milhão

**Aberto em:** 30/12/2026. **Situação:** APROVADO na 3ª sentença, só como plano. **Commit-base:** `ba3eedf`, com lotes não commitados.
**Plano julgado:** [arch/022](../arch/022_LIMITES_DE_RECURSOS_E_ESCALA.md).

## Pedido do João

> O objetivo de 1 milhão de objetos ainda é uma meta [...] Criar 10 mil, 50 mil, 500mil. Enfim. O máximo, lembrando que agora temos 32gb de ram, então coloque um limitador de memória ram, núcleos de cpu e memória de vram, isso é útil para criar requisitos para os jogos e fazer testes controlados, além de evitar vazamentos de memória.

## Quem produz e quem consome

O projeto produz o orçamento; o lançador o aplica ao processo de teste; o monitor mede; o relatório e os avisos do editor consomem.

## Decisões de quem coordena

- O teto de RAM e de núcleos vale no processo de teste, nunca no editor: ali uma alocação recusada derrubaria o trabalho aberto.
- VRAM é orçamento da engine, com aviso. Não é apresentada como teto do Windows.
- S1 (medir) vem antes de qualquer otimização de escala, dentro de um processo com teto, para não travar o PC.
- Os números de escala do plano são antigos e não servem de prova.
- Uma cena salva aceita até 100 mil objetos (`apps/editor/scene_limits.hpp`); subir isso é a S6, só com medida.

## Perguntas ao Juiz

1. Recusar textura acima do orçamento de VRAM, com textura de falta e aviso, respeita a lei 136?
2. O filho reprovado por falta de memória deixa arquivo pela metade em algum lugar?
3. O detector de vazamento prova que ele mesmo funciona?

## Testes

Nenhum foi feito: é planejamento, sem código. Cada etapa do plano traz o teste que falha antes e o critério de medida.

## Sentença do Juiz

SENTENÇA: **DEVOLVIDO**. Autos incompletos (rito, item 1).

Faltam nos autos: leis aplicáveis (nenhuma citada; ver abaixo); quem pode editar o quê (não listado); lista de arquivos do réu por etapa; comandos reproduzíveis das provas (só linhas citadas, sem comando); commit-base fixo para a medição (o plano cita `ba3eedf` com lotes não commitados).

Conferido no código (leitura, sem build): `sysmon.hpp` (:306-319 RAM, :317 working set, :344-353 VRAM), `parallel.hpp` (:52-63 `threadBudget`, :61 `hardware_concurrency`, :88 `setMaxActiveThreads`), `scene_limits.hpp:12` (100 mil). Todas as afirmações batem.

Leis aplicáveis que o processo esqueceu: 13, 34, 36, 37, 38, 47, 74, 85, 130, 132, 133, 134 (campo novo de orçamento no projeto), 136.

Perguntas da defesa:
1. Recusar textura acima do VRAM com textura de falta respeita a 136? Sim, desde que a recusa grave `TOOL-Exxx` com contexto (lei 38: textura, tamanho, orçamento, uso). Não é `catch` silencioso. Lei 132 também cumprida. Lacuna da L4: o texto do log ainda não está escrito.
2. Filho reprovado deixa arquivo pela metade? O plano não diz onde o filho grava o relatório nem como limpa a pasta temporária. Lacuna da L2: gravação em temporário com troca atômica, e limpeza ao sair.
3. O detector prova que funciona? Sim, o plano prevê vazamento plantado em cópia fora do repositório (lei 47), e a L3 exige 50 ciclos limpos sem reprovar. Falta calibrar o limiar de 0,2 MB por ciclo e dizer que a build Debug dos testes não substitui o `Projeto Final/ToolEditor.exe` Release.

Bloqueiam o início (antes de L1 e L2):
- Autos completos (as lacunas acima).
- S1 depende de L1 (medir commit) e de L2 (rodar dentro de job com teto). Ordem não declarada no plano.
- S1 precisa de commit-base fixo e do instrumento de medição da lei 74 (Profiler ou timestamps de GPU), citado só como "plano 04".

Resolvíveis em cada etapa:
- L1: o orçamento salvo no projeto precisa tolerar chave ausente (lei 134); definir a amostra de commit fora da linha principal.
- L2: gravação atômica e limpeza do temporário; funções do lançador abaixo de 80 linhas (lei 34); handles com RAII (lei 36).
- L3: limiar calibrado; build Debug dos testes só em pasta própria, sem tocar o Release do editor.
- L4: log `TOOL-Exxx` com contexto (lei 38).
- S2 a S6: critérios de medida como estão no plano; cada um com seu teste nomeado.

Não verificado: nada foi medido nem compilado. Os caminhos de `world.hpp`, `editor_hier.cpp`, `components.hpp` e `wb_ai_runtime.hpp` batem com o plano; o plano 021 é `docs/arch/021_IA_NAVEGACAO_E_VISAO.md`.

Denúncias fora do processo: nenhuma.

Como reverter: apagar este bloco final do arquivo.

## Defesa (30/12)

- **Leis aplicáveis:** 13, 34, 36, 37, 38, 47, 74, 85, 130, 132, 133, 134 e 136.
- **Quem edita:** só quem coordena, uma etapa por vez. O botão e o painel (L1 e L2) pedem plano do Painter.

| Etapa | Arquivos do réu |
|---|---|
| L1 | `engine/core/include/tool/core/resource_limits.hpp` (novo), `apps/editor/sysmon.hpp`, `apps/editor/project.hpp` (1.188 linhas: leitura do orçamento em arquivo próprio), `tests/` |
| L2 | o mesmo cabeçalho, com o lançador em `.cpp` próprio, e `tests/` |
| L3 | arquivo novo de comandos `perf.leak` no editor |
| L4 | `engine/render`, contagem em arquivo próprio |
| S1 | nenhum arquivo de produção: só bancada e relatório |
| S2 a S6 | lista própria, escrita depois da S1, pelo que ela mostrar |

- **Provas:** `ctest --test-dir out -C Release -R <teste nomeado>`; na S1, a bancada com `--instances`, `--ecs-mover` e as opções de `bench_cli.hpp`.
- **Demais lacunas:** respondidas na seção 9 do plano, que vale sobre o resto.

## Segunda sentença do Juiz

SENTENÇA: **REPROVADO** (lacunas de etapa, sem bloquear o rito de autos).

Bloqueios de início fechados: autos (leis, arquivos, quem edita, provas), ordem L1, L2, S1, base medida (commit, SHA-256, mediana de 3), gravação atômica com `relatorio.json.tmp` e limpeza do temporário, texto do aviso de VRAM.

Lacunas que o plano ainda tem, a resolver antes de cada etapa:
- L1: `apps/editor/project.hpp` tem 1.188 linhas (lei 13, limite 1.200). O plano não diz quantas linhas entram nele. Antes de L1: declarar o teto de linhas ou mover a leitura do orçamento para fora.
- L1 (botão e painel): sem plano do Painter em `docs/painter/` (regra do Painter). A parte de biblioteca pode seguir; a de UI espera o plano.
- L4: código `TOOL-Exxx` "reservado ao programar". Lei 37 pede o código. Antes de L4: registrar o código.

LEIS: 13, 37, 38, 36, 34, 132, 133, 134, 136 cumpridas no texto; 13 e 37 com lacuna acima.
NÃO VERIFICADO: nada medido ou compilado. Contagem de linhas de `project.hpp` lida agora (1188); `bench_cli.hpp` e `--instances` existem.
COMO REVERTER: apagar este bloco final.

## Terceira sentença do Juiz

SENTENÇA: **APROVADO** (plano arch/022, seção 10). Lacunas da segunda sentença fechadas:
- `project.hpp`: no máximo 2 linhas, até 1.190 (lei 13). Leitura e validação em `resource_budget.hpp` novo. Fechado.
- Tela: L1 e L2 só biblioteca, console e avisos no Console; botão e painel esperam plano do Painter aprovado (fora do escopo de aprovação). Fechado.
- Códigos `TOOL-W250` a `TOOL-W253` e `TOOL-E250`, `TOOL-E251`: nenhum uso fora do plano (busca de 30/12). Fechado.

NÃO VERIFICADO: nada medido ou compilado. A aprovação vale para o plano, não para o código: cada etapa é julgada ao ser executada, com teste que falha antes.
COMO REVERTER: apagar este bloco final.
