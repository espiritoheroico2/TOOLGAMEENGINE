# mge_bot: ler e testar gastando pouco

O bot responde perguntas sobre o código sem despejar arquivos inteiros. Tudo roda localmente, só com Python: `python tools/bot/mge_bot.py <comando>`.

## O que usar no lugar de quê

| Preciso de | Comando | Em vez de |
|---|---|---|
| Saber o que há num arquivo | `outline <arquivo> [--find texto]` | abrir o arquivo |
| Ler uma função ou tipo | `show Classe::metodo Tipo nome@arquivo` | adivinhar a faixa de linhas |
| Só a assinatura | `show ... --sig` ou `api <Tipo> [membro]` | abrir o header |
| Quem chama | `corda <funcao> [--depth N]` (testes resumidos; `--tests` lista) | grep e leitura |
| Onde um termo aparece | `context <termo> --limit N` | grep no projeto |
| Rever o que mudou | `changed [caminhos]` e depois `show` da função | `git diff` inteiro |
| Resultado de build ou teste | `log <arquivo>` (falhas sem repetição e totais) | ler o log |
| Checar antes da build | `precheck <arquivos>` | esperar o compilador |

`nome@arquivo` procura só naquele arquivo e responde mais rápido. Todo corte é avisado na saída.

## Por que estes comandos

Numa sessão longa (30/12/2026), as saídas de ferramenta somaram cerca de 4,17 milhões de tokens: 55% foram trechos de código lidos por faixa de linhas e 20%, saídas de build e teste. A busca (grep) ficou em 1%.

Comparação em seis casos daquela sessão (tokens estimados como caracteres ÷ 4):

| Caso | Antes | Com o bot |
|---|---:|---:|
| Ler `startPlay` e `stopPlay` | 2.120 | 1.109 |
| Ler `openScene` | 1.258 | 611 |
| Achar as funções de textura de `project.hpp` | 4.492 | 160 |
| Ver o que mudou no lote | 17.412 | 826 |
| Resultado de um selftest | 10.354 | 82 |
| Cadeia de chamadas de `silentReason` | 1.228 | 377 |

Os casos do meio não são equivalentes: `outline`, `changed` e `log` dizem onde olhar, e às vezes ainda é preciso um `show`. **Não medido:** a economia numa sessão inteira.

## Limites
- A leitura é por texto, não por compilador: macros que escondem chaves podem confundir `show` e `outline`.
- `show` só acha definições com corpo.
- `log` conhece as saídas de MSVC, CTest, selftest e Python. Sem nenhum total, ele avisa que o log pode estar incompleto.

Testes: `python tools/bot/test_bot_read.py` e `python tools/bot/test_bot_truth.py` (sem rede, também na CI).
