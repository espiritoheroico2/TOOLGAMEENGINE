# Ativos: SINTAXE (sintaxe fácil e intuitiva, scripts, Narrative e objetos)

> Gerado pelo Arch em 2026-12-31 a partir de `docs/processos`, `docs/flow` e `docs/arch`. Só pendências reais. A sintaxe é o que o criador escreve; o Flow julga o uso, o Juiz julga o código, o Arch julga a arquitetura.
>
> **Conflito a resolver pelo João:** a memória de decisão diz "sintaxe intuitiva aprovada em 2026-12-30, implementar por etapas". O processo 113 registra **REPROVADO** (30/12), e o 118 registra "APROVADO na 6ª sentença, só como plano". Até o João dizer qual vale, nenhuma etapa entra em código.

## 1. Pendências reais

| # | Pendência | Origem | Arquivos | Critério de pronto |
|---|---|---|---|---|
| Y1 | **Sintaxe intuitiva (plano)**: 113 reprovado (plano em escrita). Decisões U4 a U12 do Flow (020) e lacunas da sentença (arch/020, seção 13) | 113, flow/020 (684 linhas), arch/020 (v5) | `script_compiler.hpp`, `easy.hpp` (a confirmar no lote) | Juiz aprova o plano; João confirma o conflito acima |
| Y2 | **Blocos da sintaxe (Narrative)** e áreas que faltam: Narrative e Shader Nodes andam juntos (regra do Flow) | flow/021, flow/022, 118 | Narrative (a localizar) | Plano aprovado com código e blocos no mesmo lote |
| Y3 | **Objetos e componentes** (`tool::Object`, estado por objeto): etapa 1 pronta em 24/12; faltam as etapas 2 a 5 | flow/002 (planos/14 item F) | scripts | Etapas 2 a 5 com teste e tela |
| Y4 | **Troca de cenas e sintaxe fácil**: 112 reprovado, por causa da condição 1 (fechar antes de programar). O plano revisado está em flow/019 (aprovado como plano na 3ª leitura) | 112, flow/019 | cenas | Condição 1 fechada, com prova |
| Y5 | **FPS como Narrative**: abertura pelo Narrative no jogo novo; faltam tópicos do plano 023 na ajuda | 119 (itens 24 e 25), flow/023 | jogo `Meu Jogo2` | Visto rodando; tópicos na ajuda |
| Y6 | **Regra da Ajuda**: comando novo entra na Ajuda no mesmo lote, por categoria (memória do João, 30/12) | memória de decisão | `apps/editor/help/` | Checado a cada lote de sintaxe |

## 2. Origens classificadas

| Documento | Classe | Nota |
|---|---|---|
| processos/112 | SUPERADO | Reprovado; absorvido por 113 e flow/019. Vai para ARQUIVAR só se o coordenador decidir (é auto dele) |
| processos/113 | ATIVO | Reprovado; Y1 |
| processos/118 | ATIVO | Aprovado como plano na 6ª sentença; Y2 |
| processos/116 | ATIVO | Aprovado como plano (3ª sentença), IA0 liberada. Fica em FISICA_IA, citado aqui pelo Y2 |
| processos/117 | ATIVO | Limites de recursos, em DESEMPENHO |
| flow/002 | ATIVO | Y3 |
| flow/019 | ATIVO | Y4 |
| flow/020 | ATIVO | Y1 |
| flow/021 | ATIVO | Y2 |
| flow/022 | ATIVO | Y2 |
| flow/023 | ATIVO | Y5 |
| arch/020 | ATIVO | Proposta v5; Y1 |

## 3. Não verificado

- Não foi conferido no código se `easy.hpp` e `script_compiler.hpp` são os arquivos que o plano 113 altera. Os nomes vieram do próprio plano.
- A condição 1 do processo 112 não foi lida linha a linha.
