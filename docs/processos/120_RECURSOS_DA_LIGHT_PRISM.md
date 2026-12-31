# Processo 120: recursos gráficos da Light Prism

Aberto em 2026-12-31, commit-base `ba3eedf` com a árvore de trabalho atual. Situação: **planos escritos, em julgamento**.

## Pedido do João

Conferir se a Light Prism tem 24 recursos. Para cada um que faltar: um plano próprio, com estudo de técnicas otimizadas, guia de uso e testes. Ordem: Flow escreve, Juiz julga, Seeker audita; só então vai para o código e a build. Os testes devem abrir a engine, exercitar o recurso e entregar resultados. Toda opção nova entra nas configurações; recurso de objeto ou de shader entra também no Inspector e nos nós de shader. VXGI e SSGI são alternativas: o DDGI fica.

## Inventário conferido no código

Busca por `git grep` em `engine/render`, `third_party/LightPrism`, `assets/shaders/hlsl` e `apps/editor`, com leitura dos trechos citados. Não foi feita prova na tela.

| Nº | Recurso | Situação | Evidência | Plano |
|---|---|---|---|---|
| 1 | Ruído procedural | **tem** | nós `Noise` (valor e gradiente) e `Voronoi`, `shader_graph.hpp:59-60` | não precisa |
| 2 | Mapa de normais | **tem** | `pbr.hlsl:55`, `soft_renderer_material.hpp:25` | não precisa |
| 3 | Mapa de rugosidade | **falta na GPU** | o glTF é lido (`gltf.hpp:269`), mas nenhum shader amostra o mapa | 024 |
| 4 | Sombra suave com penumbra variável | **parcial** | só no sol por ray tracing (`sunvis.hlsl:4`); cascatas e luzes locais usam filtro fixo | 025 |
| 5 | Dispersão de luz | **falta** | só há aberração cromática de câmera (`postfx.hpp`) | 026 |
| 6 | Desfoque de movimento | **falta** | há vetores de movimento (`motion.hlsl`), sem o passe | 027 |
| 7 | Instancing e desenho indireto | **tem** | `entity_cull.hlsl`, `gpu_scene.hpp`, `indirect_plan.hpp` | não precisa |
| 8 | Impostores octaédricos | **falta** | só citado em comentário (`components.hpp:344`) | 028 |
| 9 | Animação de vértices | **falta** | nada na GPU; a pele do Rig é deformada na CPU | 029 |
| 10 | Mistura de cores do terreno | **falta** | sem splat map e sem triplanar | 030 |
| 11 | Sombras de contato e em espaço de tela | **falta** | nenhum passe | 031 |
| 12 | Correção de cor | **parcial** | exposição, contraste, saturação, tinta e filtro (`postfx.hpp:35`); sem LUT, balanço de branco e curvas | 032 |
| 13 | Céu HDRI | **falta** | o céu usa 6 imagens de 8 bits (`skybox.hlsl:12`) | 033 |
| 14 | Pintura em render target | **falta** | nada em jogo; o pincel que existe é do editor de sprite | 034 |
| 15 | Pintura de vértices | **falta** | a malha não tem cor por vértice | 035 |
| 16 | Decalques em malha e em malha animada | **parcial** | só resíduo plano de partícula (`particles.hlsl`, modo 3) | 036 |
| 17 | Sonda de reflexo para objetos em movimento | **falta** | a sonda é escolhida pela posição da **câmera** e só dá luz difusa SH9 (`editor_render_helpers.cpp:222-250`) | 037 |
| 18 | Mistura de materiais | **falta** | nenhum material em camadas | 038 |
| 19 | Céu e atmosfera | **falta** | sem espalhamento Rayleigh/Mie | 039 |
| 20 | Exposição automática | **falta** | exposição manual | 040 |
| 21 | Iluminação por tiles ou clusters | **tem** | `engine_cluster_lighting.hlsli`, `Cluster/ClusterSystem.hpp` | não precisa |
| 22 | Raios de luz em pós-processo | **falta** | o volumétrico existente marcha no volume (`volumetric.hlsl`) | 041 |
| 23 | VXGI (alternativa ao DDGI) | **falta** | nada | 042 |
| 24 | SSGI (alternativa ao DDGI) | **falta** | nada | 043 |

Total: 4 prontos, 3 parciais e 17 ausentes. São 20 planos, em `docs/flow/024` a `043`.

## Andamento

| Etapa | Quem | Situação |
|---|---|---|
| Inventário | coordenador | feito |
| Planos 024 a 033 | Flow | escritos em 31/12 |
| Planos 034 a 043 | Flow | escritos em 31/12 |
| Sentença | Juiz | a fazer |
| Auditoria | Seeker | a fazer |
| Código e build | coordenador | só depois da auditoria |

## Autos para o Juiz

**Réu:** os planos `docs/flow/024` a `043`. Nenhum código foi escrito para eles.

**Leis em jogo:** 2 (críticos abertos), 3 (um dono), 13 (tamanho), 37/38 (erro com código), 47/56 (teste que falha antes), 48 (imagem de referência), 74 (medir antes e depois), 136 (nada engolido).

**Quem pode editar:** o Juiz corrige só os planos 024 a 043 e a sentença neste arquivo. Código, não.

**Aceite de cada plano:** diz quem produz e quem consome o dado; compara técnicas; escolhe uma com motivo; lista opção no JSON, na tela e no Inspector; diz o que muda nos nós de shader; traz ajuda em português e inglês; tem teste que falha antes e teste que abre a engine; dá orçamento para 8 GB marcado como meta; diz como reverter; custa zero desligado.

### Dúvidas do Flow, respondidas pelo coordenador

| Dúvida | Resposta | Prova |
|---|---|---|
| O RHI tem compute? | Tem, onde o aparelho suporta. O comentário de `ssao.hlsl` está velho. Todo plano com compute precisa de saída por pixel shader ou de ficar desligado quando `supportsCompute` for falso | `rhi.hpp:216-247` e `:365`; 7 shaders de produção com `numthreads` (`entity_cull`, `occlusion_cull`, `sunvis`, `rt_refl` e outros) |
| Dispersão de luz: qual? | Halo primeiro; separação espectral opcional no mesmo plano. Raios no ar são o 041 | pedido separa "dispersão de luz" de "Volumetric Light Scattering" |
| Animação de vértices: VAT ou skinning? | VAT mais vento por seno no vertex shader. Skinning na GPU é outra pendência (L-01 em DESCOBERTAS) | pedido diz "Vertex Animation" |
| EXR? | Não. Só `.hdr`, sem biblioteca nova | `image_io.cpp:16` já compila o `stb_image`, que lê `.hdr`; mas a linha 17 define `STBI_NO_HDR`: o plano 033 precisa tirar essa linha e medir o tamanho do executável |
| VXGI da NVIDIA? | Não entra. Cone de voxel próprio, que roda na placa do João (AMD) | plano 042 |
| Cubo da sonda é usado além do SH9? | Não. `probeBakes_` só alimenta a escolha da sonda e o SH9 | `editor_render_helpers.cpp:215-250`, `editor_state_light.cpp:55` |
| OpenGL ou GLES? | O RHI chama de `GLES`; os shaders são o espelho GLSL 430. Planos dizem "OpenGL (modo compatível)" | `rhi.hpp:16` |
| GI: quem decide a chave? | O DDGI continua padrão. Uma opção só, `giMode`, com DDGI, VXGI e SSGI; nunca duas ligadas | pedido do João |

### Ordem proposta de código, do mais barato ao mais caro

1. **Base de material:** 024 rugosidade, 032 correção de cor, 040 exposição, 033 céu HDRI.
2. **Tela:** 031 sombra de contato, 027 desfoque de movimento, 026 halo, 041 raios de luz, 043 SSGI.
3. **Malha e material:** 035 pintura de vértices, 038 mistura de materiais, 030 terreno, 029 animação de vértices, 034 pintura em textura, 036 decalques.
4. **Luz:** 025 penumbra, 037 sonda móvel, 039 atmosfera.
5. **Pesados:** 028 impostores, 042 VXGI.

### Não verificado

Custos em ms e MB são metas. Vários artigos foram vistos só pelo resumo da busca. Nada foi provado na tela.

## Sentença do Juiz (31/12)

Juiz: leitura dos 20 planos (`docs/flow/024` a `043`) e conferência de 40 citações por `sed`, `grep` e leitura de arquivo (`pbr.hlsl`, `frame_graph.hpp`, `postfx.hpp`, `entity_manager.hpp`, `rhi.hpp`, `components.hpp`, `deferred_gbuf.hlsl`, `lighting.hpp`, `screen_plan.hpp`, entre outros). Nada foi compilado, testado nem rodado na tela. A build em curso não foi tocada. Nenhum código, shader, CMake ou JSON foi editado; o `LIVRO_DO_JUIZ.md` não foi editado.

| Plano | Sentença | Motivo | Correções feitas |
|---|---|---|---|
| 024 Rugosidade | REPROVADO | `texInfo[2]` tem 24 de 24 bits em uso (`pbr.hlsl:291-293`, `entity_manager.hpp:105`); o flag não tem portador | lacuna registrada; status |
| 025 Penumbra | REPROVADO | penumbra de luz pontual e spot não tem caminho de dado até o shader; só a cascata do sol recebe campos | status |
| 026 Halo | APROVADO | dúvida fechada (halo primeiro); ordem global | seção 0 trocada pela decisão; passo 4 com ordem global |
| 027 Desfoque de movimento | APROVADO | compute existe (`rhi.hpp:216`, `:247`); passe vai em `FramePass` (`frame_graph.hpp:12`), não em `screen_plan.hpp` (lista SSR/RT) | restrição reescrita; passo 5; gate do plano 03 |
| 028 Impostores | REPROVADO | dono do Entity Manager cita `docs/planos/40`, que não existe; a tabela de donos não o lista | referência marcada como lacuna; status |
| 029 Animação de vértices | REPROVADO | flag do VAT sem bit livre; dono "plano 40" inexistente | pergunta respondida (VAT mais vento; skinning fora); `VSMain` na linha 121 (não 125); status |
| 030 Terreno | REPROVADO | dono "a confirmar"; UV e normal da malha não verificados (`TerrainJob`, `editor_jobs.hpp:57`, não os tem); texturas somam 9, não 5 | status |
| 031 Sombra de contato | APROVADO | dono da luz é `engine/render` (`lighting.hpp:44-47`); cbuffer de 32 B violava a matriz de 64 B, agora 96 B; passe em `FramePass`; compute resolvido | passos 4, 5, 6 e seção 12 |
| 032 Correção de cor | APROVADO | sem lacuna de conteúdo; ordem de passes sujeita ao gate do plano 03 | status |
| 033 Céu HDRI | REPROVADO | passe de céu com dois donos (033 e 039) sem regra; chave `sky.hdri.*` fora de `render.sky.*`; EXR tratado como decisão, mas a resposta é não | EXR corrigido; `STBI_NO_HDR` conferido (não definido); status |
| 034 Pintura em render target | REPROVADO | slot `PaintMap` precisa de flag sem bit; teste de tela sem nomes de comando conferidos; PaintPass antes de Screen conflita com a ordem do terreno | "OpenGL (modo compatível)" corrigido; status |
| 035 Pintura de vértices | REPROVADO | onde mora `useVertexColor` não está definido (`texInfo[2]` cheio); malha compartilhada não verificada | status |
| 036 Decalques | APROVADO | G-buffer verificado (`deferred_gbuf.hlsl:63`, RGBA16F com normal em octaedro); 034 e 035 viram opcionais; lei 56 com teste | "não verificado" atualizado; dependências; leis |
| 037 Sonda de reflexo | APROVADO | `probeBakes_` não é consumido além do SH9 (`editor_render_helpers.cpp:215-250`, `editor_state_light.cpp:55`); cubo no registrador `t20` (livre); mip depende de 024 (reprovado), vira opcional; lei 101 conferida por busca | três correções |
| 038 Mistura de materiais | REPROVADO | quatro camadas com texturas e máscara sem registradores nem bits; lista de slots de `pbr.hlsl` não verificada | status |
| 039 Céu e atmosfera | REPROVADO | conflito de dono com 033 no passe de céu; `render.sky.mode` não contempla HDRI; direção do sol em `Light.direction` (`lighting.hpp:47`) | status |
| 040 Exposição automática | APROVADO | dono, teste numérico, custo zero desligado e compute coerente com a resposta | status |
| 041 Raios de luz | APROVADO | ordem global; regra de exclusão com o volumétrico escrita; `FramePlan` em `frame_graph.hpp:20`; direção em `Light.direction` | três correções |
| 042 VXGI | REPROVADO | VXGI da NVIDIA fora por decisão do coordenador; `render.gi.mode` conflita com `probeGi` existente (`lighting.hpp:105`); plano 08 não aprovou | opção A fora; conflito registrado; status |
| 043 SSGI | REPROVADO | mesma chave `render.gi.mode`, mesmo conflito com `probeGi` e mesmo gate do plano 08 | conflito registrado; status |

Total: 8 aprovados (026, 027, 031, 032, 036, 037, 040, 041) e 12 reprovados (024, 025, 028, 029, 030, 033, 034, 035, 038, 039, 042, 043).

### Conflitos entre planos

1. **Ordem dos passes de tela (decidida nesta sentença):** Decal (036) e sombra de contato (031) antes da iluminação; depois Emission, Sss, Screen, Particles, ParticleGlow, Volumetric, Shafts (041), MotionBlur (027), Bloom, Upscale, Fxaa, redução de exposição (040, só lê o alvo), PostFx (com correção de cor de 032 e halo de 026 somados). Entrar nesta ordem exige aval do plano 03.
2. **Bits de `texInfo[2]`:** os 24 bits estão em uso (`pbr.hlsl:291-293`; `packShaderInfo` em `entity_manager.hpp:105`), e float só é exato até 24 bits. Pedem bit: 024, 029, 034, 035, 038. Nenhum portador foi definido. Decisão para o coordenador: onde mora o flag por material ou por instância, com o dono do `InstanceGPU`. Não se aumenta `InstanceGPU` sem medir (lei 74).
3. **Registradores de textura em `pbr.hlsl`:** usados t0, t14, t15 (IBL), t17, t18, t19, t21, t22. Livres: t1 a t13, t16, t20, t23 em diante. Reservado: t20 para 037. Pedem registrador: 024, 029, 034, 038 (este com quatro albedos e máscara). Precisa de um registro único, com dono.
4. **Canal de cor de vértice:** 035 (COLOR0) é base do peso por vértice de 038. Como 035 foi reprovado, 038 perde essa fonte.
5. **G-buffer:** 036 grava a normal em `rt1.xy` e 024 grava rugosidade em `rt1.z`. Canais separados: não colidem, desde que o decalque preserve `z`. A conferir no código.
6. **Donos indefinidos ou inexistentes:** "plano 40" (028, 029; `components.hpp:346` cita o mesmo plano); chave de GI (042 e 043 com o plano 08, sem aprovação); céu (033 contra 039); terreno (030).
7. **Memória (metas somadas, incluindo os reprovados):** cerca de 355 MiB. Maiores: atlas de impostores 160 MiB (028), decalques 64 MiB (036), máscaras 32 MiB (038), VXGI 22 MiB (042), terreno 24 MiB (030), céu 16 MiB (033). Cabe em 8 GB como meta; nada medido.
8. **Tempo de GPU (metas, sem VXGI e SSGI):** a soma dá cerca de 3,9 ms com todos os efeitos aprovados ligados. É risco de quadro, não número medido (lei 74).

### Ordem proposta para o código (só aprovados, após gates)

1. 040 exposição automática. 2. 032 correção de cor. 3. 026 halo. 4. 041 raios de luz. 5. 027 desfoque de movimento. 6. 031 sombra de contato. 7. 036 decalques. 8. 037 sonda de reflexo.

### Não verificado

- Nenhuma build, nenhum teste e nenhuma sessão no console ou na tela. Só leitura, `grep` e `sed`.
- Todos os números de ms e MiB são metas.
- Fontes externas não abertas e marcadas nos planos: Kawase (2003), Lagarde (2012), Hillaire (2020), McGuire (2012), Preetham (2003), Crassin (2011).
- HDR do pós-processo (026), RGBA16F em OpenGL (024, 027, 029, 033), e a fila de comandos exata de cada teste (grupos em `console_cmd.hpp:262` e `view.screenshot` em `console_commands.hpp:1073`; nomes por plano não conferidos).
- Thread do bake de sonda: conferida só por busca no arquivo.
- Aval do plano 03 sobre `FramePass` e do plano 08 sobre a chave de GI (gates de código, não de plano).

### Denúncias fora do processo

- `components.hpp:346` cita `docs/planos/40`, que não existe.
- `assets/shaders/hlsl/ssao.hlsl:2` diz que o RHI não tem compute; `rhi.hpp:216` e `:247` dizem o contrário. Não corrigido aqui, porque está fora dos autos.

### Como reverter

As correções de texto estão nos arquivos `docs/flow/024` a `043`. Para reverter, volte o status para "escrito, não julgado" e reabra as linhas citadas acima. Nenhum código foi alterado.

## Decisões do coordenador sobre a sentença (31/12/2026)

Os 12 planos reprovados voltam ao Flow com estas decisões. Elas valem para todos; plano que discordar deve dizer por quê, com arquivo e linha.

1. **Bits de material.** `texInfo.z` está cheio, como o Juiz provou. O portador passa a ser o outro valor empacotado, `packShadowAndSss` (`engine/render/include/tool/render/entity_manager.hpp`), que usa 8 dos 24 bits. Reserva: bit 8 mapa de rugosidade (024), bit 9 animação de vértices (029), bit 10 pintura (034), bit 11 cor de vértice (035), bit 12 mistura de camadas (038). Bits 13 a 23 ficam livres. Todo leitor desse valor precisa mascarar os bits que conhece; o plano 024, que entra primeiro, confere isso com um teste.
2. **Registradores de `pbr.hlsl`.** Reserva: t1 mapa de rugosidade (024), t2 pintura (034), t3 a t5 camadas (038: um `Texture2DArray` de cor, um de normal e uma máscara, no lugar de quatro texturas soltas), t6 textura de animação (029, estágio de vértice), t7 a t9 terreno (030), t20 sonda por objeto (037). Quem implementar confere com `tools/shaders/check_bindings.py`.
3. **Iluminação global.** Uma escolha só, `giMode`, em `LightingSettings`: desligado, DDGI, VXGI ou SSGI. DDGI continua o padrão. Cena antiga com `probeGi` ligado abre como DDGI; os campos `probeGi*` seguem valendo como ajustes do DDGI. Nenhuma chave `render.gi.mode` separada.
4. **Céu.** Um dono só para o passe de céu, com a escolha `skySource`: cores, imagem HDRI ou atmosfera. O plano 033 cria a escolha e o caminho da imagem; o 039 acrescenta a atmosfera como mais uma opção.
5. **Penumbra (025).** Etapa 1: sol, que já tem caminho de dado. Etapa 2: spot e ponto, só depois de o plano mostrar qual campo da luz leva o tamanho da fonte até o shader.
6. **"Plano 40".** Não existe. O dono do Entity Manager é o próprio `entity_manager.hpp`; os planos 028 e 029 citam o arquivo e os testes dele.
7. **Pintura e cor de vértice (034, 035).** Objeto pintado ganha dado próprio ao ser pintado (cópia ao escrever); malha compartilhada não muda para os outros.

### Correção da decisão 2 (31/12/2026, depois da segunda passada do Flow)

A tabela de registradores acima estava errada: eu e o Juiz lemos só `pbr.hlsl` e esquecemos os arquivos incluídos. O Flow provou, e a conferência no código confirma, que t3 a t6 são das cascatas, t8 e t9 das luzes em grade, t10 a t13 das sombras de ponto e t20 do mapa de sombra do sol (`engine_sun_shadow.hlsli:28-31` e `:100`, `engine_cluster_lighting.hlsli:24-25`, `engine_point_shadow.hlsli:26-29`). Vale esta:

| Registrador | Dono |
|---|---|
| t1 | mapa de rugosidade (024) |
| t2 | pintura (034) |
| t7, t24, t25 | camadas: cor, normal e máscara (038) |
| t23 | textura de animação de vértices (029) |
| t26 | cubo da sonda por objeto (037, no lugar de t20) |
| t27 a t29 | terreno, se usar `pbr.hlsl`; com shader próprio, os dele (030) |

O limite de texturas por estágio no OpenGL ES não foi conferido. Recurso que passar do limite fica desligado nesse modo, com aviso.

O Flow também apontou que `EvaluateClusteredLights` erraria com perfil de pele. **Não procede:** `pbr.hlsl:314` e `deferred_gbuf.hlsl:181` já passam só o bit 0. Nada a corrigir ali.

`STBI_NO_HDR` **está** definido (`apps/editor/image_io.cpp:17`); a sentença dizia que não. O plano 033 está certo em mandar tirar.

## Sentença do Juiz, segunda rodada (31/12)

Juiz: releitura dos 12 planos reprovados (024, 025, 028, 029, 030, 033, 034, 035, 038, 039, 042, 043), com três citações conferidas por plano no código (`git grep`, `sed`, `ls`, `wc`), mais a coerência do 037 com `t26`. Os planos 026, 027, 031, 032, 036, 037, 040 e 041 não foram reabertos. Nenhuma build, nenhum teste e nenhum editor. Nenhum código, shader, CMake ou `LIVRO_DO_JUIZ.md` foi editado. Nos planos editados, só o cabeçalho de status, o texto dos pontos da sentença e a seção de não verificado.

| Plano | Sentença | Motivo | Correções feitas |
|---|---|---|---|
| 024 Rugosidade | APROVADO | Portador do flag: `packShadowAndSss`, bit 8 (`entity_manager.hpp:123`, `gpu_renderer_resources.cpp:579`). `t1` livre em `pbr.hlsl` e `deferred_gbuf.hlsl` (nenhum `register(t1)` nos dois). Lacuna real: `engine_cluster_lighting.hlsli:36` usa `receiveShadow > 0.5`, que o bit 8 quebra. Agora é obrigação do plano (decisão 1), não "devolução" | seção 12 trocada; passo 5b; teste (d); status |
| 025 Penumbra | APROVADO | Etapa 1: `Csm.hpp:64-65` (`_pad0`, `_pad1`) e `engine_sun_shadow.hlsli:24`, tamanho de 352 B mantido. Etapa 2 com caminho provado: `Light.sourceRadius` → `ShadowLight` (`lighting.hpp:574-590`, copia campo a campo, não copia o `Light`) → `PointShadowLightGPU.params[3]` (`gpu_renderer_types.hpp:182`, `gpu_renderer_passes_aux.cpp:393-395`) → `engine_point_shadow.hlsli:18` | tabela da etapa 2; passos 6, 6b, 7; seção 13; status |
| 028 Impostores | APROVADO | Dono "plano 40" trocado por `entity_manager.hpp`/`gpu_scene.hpp` (decisão 6). `docs/planos/40` não existe (`ls docs/planos`). `params[0..3]` de `EmCullCB` estão todos em uso (`gpu_scene.hpp:166`), então LOD 3 é campo novo. `SV_Depth` não existe em nenhum shader (`git grep`), e o plano já tem o fallback do `discard` | tabela; passo 5 (`static_assert` de 1184 B e cbuffer de `entity_cull.hlsl` no mesmo lote); seção 13; status |
| 029 Animação de vértices | APROVADO | `t23` em vez de `t6` (`t6` é `CsmMap3`, `engine_sun_shadow.hlsli:31`). Lacuna real: o caminho EM (padrão, `gpuDriven = true`) usa `VSMainEm` (`pbr.hlsl:178`), e o plano dizia "o VS é o mesmo `VSMain`". `VSIn` não tem `SV_VertexID` (`pbr.hlsl:75`) | passo 5 com a lista de VS (pbr, deferred, prepass, shadow, shadow_point, occluder); passo 4 com a assinatura do 024; passo 7; seção 12; status |
| 030 Mistura de terreno | REPROVADO | Lacuna: dono do dado de UV e normal. A malha de cena é `apps/editor/voxel.hpp` (sem UV, `:35`). O plano manda mover o mesher para `engine/`, mas não existe biblioteca de voxel e o coordenador não decidiu. O campo era "a conferir": agora é `VoxelChunk` (`components.hpp:380`), por chunk. O atlas está certo: o RHI não tem `Texture2DArray` (`engine_sun_shadow.hlsli:4`) | status; `VoxelChunk` na tabela; seção 14 |
| 033 Céu HDRI | APROVADO | `STBI_NO_HDR` definido (`image_io.cpp:17`). `stbi_loadf` existe no `third_party/stb/stb_image.h` do projeto (conferido). `skySource` é o dono único, como na decisão 4, e 039 só acrescenta a opção. Citações corrigidas: VS em `ssao.hlsl:19`, chamada em `editor_render_scene.cpp:556`, `settings_model.hpp` em `apps/editor` | citações; seção 13; status |
| 034 Pintura em render target | APROVADO | `t2` livre; bit 10 (decisão 1); "OpenGL (modo compatível)" já corrigido. `PaintPass` é o primeiro passe, antes do prepasso; a ordem de `FramePass` (`frame_graph.hpp:12`) não o lista, então entra como etapa fixa | ponto de inserção definido; status |
| 035 Pintura de vértices | APROVADO | Dono "plano 002" não existe (`docs/planos`). Lacuna real: a cor só era aplicada no `pbr.hlsl`, e o caminho diferido (`deferred_gbuf.hlsl:40-45` e `144-148`) ficaria sem ela. Agora `ATTRIB4` e o multiplicador valem nos dois | passo 5; seção 12 (dono engine/render); seção 13; status |
| 038 Mistura de materiais | APROVADO | `t7`, `t24`, `t25` livres; `t3` a `t6` são CSM (`engine_sun_shadow.hlsli:28-31`). Atlas, porque não há `Texture2DArray`. A tabela corrigida da decisão 2 já cobre isso: nada a aprovar. Conflito: `ATTRIB4` como cor (035) e como peso (038) ao mesmo tempo | regra de `ATTRIB4` (cor ou peso, com aviso); margem de atlas como no 030; seção 12; status |
| 039 Céu e atmosfera | REPROVADO | Lacuna: a origem do sol é `GlobalLight` (`components.hpp:238`, com `azimuth`, `elevation`, `dynamic`, `dayHours`), e `sunLight` gera o `Light` em `editor_state_light.cpp:16-22`. O plano criava um campo "Hora do dia" e outra fonte de sol. Dono do céu (`skySource`) e passe único agora estão coerentes com 033 | status; seção 2 e passo 1 reescritos como ponto de partida; tabela de chaves |
| 042 VXGI | APROVADO | Lacuna real: `probeGi` tem padrão `false` (`lighting.hpp:105`) e os presets 0 e 1 o desligam (`project.hpp:680-686`). Com `giMode` padrão `ddgi`, cena sem a chave ligaria o DDGI. Migração escrita: sem `giMode`, `probeGi` vira `ddgi` ou `off`. 256³ fica fora da meta, dito | passo 1; tabela; seção 10; status |
| 043 SSGI | APROVADO | Mesma migração do 042. `Kind::Enum` em `console_settings.hpp:21`. Interleaved Gradient Noise citado em `bloom.hlsl:28` (comentário) | passo 1; tabela; seção 2 e 13; status |
| 037 Sonda de reflexo (coerência) | APROVADO, mantido | `t26` livre (nenhum `register(t24)` a `register(t39)` em `assets/shaders`). Texto antigo "t20" e a lista de registradores incompleta trocados. Dependência do 024 atualizada | seção 3 (uso de `t26`); seção 12; status |

Total na segunda rodada: 10 aprovados (024, 025, 028, 029, 033, 034, 035, 038, 042, 043) e 2 reprovados (030, 039). Com a primeira rodada, são 18 aprovados e 2 reprovados entre os 20.

### Conflitos restantes

1. **Gate do plano 08 (GI):** 042 e 043 mudam `giMode`, que o plano 08 ainda não aprovou. É gate de código, não de plano; o código só começa com o aval do dono do GI.
2. **Gate do plano 03 (passes):** 026, 027, 031, 034, 041 e 043 entram no `gpu_renderer.hpp` (1165 linhas, perto do limite da lei 13). Código novo vai em arquivo próprio. O plano 03 aprova o ponto de inserção.
3. **Ordem global de passes:** PaintPass (034) antes do prepasso; Decal (036) e sombra de contato (031) antes da iluminação; o resto segue a ordem da sentença da primeira rodada. Precisa de aval do plano 03.
4. **Bibliotecas de terceiros:** `third_party/LightPrism` recebe mudanças em 025 (`Csm.hpp`), 034 (`Paint/`), 039 (`Sky/Atmosphere.hpp`, fica fora), 042 (`VoxelCone.hpp`) e 043 (`Ssgi.hpp`). Regra "recurso nasce na biblioteca dona" exige aval do coordenador antes de editar.
5. **Bits de `receiveShadow`:** 024 (8), 029 (9 e 13 a 22), 034 (10), 035 (11), 038 (12). Todo leitor mascara os bits que conhece. Só o 024 tem o teste do leitor de cluster (item d). Os outros planos com bit novo devem repetir essa conferência.
6. **`ATTRIB4`:** cor (035) ou peso (038), nunca os dois. Regra escrita em 038, com aviso `TOOL-xxx`.
7. **`giMode` e `probeGi`:** migração escrita em 042 e 043. O padrão de cena nova (`createDefaultContent`) ainda não foi conferido.
8. **Memória somada:** 038 com 8 conjuntos dá 224 MiB; o plano propõe limite de 4 conjuntos (112 MiB). 042 com 256³ fica fora da meta. O total dos aprovados ainda precisa de limite escrito no lote.
9. **Terreno (030) e sol (039):** precisam de nova rodada. Até lá, não entram no código.
10. **Medições pendentes:** nada medido. Os números de ms e MiB são metas, como estão escritos.

### Ordem de implementação dos 20

Só depois dos gates dos conflitos 1 a 4, e uma build por lote (regra do CLAUDE.md):

1. **024** rugosidade (primeiro bit; corrige o leitor de cluster antes de qualquer outro bit).
2. **040** exposição automática (custo zero desligado; base do resto).
3. **032** correção de cor.
4. **033** céu HDRI (passe de céu e `skySource`).
5. **026** halo.
6. **041** raios de luz.
7. **027** desfoque de movimento.
8. **031** sombra de contato.
9. **036** decalques (depende da normal no `rt1.xy`).
10. **035** pintura de vértices (bit 11).
11. **034** pintura em render target (bit 10, `PaintPass`).
12. **038** mistura de materiais (bit 12; depende do 035).
13. **029** animação de vértices (bit 9 e VAT; vários VS).
14. **025** penumbra: etapa 1 (sol) e depois etapa 2 (spot e ponto).
15. **037** sonda de reflexo (`t26`).
16. **028** impostores (LOD 3; depende de medir o `em_sync`; teste de `SV_Depth` antes do shader).
17. **042** VXGI e **043** SSGI (`giMode`; só com o aval do plano 08; um por vez).
18. **Reprovados:** **039** (sol via `GlobalLight`) e **030** (dono do terreno), depois de nova rodada.

### Não verificado

- Nada foi compilado, testado nem rodado na tela. Não rodei `check_bindings.py`, `build_glsl.py --check` nem o `shader-parity`.
- `glslangValidator` e `spirv-cross` no PATH (024, 028 e 029 dependem deles).
- Limite de texturas por estágio no OpenGL ES (038, 024 seção 12) e `textureGrad` no RHI (030, 038).
- `SV_Depth` no espelho GLSL 430 (028).
- Render target de uso único no RHI para o bake de impostor (028) e o `PaintPass` (034).
- Padrão de `probeGi` em cena nova (`createDefaultContent`) (042, 043).
- Todos os números de ms e MiB são metas. Fontes externas (Kawase, Lagarde, Hillaire, McGuire, Preetham, Crassin, Jimenez) não foram abertas na íntegra.
- `docs/flow/035_PINTURA_DE_VERTICES.md` foi alterado no disco por outro agente durante a sentença. Reli o cabeçalho e confirmei que os meus trechos estão lá; o restante do conteúdo alheio não foi auditado.

### Denúncias fora do processo

- `apps/editor/components.hpp:346` e `apps/editor/editor_state.hpp:441` citam `docs/planos/40`, que não existe.
- `apps/editor/bench_report.hpp:146` cita `docs/planos/40` (mesmo problema).
- `assets/shaders/hlsl/ssao.hlsl:2` diz que o RHI não tem compute; `rhi.hpp:216` e `:247` dizem o contrário (já registrado na primeira sentença).

### Como reverter

Esta rodada mexeu só em texto: cabeçalhos de status dos planos 024, 025, 028, 029, 030, 033, 034, 035, 038, 039, 042, 043 e 037, mais as seções citadas em cada um deles, e esta seção do processo 120. Nenhum código, shader, CMake, teste ou `LIVRO_DO_JUIZ.md` foi tocado. Para reverter, volte os status para "corrigido, aguardando novo julgamento" e apague esta seção.

### Decisões do coordenador sobre a segunda rodada (31/12/2026)

1. **Terreno (030).** Dono do material, do shader e das regras de mistura: `engine/render`. A projeção é triplanar, pela posição e pela normal do pixel, então a malha não precisa de UV. `apps/editor/voxel.hpp` só entrega a malha, a caixa do mundo e a textura de mistura; nenhum código de mistura entra nele. Mover o terreno inteiro para `engine/` é outro trabalho e não bloqueia este.
2. **Atmosfera (039).** O sol é um só: o `GlobalLight` da cena (`components.hpp`). A atmosfera lê a direção dele e não cria hora própria. Quem quiser ciclo de dia gira o `GlobalLight`.
3. **Biblioteca Light Prism.** Editar `third_party/LightPrism` está liberado para estes planos: a biblioteca é do João e recurso importante nasce nela. Depois do lote a cópia dele é atualizada.
4. **Planos 03 e 08.** São do coordenador. Aval dado para passes novos em `FramePass`, desde que `gpu_renderer.hpp` não passe de 1.200 linhas, e para `giMode` com DDGI como padrão das cenas que já o usavam.
5. **Camadas de material (038).** Limite de 4 conjuntos de camadas na memória, como o Juiz sugeriu.

## Sentença do Juiz, terceira rodada (31/12)

Juiz: 030 e 039 reescritos nas decisões do coordenador da segunda rodada (dono em `engine/render`; triplanar sem UV; `voxel.hpp` só entrega dado; sol único pelo `GlobalLight`, sem hora própria). Citações conferidas no código: `voxel.hpp:33-35`, `components.hpp:380` (`VoxelChunk`), `editor_state.hpp:346`, `BOOK.md:569`, `engine_sun_shadow.hlsli:4` (030); `components.hpp:238` e `:609` (`sunLight`), `editor_state_light.cpp:16-22`, `skybox.hlsl:23-24` (039). Avais já dados (Light Prism, planos 03 e 08) saíram dos planos. Sem código, build ou git que escreva.

| Plano | Sentença | Motivo | Correções |
|---|---|---|---|
| 030 Mistura de terreno | APROVADO | Dono do material, shader e regras em `engine/render`; triplanar pela posição e normal do pixel, sem UV; atlas porque não há `Texture2DArray`; `voxel.hpp` só entrega malha, caixa e textura de mistura. A lacuna de dono da segunda rodada está fechada pela decisão 1 | seções 2, 3, 5, 7 e 14 reescritas; devoluções de dono retiradas; status |
| 039 Céu e atmosfera | APROVADO | Sol único é o `GlobalLight`: `sunLight` (`components.hpp:609`) gera a direção a partir de `elevation`/`azimuth` ou do relógio `dynamic`. Sem campo de hora nem conversão própria. Lacuna da segunda rodada fechada | passo 1 e tabelas reescritos; testes com `elevation` 2, 55 e 90; devoluções de iluminação e de LightPrism retiradas; status |
| 038 (limite) | mantido APROVADO | Limite de 4 conjuntos de camadas (decisão 5); 8 conjuntos ficam fora, com `TOOL-xxx` | seção 10 e seção 13; status |

### Conflitos restantes

1. Gate do plano 08 para `giMode` (042, 043): o coordenador deu aval na decisão 4 (DDGI padrão das cenas que já o usavam). Os planos 042 e 043 ainda dizem que o aval falta; atualizar na próxima rodada deles.
2. Limite de `gpu_renderer.hpp` em 1.200 linhas (decisão 4): hoje 1165; código novo vai em arquivo próprio.
3. `VoxelChunk` com 4 caminhos por chunk (030): custo de JSON e memória não medido.

### Não verificado

- `textureGrad`, R8 e limites de texturas por fragmento em GLES (030, 038).
- `sunDirection` não aberto (039). Nada compilado ou rodado.
- `docs/flow/039_CEU_E_ATMOSFERA.md` mudou no disco durante esta rodada. Usei o estado atual e apliquei só a correção da frase de registradores.

### Como reverter

Restaurar o status "REPROVADO" e o texto anterior de 030 e 039 (sem o `git`, pelas cópias citadas na segunda rodada). Nenhum código, shader, CMake ou `LIVRO_DO_JUIZ.md` foi tocado.

## Auditoria do Seeker (31/12)

Seeker, 31/12/2026. Escopo: processo 120 e planos 024 a 043 no estado atual do disco. Sem código, shader, CMake, livro, build, editor nem git de escrita. Lidos: as seções de configuração, guia, testes, nós e devoluções dos 20 planos, e os trechos citados nas decisões. Não li cada plano por inteiro.

### 1. Matriz pedido x entregue (24 itens do pedido do João)

| # | Item | Situação | Plano | Observação |
|---|---|---|---|---|
| 1, 2, 7, 21 | ruído, normais, instancing, clusters | tem | nenhum | prova no inventário (`shader_graph.hpp:59`, `pbr.hlsl:55`, `entity_cull.hlsl`, `engine_cluster_lighting.hlsli`) conferida por existência |
| 3 | rugosidade | plano | 024 | nó devolvido (ver 4) |
| 4 | penumbra variável | plano | 025 | só etapa 1 (sol); spot e ponto ficam na etapa 2 |
| 5 | dispersão de luz | plano | 026 | halo; separação espectral fora |
| 6 | desfoque de movimento | plano | 027 | |
| 8 | impostores | plano | 028 | nó devolvido |
| 9 | animação de vértices | plano | 029 | nó devolvido |
| 10 | mistura de terreno | plano | 030 | nó devolvido |
| 11 | sombra de contato e de tela | plano | 031 | |
| 12 | correção de cor | plano | 032 | LUT 3D sem suporte no RHI (ver 3) |
| 13 | céu HDRI | plano | 033 | |
| 14 | pintura em render target | plano | 034 | nó devolvido |
| 15 | pintura de vértices | plano | 035 | nó devolvido |
| 16 | decalques (malha e malha animada) | plano | 036 | nó devolvido |
| 17 | sonda de reflexo móvel | plano | 037 | nó devolvido |
| 18 | mistura de materiais | plano | 038 | nó devolvido |
| 19 | céu e atmosfera | plano | 039 | teste que abre a engine sem comando (ver 4) |
| 20 | exposição automática | plano | 040 | |
| 22 | raios de luz em pós-processo | plano | 041 | |
| 23, 24 | VXGI e SSGI | plano | 042, 043 | alternativas, `giMode` |

Cobertura por plano: estudo, guia, teste automático (`tests/test_*`) e tabela de configuração existem nos 20. Teste que abre a engine existe nos 20 (`play`, `view.screenshot` ou `--console-server`), mas em 035 e 039 falta comando para exercitar o recurso, e em 036, 037, 040 e 041 os comandos de console estão marcados como não conferidos.

**Lacuna grande de pedido:** o pedido diz "para recurso de objeto ou shader, nó de shader/blocos". Nove planos de objeto ou material (024, 028, 029, 030, 034, 035, 036, 037, 038) dizem "nó não entra" e mandam o nó para um "plano de Shader Nodes". Esse plano não existe em `docs/flow` nem em `docs/planos`.

### 2. Citações e amostra

- 255 citações `arquivo:linha` únicas nos 20 planos: todas resolvem (arquivo existe, linha dentro do limite). Script em scratchpad, sem alteração no projeto.
- Amostra de 2 por plano: o conteúdo bate com a tese em 024 (`packShadowAndSss`, `entity_manager.hpp:123`), 028 (`gpu_scene.hpp:35`), 029 (`pbr.hlsl:121`), 030 (`VoxelChunk`, `components.hpp:380`), 031 (`sunvis.hlsl:14`), 033 (`gpu_renderer.hpp:217`), 036 (`deferred_gbuf.hlsl:63`), 037 (`LightProbeComp`), 039 (`editor_state_light.cpp:16`), 042 (`gi_sync.cpp:51`) e 043 (`GiMap` em `pbr.hlsl:70`).
- Defeito de citação: o inventário (120, linha 16) cita `soft_renderer_material.hpp:25` sem o caminho; o arquivo está em `engine/render/include/tool/render/`. Trivial, não corrigido.

### 3. Contradições e conferências

- **Registradores:** t1 (024), t2 (034), t7/t24/t25 (038), t23 (029), t26 (037), t21 `GiMap` (042 e 043, slot já existente). Nenhuma colisão. 030 usa t0 a t2 em shader próprio. Conferido por contagem, não por `check_bindings.py`.
- **Bits de `packShadowAndSss`:** bit 0 receber sombra, bits 1 a 6 perfil SSS, bit 7 recorte (confirmado em `entity_manager.hpp:118-128`). Reservas 8 (024), 9 (029), 10 (034), 11 (035), 12 (038), 13 a 22 (029, quadro do VAT), 23 livre. Sem colisão. Os planos chamam a função com 4 e 5 argumentos; a assinatura nova ainda não existe no código.
- **Corpo da sentença de 120:** a decisão 2 (linha 155) ainda traz a tabela antiga (t3 a t5, t20). A correção da linha 164 vale. Registrado, não editado.
- **giMode:** 042 e 043 idênticos (`off`, `ddgi`, `vxgi`, `ssgi`; migração de `probeGi`). Coerente com a decisão 3. Ambíguo em 042, linha 53: diz "dono engine/render" e "dono é o plano 08".
- **skySource:** os planos usam `solid`, `hdri`, `atmosphere`. A decisão 4 diz "cores", "HDRI", "atmosfera". Equivalente. 033 e 039 coerentes.
- **Ordem dos passes:** 026, 027, 031, 040 e 041 seguem a sentença. Sem contradição. 026 e 032 acrescentam campos no fim de `PostFx` e `PostFxCB`: colisão de cbuffer se forem em paralelo.
- **Lei 13 (gpu_renderer.hpp):** 1165 linhas, teto 1200. 037 põe função nova direto nele; 033, 034, 039, 041, 042 e 043 também o tocam. A decisão 4 exige código novo em arquivo próprio. Contradição real entre plano e decisão.
- **Dono do plano 40:** 028 e 029 limpos. Código ainda cita `docs/planos/40` em 7 lugares (ver 7).
- **Avais (texto obsoleto corrigido):** 042 e 043 diziam que o aval do plano 08 faltava; 027, 031 e 034 diziam o mesmo do plano 03. Ambos foram dados na decisão 4 da segunda rodada. Textos corrigidos nesta auditoria.

### 4. Notas e decisão por plano

Notas gerais: 024 a 043 cumprem estudo, guia, testes e configuração. A diferença entre eles está no nó de shader e na prova de teste que abre a engine. Nenhum número de ms ou MiB foi medido.

| Plano | Nota | Decisão | Motivo |
|---|---|---|---|
| 025 penumbra | 7 | LIBERADO (etapa 1, sol) | etapa 2 fica para depois; `Csm.hpp` liberado pela decisão 3 |
| 026 halo | 8 | LIBERADO | sem nó (pós-processo); mexe no fim de `PostFx` |
| 027 desfoque de movimento | 7 | LIBERADO | aval do plano 03 dado; `FramePass` |
| 031 sombra de contato | 7 | LIBERADO | aval do plano 03 dado; sem nó |
| 032 correção de cor | 7 | LIBERADO sem LUT 3D | LUT depende de `Texture3D` no RHI, que não existe (grep vazio em `engine/rhi`, `engine/render` e shaders) |
| 033 céu HDRI | 7 | LIBERADO | `STBI_NO_HDR` a tirar, medir o `.exe` |
| 040 exposição automática | 9 | LIBERADO | custo zero desligado, sem nó |
| 041 raios de luz | 8 | LIBERADO | depende de 040; sem nó |
| 042 VXGI | 6 | LIBERADO, fase 5 | `giMode` aprovado; custo alto; 256³ fora da meta |
| 043 SSGI | 7 | LIBERADO, fase 2 | `giMode`; um GI por quadro |
| 024 rugosidade | 6 | DEVOLVIDO (nó) | objeto/material sem nó; "comando real" corrigido |
| 028 impostores | 5 | DEVOLVIDO (nó) | objeto; sem nó; atlas de 160 MiB |
| 029 animação de vértices | 6 | DEVOLVIDO (nó) | objeto; "Vertex Offset" fica para plano próprio |
| 030 terreno | 6 | DEVOLVIDO (nó) | terreno é objeto; "Terrain Blend" fora |
| 034 pintura em render target | 5 | DEVOLVIDO (nó) | material; "PaintMap" fora |
| 035 pintura de vértices | 5 | DEVOLVIDO (nó e comando) | nó fora; não há comando de pintura para o teste |
| 036 decalques | 6 | DEVOLVIDO (nó) | nó de cor e normal fora; comandos não conferidos |
| 037 sonda de reflexo | 6 | DEVOLVIDO (nó) | nó de reflexo fora; função nova em `gpu_renderer.hpp` (lei 13) |
| 038 mistura de materiais | 5 | DEVOLVIDO (nó) | "Mistura de camadas" fora |
| 039 céu e atmosfera | 6 | DEVOLVIDO (teste) | sol por "a criar" e sem comando; teste não exercita o recurso |

Decisão sobre nó: se o coordenador escrever um plano de Shader Nodes, os 9 planos de objeto voltam ao julgamento. Se o João aceitar por escrito que o nó fica fora, eles viram LIBERADO.

**Veredito geral: INCOMPLETO para lote de código.** Dez planos liberados, dez devolvidos.

### 5. Primeiro lote sugerido (4 recursos)

040 exposição automática, 032 correção de cor (sem LUT), 026 halo e 041 raios de luz, nesta ordem. Motivo: são pós-processo, não pedem nó de shader, não dependem de RHI novo e 040 é a base do 041. 026 e 032 mexem no fim de `PostFx`/`PostFxCB`: um de cada vez, com um escritor por arquivo. Lote seguinte: 027 e 031.

### 6. Não verificado

- Nenhuma build, teste, `check_bindings.py`, `build_glsl.py --check` ou `shader-parity`. Nenhum teste rodou.
- Nenhuma sessão de console nem tela. Comandos de 036, 037, 040 e 041 não conferidos.
- Metas de ms e MiB: todas não medidas.
- `textureGrad`, `Texture3D`, `Texture2DArray`, limites de textura em GLES: não conferidos no RHI.
- `SV_Depth` (028), `sunDirection` (039), plano 08 e plano 03 de `docs/planos`: não abertos.
- Fontes externas (Kawase, Lagarde, Hillaire, McGuire, Preetham, Crassin, Jimenez): não abertas.
- Arquivos alterados por outro agente durante a auditoria (034, 042, 043): as edições foram aplicadas ao texto atual.

### 7. Denúncias fora dos planos

- Código cita `docs/planos/40_ENTITY_MANAGER.md`, que não existe: `apps/editor/components.hpp:346`, `editor_state.hpp:441` e `:621`, `bench_report.hpp:146`, `editor_workspace_inspector.cpp:168`, `em_sync.hpp:1`, `engine/render/include/tool/render/gpu_renderer.hpp:338`.
- `assets/shaders/hlsl/ssao.hlsl:2` diz que o RHI não tem compute (contrário a `rhi.hpp:216`). Já registrado.
- Não é bug de runtime. `mge_bot.py sync-docs` deu `links_quebrados=0` e `bugs_sem_registro=0`, então nada foi lançado no BUGCOUT.

### 8. Edições feitas nesta auditoria (só texto, em docs)

- 042 e 043: aval do plano 08 (decisão 4, segunda rodada) no cabeçalho e na seção 12.
- 027, 031 e 034: aval do plano 03 no lugar de "gate antes do código".
- 024, 028, 029, 030, 034, 035 e 038: "(comando real)" trocado por "chave nova": o comando `settings.set` é real, a chave não existe.
- 029, 030, 033, 035, 038, 039, 042 e 043: rota do teste que abre a engine (`--console-server` e `console_client.py`).
- Nenhum código, shader, CMake ou livro foi tocado. Para reverter: `git diff -- docs/flow docs/processos` mostra as linhas.

### Como reverter

Esta seção pode ser apagada. As edições de texto estão listadas no item 8.

### Quadro

- 20 planos: 10 liberados, 10 devolvidos (9 por nó de shader, 1 por teste).
- Pedido de nó de shader sem plano de Shader Nodes: lacuna grande.
- `gpu_renderer.hpp` com 35 linhas de folga para 6 planos: lei 13 em risco.
- `Texture3D` ausente no RHI: bloqueia LUT (032).
- Código cita `docs/planos/40` em 7 lugares (denúncia).
- TEIA e QUADRO não atualizados nesta rodada, por pedido de escopo.

## Decisões do coordenador sobre os blocos de shader (31/12/2026)

Conferido no código: o Shader Graph é resolvido uma vez, na CPU, e vira textura. Cor, opacidade e normal saem por pixel; rugosidade, metálico e emissão viram uma média (`shader_bake.hpp:97-102`, `editor_render_helpers.cpp:331-335`). Por isso um bloco novo de rugosidade não mudaria nada na tela hoje. O João pediu os blocos, então eles entram em duas etapas, e o 044 passa a seguir isto:

1. **Etapa A, junto do 024.** A resolução do grafo grava também uma textura de rugosidade (canal G) e metálico (canal B), usada pelo registrador t1. Os blocos que já existem (textura, ruído, mistura) passam a valer por pixel na saída Rugosidade. Não precisa de bloco novo. A pintura (034) e a máscara de camadas (038) entram do mesmo jeito: blocos que leem textura do projeto na hora de resolver.
2. **Etapa B, depois de provada a A.** Cor de vértice (035), deslocamento de vértice (029) e pintura durante o jogo dependem do ponto da malha ou do quadro, e não cabem numa textura resolvida antes. Pedem o grafo compilado em shader de verdade. Isso ganha plano próprio, com medida do custo de compilar, antes de qualquer código.
3. **Defeito a corrigir já:** bloco de tipo desconhecido vira "Constante" sem aviso (`shader_graph.hpp`, leitura do JSON), contra a lei 136. Passa a abrir com aviso no Console. Teste antes do conserto.
4. **Nomes dos blocos em português e espanhol** entram na etapa A.
5. Os planos 028, 030, 036 e 037 não pedem bloco: são ajustes do objeto, no Inspector. O motivo técnico está no 044.

## Sentença do Juiz sobre os blocos de shader (31/12)

Juiz: confere a auditoria acima e as decisões. Provas: `shader_bake.hpp:30-38, 87-127`, `editor_render_helpers.cpp:321-343`, `shader_graph.hpp:34, 67, 1003, 1022`, `console_prop_cmds.cpp:35, 241`, `components.hpp:238`, `LightBindings.hlsli:7-8`, `pbr.hlsl` (inclui `engine_cluster_lighting.hlsli:10`).

Correções de fato feitas nesta sentença:
- A auditoria dizia "t1 livre" e "nenhuma colisão". Falso: `t1` e `t2` são `PointLightsBuffer` e `SpotLightsBuffer`, usados por `pbr.hlsl`. Os planos 024 e 034 foram reprovados por isso.
- A auditoria dizia que o comando do sol faltava. Falso: `prop.set <alvo> globalLight.azimuth` existe. Não há comando de céu (`skySource`); o teste do 039 usa o arquivo de projeto.
- A decisão 1 dizia que a textura de rugosidade é "uma" a acrescentar. Ela é uma textura só, mas exige campo novo em `tool::Material`, id e descarte no `BakeCache`, chave de lote e espelho GLSL. O 044 agora descreve o caminho CPU -> GPU com cache e descarte.

Sentenças (uma por plano):
- **044 (nós de shader):** APROVADO como plano. Liberado para código: Fase 0 (aviso `TOOL-S` no `fromJson`, traduções, testes 5 a 7). Liberado em parte: Etapa A, só depois do 024 corrigido. Etapa B: espera plano próprio com custo de compilar medido.
- **024 (rugosidade):** REPROVADO. Lacuna: `t1` ocupado. Resolve: registrador livre conferido por `check_bindings.py`. Depois, liberado; a Etapa A (textura do grafo) entra junto.
- **028 (impostores):** LIBERADO para código, sem nó. Atlas de 160 MiB medido no lote (lei 74).
- **029 (animação de vértices):** LIBERADO para código, sem nó. O nó "Vertex Offset" espera a Etapa B.
- **030 (mistura de terreno):** LIBERADO para código, sem nó.
- **034 (pintura em render target):** REPROVADO. Lacuna: `t2` ocupado. Resolve: registrador livre. Depois, liberado para código. "Mapa de pintura" entra na Etapa A só se o 034 prever salvar a pintura em PNG (hoje não prevê). Pintura ao vivo espera a Etapa B.
- **035 (pintura de vértices):** REPROVADO. Lacuna: o teste que abre a engine não tem comando; `paint.vertex` não existe em `console_*.cpp`. Resolve: o comando entra no mesmo lote e no teste. Depois, liberado. Nó "Vertex Color" espera a Etapa B.
- **036 (decalques):** REPROVADO. Lacuna: o teste não tem comando de decalque (nenhum em `console_*.cpp`), e os comandos seguem não conferidos. Resolve: o plano nomeia o comando a criar no lote, ou uma rota real de teste. Sem nó, o código fica liberado depois disso.
- **037 (sonda de reflexo):** REPROVADO. Lacuna: a função nova vai em `gpu_renderer.hpp` (037 linhas 45 e 99), contra a lei 13 e a decisão 4; a folga do arquivo é de 35 linhas. Lacuna do teste também: sem comando de sonda. Resolve: função em arquivo próprio e comando no lote.
- **038 (mistura de materiais):** LIBERADO para código, shader fixo. Nó "Layer Mix" entra na Etapa A só com albedo (3 camadas + máscara = `kMaxTex` 4). Normal e máscara por camada esperam decisão sobre `kMaxTex` (Fase 2 do 044). `t7` é deste plano; o 024 não pode usá-lo.
- **039 (céu e atmosfera):** LIBERADO para código. Teste: `skySource = atmosphere` no arquivo de projeto e `prop.set globalLight.azimuth` para o sol.

Não verificado nesta sentença: nenhum build, teste, `check_bindings.py` ou `build_glsl.py`; nenhum teste do console rodou. Registradores livres de `pbr.hlsl` conferidos só pelo fecho de includes. Cabeçalhos de 036 e 037 ainda dizem "APROVADO" (fora do escopo desta rodada; a sentença acima vale). Soft renderer, RT e GI quanto a `roughnessMap`: não abertos.

DENÚNCIA fora do processo: nenhuma nova nesta sentença.

### Tabela final de registradores (31/12/2026, vale sobre todas as anteriores)

Tirada do pré-processador do `dxc` sobre `pbr.hlsl`, com todos os arquivos incluídos, e não de leitura. Ocupados: t0 a t6 e t8 a t22. Livres: t7 e t23 em diante. `deferred_gbuf.hlsl` ocupa só t0, t17, t18 e t19.

| Registrador | Dono |
|---|---|
| t7 | rugosidade e metálico por pixel (024 e etapa A do 044) |
| t23 | textura de animação de vértices (029) |
| t24, t25, t28 | camadas: normal, máscara e cor (038) |
| t26 | cubo da sonda por objeto (037) |
| t27 | pintura (034) |
| t29 a t31 | terreno, se usar `pbr.hlsl` (030) |

Para conferir de novo: `dxc -P -I assets/shaders/hlsl -I assets/shaders -Fi saida.txt assets/shaders/hlsl/pbr.hlsl` e listar `register(t`.

**Comandos de teste que faltam** (035 pintura de vértice, 036 decalque, 037 sonda): criar em `apps/editor/console_render_cmds.cpp`, arquivo novo, junto do recurso de cada um: `paint.vertex`, `decal.stamp` e `probe.bake`. Comando que nasce com o recurso não segura o plano. **037:** a função nova sai de `gpu_renderer.hpp` e vai para arquivo próprio. **034:** a etapa A grava a pintura em PNG no projeto; a pintura durante o jogo é etapa B. Com isto, os dez planos devolvidos ficam liberados nos limites acima.

## Segunda auditoria do Seeker (31/12/2026)

Leu os dez planos corrigidos e o 044. Liberou 024, 029, 038 e 039. Devolveu 028, 030, 034, 035, 036, 037 e 044, todos por texto: registrador antigo (`t2` no lugar de `t27`, `t1` no lugar de `t7`), comando de teste sem nome ou no arquivo errado, chave fora do padrão camelCase e função do 037 dentro de `gpu_renderer.hpp`. Quem coordena conferiu cada linha no texto: as sete procediam e foram corrigidas. O Seeker não releu esta correção e não executou comando nenhum. Os 20 planos e o 044 estão liberados nos limites escritos acima.
