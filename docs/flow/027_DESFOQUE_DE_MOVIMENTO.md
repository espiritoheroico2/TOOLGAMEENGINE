# Plano 027 — Desfoque de movimento (motion blur)

Autor: Flow. Status: **APROVADO pelo Juiz (processo 120, 31/12), com as correções da sentença.**
Fontes de leitura: processo 120 (item 6, "falta: há vetores de movimento, sem o passe"), `docs/planos/MODELO_DE_PLANO.md`.

## 1. Resumo

A engine já calcula para que lado cada pixel se move (vetores de movimento). Falta o passe que usa esse
dado para arrastar a imagem na direção do movimento, como uma câmera de cinema com obturador aberto. Sem
isso, um carro rápido parece parado em cada quadro.

Para o usuário: ele liga "Desfoque de movimento" em Post Processing e ajusta a abertura do obturador. Zero
desliga tudo.

## 2. Hoje no código

| Dado | Produz | Consome | Situação |
|---|---|---|---|
| vetor de movimento da câmera | `assets/shaders/hlsl/motion.hlsl` (cabeçalho: `MotionCamMain`, tela cheia, reprojeta com o `viewProj` do quadro anterior) | ninguém além do próprio motion | **existe**, sem blur |
| vetor de movimento dos objetos | `motion.hlsl` (`VSMainObj`/`MotionObjMain`, só objetos do Entity Manager que mudaram; struct `MotionObj` com `prevWorld`) | — | **existe**, parcial: objetos fora do Entity Manager não têm vetor |
| alvo RG16F de movimento | citado em `motion.hlsl` (cabeçalho) | — | existe; formato conferido só pelo comentário |
| passe de blur | não há (busca por `motion blur` em `engine` e `assets/shaders/hlsl` sem resultado) | — | **falta** |
| campo de efeito de câmera | `engine/render/include/tool/render/postfx.hpp` (`PostFx`, linhas 35-50) | `postfx.hlsl` | existe; sem campo de movimento |

Conferido: os vetores existem e a convenção está no cabeçalho de `motion.hlsl` (velocidade = UV anterior −
UV atual, y para baixo). Não conferido: se o passe de movimento roda em todas as cenas ou só no
Entity Manager.

Limite já visível: pelo cabeçalho, só os objetos do Entity Manager que mudaram de matriz entram no
passe de objeto. Objetos de fora dele dependem só do movimento da câmera. **Não verificado** quantas
cenas reais usam o Entity Manager.

## 3. Estudo de técnicas

**A. Tile max + vizinho máximo + reconstrução (McGuire 2012, escolhida).** Divide a tela em tiles de K
pixels, guarda a maior velocidade de cada tile, depois a maior entre vizinhos; no fim, borra cada pixel
ao longo dessa velocidade com S amostras. Custo: 2 passes pequenos (tiles) e 1 passe de blur com S = 15 a
25 amostras por pixel. Memória: 2 alvos pequenos (1/20 da tela). Qualidade: boa, sem o "fantasma" de
objetos rápidos ao lado de fundo parado. Fontes:
- artigo original, McGuire et al., ACM 2012, DOI 10.1145/2159616.2159639 (dado pela busca; texto **não
  aberto**);
- secundária, NVIDIA Research (Guertin 2013): https://research.nvidia.com/sites/default/files/pubs/2013-11_A-Fast-and/Guertin2013MotionBlur-small.pdf (aberta pela busca, só trecho);
- amostra de referência, NVIDIA GameWorks: https://docs.nvidia.com/gameworks/content/gameworkslibrary/graphicssamples/d3d_samples/motionblurd3dadvancedsample.htm (fala de K perto de 20 e S perto de 15; **não aberta** na íntegra).

**B. Borrão por pixel ao longo do vetor (sem tile).** Mais simples: 1 passe e S amostras. Custo: igual ao
de A no passe final, mas sem o máximo de vizinhança, então objetos rápidos ao lado de fundo parado
ficam com borda "sangrando" no fundo. Qualidade: menor. Descartada por qualidade.

**C. Acúmulo temporal de quadros.** Mistura o quadro atual com os anteriores. Custo: baixo por quadro,
mas precisa de memória de histórico e dá fantasma com mudança brusca. Qualidade depende do TAA. Não
escolhida agora: o TAA da engine é plano 03 de docs/planos (não verificado o estado).

Escolha: **A**. Motivo: é o padrão para efeito de câmera com objetos rápidos, e o custo cabe na RX 6500 XT
com S pequeno.

## 4. Técnica escolhida e por quê

**A** (tile max + vizinho máximo + reconstrução), S = 15 como padrão. Por que não B: a borda de objeto
rápido sangra no fundo, que o usuário percebe. Por que não C: depende de TAA e de histórico, mais
frágil.

**Restrição real da engine (corrigida pelo coordenador):** o RHI tem compute onde o aparelho suporta (`rhi.hpp:216` e `:247`); o cabeçalho de `ssao.hlsl` está velho. O passe usa compute quando `supportsCompute` for verdadeiro. Sem compute (ex.: GLES 3.0), os passes de tile viram pixel shaders em alvos pequenos (um fragmento por tile,
varrendo K x K amostras, ou dois passes separáveis de máximo). Isso custa mais que um compute, e é o
principal risco de desempenho do plano.

## 5. Implementação passo a passo

Recurso nasce em `engine/render` (novo `engine/render/include/tool/render/motion_blur.hpp` e
`engine/render/src/motion_blur_pass.cpp`, para não crescer `postfx_pass.cpp`).

1. **Parâmetro.** `struct MotionBlur { bool enabled = false; float shutter = 0.5f; int samples = 15; int tile = 20; };`
   em `motion_blur.hpp`. `shutter` é fração de quadro (0 = sem blur, 1 = o quadro inteiro).
2. **Passe 1: tile max.** `assets/shaders/hlsl/motion_tile.hlsl`: pixel shader em alvo de tamanho W/20 x H/20
   (RG16F), que varre o tile e guarda a velocidade de maior comprimento.
3. **Passe 2: vizinho máximo.** Mesmo arquivo, `NeighborMaxPS`: 3x3 de tiles, guarda o maior.
4. **Passe 3: reconstrução.** `assets/shaders/hlsl/motion_blur.hlsl`: para cada pixel, lê a velocidade
   do vizinho máximo, faz S amostras ao longo dela (peso triangular), com teste de profundidade para
   não borrar objeto na frente. Usa `Src` (cor) e `GBuf` (profundidade).
5. **Ordem.** Ordem global (sentença do processo 120): Volumetric -> Shafts -> MotionBlur -> Bloom -> Upscale -> Fxaa -> PostFx (`postfx_pass.cpp:14-19`). Entra em `FramePass` (`frame_graph.hpp:12`) e em `FramePlan`, **não** em `screen_plan.hpp` (`ScreenPassKind`, linha 12, lista passes SSR/RT). Mexe no plano de passes, então
   precisa de aviso ao plano 03 de docs/planos (seção 12).
6. **Cbuffer.** `MotionBlurCB` (shutter, samples, tile, resolução): 32 B. Sem mexer no `FrameBuffer`.
7. **Vulkan, D3D12, OpenGL.** Mesmo HLSL. OpenGL pelo espelho 430 (`tools/shaders/build_glsl.py`).
   **Não verificado:** o formato RG16F do alvo em OpenGL (o cabeçalho cita RG16F, sem prova de backend).
8. **Objetos fora do Entity Manager.** Sem `prevWorld`, o blur deles fica só o da câmera. Isso é um
   limite explícito (seção 11), não um erro. Ligar o resto depende do plano 029 (animação de vértices).
9. **CPU.** Não há caminho de CPU para este passe: se o renderizador por software estiver ativo,
   o efeito fica desligado com aviso `TOOL-Wxxx` (lei 136).

Fallback: sem `enabled`, os 3 passes não são criados (custo zero).

## 6. Configurações

| Nome no JSON (proposto) | Faixa | Padrão | Onde |
|---|---|---|---|
| `postprocess.motionBlur.enabled` | liga/desliga | desligado | Settings > Post Processing |
| `postprocess.motionBlur.shutter` | 0 a 1 | 0.5 | Settings > Post Processing |
| `postprocess.motionBlur.samples` | 8, 15 ou 25 | 15 | Settings > Post Processing |
| `camera.postfx.motionBlur` | liga/desliga por câmera | desligado | Inspector da câmera (**campo novo**) |

## 7. Inspector e nós de shader

Efeito de câmera: vai no Inspector da câmera (campo "Desfoque de movimento") e no Settings global. **Não**
é de objeto e não tem nó de shader. Objeto com vetor próprio (`prevWorld`) continua sendo do Entity
Manager, que é o dono dessa informação.

## 8. Guia de uso

**Português simples.** O desfoque de movimento risca a imagem no sentido do movimento. "Obturador" é
quanto tempo a câmera fica aberta: quanto maior, mais risco. Para cenas paradas, não faz diferença.

Ajuda PT:
> **Desfoque de movimento.** Arrasta a imagem no sentido do movimento, como uma foto de carro rápido.
> Obturador 0,5 é um bom começo. Com ele desligado, nada muda. Objetos que não usam o Entity Manager
> recebem só o movimento da câmera.

Ajuda EN:
> **Motion blur.** Smears the image along the direction of motion, like a fast car in a photo. Shutter
> 0.5 is a good start. Off means no change. Objects outside the Entity Manager only get camera motion.

Exemplo (**não compilado**): `camera.postfx.motionBlur = true;`

## 9. Testes

- **Unidade.** `tests/test_motion_blur.cpp`: (a) `shutter = 0` produz a mesma imagem (diferença zero);
  (b) o tile de 20 px com tela 1280x720 dá 64x36 tiles; (c) o vizinho máximo nunca é menor que o tile.
  **Deve falhar antes** (arquivo não existe).
- **Selftest.** `apps/editor/selftest_render.cpp`: quadro com um objeto em movimento de 40 px por quadro;
  com o blur, a área de borda do objeto tem mais pixels com variação do que sem.
- **Teste que abre a engine (não medido).** `ToolEditor.exe --project "Meu Jogo2" --console-server` com
  `tools/console_client.py`: `play`, `view.screenshot` com blur desligado e ligado (e a câmera girando, via
  `settings`/comando de câmera do console). Critério: desligado = igual à imagem de antes; ligado = borrão
  com comprimento ao longo da direção de movimento, sem fantasma de objeto parado a mais de 2 tiles.
- **Tempo de GPU.** 60 quadros, 15 de aquecimento, 1280x720: meta abaixo de 0,8 ms com S = 15 na RX 6500 XT.
  **META, não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Memória: 2 alvos RG16F de 64x36 (negligível) mais a cor. Tempo: 3 passes; o mais caro
é o da reconstrução, com S amostras por pixel.

## 11. Riscos, limites e como reverter

- **Risco principal:** custo sem compute, passes de tile em pixel shader. Mitigação: medir; se passar da
  meta, reduzir S ou usar o caminho B em cenas leves.
- **Risco:** fantasma em cortes de câmera. Mitigação: zerar o histórico quando a câmera teleporta.
- **Limite:** objetos fora do Entity Manager sem vetor próprio não recebem o blur deles.
- **Limite:** sem vetor de skinning na CPU (o Rig é deformado na CPU, `editor_render_helpers.cpp:92`).
- **Reverter:** `postprocess.motionBlur.enabled = false`; apagar os arquivos novos. Nenhum campo antigo muda.

## 12. Dependências de outros planos

- **Plano 029 (animação de vértices):** precisa do `prevWorld` dos vértices animados para o blur deles.
- **Plano 03 de docs/planos (renderizador, dono do render graph):** o passe novo entra em `FramePass`.
  **Aval dado** pelo coordenador (decisão 4 da segunda rodada, 31/12): passe novo em `FramePass`, desde que `gpu_renderer.hpp` não passe de 1.200 linhas (hoje 1165). Não é mais condição de código.
- **Plano 025 e 026:** a ordem está fixada na sentença: blur antes do Bloom; halo depois do Bloom.
- **Narrative e Shader Nodes:** não mudam.

Leis: lei 13 (`postfx_pass.cpp` não cresce), lei 3 (um assunto, um dono: o blur é dono do próprio
arquivo), lei 74 (medir antes e depois), lei 136 (aviso `TOOL-W` no caminho sem GPU). **Não verificado:**
o artigo original (McGuire 2012) e o formato do alvo em OpenGL.
