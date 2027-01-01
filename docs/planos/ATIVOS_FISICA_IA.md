# Ativos: FISICA_IA (física, ECS, projéteis, partículas e IA)

> Gerado pelo Arch em 2026-12-31 a partir de `docs/processos`, `docs/flow`, `docs/arch` e `docs/planos`. Só pendências reais. Partículas ficam aqui porque são simulação, não luz (a luz de partículas fica em LIGHTPRISM).

## 1. Pendências reais

| # | Pendência | Origem | Arquivos | Critério de pronto |
|---|---|---|---|---|
| F1 | **Newtoon, sentença que falta**: fechar a seção 13 do processo 005 (item A3 do plano 14). Juntas, ragdoll e carro ficam; não remover (decisão do João, memória de 23/12) | 005, 14 (A3), 004 (biblioteca, aberto em 24/12) | `engine/` Newtoon (a localizar por símbolo) | Sentença aprovada; cena prática rodando na tela (memória do João: teste de juntas = cena prática) |
| F2 | **ECS, etapas 3 e 4** (cópia completa, cena grande sem perda, laço seguro, avisos): etapas 1, 2 e 5 feitas no build 33. Falta medir o custo | 022 (código reprovado, plano aprovado), planos/22 | `engine/` ECS | Etapas 3 e 4 com teste; custo medido antes e depois |
| F3 | **Projétil no Play** (BUG-425): `Projectile` não funciona no Play. `ProjectileComp` existe em 15 arquivos. Reaberto no processo 115 (PN-18). O 115 marca como não verificado se `ObjectFactory::duplicate` copia `ProjectileComp` | 115, 121 (próxima leva, item 2) | `ProjectileComp` (15 arquivos) | Atira no Play; teste no selftest; Juiz aprova |
| F4 | **Dois sistemas de partículas** (`engine/particles` e `engine/particles_ecs`): consulta ao João, mérito fechado em 26/12, nenhum código mudou | 035, flow/010 | `engine/particles/`, `engine/particles_ecs/` | Decisão do João; um sistema só ou dois com fronteira |
| F5 | **Partículas com imagem, shader e malha** (PN-12): plano aprovado, aguarda decisões do João sobre alpha e instancing | 045, planos/24 (flow/014 absorvido) | `engine/particles/` | Decisões do João; código por etapa |
| F6 | **Próxima leva: som, consultas de física e bibliotecas** (B1 a B8): BUGCOUT com 4 abertos (385, 386, 387 e 408). O 408 espera o commit do João. Casts A3 e A4: 11 testes fora do editor, 0 falhas; dentro do editor, falta a suíte `play` | 111 | `engine/audio/`, `third_party/PrincipiaSound` (PSS) | Suíte `play` verde; B1 a B8 fechados |
| F7 | **IA: navegação e visão** (IA0 liberada): plano aprovado como plano; falta o código da IA0 | 116, arch/021 | `engine/ai/` (a localizar) | IA0 com teste; Juiz aprova a etapa |
| F8 | **Rastro em fita (ribbon)** para fumaça de cano e rastros: proposta sem código. DESCOBERTAS L-09 (31/12): hoje rastros são partículas em sequência (`engine/particles/include/tool/particles/system.hpp:364-378`) e o Arch não achou um pass de ribbon. Confirmar antes de planejar | arch/026 | `engine/particles/` (a localizar) | Confirmar o que existe; depois, plano por etapa |
| F9 | **Física na GPU** (Newtoon GPU): experimento desligado por padrão, depois do plano 14 | planos/13 | — | Só depois da fila de DESEMPENHO |
| F10 | **Estudos parados** à espera do João: SDF (16), cabelos (17) e deformação de malha (18). Não tocar sem decisão | planos/16, 17, 18 | — | Decisão do João |

## 2. Origens classificadas

| Documento | Classe | Nota |
|---|---|---|
| processos/005 | QUASE | F1 |
| processos/022 | ATIVO | F2 |
| processos/035 | ATIVO | F4 |
| processos/045 | ATIVO | F5 |
| processos/111 | ATIVO | F6 |
| processos/115 | ATIVO | F3 (reaberto por PN-18) |
| processos/116 | ATIVO | F7 |
| flow/004 | ATIVO | Biblioteca Newtoon: "boa de usar?". Status não lido em detalhe (F1) |
| flow/010 | ATIVO | Dois sistemas de partículas; decisão de 035 (F4) |
| flow/014 | SUPERADO | Absorvido por processos/045 e planos/24. Vai para ARQUIVAR.txt |
| flow/018 | ATIVO | Som e consultas de física; absorvido por processos/111 (F6). Fica até o 111 fechar |
| arch/021 | ATIVO | Proposta da IA (F7) |
| arch/026 | ATIVO | F8 |
| planos/04 | ATIVO | ECS, física e escala. Sem etapa nova além de F2 |
| planos/13 | ATIVO (parado) | F9 |
| planos/16, 17, 18 | ATIVO (parado) | F10 |
| planos/22 | ATIVO | Mapa do ECS (F2) |
| planos/24 | ATIVO | F5 |

## 3. Divergências

- Plano 00, §5: diz que `SphereCast` e `BoxCast` não existem. `git grep` acha ambos (7 e 6 arquivos). `CapsuleCast` não existe. Corrigir o plano 00 no próximo lote de docs.

## 4. Não verificado

- Os nomes de arquivo entre parênteses "(a localizar)" não foram conferidos.
- Build e testes desta área não foram rodados.
