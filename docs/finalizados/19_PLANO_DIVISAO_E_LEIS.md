# 19 — Fatiar os arquivos gigantes e cumprir as leis

> **Status:** `CONCLUÍDO` (2026-12-30 — arquivado em `docs/finalizados/`). Todos os monólitos de produção (`> 1.200L`) foram fatiados (`013`, `017`, `018`, `019`, `051`–`055`, `058`, `059`, Plano `29`) e `check_laws.py` está ativo com `0` pioras. Segue o [modelo](../planos/MODELO_DE_PLANO.md). As fichas técnicas continuam nos donos: renderizador no [03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) e editor no [01](../planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md).

## 1. Objetivo

Mexer numa parte da engine sem abrir um arquivo de milhares de linhas, e saber, com prova, quais das 100 leis obrigatórias são cumpridas.

## 2. É necessário?

| Prova (medida em 24/12) | Consequência |
|---|---|
| `gpu_renderer.hpp`: **5.020** linhas em 25/12. O pedido citava 6.132, um número antigo | Risco em toda mudança de imagem |
| `editor_state.hpp`: **3.579** linhas em 25/12 (eram 3.753). O pedido citava mais de 4.000 | Quase todo `.cpp` do editor recompila |
| Dez funções acima de 80 linhas no renderizador somam 2.350 linhas; só `end` tem 891 e `init`, 459 | Dividir por passes resolve quase metade |
| Uma função só, `renderScene`, tem 1.298 linhas no editor | É a maior função do projeto |
| **O plano 01, inteiro, tira cerca de 1.450 linhas e deixa o arquivo com uns 2.300** | O plano atual **não cumpre** a lei 13; faltava a onda 3 abaixo |
| 14 arquivos passam de 1.200 linhas | Lei 13 |
| Leis obrigatórias: 13 cumpridas, 34 em parte, 17 não, 32 nunca medidas, 4 do usuário (recontado em 24/12) | "Baixa conformidade" é, em um terço, falta de medição |

## 3. Regras de cada fatia

1. Uma fatia por vez, cada uma com build, testes e imagens iguais. Nenhuma mistura divisão com recurso novo.
2. Código sai para o dono certo, com o estado que usa. Mover texto para outro arquivo que lê os mesmos 200 campos não conta.
3. O número de linhas gravado em `tools/leis/baseline.json` só desce.
4. O tempo por quadro fica dentro da variação de duas rodadas (Bistro, Vulkan e D3D12).
5. O Juiz julga ao fim de cada onda, não de cada fatia.

### Por que separar em classes, e não só diminuir linhas

Observação do João em 24/12: "só diminuir linhas não seja a solução, mas separar partes do código em outras classes". É a regra 2, e a medida abaixo mostra por quê.

`GpuRenderer` é **uma classe só**, com cerca de 500 campos e 220 funções (contagem por script, aproximada). `end` sozinha lê ou escreve mais de 200 campos. Passar `end` para outro arquivo tiraria 891 linhas e deixaria os mesmos 200 campos amarrados.

| Parte | Campos | Funções que os tocam | Funções em que são pelo menos metade dos campos usados | Leitura |
|---|---:|---:|---:|---|
| Ray tracing | 61 | 34 | 21 | A mais fácil de virar classe própria |
| Movimento e upscale | 30 | 21 | 11 | Metade já está isolada |
| Oclusão | 33 | 18 | 8 | Média |
| Sombras | 24 | 18 | 6 | Amarrada a `end` |
| Espelho | 16 | 12 | 1 | Pequeno, mas espalhado |

Os campos foram agrupados pelo nome; quem fizer a fatia confere um a um. Cada classe nova segue o modelo dos dez passes já separados (`BloomPass`, `AoPass`...): é dona das suas texturas, buffers e pipelines, cria e solta sozinha, e recebe o resto por uma estrutura de entrada. Sinal de que a fatia deu certo: o número de **campos** de `GpuRenderer` cai, não só o de linhas.

## 4. Ondas

| Onda | O que sai | Ficha | Tam. | Meta ao fim |
|---:|---|---|---|---|
| 0 | Rede de proteção: imagens de referência por API; contador de funções longas no verificador | 03 etapa 1; seção 6 | M | Provar "imagem igual" |
| 1 | Renderizador: cache de geometria, ray tracing de tela, sombras e espelho | 03 etapas 2 a 5 | G | `gpu_renderer.hpp` abaixo de 3.500 |
| 2 | Editor: `renderScene` em passos | 01 etapas 3 a 5 | G | `renderScene` até 150 linhas; arquivo perto de 2.450 |
| 3 | Editor, a parte que faltava: seção 5 | aqui | G | `editor_state.hpp` abaixo de 1.200 |
| 4 | Renderizador: geometria, `init` por passe, modo diferido | 03 etapas 6 e 7 | G | `gpu_renderer.hpp` abaixo de 1.200 |
| 5 | Os outros 12, do mais tocado para o menos: `main.cpp`, `components.hpp`, `diligent_device.cpp`, `console_commands.hpp`, `shader_graph_panel.hpp`, `sprite_editor_panel.hpp`, `coding_panel.hpp`, `soft_renderer.hpp`, `scenes_spriteui.hpp` e três arquivos de teste | ficha por arquivo, na hora | G | Lei 13 cumprida |

As metas das ondas 1 e 2 são estimativas pela soma das funções. O número real é medido ao fim de cada fatia.

A ordem 1 → 2 → 3 → 4 evita dois escritores: `renderScene` chama o renderizador, e cada onda fecha um lado.

## 5. Onda 3: o que sobra em `editor_state.hpp`

O `Editor` guarda quase tudo num objeto só (lei 23). Cada fatia vira uma parte com estado próprio, que o `Editor` **possui** (complemento, não herança).

| Fatia | Leva | Teste que protege |
|---|---|---|
| Câmera da Scene | Órbita, navegação livre, foco | Autoteste da navegação; o item do Alt (plano 05, etapa 16) entra **depois** ou junto |
| Assinaturas de sombra | `shadowSignature`, `pointShadowSignature`, `casterHash` | Mover objeto refaz a sombra; mover só a câmera não |
| BVH de ray tracing | `rtBvh_`, assinaturas e trabalho em segundo plano | `RtBvhAsync` |
| Criação e cópia de objetos | `make*`, `duplicate`, scripts do objeto | Duplicar, desfazer, apagar |
| Dispositivos e medição | Troca de API, contadores | `window_api_switch` |

O inventário de campos (quem lê, quem escreve) é o primeiro passo e pode mudar esta tabela.

## 6. Revisão das leis

Quatro lotes. Cada lei termina em **cumpre**, **parcial** ou **não cumpre**, com arquivo, comando ou número. "Não medido" deixa de existir, salvo Linux e macOS, que esta máquina não testa.

| Lote | Leis | Como |
|---|---|---|
| L1. O verificador mede sozinho | 31, 34, 35, 40, 41, 44, 54, 60 | Regras novas em `check_laws.py` (a 54, rodando o `ctest` em ordem sorteada), com linha de base: a dívida antiga fica anotada e só pode cair |
| L2. O editor aberto mede | 7, 25, 63, 64, 65, 70, 71, 119 | Etapa H4 do [14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) |
| L3. Leitura por sistema, com contrato escrito | 12, 19, 20, 22, 28, 30, 33, 37, 38, 42, 43, 45, 62, 67, 68, 79, 80, 82, 84, 97; e, da faixa 101 a 140, as 14 não medidas, fora a 119 | Etapa H5 do 14. Um sistema por vez, com subagente que lê e Juiz que confere |
| L4. O que já se sabe que falha | 13, 14, 23 (ondas acima); 48 (onda 0); 29, 51, 58 (H3); 66, 17 (ficha própria); 76, 77 (H6) | Cada uma com dono |

Ficam com o usuário: 6 (pausa para limpeza), 86 a 88 (commits e versões) e 93, 95, 98 e 100. A lei 5 depende da 76.

**Meta honesta:** acabar primeiro com as 32 não medidas. O total de "não cumpre" **pode subir** no começo, porque medir revela dívida. Não há meta de número de leis cumpridas: ela convidaria a classificar com boa vontade.

## 7. Aceite do plano

- Nenhum arquivo acima de 1.200 linhas; nenhuma função nova acima de 80.
- Autoteste e `ctest` sem falha ao fim de cada fatia; imagens iguais nas três APIs.
- Tempo de recompilar depois de tocar em `editor_state.hpp`, medido antes e depois.
- `CONFORMIDADE_LEIS.md` sem "não medido" nas leis 1 a 100, fora a 91.

## 8. Riscos

- Divisão grande com recurso novo ao mesmo tempo. Resposta: a fila do 14 alterna, nunca mistura.
- Arquivo dividido que continua amarrado. Resposta: regra 2 e o Juiz.
- `renderScene` guarda estado entre quadros. Resposta: comparar hashes por quadro, como manda o plano 01.

## 9. Decisão do usuário

| Pergunta | Recomendação |
|---|---|
| Parar recursos novos durante as ondas 1 e 2? | Só os que mexem em render. Editor e scripts podem andar juntos |
