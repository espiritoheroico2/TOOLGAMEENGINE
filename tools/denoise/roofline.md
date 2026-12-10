# Q-199 passo 2: roofline do denoiser neural na RX 6500 XT

Calculo reproduzivel: `python tools/denoise/roofline.py` (FLOP = 2 x MAC; conv 3x3 = 9 x Cin x Cout MAC por pixel).

## Hardware e premissas
- RDNA2, 16 CU, 1024 ALUs, ~5,8 TFLOPS FP32, ~11,5 TFLOPS FP16 empacotado, 144 GB/s (GDDR6 de 64 bits), 16 MB de Infinity Cache, sem nucleos de matriz (convolucao vira FMA comum).
- Eficiencia realista de ALU em conv 3x3 escrita a mao em HLSL: 35% do pico FP32 (2,0 TFLOPS) ou 30% do pico FP16 (3,5 TFLOPS). Caso "otimista": 55% do FP16 (6,3 TFLOPS).
- Memoria: "desfundido" = cada camada grava e le a ativacao em FP16 (VRAM/cache); "fundido" = um unico dispatch com a rede inteira em LDS por bloco (halo ~30%), so entrada e saida tocam a memoria.
- Entrada da rede: 12 canais (GI rgb, AO, profundidade, normal xyz, cor base rgb, rugosidade/metal) em FP16. Saida da rede de kernel: 25 pesos (filtro 5x5 por pixel) aplicados ao GI/AO ruidoso (+100 MAC/px).

## Resultados (ms por quadro, so a rede)

1920x1080 (2,07 M px)

| Rede | MAC/px | GFLOP | FP32 35% | FP16 30% | FP16 55% | Mem desfundida | Mem fundida |
|---|---|---|---|---|---|---|---|
| (a) KPN 12>16>16>16>25 (3x3) | 10 036 | 41,6 | 20,5 | 12,1 | 6,6 | 585 MB = 4,1 ms | 98 MB = 0,7 ms |
| (a) KPN 12>24>24>24>25 (3x3) | 18 460 | 76,6 | 37,7 | 22,2 | 12,1 | 784 MB = 5,4 ms | 0,7 ms |
| (a) KPN-8 10>8>8>25 (3x3) | 3 196 | 13,3 | 6,5 | 3,8 | 2,1 | 311 MB = 2,2 ms | 0,6 ms |
| (b) U-Net base 16, 3 niveis | 29 952 | 124 | 61,2 | 36,0 | 19,6 | 946 MB = 6,6 ms | 0,6 ms |
| (b) U-Net base 8, 3 niveis | 8 064 | 33,4 | 16,5 | 9,7 | 5,3 | 514 MB = 3,6 ms | 0,6 ms |

960x540 (518 k px, resolucao do RT com rtScale 1)

| Rede | MAC/px | GFLOP | FP32 35% | FP16 30% | FP16 55% | Mem desfundida | Mem fundida |
|---|---|---|---|---|---|---|---|
| (a) KPN 12>16>16>16>25 | 10 036 | 10,4 | 5,1 | 3,0 | 1,65 | 146 MB = 1,0 ms | 0,17 ms |
| (a) KPN 12>24>24>24>25 | 18 460 | 19,1 | 9,4 | 5,6 | 3,0 | 196 MB = 1,4 ms | 0,17 ms |
| (a) KPN-8 10>8>8>25 | 3 196 | 3,3 | 1,63 | **0,96** | 0,52 | 78 MB = 0,5 ms | 0,15 ms |
| (b) U-Net base 16 | 29 952 | 31,1 | 15,3 | 9,0 | 4,9 | 236 MB = 1,6 ms | 0,16 ms |
| (b) U-Net base 8 | 8 064 | 8,4 | 4,1 | 2,4 | 1,3 | 129 MB = 0,9 ms | 0,16 ms |

Estrutura do U-Net: 3 niveis (1, 1/2, 1/4 de lado), canais b, 2b, 4b, 2 convs por nivel no encoder, upsample + concat + 2 convs no decoder, saida 4 canais.
KPN-8 = 3 convs 3x3 (10>8, 8>8, 8>25), campo receptivo 7x7, filtro 5x5 por pixel.

## Quem limita
- **Compute.** Balanco da maquina: 5,8 TFLOPS / 144 GB/s = 40 FLOP/byte (FP32), ~80 em FP16. A rede fundida tem 200-1000+ FLOP/byte (KPN-8 a 540p: 6,4 kFLOP / ~28 B = 230), bem acima do balanco: limite e a ALU. Mesmo desfundida o tempo de memoria (0,5-1,0 ms a 540p) e menor que o de compute da mesma rede (1-5 ms). O Infinity Cache (16 MB) ajuda: a 540p uma ativacao de 8-16 canais FP16 (4-8 MB) cabe nele; a 1080p (16 canais = 66 MB) nao cabe.
- Memoria so vira o gargalo no U-Net desfundido a 1080p com poucos canais por camada, que ja esta fora de qualquer orcamento por compute.
- Sem nucleos de matriz nao ha atalho: custo = MAC x pixels / (FMA/s). Para 1 ms a 1080p o orcamento e ~2-3,5 GFLOP = 500-850 MAC/px, ou seja, uma rede de ~2 camadas de 8 canais: nao tem capacidade para prever um filtro 5x5 melhor que o bilateral.

## Gemini (regra 14 do doc 76; `tools/ask_gemini.py -m gemini-3.5-flash-lite`, o `gemini` CLI deu 503)
- Conclusao confirmada: 1 ms a 1080p e inviavel; so ~3k MAC/px a meia resolucao em FP16 cabe.
- Ele acha 30-35% de eficiencia otimista para HLSL escrito a mao (15-20% se faltar registro/LDS bem usados). Com 20% em FP16 o KPN-8 a 540p sobe de 0,96 para ~1,4 ms. Aceito como risco: o portao de 1 ms so fecha se a implementacao fundida chegar a >= 30%.
- Correcao minha: ele disse que os quadros de 1080p cabem nos 16 MB; nao cabem (RGBA16F de 1080p = 16,6 MB), so a 540p.

## Veredito do portao (<= 1,0 ms a 1080p)
- **A 1080p inteiro: inalcancavel.** A rede de kernel pedida (3-4 convs 3x3 de 16-24 canais) custa 12-22 ms em FP16 e o U-Net pequeno 10-36 ms. Mesmo a menor (KPN-8) fica em 3,8 ms.
- **Alcancavel so assim:** rede de kernel minuscula (KPN-8: 3 convs 3x3 de 8 canais, ~3,2k MAC/px) rodando na **resolucao do RT = meia resolucao (960x540 quando a tela e 1080p)**, em **FP16 empacotado, fundida em um dispatch com LDS**, com o filtro 5x5 aplicado a esse GI de meia resolucao e o upsample bilateral de sempre. Estimativa: 0,96 ms (30% de eficiencia), 0,5 ms (55%), 1,4 ms (20%). Margem pequena; passa por pouco, precisa do kernel fundido e ainda deve ser medido.
- Para dar folga: cortar para ~2k MAC/px (entrada de 8 canais, 3 convs de 6-8 canais) ou aplicar a rede so a cada 2 quadros / so onde a acumulacao temporal tem poucas amostras.
- U-Net: so se for minusculo (base 8, 1 nivel de queda) e a 1/4 de resolucao; nao vale o custo frente ao KPN.
- **Recomendacao:** seguir para o passo 3 (treino) com a KPN-8 (e uma KPN-12 de comparacao) a 540p, medindo a qualidade (PSNR contra a referencia) antes de gastar tempo na inferencia em HLSL: se a KPN-8 nao superar o bilateral em PSNR, o experimento para ali.
