# 024 - Partículas volumétricas, malha como corpo e nuvens no céu

Estado: **planejamento (sem código)**. Autor: Architech (Arch). Data: 2026-12-31.
Commit-base: `66a85f3` (árvore de trabalho com alterações não commitadas; as citações `arquivo:linha` foram lidas nessa árvore).
Escopo: este documento não altera código, não roda build, editor ou testes. Git só de leitura.
Fora de escopo: quadro, render graph e APIs gráficas (planejados no 023, outro Arch). Aqui só listamos o que precisamos deles (seção 9).

## 0. Resumo para o João

- **Decisão sobre os dois sistemas:** o `engine/particles_ecs` (SoA, GPU, até 4 milhões de partículas) vira o **núcleo de simulação**. O `engine/particles` (clássico, com módulos, sub-emissores e fluidos) continua como **camada de autoria e presets**, traduzida para o ECS pela ponte `bridge.hpp`. A fusão física dos dois arquivos não é necessária. O que precisa acabar é o **caminho de desenho**: hoje o ECS volta para a CPU a cada quadro (seção 1). A fusão do desenho entra na etapa E2.
- **Colisão:** física Newtoon só para **eventos** (impacto, faísca, gota que bate). Para **fumaça volumétrica** e para o **resíduo de sangue**, usar um **grid de ocupação estático** gerado no carregamento da cena (não ler a GPU na CPU). A profundidade da tela serve só para o efeito de "soft" e para decidir visibilidade, não para colidir.
- **Fumaça que se expande e respeita parede:** etapa 1 = grade 2D em atlas com preenchimento por inundação (flood fill) em compute, injetando densidade na neblina existente; etapa 2 = grade 3D real, quando o RHI tiver textura 3D ou fatiamento equivalente.
- **Nuvens:** marcha de raios em um quarto de resolução com reprojeção temporal, em etapa posterior à fumaça (depende de textura de ruído 3D ou de atlas, seção 5).
- **Ordem recomendada:** E0 medição e testes → E1 malha como instância GPU → E2 desenho direto do buffer GPU (remove o readback) → E3 colisão por grade estática → E4 fumaça 2D inundação → E5 neblina froxel ligada → E6 nuvens → E7 fumaça 3D.

---

## 1. Corda de hoje: da emissão ao pixel

### 1.1 Quem usa qual sistema

| Caminho | Quem decide | Onde está |
|---|---|---|
| Clássico (`tool::particles::ParticleSystem`) | Componente `ParticleFxComp` com `useEcs = false` | `engine/particles/include/tool/particles/system.hpp:40-49` (classe, profundidade máxima de sub-emissor `kMaxSubDepth = 2` em `:43`) |
| ECS (`tool::particles_ecs::ParticleWorld`) | `useEcs = true` | `apps/editor/components.hpp:423`; mundo do editor com orçamento de 4.000.000 em `apps/editor/editor_state.hpp:763` |
| Ponte de emissor clássico para ECS | `emitterDescFromEffect` | `engine/particles_ecs/include/tool/particles_ecs/bridge.hpp:30-42` |
| Fluido (CPU, cola das partículas) | `rt.fluidSim` | `apps/editor/fx_particles.cpp:452-454` |

Os dois sistemas convivem no mesmo emissor. Quando o budget do ECS está cheio, o emissor cai para a CPU (`apps/editor/fx_particles.cpp:100`).

### 1.2 Corda do caminho ECS (o que mais importa para o pedido)

Fonte: spawn do emissor no mundo. Fim: pixel na tela.

1. **Emissão e simulação** em `ParticleWorld::update` por passo (`engine/particles_ecs/src/world.cpp:160-172`): `backend_->spawn` e `backend_->simulate`, depois `endStep`.
2. **Simulação na GPU** (`engine/particles_ecs/gpu/src/gpu_backend.cpp`): buffers estruturados `Attr` e `Keep`, compactação com prefixo (`:89-166`). Os atributos vivem na GPU.
3. **Leitura de volta para a CPU**: `ParticleWorld::collectDraws` chama `backend_->syncToCpu(*e)` **a cada quadro e por emissor** (`engine/particles_ecs/src/world.cpp:176-182`). Isso chama `GpuBackend::download`, que faz `dev_.readBuffer` de todas as linhas vivas (`engine/particles_ecs/gpu/src/gpu_backend.cpp:540-560`).
4. **Montagem de quads na CPU**: `buildQuadsFromBatch` copia posição, tamanho, cor para um `QuadBatch` de 32 B por partícula (`engine/particles_ecs/include/tool/particles_ecs/bridge.hpp:122-150`), com `parallelFor` acima de 4096.
5. **Ordenação na CPU** de emissores com alfa: `sortQuadsBackToFront` (`apps/editor/fx_particles.cpp:476-478`).
6. **Upload** do lote para a GPU: `ParticlePass::run` faz `dev.updateBuffer(buf_, ...)` com o vetor inteiro (`engine/render/src/particle_pass.cpp:73-82`).
7. **Desenho**: quads instanciados com teste de profundidade ligado e escrita desligada (`engine/render/src/particle_pass.cpp:31`), VS lê `Quads[flags.x + i.iid]` (`assets/shaders/hlsl/particles.hlsl:66-67`), PS amostra `GBuf` para o soft fade (`particles.hlsl:35`).

### 1.3 Corda da malha como corpo (modo "mesh" no ECS)

Malha por partícula existe no dado: `EmitterDesc::mesh` (`engine/particles_ecs/include/tool/particles_ecs/descriptors.hpp:66`), `DrawBatch::mesh` (`world.hpp:18`), `MeshLibrary` com quad, cubo e esfera (`mesh.hpp:21-39`).

Mas a ponte só mapeia **Cubo e Esfera** por enum (`bridge.hpp:41`); a `MeshLibrary` não é usada pelo emissor do editor. O desenho de malha passa por `submitFxMeshJob` (`apps/editor/fx_particles.cpp:487-506`):

- caminho ECS: `ed.gpu.drawParticleEcsMeshes(db, shape, ...)` (`fx_particles.cpp:502`), que monta **uma matriz de mundo por partícula na CPU** em `ecsPartWorlds_` e chama `drawMany` com teto de **65.536** instâncias (`engine/render/include/tool/render/gpu_renderer.hpp:284-288`);
- caminho clássico: teto fixo de **4096** partículas de malha (`apps/editor/fx_particles.cpp:488`), matrizes montadas na CPU (`:507-520`);
- a malha não projeta sombra (`fx_particles.cpp:492`, `castShadow = false`), e a malha de cada partícula não tem rotação própria por partícula (a matriz só tem escala uniforme e translação, `:514-515`).

### 1.4 Corda da volumetria existente

- **Luz volumétrica (feixes de luz, poeira)**: `VolumetricPass` marcha em **meia resolução** (`engine/render/include/tool/render/volumetric_pass.hpp:1`), com laços sobre janelas e locais (`assets/shaders/hlsl/volumetric.hlsl:204-205`). Não é grade de densidade; a poeira é procedural.
- **Neblina de altura e aerial perspective** no passe de luz: `assets/shaders/hlsl/deferred_light.hlsl:222-234`, fórmula analítica por pixel.
- **Neblina em froxels** existe **só como referência CPU e shader não ligado**: `third_party/LightPrism/include/LightPrism/Volumetric/Fog.hpp:19-30` (grade padrão 80 x 45 x 32, `gridX/Y/Z`) e `third_party/LightPrism/shaders/Volumetric/FogScatter.compute.hlsl:3` (escreve em `RWTexture3D<float4>`). Busca `git grep` por `Volumetric/Fog`, `LightPrism::Fog` e `FogScatter` em `engine/`, `apps/` e `assets/shaders/` não achou nenhum uso. **Não está ligado ao renderer.**
- **Céu**: `assets/shaders/hlsl/skybox.hlsl` e `assets/shaders/glsl/skybox.ps.430.glsl` (o caminho GL existe). Não há nuvem no céu. O "nuvem" que existe é o preset `clouds` de partículas, usado no teste `apps/editor/ecs_test.cpp:551-574`, que gera partículas no céu e não volume de nuvem.

### 1.5 Limites do RHI que determinam tudo

- `TextureDesc` tem só `width, height, mips, format, renderTarget, storage, isCube` (`engine/rhi/include/tool/rhi/rhi.hpp:76`). **Não tem profundidade (3D) nem camadas (array).**
- `Format` não tem formato de textura 3D nem de array; tem `R32F`, `RG16F`, `RGBA16F`, `R8`, `R11G11B10F` etc. (`rhi.hpp:57`).
- Compute escreve em UAV 2D (`textureRWNames` em `rhi.hpp:128`, `TextureDesc::storage` em `:76`). Buffers estruturados RW já são usados pelo ECS (`gpu_backend.cpp:89-166`).
- Conclusão: **nenhuma grade 3D hoje**. Qualquer volume precisa de atlas 2D (fatias lado a lado) ou de buffer estruturado com índice manual `x + y*W + z*W*H`.

### 1.6 Trabalho em dobro e gargalos encontrados

| # | Problema | Evidência | Custo estimado |
|---|---|---|---|
| T1 | GPU → CPU → GPU a cada quadro para desenhar o ECS | `world.cpp:182`, `gpu_backend.cpp:544,556`, `bridge.hpp:122-150`, `particle_pass.cpp:76-81` | Estimativa: com 1 milhão de partículas vivas, cópia de 32 B por partícula nos dois sentidos = cerca de 64 MB de tráfego por quadro, além da montagem CPU (estimativa, não medido). |
| T2 | Matrizes de malha montadas na CPU por instância | `fx_particles.cpp:507-520`, `gpu_renderer.hpp:287-288` | Estimativa: 65.536 matrizes de 64 B = 4 MB de escrita por quadro na CPU, mais o `drawMany`. |
| T3 | Teto fixo de malhas (4096 clássico, 65.536 ECS) cortando sem aviso | `fx_particles.cpp:488`, `gpu_renderer.hpp:285` | Falha silenciosa: partículas acima do teto somem. |
| T4 | Colisão por raio Newtoon só 64 raios por quadro | `apps/editor/fx_particles.cpp:236` (`budget = 64u`), `:240` (amostragem por passo) | Eventos perdidos quando há muitos impactos; é uma escolha consciente, mas não escala para sangue em massa. |
| T5 | Dois sistemas de quads: quads de ECS e de clássico passam pela mesma ordenação CPU | `fx_particles.cpp:469-478` | Trabalho repetido de ordenação quando o emissor é grande. |
| T6 | Neblina em froxel pronta na biblioteca LightPrism, nunca ligada | `Fog.hpp:19-30`, busca sem uso em `engine/`/`apps/` | Trabalho já feito e parado (perda de valor, não de tempo). |

### 1.7 Diagrama do fluxo atual (UML, Mermaid)

```mermaid
flowchart LR
  subgraph AUTORIA
    FX[ParticleFxComp / Effect JSON]
  end
  FX -->|useEcs = false| SYS[ParticleSystem CPU<br/>particles/system.hpp]
  FX -->|useEcs = true| BR[bridge.hpp<br/>emitterDescFromEffect]
  BR --> WORLD[ParticleWorld<br/>world.cpp:160-172]
  WORLD --> GPUSIM[GpuBackend simulate<br/>gpu_backend.cpp]
  GPUSIM -->|syncToCpu cada quadro<br/>world.cpp:182 / gpu_backend.cpp:544| CPUPOOL[ParticlePool CPU]
  CPUPOOL --> QUADS[buildQuadsFromBatch<br/>bridge.hpp:122]
  SYS --> QUADS2[buildQuads + sub-emissores]
  QUADS --> SORT[sortQuadsBackToFront<br/>fx_particles.cpp:477]
  QUADS2 --> SORT
  SORT -->|updateBuffer completo<br/>particle_pass.cpp:76-81| GPUDRAW[ParticlePass quads<br/>particles.hlsl]
  CPUPOOL -->|malha: matriz por instancia na CPU<br/>gpu_renderer.hpp:287| MESHDRAW[drawMany malha]
  GPUDRAW --> PIXEL[Pixel<br/>depth test + soft via GBuf]
  MESHDRAW --> PIXEL
  NEWTOON[Newtoon Raycast<br/>64 raios por quadro] -.->|notifyCollision| SYS
```

**Ponto de cópia extra:** a seta `GPUSIM → CPUPOOL → QUADS → GPUDRAW` é o trabalho em dobro (T1). A simulação já está na GPU e o desenho volta a copiar tudo.

### 1.8 Decisão: os dois sistemas viram um?

**Decisão: não fundir o código dos dois agora; fundir o caminho de desenho e o núcleo de simulação, em etapas.**

Motivos:
1. O clássico tem recursos que o ECS não tem (sub-emissores, fluido, residuos de superfície, grafo de shader por partícula, `particles.hlsl` modo 3). Reescrever tudo antes de ter o desenho direto seria um monólito de risco.
2. O ECS é o único que chega a milhões de partículas (`editor_state.hpp:763`), então é o núcleo.
3. Ponte de mão única: o clássico vira **autor** (JSON, presets, grafo), o ECS vira **simulador**. Isso é o que já existe em `bridge.hpp`; a diferença é que o ECS precisa aceitar os recursos novos (volume, colisão de grade, malha por partícula com rotação).

Etapa de fusão final: **E7**, quando o clássico passar a usar o ECS para qualquer emissor sem sub-emissor. Antes disso, o clássico continua como está (sem nova função).

---

## 2. Tabela pedido x existe x falta

Legenda: **tem** = existe e roda no caminho ativo; **parcial** = existe, mas com limite; **falta** = não há.

| Pedido do João | Existe hoje (evidência) | Falta | Etapa |
|---|---|---|---|
| Partículas volumétricas (que parecem volume) | Quads com `soft` e ruído em `particles.hlsl:1-16`; PS volumétrico (modo 0) | Volume de verdade (densidade, luz dentro) | E4, E7 |
| Não atravessam parede | Só soft fade por profundidade (`particles.hlsl:35`); colisão por raio Newtoon para eventos (`fx_particles.cpp:235-256`) | Colisão contínua com grade de ocupação | E3 |
| Expandem (fumaça que cresce) | Estirar por `stretch` (`bridge.hpp:141-142`); crescimento de tamanho por módulo `SizeOverLife` (ver `modules.hpp`, não relido nesta sessão) | Expansão guiada por espaço livre (inundação) | E4 |
| Nuvens volumétricas no céu | Nada de volume; preset `clouds` de partículas (`ecs_test.cpp:551-574`) | Marcha de raios, ruído 3D, sombra | E6 |
| Malha como corpo da partícula (igual Unity) | ECS: Cubo e Esfera (`bridge.hpp:41`), malha por instância com matriz na CPU (`gpu_renderer.hpp:287`); clássico: `MeshKind` Sprite/Cube/Sphere (`effect.hpp:32`) | Ver tabela 2.1 | E1, E2 |
| Fluidos | Simulação de fluido na CPU (`fluid_mechanics.hpp`, `fx_particles.cpp:452-459`) | Fluido na GPU; partículas de fluido voltando ao ECS | E8 (depois) |
| Fumaça | Modo 0 volumétrico no shader (`particles.hlsl:4`) | Densidade real, luz, expansão | E4 |
| Faíscas | Modo 2 (esticado) e PSAdditive (`particles.hlsl:5,10`) | Colisão barata por evento (já existe via Newtoon, T4) | E3 |
| Sangue que espirra e deixa mancha | Evento de colisão (`presets.hpp:81`, `:218`, sub-emissor `kind: blood`); resíduo de superfície modo 3 (`particles.hlsl:10,18-19`) | Mancha ligada à geometria atingida com normal correta em massa | E3 |
| Milhões de partículas | ECS com orçamento de 4.000.000 (`editor_state.hpp:763`) | Desenho sem readback (T1) | E2 |
| Presets de arma | Presets JSON (`presets.hpp`) | Presets de arma completos (tiro, rastro, impacto) | E9 (depois) |
| Receber mesh, imagem e shader | Malha: sim (cubo/esfera); imagem: `ParticleFxComp` com textura (ver `docs/flow/014`); shader: grafo por partícula (`fx_particles.cpp:480-483`) | Malha arbitrária no ECS (hoje só enum); imagem no ECS | E1 |

### 2.1 Mesh como corpo: o que já funciona e o que falta em relação à Unity

Verificado no código (leitura, não execução):

| Item | Situação | Evidência |
|---|---|---|
| Luz e material na malha de partícula | Sim, com `lit` e `Material base` (`fx_particles.cpp:491-493, 519`); material vem do `ed.gpu` | `fx_particles.cpp:487-520` |
| Sombra | **Não**; `castShadow = false` de propósito | `fx_particles.cpp:492` |
| Instancing | Sim, mas com matriz montada na CPU e teto de 65.536 | `gpu_renderer.hpp:284-288` |
| Malha arbitrária (não cubo/esfera) | **Não** no ECS (enum); o `MeshLibrary` existe mas não é usado | `bridge.hpp:41`, `mesh.hpp:21-39` |
| Rotação por partícula | **Não** (matriz só com escala e translação) | `fx_particles.cpp:513-515` |
| Animação de malha por partícula (frames, skin) | **Não** | nenhuma referência encontrada |
| Malha dentro de volume | Não (sem volume) | seção 1.4 |

Comparação com a Unity (pesquisa web): o VFX Graph tem o contexto **Output Particle Mesh** com instanciação (página de documentação encontrada, corpo não lido nesta sessão); o Shuriken legado usa renderizador em modo Mesh com instanciação GPU, que exige shader com instancing e escreve todos os dados de instância em um buffer grande, em vez de muitas chamadas (fonte: [Unity Manual, Particle System GPU instancing](https://docs.unity3d.com/2022.2/Documentation/Manual/PartSysInstancing.html), [Unity VFX Graph, Output Particle Mesh](https://docs.unity3d.com/Packages/com.unity.visualeffectgraph@12.0/manual/Context-OutputParticleMesh.html)). O que falta para igualar: malha por partícula com rotação, escolha de malha por nome, sombra opcional, e desenho do buffer direto na GPU (E1 e E2).

---

## 3. Colisão: parede, chão e sangue

Três opções, comparadas em falha e custo:

| Opção | Como funciona | Custo estimado | Falha |
|---|---|---|---|
| (a) Física Newtoon na CPU | Raio por partícula ou por evento (`fx_particles.cpp:247-251`) | 64 raios por quadro hoje (`:236`); cada raio é trabalho na CPU | Não escala para milhares de partículas batendo ao mesmo tempo; atrasa a CPU; perde evento se passar do orçamento |
| (b) Profundidade da tela na GPU | Compara a partícula com `GBuf` (`particles.hlsl:35`) | Quase zero (já existe) | Só vê a superfície visível; não empurra a partícula para fora da parede; atravessa parede que não está na tela (atrás de outra superfície) |
| (c) Campo de distância / grade de ocupação | Grade 3D (ou 2D) com "tem parede" ou distância até a parede, gerada uma vez | Memória: estimativa 64 x 64 x 64 em R8 = 256 KB por grade (estimativa, cálculo direto); leitura por partícula no compute | Precisa de geometria voxelizada; cenas dinâmicas exigem atualização da grade (custo a medir) |

**Escolha por caso:**
- **Faísca:** (a) Newtoon só para evento de impacto (já existe) + (b) para desligar a faísca quando sai de tela. Sem (c).
- **Sangue que espirra e deixa mancha:** (a) evento de impacto (um por gota) para criar o resíduo, (c) grade para a gota parar na parede da cena (sem sumir atrás de parede), (b) para o fade. Mancha = resíduo de superfície já existente (`particles.hlsl` modo 3).
- **Fumaça volumétrica:** (c) apenas. Fumaça não "bate", ela ocupa espaço livre; a inundação (seção 4) já respeita a parede.

**Regra da CPU:** nenhuma leitura de GPU na CPU para colisão. A grade é construída na CPU **uma vez** no carregamento (a partir da malha de colisão do Newtoon, ou dos triângulos com a mesma geometria) e subida para a GPU como textura ou buffer somente leitura.

---

## 4. Fumaça volumétrica que se expande e respeita parede

### 4.1 Três caminhos comparados

| Caminho | Como | Custo (estimativa) | Prós | Contras |
|---|---|---|---|---|
| A. Grade 3D local com inundação | Grade de ocupação, inundação em compute até `raio` passos (padrão de fumaça tipo granada CS2, ver fontes) | Memória: 64 x 64 x 64 em R16F = 1 MB; 128 x 128 x 128 em R16F = 8 MB (estimativa, cálculo direto). Tempo: uma passada por passo de inundação, 262 mil células em 64^3 (estimativa de ~0,1 a 0,3 ms por passo na RX 6500 XT, a medir) | Respeita parede; densidade real; luz dentro do volume | RHI sem 3D: precisa de atlas 2D ou buffer (seção 1.5) |
| B. Froxels da neblina existente (LightPrism) | Grade 80 x 45 x 32 por frustum (`Fog.hpp:29`) | 80 x 45 x 32 = 115.200 células; em RGBA16F = 8 bytes x 115.200 = cerca de 0,9 MB por volume (estimativa, cálculo direto) | Já escrito na biblioteca; custo fixo | Não é fumaça localizada: cobre o frustum; `FogScatter` usa `RWTexture3D` (`FogScatter.compute.hlsl:3`), também sem suporte no RHI |
| C. Partículas injetando densidade na neblina | Cada partícula grava densidade no froxel onde está (scatter) | Escrita atômica por partícula; com 100 mil partículas = 100 mil escritas por quadro (estimativa) | Aproveita o sistema de partículas | Sem atomics em float no RHI hoje (não verificado); ruído visual se a densidade não for suavizada |

### 4.2 Decisão

**Etapa E4 (já funciona com o RHI atual):** caminho A em **2D**: grade de ocupação e densidade em **atlas 2D**: um volume 64^3 vira 8 x 8 fatias de 64 x 64 em uma textura de 512 x 512 (cálculo direto), com inundação em compute sobre `textureRWNames` (existe no RHI, `rhi.hpp:128`). A densidade sai como textura e é somada à neblina existente via `deferred_light.hlsl:222-234`, cor e densidade por pixel.

**Etapa E7 (depois do RHI ter 3D ou array):** caminho A em 3D real, e caminho C para as partículas injetarem densidade.

Caminho B fica como **a neblina de fundo** (E5), independente da fumaça localizada.

### 4.3 Inundação (algoritmo)

1. Na carga: a grade de ocupação recebe 1 onde há parede (fonte: malha de colisão, seção 3).
2. Ao criar a fumaça em um ponto: marca a célula de origem como densidade inicial.
3. A cada passo de tempo, a inundação espalha para os vizinhos livres e para a célula vizinha só até `raio` passos (a onda para na parede; isto é o que faz "não atravessar parede").
4. Densidade de cada célula cresce até um teto e decai com o tempo de vida; a expansão é a frente da onda.

Limite conhecido: a inundação em grade tem viés de direção (quadrados/cubos), e triângulos pequenos de parede podem falhar (relato de comunidade em [Roblox DevForum, Voxelized Smoke](https://devforum.roblox.com/t/voxelized-smoke/2627924), não verificado no nosso código). Mitigação: grade com resolução moderada e teste com geometria de referência.

### 4.4 Fontes sobre a técnica

- [Roblox DevForum, "We made CS2 smoke"](https://devforum.roblox.com/t/cs2-smoke-recreation-part-1-feedback-needed/2635411): relato de inundação por passos iguais ao raio, sem atravessar parede.
- [80.lv, CS2-style responsive smoke in Unity URP](https://80.lv/articles/counter-strike-2-style-responsive-smoke-set-up-in-unity-urp): inundação de voxels e partículas dentro das células.
- Nota: a Valve não publicou o algoritmo. Tudo o que temos é reconstrução comunitária; não tratar como especificação.

### 4.5 Números (estimativas, a medir em E0)

| Grade | Formato | Memória | Passo de inundação (estimativa) |
|---|---|---|---|
| 64 x 64 (2D, por fatia de um volume 64^3 em atlas) | R16F | 1 MB total em atlas | < 0,1 ms |
| 64^3 em 3D (E7) | R16F | 0,5 MB (64^3 x 2 B = 0,5 MB) | < 0,1 ms |
| 128^3 em 3D (E7) | R16F | 4 MB (128^3 x 2 B = 4 MB) | 0,3 a 0,6 ms |

Os valores de tempo são estimativas; o cálculo de memória é direto (células x bytes). Medir antes de decidir o tamanho final (lei 74).

---

## 5. Nuvens no céu

### 5.1 Relação com o céu existente

- O céu atual é skybox de seis imagens de 8 bits (`assets/shaders/hlsl/skybox.hlsl`, citado em `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md`; leitura direta do ponto `skybox.hlsl:12` não feita nesta sessão).
- A nuvem entra **sobre** o céu: marcha de raios de um ponto de vista até uma faixa de altitude (por exemplo entre 1000 m e 3000 m, estimativa de projeto, não de medição).
- Plano de céu HDRI (`docs/flow/033_CEU_HDRI.md`) e de atmosfera (`docs/flow/039_CEU_E_ATMOSFERA.md`) são do Flow; a nuvem depende do céu, não o contrário. Não criar um segundo céu.

### 5.2 Técnica

- Ruído: forma de baixa frequência (Perlin-Worley) + detalhe de alta frequência, com ruído de bloco 3D ou atlas 2D. Fonte: Schneider (2015), [Real-time Volumetric Cloudscapes of Horizon Zero Dawn](https://www.advances.realtimerendering.com/s2015/The%20Real-time%20Volumetric%20Cloudscapes%20of%20Horizon%20-%20Zero%20Dawn%20-%20ARTR.pdf).
- Marcha em meia ou quarto de resolução com reprojeção temporal: renderiza parte dos pixels por quadro e reaproveita o resto com o vetor de movimento. Fonte: [Toft, Bowles, Zimmermann, "Optimisations for Real-Time Volumetric Cloudscapes" (arXiv 1609.05344)](https://arxiv.org/pdf/1609.05344). O mesmo artigo cita 1/16 dos passos da marcha tradicional com a otimização deles. Esse número é do artigo, não medido por nós.
- Sombra das nuvens: um raio extra até o sol por passo (custo dobra) ou mapa de transmitância 2D do sol (barato, mas sem auto-sombreamento); escolher a segunda para a primeira versão.

### 5.3 Custo por qualidade (estimativa)

| Qualidade | Resolução da marcha | Passos | Custo (estimativa, RX 6500 XT) |
|---|---|---|---|
| Baixa | 1/4 com reprojeção | 32 | 0,5 a 1,0 ms |
| Média | 1/4 com reprojeção | 64 | 1,0 a 2,0 ms |
| Alta | 1/2 com reprojeção | 96 | 3 a 4 ms |

Todos os valores são estimativas do Arch, não medidos. Memória: textura de ruído 128^3 em R8 = 2 MB; em atlas 2D (E6), mesmo volume, sem mudança de custo.

### 5.4 OpenGL

Há caminho GL do céu (`assets/shaders/glsl/skybox.ps.430.glsl`). Não verificado: suporte a compute e a UAV no caminho GL do RHI. Degradação proposta: sem compute ou sem reprojeção, a nuvem vira marcha em tela cheia de baixa qualidade, ou fica desligada com aviso (`TOOL-xxx`, leis 37 e 38).

---

## 6. API pública, componente, sintaxe e cenas salvas

### 6.1 Parâmetros novos (com padrão)

Fumaça e colisão (no `ParticleFxComp` / `EmitterDesc`):

| Campo | Padrão | Significado |
|---|---|---|
| `volume` | `"none"` | `none` / `flood2d` / `flood3d` |
| `volumeRadius` | `2.0` (m) | raio máximo da inundação |
| `volumeDensity` | `1.0` | densidade inicial |
| `collide` | `"none"` | `none` / `event` / `grid` |

Nuvens (no componente `Cloud` novo, em arquivo próprio):

| Campo | Padrão | Significado |
|---|---|---|
| `coverage` | `0.5` | fração do céu coberta |
| `altitudeMin` / `altitudeMax` | `1000` / `3000` (m) | faixa de altitude |
| `quality` | `"medium"` | `low` / `medium` / `high` |
| `castSunShadow` | `false` | sombra no chão (primeira versão: transmitância) |

Malha por partícula: `mesh` aceita nome da `MeshLibrary` e `meshRotate` (`"none"` / `"velocity"`). Valores padrão preservam o comportamento de hoje (`mesh: "sprite"` continua igual).

### 6.2 Sintaxe fácil de script

Sintaxe intuitiva (processo 113 / `docs/arch/020`): a chamada deve ser uma frase. Exemplo proposto:
- `fumaça.volume = "flood2d"` ou `fumaça.volumeRadius = 3`
- `sangue.colidir = "event"`
- `nuvens.cobertura = 0.6`

Os nomes em português entram como alias do JSON, não como campo novo. Plano do Flow exigido para qualquer bloco novo.

### 6.3 Nós de shader e blocos afetados (somente listagem; exige plano do Flow)

- Grafo de shader por partícula (`fx_particles.cpp:480-483`): precisa de nó "densidade de volume" e "colisão" (plano do Flow).
- Narrative e Animator: não afetados nesta fase.
- Editor: painel de partículas e painel de céu (interface em SpriteUI, lei do projeto).
- Documentação e Ajuda no mesmo lote (regra "ajuda acompanha a sintaxe").

### 6.4 Compatibilidade com cenas salvas

- JSON já tolera campos desconhecidos e ausentes: `json_io.hpp` lê com padrão e cai no padrão da struct (`engine/particles_ecs/include/tool/particles_ecs/json_io.hpp:3, :84`). Campo novo com padrão `none`/`false` não muda cena antiga.
- Versão do formato: incluir `"formatVersion"` no JSON novo, para migração explícita quando necessário.
- Teste obrigatório: cena antiga carregada e salva de novo deve ficar byte a byte igual quando nada mudou. Este teste passa antes e depois (é de não regressão, não de bug); precisa existir antes de E1.

---

## 7. Etapas pequenas, testes e medições

Regra: cada etapa cabe em **uma build** (leis e `CLAUDE.md`: um build por lote, Release, editor fechado). Cada etapa tem valor visível.

| Etapa | Entrega (valor visível) | Mudança principal (biblioteca dona) | Teste que falha antes e prova depois | Medição |
|---|---|---|---|---|
| **E0** Baseline | Números de partida | Nenhuma mudança de código de produção; só um teste de benchmark e contadores | Teste de regressão de contagem (já há `--clouds`, `--instances` em `bench_cli.hpp:24,56`) | 10k, 100k, 1M partículas: tempo de `syncToCpu`, `buildQuadsFromBatch`, `updateBuffer`, ms por quadro |
| **E1** Malha com rotação e malha por nome | Malha por partícula com rotação e nome da `MeshLibrary` | `particles_ecs/bridge.hpp`, `mesh.hpp`, `fx_particles.cpp` (novo arquivo para a malha de partícula) | Teste: partícula com `meshRotate = velocity` deve girar; antes falha (sem campo) | Matriz por instância: custo CPU em 65k instâncias |
| **E2** Desenho direto do buffer GPU (sem readback) | Milhões de partículas sem voltar para CPU (o maior ganho) | `gpu_backend.cpp` + `particle_pass` (VS lê o buffer de simulação). `world.cpp:176-182` deixa de chamar `syncToCpu` para desenho | Teste: contador de `readBuffer` por quadro = 0 para ECS desenhando; antes = 1 por emissor | 1M partículas: ms por quadro antes e depois |
| **E3** Colisão por grade estática | Partícula não atravessa parede (faísca, sangue) | Novo arquivo `particles_ecs/collide_grid.hpp` (grade na CPU, subida para GPU) | Teste: gota disparada contra parede fica do lado livre; antes atravessa | Memória da grade e tempo do passo de colisão |
| **E4** Fumaça 2D por inundação | Fumaça que se expande e para na parede | Novo arquivo `engine/particles_ecs/src/smoke_flood.cpp` + compute | Teste: fumaça com raio 3 m não ultrapassa parede de 1 m; antes sem inundação, ela atravessa | Memória do atlas, ms por passo |
| **E5** Ligar a neblina em froxel da LightPrism | Neblina de fundo volumétrica com sol | Biblioteca LightPrism (dona); o editor só usa | Teste: neblina com densidade zero = imagem idêntica à anterior; antes não existe | Ms do passe, memória 0,9 MB |
| **E6** Nuvens em quarto de resolução, sem reprojeção | Nuvem no céu | Novo módulo de nuvem na biblioteca de céu | Teste: cobertura 0 = céu idêntico ao anterior | Ms por qualidade (seção 5.3) |
| **E7** Reprojeção temporal das nuvens e fumaça 3D | Nuvem suave em movimento; fumaça 3D | Depende do RHI (3D ou array) | Teste: diferença entre quadros dentro do limite | Ms e MB |
| **E8** Fluido na GPU | Fluido em massa | Depois do E2 | a definir | a definir |
| **E9** Presets de arma | Pacote de presets | Dados JSON | Teste de carga de cada preset | nenhuma |

**Medições obrigatórias antes de E2 e E4** (10 mil, 100 mil e 1 milhão de partículas): tempo CPU por quadro, tempo GPU por quadro, bytes copiados CPU/GPU por quadro, número de readbacks. Sem isso, o ganho de E2 é só estimativa.

**Testes que faltam no projeto** (a lista de testes não foi lida nesta sessão; `docs/referencia/TESTES.md` não consultado): para as etapas acima, criar testes de fluxo na ponte de partículas e teste de contagem de readback. Confirmar com o Juiz antes da build.

---

## 8. Riscos e pontos de atenção

1. **RHI sem 3D e sem array** (`rhi.hpp:76`): obriga atlas 2D nas etapas E4 e E6. Trabalho extra, não impossível.
2. **Caminho OpenGL**: compute e UAV não verificados. A degradação está na seção 5.4.
3. **Crescimento de memória**: buffers de ECS com 4 milhões de partículas já são grandes. Medir antes de aumentar budget.
4. **Ordenação alfa de milhões de quads na CPU** (`fx_particles.cpp:477`): cresce com o número de partículas e vai para a GPU em E2 (ordenação por compute, a definir).
5. **Arquivos perto do limite**: `apps/editor/fx_particles.cpp` tem 597 linhas e `gpu_backend.cpp` 577 (leis 13 e 10: 1.200 linhas). Código novo vai em arquivo próprio (`collide_grid.hpp`, `smoke_flood.cpp`, módulo de nuvem).
6. **Fonte comunitária**: o algoritmo de fumaça da Valve não é público. Tratar como hipótese até medir.

---

## 9. O que precisamos do Arch do 023 (quadro, render graph, APIs gráficas)

1. **Textura 3D e array no RHI**: `TextureDesc` com profundidade e camadas (`rhi.hpp:76`) ou decisão de atlas 2D como padrão.
2. **Atomics em float/int em UAV** (para E7-scatter de densidade), se a GPU alvo permitir.
3. **Compute com UAV 2D no caminho GL** (`skybox.ps.430.glsl` é o único GL citado): confirmar.
4. **Render graph**: nó novo de "passe de volume" (inundação + neblina) e de "nuvem" (com reprojeção, precisa do buffer da frame anterior). Confirmar como o grafo declara leitura da frame anterior.
5. **Ordem de passes**: partículas depois da neblina? Hoje a neblina e as partículas têm ordem definida em `particle_pass.cpp:56-57` (declare), a confirmar com o 023.
6. **Buffer de simulação visível ao VS**: para E2 o VS lê `StructuredBuffer` da simulação, sem copiar (o `particles.hlsl:67` já lê de um buffer estruturado; confirmar que a simulação usa o mesmo tipo de buffer).

---

## 10. Estado e o que NÃO verifiquei

**Verificado por leitura de código (com arquivo:linha citado neste documento):**
- caminho do ECS e cópias CPU/GPU (`world.cpp`, `gpu_backend.cpp`, `bridge.hpp`, `particle_pass.cpp`);
- malha de partícula (`fx_particles.cpp:487-520`, `gpu_renderer.hpp:284-288`);
- limites do RHI (`rhi.hpp:57, 76, 128`);
- neblina froxel não ligada (busca `git grep`).

**Não verifiquei:**
- comportamento em tempo de execução, FPS, tempo de readback e memória real (nenhuma medição; nenhuma build rodada, por regra do pedido);
- conteúdo completo de `docs/flow/010`, `014`, `docs/planos/24`, `docs/processos/035` e `045`, `docs/flow/039`, `docs/flow/033` (citados pelo pedido; só `120` e `010` parcialmente lidos por busca);
- `modules.hpp`, `presets.hpp` e `quads.hpp` em detalhe (só buscas pontuais);
- `tools/bot/mge_bot.py` (não rodado; o pedido pedia `outline`/`corda`, mas a leitura foi por `git grep`, que o pedido também permitia);
- caminho OpenGL de compute e UAV;
- conteúdo do corpo da página Unity Output Particle Mesh (só o título e a navegação);
- algoritmo real de fumaça da Valve (só relatos comunitários);
- estimativas de custo em ms (marcadas como estimativas; medir em E0);
- lei 140 e demais leis: lidas por referência, não relidas linha a linha nesta sessão.

---

## 11. Plano de documentação

- Este arquivo (024) é a fonte do plano de partículas e nuvens.
- Atualizar `docs/arch/DESCOBERTAS.md` com as descobertas datadas (RHI sem 3D; neblina LightPrism sem uso; readback por quadro no ECS; teto de malha 65.536 e 4096) quando o João autorizar a escrita (fora desta entrega única).
- Ao iniciar cada etapa: plano do Flow em `docs/flow/` para os blocos afetados (seção 6.3).
- Ajuda e exemplos entram no mesmo lote de cada etapa.

## 12. Próximos passos recomendados

1. E0: medição de referência com 10 mil, 100 mil e 1 milhão (sem mudar código de produção).
2. Pedir ao Arch do 023 as respostas da seção 9 (textura 3D/array, UAV no GL, ordem de passes).
3. Juiz revisa este plano antes de qualquer código (lei de processo).
4. Só então E1 e E2.

## Fontes (web, sem dados do projeto)

- [Schneider, Real-time Volumetric Cloudscapes of Horizon Zero Dawn (SIGGRAPH 2015)](https://www.advances.realtimerendering.com/s2015/The%20Real-time%20Volumetric%20Cloudscapes%20of%20Horizon%20-%20Zero%20Dawn%20-%20ARTR.pdf)
- [Toft, Bowles, Zimmermann, Optimisations for Real-Time Volumetric Cloudscapes (arXiv 1609.05344)](https://arxiv.org/pdf/1609.05344)
- [Unity Manual, Particle System GPU instancing](https://docs.unity3d.com/2022.2/Documentation/Manual/PartSysInstancing.html)
- [Unity VFX Graph, Output Particle Mesh](https://docs.unity3d.com/Packages/com.unity.visualeffectgraph@12.0/manual/Context-OutputParticleMesh.html)
- [Roblox DevForum, We made CS2 smoke](https://devforum.roblox.com/t/cs2-smoke-recreation-part-1-feedback-needed/2635411)
- [Roblox DevForum, Voxelized Smoke](https://devforum.roblox.com/t/voxelized-smoke/2627924)
- [80.lv, CS2-style responsive smoke in Unity URP](https://80.lv/articles/counter-strike-2-style-responsive-smoke-set-up-in-unity-urp)
