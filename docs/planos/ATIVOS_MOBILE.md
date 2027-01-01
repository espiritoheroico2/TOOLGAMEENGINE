# Ativos: MOBILE (toque, controles virtuais, joystick e exportação Android)

> Gerado pelo Arch em 2026-12-31 a partir de `docs/processos`, `docs/flow`, `docs/painter` e `docs/planos`. Só pendências reais. Os dois controles (botão e joystick) saem do mesmo plano; a exportação Android tem produção pausada até fechar os bugs do editor.

## 1. Pendências reais

| # | Pendência | Origem | Arquivos | Critério de pronto |
|---|---|---|---|---|
| M1 | **Botão de entrada (`InputButton`) e joystick virtual multi-instância**: plano aprovado. Falta a decisão do João (D1 e D2: tamanho padrão e comportamento). `Joystick` em 32 arquivos e `InputButton` em 2 | 047 (flow 015 absorvido), planos/25 | `engine/` (input), `apps/editor/` | Decisões D1 e D2 do João; código por etapa; teste de toque |
| M2 | **Inspector e controles de toque** (Painter): aprovado no plano. Falta a Etapa 1 do 047 e duas decisões de UX do João. Inclui a parte de inspector que o Painter pede | 063 (absorve 010) | `apps/editor/inspector_model.hpp` (citado no 063) | Etapa 1 do 047 pronta; decisões de UX; tela |
| M3 | **Exportação Android (APK de teste compilado, assinado e validado em aparelho real)**: produção pausada até fechar os bugs restantes. Ambiente em instalação em `C:\ANDROID` (JDK 21, SDK 36, NDK 30) | 064, planos/30 | exportação | Ambiente pronto; APK assinado; aparelho real |
| M4 | **Restante da lista de celular**: o plano 23 diz escritos o formato de tela, o toque no jogo e as ações nos scripts; falta o analógico (já em M1) e as etapas 8 a 11 de exportação (já em M3). Nada novo sai daqui | planos/23 | — | Fechado quando M1 e M3 fecharem |

## 2. Origens classificadas

| Documento | Classe | Nota |
|---|---|---|
| processos/047 | ATIVO | M1 |
| processos/063 | ATIVO | M2 |
| processos/064 | ATIVO (pausado) | M3 |
| flow/015 | SUPERADO | Parecer absorvido por 047 e planos/25. Vai para ARQUIVAR.txt |
| planos/23 | SUPERADO (referência) | Dono da lista: 025 (botões e joystick) e 030 (exportação). Fica como histórico, sem arquivar |
| planos/25 | ATIVO | M1 |
| planos/30 | ATIVO (pausado) | M3 |

## 3. Não verificado

- Que `Joystick` e `InputButton` em `engine/` e `apps/editor/` são os mesmos símbolos do plano 25: a contagem de arquivos é de `git grep`, não uma leitura dos arquivos.
