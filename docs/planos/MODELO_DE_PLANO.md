# Modelo de plano

> Criado em 23/12/2026, a pedido do usuário: planos mais detalhados, com a necessidade conferida e divididos em etapas. Vale para todos os planos desta pasta.

A lei 3 pede no máximo 2 páginas por feature. Para ter mais detalhe sem quebrar a lei, o plano tem duas partes: uma **capa** curta e uma **ficha por etapa**. Cada ficha cabe em 2 páginas e pode ser executada por quem não leu o resto.

## Capa

1. **Objetivo:** o que o usuário passa a conseguir fazer, em até 3 frases.
2. **É necessário?** Prova no código ou medição de que o problema existe hoje, e o que acontece se nada for feito. Sem prova, a etapa vira "a medir" e não entra na fila.
3. **Estado real:** tabela com o que está pronto, o que está em parte e o que não existe, com arquivo e função. Número de linha só quando ajuda, porque envelhece.
4. **Fora do escopo**, e em qual plano está.
5. **Depende de** quais planos, etapas ou decisões do usuário.
6. **Etapas:** tabela com ordem, situação, tamanho (P, M ou G) e o que cada uma libera.
7. **Decisões do usuário**, com recomendação e consequência. Nunca escritas como já tomadas.

## Ficha de etapa

| Campo | Conteúdo |
|---|---|
| Objetivo | Um resultado que dá para ver ou medir |
| Por que agora | Prova da necessidade |
| Arquivos | Quem produz o dado, quem consome, o que muda e o que é novo |
| Passos | Numerados e pequenos; cada um deixa o projeto compilando |
| Testes | Nome, o que confere e por que falharia antes |
| Medição | Cena, API, número de antes e meta. "Não se aplica" só com motivo |
| Aceite | Lista de sim ou não, inclusive a conferência na tela |
| Riscos | O que pode quebrar e como se percebe |
| Como reverter | Opção desligada, caminho antigo mantido ou commit único |
| Leis | Só as que decidem algo nesta etapa |

## Regras

- Um assunto tem um dono só. Os outros planos apontam para ele.
- Item feito sai do plano e vai para o [CHANGELOG](../referencia/CHANGELOG.md). O texto antigo vai para `docs/finalizados/`, sem ser apagado.
- A ordem entre planos fica só no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md).
- Afirmação sobre API externa traz o link da documentação oficial.
- O que não foi conferido é marcado **não verificado**.

## Donos dos assuntos repetidos

Achados na [revisão de 23/12](../finalizados/REVISAO_PLANOS_2026-12-23.md).

| Assunto | Aparecia em | Dono |
|---|---|---|
| Ordem de trabalho | 00, 01, 12, 14 | 14 |
| Divisão do renderizador e render graph | 03, 12, 14, 15 | 03 |
| Divisão do editor | 01, 12, 14 | 01 |
| GI, `GiTemporal` e ajustes | 02, 03, 08, 12 | 08 |
| HDR e TAA | 03, 12, 17 | 03 |
| Animação | 05, 07, 10 | 10 |
| Prefabs | 05, 11 | 05 (o 11 só expõe comandos) |
| MCP | 05, 11 | 11 |
| Colisões que faltam | 00, 16 | 04 |

## Reestruturação

| Lote | Planos | O que sai |
|---|---|---|
| 1 | 14 e 00 | A ordem e o índice, primeiro, porque os outros apontam para eles |
| 2 | 03 (recebe o que falta do 15 e a etapa 8 do 12) e 08 (recebe o que falta do 02) | Render e GI |
| 3 | 01, 04 e 05 | Editor, ECS, física e ferramentas |
| 4 | 09, 10, 11 e 13 | Sprite, animação, MCP e Newtoon na GPU |
| 5 | 16 e 17 | Só as lacunas; continuam estudos |

**Situação em 23/12, 17:30:** lotes 1 a 4 escritos e conferidos por amostragem no código. Lote 5: 16 e 17 já têm etapas com testes, limites e decisões; nada mudou neles, e continuam esperando o usuário. Nenhum plano foi julgado pelo Juiz.

Arquivados em 23/12, com aceite do usuário: 02, 07 e 15. O 12 fica como registro das 10 etapas.
