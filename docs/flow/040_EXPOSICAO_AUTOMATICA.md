# PLANO 040 — Exposição automática (olho que se acostuma com a luz)

Autor: Flow. Status: **APROVADO pelo Juiz (processo 120, 31/12), com as correções da sentença.**
Commit-base: `ba3eedf`. Recurso 20 do processo 120.

## 1. Resumo

Ao sair de um quarto escuro para o sol, a tela fica branca. Exposição automática faz a imagem clarear ou escurecer devagar, como o olho. Hoje a exposição é um número fixo que o usuário digita. Este plano mede o brilho médio da tela na GPU e ajusta a exposição sozinha, com suavização no tempo. O usuário liga uma chave e escolhe a velocidade.

## 2. Hoje no código

| Dado | Quem produz | Quem consome | Onde |
|---|---|---|---|
| Exposição manual (em EV) | usuário | ganho da imagem | `engine/render/include/tool/render/postfx.hpp:37` (`float exposure`, em stops) |
| Ganho | `PostFx` | passe de pós-processo | `postfx.hpp:153` (`std::exp2(fx.exposure)`) |
| Exposição da sonda (EV) | editor | pós-processo | `apps/editor/editor_render_helpers.cpp:255` (`probeExposureEv_`) |
| Soma da sonda no pós | editor | `PostFx` | `apps/editor/editor_state_view.cpp:57` (`probeFx.exposure += probeExposureEv_`) |
| Tempo entre quadros com limite | editor | sonda | `editor_render_helpers.cpp:234-235` (`dt`, `std::clamp(dt, 0.f, 0.1f)`) |

Fatos verificados:
- A exposição é uma soma de EV. O ganho é `exp2(exposure)` (`postfx.hpp:153`): +1 dobra o brilho.
- A exposição da sonda já é somada à do pós (`editor_state_view.cpp:57`). A automática precisa somar do mesmo jeito, sem apagar a da sonda.
- O editor já limita o `dt` a 0,1 s (`editor_render_helpers.cpp:235`). Esse é o padrão para suavizar no tempo.
- Não há medição de brilho da tela no código. **Não encontrei leitura de tela para a CPU**, e não é o caminho escolhido.

## 3. Estudo de técnicas

**Opção A. Média de luminância por redução na GPU, com suavização no tempo (recomendada).** Uma cadeia de reduções (cada passo tira a média de blocos 4×4 ou 2×2) chega a um valor só, guardado numa textura de 1×1. A exposição alvo é `chave / média`, e a exposição atual sobe ou desce em direção ao alvo com velocidades diferentes (mais rápido para escurecer, mais lento para clarear). Custo: alguns despachos pequenos por quadro. Sem leitura para a CPU, portanto sem travamento.

**Opção B. Histograma de luminância.** Conta quantos pixels caem em cada faixa de brilho e escolhe a exposição pelo percentil. Mais estável (ignora pixels muito claros ou escuros), custo maior (um contador por faixa, com atômicos). Base teórica: Larson et al., 1997, TVCG, ajuste de histograma para tone mapping (o título exato não foi conferido na busca): https://graphics.cs.yale.edu/sites/default/files/1997tvcg_hdr_tonemapping.pdf (encontrado por busca; resumo lido, não aberto por inteiro). A busca por "histograma de adaptação de olho" **não** trouxe artigo de Krawczyk sobre histograma; o artigo de Krawczyk encontrado é de tone mapping em tempo real: https://resources.mpi-inf.mpg.de/hdr/peffects/krawczyk05sccg.pdf (aberto só como resultado de busca).

**Opção C. Ler a média na CPU.** Copia a textura de 1×1 para a CPU. Simples, mas a leitura espera a GPU terminar o quadro e causa travamento. **Rejeitada**: o custo de sincronização é o que a lei 74 pede para medir antes; aqui já sabemos que é ruim.

## 4. Técnica escolhida e por quê

**Opção A.** Sem leitura para a CPU, custo previsível, e a suavização reusa o `dt` com limite que o editor já usa. A opção B fica como melhoria posterior, se a média der variação ruim em cenas com sol direto na câmera.

## 5. Implementação passo a passo

Dono: **Light Prism** para as reduções (`third_party/LightPrism/include/LightPrism/Post/AutoExposure.hpp`, arquivo novo). O pós-processo da engine (`postfx.hpp`) só recebe o valor final, somado à exposição manual.

1. **Reduções**: passe `ExposureReduce` com cadeia de texturas menores (metade a cada passo) até 1×1. Usa o alvo final do quadro (antes do PostFx).
2. **Estado**: textura 1×1 com a exposição atual em EV. Atualizada na GPU, sem voltar para a CPU.
3. **Suavização**: `atual += (alvo - atual) * (1 - exp(-dt / tau))`, com `tau` diferente para subir e para descer. `dt` com limite 0,1 s, como em `editor_render_helpers.cpp:235`.
4. **Soma**: `PostFx` usa `exposure_manual + exposure_auto + exposure_sonda`. A soma existente de `probeFx.exposure` (`editor_state_view.cpp:57`) fica igual.
5. **Limite**: exposição automática limitada a ±4 EV (configurável), para não estourar nem apagar.
6. **Editor**: chave e velocidades no Inspector de cena. Texto PT e EN.

Vulkan e D3D12: reduções por compute ou por render target 1×1; barreira entre cada passo. GLES: reduções por render target (sem compute). Fallback: exposição fixa (como hoje), com aviso `TOOL-S` se a cadeia falhar.

## 6. Configurações

Quadro de quatro pontos (`console_settings.hpp:100`, `editor_settings_rows.cpp:418`, `project.hpp:807`/`:873`, `gi_sync.cpp:51`).

| Nome no JSON | Faixa | Padrão | Onde aparece | Custo se desligado |
|---|---|---|---|---|
| `render.exposure.auto` | 0 ou 1 | 0 | Configurações > Render > Exposição | zero |
| `render.exposure.speedUp` | 0,1 a 10 | 2 | Configurações > Render > Exposição | zero |
| `render.exposure.speedDown` | 0,1 a 10 | 1 | Configurações > Render > Exposição | zero |
| `render.exposure.key` | 0,05 a 0,5 | 0,18 | Configurações > Render > Exposição | zero |
| `render.exposure.limit` | 1 a 8 EV | 4 | Configurações > Render > Exposição | zero |

Desligado: exposição manual, como hoje.

## 7. Inspector e nós de shader

- **Inspector**: campo `Exposição automática` na cena, com as velocidades. Texto PT e EN.
- **Nós de shader**: não se aplica. Exposição é pós-processo, não material. **Não entra em Shader Nodes.**

## 8. Guia de uso e ajuda

**Guia (PT):** Ligue "Exposição automática" em Configurações > Render. A imagem vai se ajustar sozinha quando a cena muda de claro para escuro. Se a tela piscar, diminua a velocidade de subida. Para uma cena fixa, deixe desligado e use a exposição manual.

**Ajuda (PT):** "Exposição automática: a imagem clareia ou escurece como o olho. Desligada, usa a exposição que você digitou."

**Ajuda (EN):** "Auto exposure: the image brightens or darkens like an eye. Off, it uses the exposure you typed."

## 9. Testes

- **Unidade** (`tests/test_auto_exposure.cpp`): (a) média 0,18 dá exposição zero; (b) média 0,5 dá exposição negativa; (c) com `dt` grande, a suavização usa o limite de 0,1 s; (d) o limite de ±4 EV é respeitado. **Falha antes:** o módulo não existe.
- **Selftest do editor**: troca uma cena escura por uma clara e confere a curva de exposição por 3 segundos.
- **Teste que abre a engine**: `ToolEditor.exe --project <teste> --console-server` + `console_client.py`; `view.screenshot` antes e depois de mover a câmera de um quarto escuro para o sol, com `auto` 0 e 1. Critério: com `auto` 1, a média de luminância da imagem após 3 s fica entre 0,3 e 0,6 (faixa de meio-tom); com `auto` 0, a imagem fica igual ao baseline.
- **Tempo de GPU**: com `auto` 0 e 1 (`console_commands_perf.hpp:104`). Critério: custo adicional menor que 0,1 ms.

## 10. Orçamento (RX 6500 XT 8 GB) — **META, não medido**

- Memória: cadeia de reduções, da ordem de 1 MiB (textura de meia resolução e menores). **Não medido.**
- Tempo: meta de até 0,1 ms por quadro. **Não medido.**

## 11. Riscos, limites e como reverter

- **Piscar**: velocidade de subida muito alta; o padrão é mais lento para clarear.
- **Média enganada** por céu muito claro: o histograma (opção B) resolve, se preciso.
- **Soma com a exposição da sonda**: pode passar do limite; o limite de ±4 EV vale para a soma final.
- **Como reverter**: `render.exposure.auto = 0`.

## 12. Dependências

- **Depende de:** nenhum outro plano. É usado por 039 (céu não estoura) e 041 (raios).
- **Quem é afetado** (devolvido ao planejador): `postfx.hpp` (soma de exposição), `editor_state_view.cpp` (soma com a sonda), `FramePass` (passe novo). **Desempenho**: alguns passes por quadro; avisar antes.
- **Leis:** 3, 13, 34, 47, 74, 136.

## Não verificado (resumo)

- Artigo de Krawczyk sobre histograma de exposição (não encontrado).
- Larson 1997 aberto só por resumo.
- Se a textura 1×1 é suportada como alvo em todos os backends.
- Números de tempo e memória (metas).
- Comandos de console.
