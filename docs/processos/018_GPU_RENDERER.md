# Processo 018 — `gpu_renderer.hpp`: aplicar a lei 13

Aberto em 24/12/2026. Commit-base `a06e68c` mais as mudanças locais, sem commit.

## 1. Pedido do João

"tem mais codigos gigantes com mais de 3mil linhas ? se houver, manda pro juiz aplicar a lei"

Antes, ele já tinha dito: "acredito que só diminuir linhas não seja a solução mas separar partes do codigo em outras classes, ou arquivos separados".

## 2. Réu

`engine/render/include/tool/render/gpu_renderer.hpp`, 5.020 linhas. Fora: `editor_state.hpp` (017) e o resto de `engine/render`.

## 3. Provas

- Contagem de 24/12: 5.020 linhas; o limite é 1.200.
- Dez funções passam de 80 linhas. As maiores: `end` (891), `init` (459), `buildSunAccel` (181), `setLighting` (171).
- Medidor de acoplamento: 510 campos e 220 funções. `end` toca 239 campos; `release`, 314.
- Ray tracing: 61 campos, tocados por 32 funções; 21 delas quase só usam isso. Sombras: 24 campos e 15 funções.
- Comando que reproduz os dois últimos itens: `python tools/leis/coupling.py engine/render/include/tool/render/gpu_renderer.hpp GpuRenderer "^rt|^blas|^tlas" "shadow|csm|casc"`. Ele lê o texto, sem compilar: serve para comparar antes e depois.

## 4. Acusações

| # | Acusação | Prova |
|---|---|---|
| A1 | Quatro vezes o limite de linhas | Contagem |
| A2 | `end` tem 11 vezes o limite de função e toca quase metade dos campos | Linha 1656 |
| A3 | Uma classe com 510 campos faz geometria, sombras, ray tracing, espelho e iluminação | Medidor |

## 5. Leis em jogo

13 (arquivo), 14, 23, 34 (função), 47, 48, 56, 74.

## 6. Defesa

A separação foi pedida pelo João e começou. Está parada porque ainda faltam as imagens de referência, que provam que a tela não mudou.

## 7. Plano (é isto que se julga)

**Dono:** quem coordena. Base: etapas 1 a 7 do [plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md).

| Passo | O que sai | Aceite |
|---|---|---|
| 1 | Nada: gravar as imagens de referência em Vulkan, D3D12 e OpenGL. Inclui as cenas `shadow_csm`, `shadow_point`, `mirror`, `sky`, `deferred`, `sunvis`, `rt_refl`, `motion` e `resize`, cada uma comparada com o efeito desligado | Ver "Aceite do passo 1" |
| 2 | Cache de geometria, em classe própria. Vem antes do ray tracing porque `buildSunAccel` já pede a ele o BLAS de cada malha | Imagens iguais; menos campos em `GpuRenderer` |
| 3a | Acelerador (TLAS, BLAS e BVH de luz): `RtAccelScene`, em `rt_accel_scene.hpp/.cpp`. Primeiro, porque o DDGI também o lê | O mesmo, e tempo do quadro (antes e depois, Bistro, D3D12 e Vulkan) dentro da variação de três medidas |
| 3b | Sol por raio: `SunVisPass`, em `sunvis_pass.hpp/.cpp` | O mesmo |
| 3c | Ray tracing de tela: `RtScreenPass`, em `rt_screen_pass.hpp/.cpp`. Recebe um `RtFrameParams` e o acelerador só para leitura | O mesmo; as funções públicas do renderizador mantêm o nome |
| 4a | Sombras, em classe própria | O mesmo |
| 4b | Espelho, em classe própria | O mesmo |
| 5a | Geometria (etapa 6 do plano 03). Cada classe extraída passa a criar os próprios recursos, e `init` encolhe junto | O mesmo |
| 5b | Corte automático no quadro inteiro (etapa 7 do plano 03) | Arquivo abaixo de 1.200 linhas e `end` até 80 |

**Aceite do passo 1:**

- Cada cena roda duas vezes por API. Mede-se a maior diferença por canal (0 a 255) e a fração de pixels acima de 1/255. A tolerância da cena é a maior diferença entre as duas rodadas, gravada no teste.
- Efeito ligado e desligado precisam dar imagens diferentes; se saírem iguais, a cena não prova nada e reprova.
- Onde a API não tem ray tracing, o teste escreve "não suportado" com o nome da cena. No OpenGL é o esperado para `rt_refl`; confirmar ao rodar.
- As imagens foram abertas e olhadas.
- Ficam em `out/ref_passes/<api>`, que o Git ignora, com um `manifesto.txt` (executável, data, cena, tolerância e soma de verificação).
- Tempo "antes": ms por quadro no Bistro, 1080p, em Vulkan e D3D12, três medidas cada.

O sucesso de cada passo é o número de campos de `GpuRenderer` cair, não só o de linhas.

## 8. Não verificado

- O número de campos que cada passo tira.
- O cache de geometria está escrito fora do projeto e nunca foi aplicado. O Vulkan aceita só 8 buffers dinâmicos por conjunto, e isso limita o desenho.

## 9. Quem pode editar

**Ninguém nesta rodada.** O Juiz lê, julga e devolve a sentença no texto. A correção é liberada depois da sentença e do passo 1.

## 10. Sentença e resposta

**Primeiro julgamento (24/12/2026): DEVOLVIDO.** O medidor não estava no projeto, faltava a lei 34 e o passo 3 não separava o acelerador, que o DDGI também usa. Tudo procede. O medidor entrou em `tools/leis/coupling.py`; ao levá-lo, a coordenação achou e corrigiu um erro que inflava `release` (era 348 campos, são 314).

O número "antes" do tempo de quadro será medido no passo 1, junto com as imagens, porque depende do mesmo executável.

**Segundo julgamento: REPROVADO**, por seis lacunas no aceite do passo 1 (método da tolerância, lista de cenas, OpenGL sem ray tracing, pasta das imagens, tempo "antes" e conferência com os olhos). Todas procedem e foram fechadas na seção 7. O Juiz rodou o medidor e confirmou os números.

**Passo 1, primeira rodada (24/12, executável do build 31, 320x180):** 41 imagens em Vulkan, 41 em D3D12 e 24 em OpenGL (18 casos não existem lá: ray tracing, velocidade, GTAO, SSS e FSR 1). Três casos **não provavam nada** e foram consertados no teste, à espera do build 32: o céu ficava escondido pelo chão, o modo diferido tem de sair igual (não diferente) e as sondas nunca eram ligadas. As imagens valem como referência só depois dessa correção, e a segunda rodada (tolerância) ainda não foi feita.

**Terceiro julgamento: APROVADO** para começar pelo passo 1. Não verificado pelo Juiz: a execução dos testes, os valores da tolerância e o ray tracing no OpenGL.
