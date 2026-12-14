# 66 - Luz volumetrica no lugar do Tyndall, e iluminacao das engines grandes

2026-12-06. Plano do Gemini Hydrogen medio, revisado pelo Opus contra o codigo. **Implementado no mesmo dia, as 6 etapas; estado e medidas na secao 7.** Atualizacao 2026-12-07: custo medido na RX 6500 XT de 4 GB em Play (vista Game): **0,90 ms** no D3D12 e **253 FPS** (D3D12) / **206 FPS** (Vulkan) com GTAO + Sondas GI + Volumetrica. As secoes 1 a 5 sao o plano. A resposta original, com o HLSL completo, esta em [arquivo/66_ANEXO_GEMINI.md](arquivo/66_ANEXO_GEMINI.md); onde ela e este documento divergem, vale este.

## 1. Por que o Tyndall atual nao convence

Ele e um borrao 2D: cada pixel anda pela tela ate a posicao do sol e soma luz onde ve **ceu** (`tyndall.hlsl`). Consequencias:

- Com parede ou chao atras da janela nao ha ceu no caminho, e o feixe some.
- Com o sol fora da tela ou atras da camera, nao ha feixe. E o caso comum dentro de uma casa.
- Nao consulta nenhum mapa de sombra: a luz nao e recortada pela fresta.
- Spot vira um halo redondo, sem cone (`gpu_renderer.hpp:979`).
- "Beam length" e fracao do caminho na tela, nao metros. Nao ha controle por luz.

## 2. Troca proposta

Marchar pelo ar em 3D: para cada pixel (em meia resolucao), andar da camera ate a superficie e perguntar ao **mapa de sombra**, em cada passo, se a luz chega ali. O feixe passa a ter a forma da janela, aparece com o sol fora da tela e e cortado por quem passar na frente.

Alternativa avaliada: grade 3D (froxels), usada por Unreal, Frostbite e HDRP. Fica para depois: o nosso RHI nao tem textura 3D, e celulas grandes borram frestas finas, que sao o que se quer mostrar. `LightPrism/Volumetric/Fog.hpp` ja tem essa matematica em versao de CPU e serve de referencia para os testes.

Custo: meta de ate 0,8 ms a 1080p, e zero desligado. **E estimativa.** A cena de teste ja usa 6 a 7,4 ms dos 8,3 ms de GPU, entao a folga e pequena.

## 3. Controles

Cada luz (sol, ponto e spot) ganha **Volumetric: Off / Use global / Custom**. `Custom` funciona mesmo com o efeito global desligado: da para ter feixe em uma unica lampada.

| Controle | Global (Settings > Advanced Light) | Por luz (Inspector) | Faixa | Padrao |
|---|---|---|---|---|
| Ligar | sim, desligado | modo, "Use global" | | |
| Intensidade | sim | sim | 0 a 10 | 1 |
| Densidade do ar (1/m) | sim | sim | 0,001 a 0,25 | 0,05 |
| Direcionalidade (mais forte contra a luz) | sim | sim | -0,9 a 0,95 | 0,3 |
| **Distancia do rastro (m)** | sim | sim | 0 a 250 | sol 60; ponto e spot usam o alcance da luz |
| Cor do feixe | nao | sim | | cor da luz |
| Poeira: quantidade e tamanho | sim | nao | 0 a 1; 0,05 a 2 | 0 |
| Poeira: velocidade (Dust speed, doc 70) | sim | nao | 0 a 10 (0 = parada) | 1 |
| Passos (qualidade) | sim | nao | 8 a 32 | 8 |

**Limite da distancia do rastro no sol.** Em ponto e spot ela e medida a partir da luz, como se espera. No sol so da para medir a partir da camera: o mapa de sombra diz se um ponto esta iluminado, mas nao a que distancia esta a janela por onde a luz entrou. Para controlar o rastro de **uma janela**, a etapa 6 cria uma caixa volumetrica: um objeto posto no vao, com comprimento, densidade e intensidade proprios.

## 4. Correcoes ao plano do Gemini

1. A marcha usava a maior profundidade de 4 pixels, e a juncao comparava com a de 1 pixel. As duas precisam usar o mesmo pixel, senao a luz vaza nas bordas.
2. Alem da ultima cascata a sombra responde "iluminado": uma sala distante ficaria cheia de luz. A marcha do sol para no fim das cascatas.
3. 16 passos com ruido e so 2x2 amostras na juncao deixam granulado. Entra um filtro 4x4 que respeita profundidade.
4. `castShadow` vem **desligado** em ponto e spot. Sem sombra o feixe atravessa paredes: o Inspector precisa avisar, e a luz volumetrica ter prioridade nas 4 vagas de sombra.
5. O Tyndall tambem desenha o disco do sol. O disco precisa continuar.
6. `tyndallDensity` antigo (fracao da tela) nao vira densidade do ar. Projeto com Tyndall ligado abre com o efeito novo ligado e valores padrao.
7. Na parte de engines ele sugeriu RT em meia resolucao; ja existe (`rtScale`) e a cena de teste ja usa.

## 5. Etapas

| # | Etapa | Teste |
|---|---|---|
| 1 | Campos novos, JSON e compatibilidade | selftest: projeto antigo carrega; valores vao e voltam |
| 2 | Marcha do sol em meia resolucao + juncao, disco do sol mantido | parede com fresta: ar na frente da fresta claro, atras da parede escuro, com o sol **fora** da tela |
| 3 | Ponto e spot com sombra e cone | mesmo teste com spot; atras da parede escuro |
| 4 | Settings e Inspector, com aviso de sombra desligada | modo por luz muda so aquela luz |
| 5 | Filtro 4x4, poeira, medicao em D3D12 e Vulkan | ate 0,8 ms a 1080p; 0 desligado; captura antes e depois |
| 6 | Caixa volumetrica para janelas | o rastro termina na distancia pedida |

Risco: com a sombra do sol por raio ligada, o efeito ainda precisa das cascatas, que custam ~1 ms.

## 6. O que as engines grandes fazem e serve ao Light Prism

| Tecnica | Ideia | Para nos | Fila |
|---|---|---|---|
| Sombras por ritmo | cascatas distantes nao sao refeitas todo quadro | melhor ganho por esforco; sombras custam ~1 ms | Q-012 |
| SSAO em meia resolucao | 1/4 dos pixels e reconstrucao pelas bordas | SSAO custa ~0,8 ms | Q-167 |
| Escolha de luzes por sorteio ([MegaLights, Unreal](https://dev.epicgames.com/documentation/unreal-engine/megalights-in-unreal-engine)) | numero fixo de raios por pixel, para as luzes importantes, e um filtro | muitas luzes com sombra a custo fixo; exige acumulacao temporal | Q-168 |
| Sondas de GI (Lumen, Unreal) | poucos pontos tracam raios e os pixels vizinhos aproveitam | pode cortar o passe de RT (~3 ms), o mais caro do quadro | Q-169 |
| Froxels ([Wronski, SIGGRAPH 2014](https://www.advances.realtimerendering.com/s2014/wronski/bwronski_volumetric_fog_siggraph2014.pdf); [Frostbite](https://www.slideshare.net/DICEStudio/physically-based-and-unified-volumetric-rendering-in-frostbite)) | luz do ar numa grade 3D | depois de ter textura 3D no RHI | Q-170 |
| Multiplicador volumetrico por luz ([HDRP](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.5/manual/Volumetric-Lighting.html)) | cada luz tem forca e sombra proprias na neblina | confirma o "global ou individual" da secao 3 | Q-166 |
| Virtual Shadow Maps (Unreal) | sombras em paginas, so onde aparecem | nao agora: muito complexo e pesado para 4 GB | - |

Conferido por busca: MegaLights, HDRP e a ideia geral dos froxels. Lumen, Virtual Shadow Maps e sombras por ritmo vem da resposta do Gemini e de conhecimento geral, sem fonte aberta nesta rodada. Nenhum ganho foi medido aqui.

## 7. Como ficou

**Onde ligar.** Settings > Advanced Light: efeito global (vem desligado). Inspector de cada luz: Off / Use global / Custom. **+ Create > Light Window (sun beam)**: retangulo posto no vao de uma janela, com comprimento do feixe, intensidade, densidade e cor proprios; funciona com o global desligado. Padrao da janela: intensidade 0,5, densidade 0,1, comprimento 6 m. Limites: 4 luzes locais e 4 janelas por quadro.

**Passes** (`volumetric.hlsl`): marcha em meia resolucao; media 4x4 em meia resolucao; ampliacao com 4 leituras, soma na imagem e disco do sol. A matematica de CPU fica em `volumetric.hpp`. `tyndall.hlsl` foi apagado.

**Ajustes feitos olhando a imagem:**

1. Com os valores do plano, o feixe global sumia dentro da sala; mais forte, deixava o ceu branco. O raio cruza 1 a 2 m de feixe na sala e dezenas de metros ao ar livre. Agora uma curva segura so o caso aberto (`kSunHaze`).
2. Paredes inclinadas ganhavam listras na juncao: o peso por profundidade caia cedo demais.
3. **Listras na sombra de ponto e spot em luz rasante** (defeito antigo, sem relacao com o feixe): o afastamento pela normal nao acompanhava o angulo nem o tamanho do texel. Corrigido em `PointShadow.hlsli` e `soft_renderer.hpp`.

**Medidas:**

Copia do jogo do usuario, RX 6500 XT, vista Game menor que 1080p:

| Caso | Tempo de GPU |
|---|---|
| Sol, 8 passos | 0,9 ms (D3D12) |
| Sol, 16 passos | 1,1 ms (D3D12), 1,2 ms (Vulkan) |
| Sol, 32 passos | 1,7 ms |
| Um spot e um ponto | 0,4 ms |
| Uma Light Window | 0,3 ms |

FPS perto de 120 com o efeito ligado ou desligado; p99 de 8,36 a 8,7 ms. A meta de 0,8 ms para o sol global **nao foi atingida**.

**Medidas em Play (2026-12-07, RX 6500 XT 8 GB, vista Game, medianas de passe / medias de FPS):**

- Passe de luz volumetrica (D3D12): **0,90 ms**.
- FPS com GTAO + Sondas GI + Volumetrica: **253 FPS** (D3D12) / **206 FPS** (Vulkan).
- FPS com RT + Sondas GI + Volumetrica: **216 FPS** (D3D12) / **182 FPS** (Vulkan); `p99` D3D12 entre **3,1 e 5,9 ms** (abaixo dos 8,3 ms de 120 Hz).

**Limites conhecidos:**

- No feixe global, frestas de poucos centimetros ainda deixam listras verticais fracas na parede ao lado. Aumentar os passos para 32 nao muda; a suspeita, nao confirmada, e a resolucao do mapa de sombra do sol. A Light Window nao tem esse problema.
- Sem **Cast shadow**, o feixe de ponto e spot atravessa paredes; o Inspector avisa.
- Camera ortografica: sem feixes.

**OpenGL:** o passe tem GLSL 430 (`volmarch.ps`, `volblur.ps`, `volapply.ps` em `assets/shaders/glsl/`), gerado de `volumetric.hlsl` por `tools/shaders/build_glsl.py` (mesmos bindings; VS e o do SSAO). Antes o `gpu_test opengl` falhava com TOOL-E140 (GLSL nao achado) e a contagem de erros do teste ficava acima de zero. Nao testado em GPU OpenGL.
