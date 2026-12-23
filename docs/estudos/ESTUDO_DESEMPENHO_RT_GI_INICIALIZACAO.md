# Estudo: desempenho do Ray Tracing, vazamento e saltos do GI, oclusão, travadas e abertura do projeto

> **Estado (22/12/2026):** parcialmente tratado; o que segue aberto está no plano 14 (`../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md`). Itens não reconferidos um a um.

Data: 2026-12-09. Somente leitura: nenhum código, shader, CMake ou binário foi alterado, nada foi compilado nem executado.
Máquina de referência: RX 6500 XT 8 GB (RDNA2, 16 unidades de raio, PCIe 4.0 x4, 16 MB de Infinity Cache, barramento de 64 bits, ~128 GB/s).
Cena do usuário: cópia em `%LOCALAPPDATA%\Temp\mj2_study` (`Scenes/teste.scene.json`, 766 KB).

Etiquetas (as mesmas do doc 73): **[V]** verificado no código/arquivo; **[M]** medido e registrado em outro doc ou no `spikes.log`; **[H]** hipótese, precisa de medida; **[E]** estimativa de ordem de grandeza (conta de guardanapo).

## 0. O que a cena do usuário liga (fatos que mudam a leitura)

Lido de `teste.scene.json` **[V]**:

| Item | Valor | Consequência |
|---|---|---|
| Entidades | 1477; 1415 com `mesh` (todas `shape 3`, nó do `BistroInterior_Wine.fbx`, 48,7 MB), 1 `entityManager` (`gpu: true`, `loadRadius 400`) | Tudo passa pelo Entity Manager (EM): 1 draw indireto por (grupo, LOD) |
| Luzes | 2 `light`, **as duas `inactive: true`** | Sombra local RT e luz de ponto não têm o que fazer nesta cena; sobra o sol (`globalLight`) |
| Texturas | 644 arquivos, 1,4 GB (622 `.dds`, 11 `.ntbc`, 11 `.tga`) | DDS BC entra sem decodificar; TGA e NTBC passam pelo gerador de mips na CPU |
| `render.lighting` | `rayTracing:false`, `rtBackend:2` (DXR), `rtScale:1` (meia resolução por eixo), `rtTemporal:false`, `rtDenoise:true`, `rtGiRays:4`, `rtAoRays:11`, `rtGiDistance:11 m`, `rtShadowSamples:4`, `probeGi:false`, `probeGiSpacing:1.1975`, `ssao:true`, `aoMethod:1` (GTAO), `shadows:true`, `volumetric:true` | O arquivo foi salvo com RT desligado. O usuário liga no editor. **A acumulação temporal vem desligada nesta cena** (o padrão em `lighting.hpp:114` é `true`, mas o arquivo grava `false`) |
| Oclusão | `occlusionCull:true`, `occlusionMode:"gpu"` | Ligada por padrão (`project.hpp:333,336`) |
| Triângulos | O Bistro Interior costuma passar de ~1 M triângulos (valor público do asset, **[H]** até ver o Profiler) | Acima dos tetos de 300 mil (BVH de RT) e 400 mil (sondas de GI). Ver 1.3 e 2 |

Sobre o `Projeto Final/spikes.log` (306 linhas, escrito em 06/12, projeto `Meu Jogo2`) **[V]**: o regime estável é **~55 a 60 ms por quadro** (`Game view render` 33 a 40 ms de GPU, `Present (VSync)` ~15 ms). Ou seja, o log já mostra ~18 fps sem nenhum pico: a GPU da RX 6500 XT já está saturada antes de entrar no assunto RT. Os picos são 5 linhas (seção 5).

## 1. Problema 1: ligar o RT derruba para ~4 FPS

### 1.1 Mapa do custo por quadro, por backend

Roteamento em `gpu_renderer.hpp:1787-1791` **[V]**: `rtBackend` 0 = Auto, 1 = Light Prism (compute), 2 = DXR/RayQuery, 3 = Híbrido (as duas). A cena grava `2`.

**Um único dispatch fundido por pixel, por vista.** `dispatchRtPass` (`gpu_renderer.hpp:2750`) lança **uma** thread por pixel do alvo RT (`numthreads(8,8,1)`) e essa thread faz, em sequência, todos os efeitos ligados (`rt_lightprism.hlsl:157-398`, `rt_refl.hlsl`). Não há um passe por efeito, exceto no Híbrido (`gpu_renderer.hpp:2125-2126`: um dispatch Light Prism para GI+AO+sombra local e outro DXR para reflexo). Depois vêm o `rt_accum` (se `rtTemporal`) e o composite bilateral 3x3 (`rt_refl_comp.hlsl:67-71`).

**Cada vista desenhada traça de novo.** O RT está dentro de `render()`, que roda por vista (`giSync(..., vi, ...)` e `gpu.begin` em `editor_state.hpp:2896-2899`). Com Scene e Game visíveis ao mesmo tempo o custo de RT é **2x**. **[V]** pelo fluxo; o fator exato **[H]**.

**Resolução.** `div = 1, 2 ou 4` por eixo (`gpu_renderer.hpp:2751`; o rótulo "Half - 4x faster" na UI quer dizer 1/4 dos pixels). A resolução de vista é o `GBuf` completo; o RT lê `GBuf` em `fullP` e escreve em `RtPixelOut` (32 B por pixel). Não há upsample com consciência de profundidade, só o bilateral 3x3 do composite.

Raios por pixel (pior caso de cada efeito no shader, com `N` = raios configurados) **[V]**:

| Efeito | Raios por pixel | Onde | Observação |
|---|---|---|---|
| Reflexo (bit 0) | 1 de reflexo + 1 de sombra do sol no ponto atingido, só se o ponto não estiver na tela | `rt_lightprism.hlsl:186-224` | Só pixels com `reflBits` e `weight > 0.001` (liso/metálico). Se o ponto atingido está visível na tela, reaproveita `Src` (sem sombra) |
| GI (bit 1) | `nGi` (1..16; 4 na cena) x (1 raio principal + 1 de sombra do sol no acerto + 1 de sombra do emissor se a amostragem direta liga) = **até 3 N** | `rt_lightprism.hlsl:233-300` | A sombra do sol no acerto usa normal falsa (`lerp(-dir, up, 0.35)`, linha 253). O orçamento por distância só reduz a 25% a partir de 150 m (`budgetParams` 30/150, `gpu_renderer.hpp:2793`): num interior, tudo fica abaixo de 30 m e usa todos os raios |
| AO (bit 2) | `nAo` (1..32; 11 na cena) raios de oclusão (qualquer-acerto) | `rt_lightprism.hlsl:303-316` | Redundante com o GTAO (0,56 ms [M]) e com o GI por sondas |
| Sombra local (bit 3) | 1 raio por luz no alcance, até 32 luzes | `rt_lightprism.hlsl:319-352` | Nesta cena as 2 luzes estão inativas: custo ~0 |
| Sombra do sol (bit 4, só Light Prism) | 1 | `rt_lightprism.hlsl:355-359` | No DXR a sombra do sol é outro passe (`sunvis.hlsl`, resolução cheia, `rtShadowSamples` raios) |

Com os valores da cena (GI 4, AO 11, refl 1+1, sol 1): **~26 raios por pixel RT**; com GI 16 e AO 32: até ~100. **[E]** a 1080p: meia resolução = 0,52 Mpx x 26 = **~14 Mraios por quadro por vista**; resolução cheia = 2,07 Mpx x 26 = **~54 Mraios**; vezes 2 vistas.

### 1.2 Por que a RX 6500 XT sofre (causas ranqueadas)

**Causa 1 (mais provável): travessia em compute, com pilha em memória privada, num BVH maior que o Infinity Cache. [V] código, [H] magnitude.**
- `LP_STACK 64`: `uint stack[64]; float stackT[64]` indexados dinamicamente (`rt_lightprism.hlsl:46,121-122`). Arrays com índice dinâmico em HLSL viram memória privada (scratch) na AMD: 512 B por thread, com latência de memória de VRAM, em todo passo da travessia. A versão qualquer-acerto (`BvhOccluded`) tem pilha de 256 B.
- Nó de 32 B, binário, folha até 4 triângulos (`Bvh.hpp:63-67,77`). Cada passo lê o nó pai e **os dois filhos separados** (`rt_lightprism.hlsl:131-133`: `BvhNodes[c0]`, `BvhNodes[c1]`), duas cargas dependentes de 32 B por nó descido.
- Triângulo: 3 `float4` consecutivos (48 B por triângulo, `makeVerts4`, `editor_state.hpp:2376-2381`) + material `RtInstInfo` de 48 B **por triângulo** (`makeLeafMats`, `editor_state.hpp:2368-2375`). Com 300 mil triângulos: nós ~5 MB + vértices 14,4 MB + materiais 14,4 MB = **~34 MB** (bate com os "~30 MB" do doc 74 §8b). Só nós + vértices (os que a travessia toca) somam ~19 MB, **acima dos 16 MB do Infinity Cache**: os raios incoerentes de GI/AO caem para a GDDR6 de 128 GB/s.
- Divergência: GI/AO com direção por pixel (hemisfério por pixel, semente por pixel) são raios incoerentes; as threads de uma onda (wave32/64) divergem no laço de travessia e no laço `for s < nGi`, e o shader fundido tem laços aninhados (GI > AO > luzes) com o pior caminho dominando a onda.
- Em DXR (`rt_refl.hlsl`) a travessia usa `RayQuery` (BVH de hardware nas 16 unidades de raio), mas com `RAY_FLAG_FORCE_OPAQUE` e **sem** `ACCEPT_FIRST_HIT` nos raios principais, e cada amostra de GI abre 3 `RayQuery` diferentes (principal, sombra do sol, emissor), cada um com seu estado em registradores.

**Causa 2: número de raios por pixel e ausência de reuso. [V]**
- A acumulação temporal existe (`rt_accum.hlsl`, 0,62 ms [M]) mas a cena grava `rtTemporal:false`. Sem ela, o ruído de 4 raios de GI e 11 de AO só é atenuado pelo bilateral 3x3, então o usuário precisa de N alto para a imagem ficar aceitável.
- O GI não usa o truque que o reflexo já usa: reaproveitar a cor já sombreada da tela quando o ponto atingido está visível (`rt_lightprism.hlsl:197-213`). Para o GI cada acerto gasta mais 1 a 2 raios de sombra.
- O AO por RT roda junto com GTAO ligado (`aoMethod:1`) e/ou GI por sondas: o mesmo efeito calculado duas vezes.

**Causa 3: o BVH de CPU e a reconstrução (efeitos de picos, não do custo estável). [V]**
- Teto de 300 mil triângulos (`editor_state.hpp:2397`); acima disso a cena é cortada pela ordem de visita das entidades, **não** pela distância da câmera (`:2476-2480`). Aviso `TOOL-W158` no console.
- Cena parada: assinatura por versão (doc 74 §8) e `sig == rtSig_` fazem a CPU custar ~0. Cena com movimento: BVH refeito por Refit assíncrono (doc 74 §8b: 7,7 ms por quadro em 100 mil instâncias). Para a cena do usuário (1415 estáticos) isso não é o gargalo.
- DXR: o TLAS só reconstrói quando a assinatura muda (`gpu_renderer.hpp:2692-2696`, Q-005 feito) e o BLAS é construído uma vez por malha (`ensureBlas`, `:2580`). **Não** reconstrói todo quadro, mas **o primeiro quadro com RT ligado constrói ~1400 BLAS** de uma vez (travada de abertura, ver 5).
- Backends: DXR (2) não monta BVH de CPU (`dxrOnlyGi`, `editor_state.hpp:2908`), só extrai emissores (varredura O(N) a cada mudança de assinatura por valor, `rtSignature(true)`).
- CPU RT (`soft_renderer`/linha `editor_state.hpp:3207`) só roda com a API "CPU" (`apiActive == 0`); com D3D12/Vulkan não corre em paralelo.

**Causa 4: duas vistas, sem DRS. [V]** Scene+Game duplicam o RT; não há resolução dinâmica (Q-013 aberto).

**Causa 5 (a verificar): VRAM e PCIe x4. [H]** 1,4 GB de texturas BC + BLAS de ~1 M triângulos + TLAS + BVH de 34 MB + alvos de 2 vistas, em 8 GB (doc 74 §7 leu 7379 MB de orcamento). Menos provavel com 8 GB, mas a medir. Se passar, o driver pagina por PCIe x4 e o quadro cai de forma que nenhum ajuste de shader resolve. O doc 74 §7 mediu 639 MB de 7379 MB (cena `bench_mj2`, outra): na Bistro precisa medir.

### 1.3 Ordem de grandeza e consistência com as medidas

- `bench_mj2` (cena pequena): `rt_lightprism` 3,2 a 3,6 ms, 55% da GPU **[M]** (doc 74 §7). Quadro de 8,3 ms. Não é a cena do usuário.
- Bistro com GI 4 + AO 11 + reflexo + sol, ~14 Mraios/quadro a meia resolução. Se a travessia incoerente em compute rende ~50 a 150 Mraios/s nessa GPU **[E]**, dá 0,1 a 0,3 s por vista: **3 a 10 fps**, na faixa de "4 FPS". Resolução cheia: 4x pior. Duas vistas: 2x. É a mesma ordem do relato, então a causa é custo de raios e não bug. **Isto é uma estimativa: não foi medido.**

### 1.4 Reduções propostas

Simples primeiro (cada uma pequena, mede-se sozinha):

| # | Mudança | Ganho esperado | Risco |
|---|---|---|---|
| S1 | Ligar `rtTemporal` por padrão na cena e **baixar GI para 1 e AO para 2-4 raios** com acumulação (16 quadros) | Raios por pixel de ~26 para ~8 (**~3x**). `rt_accum` custa 0,62 ms [M] | Fantasma em objetos em movimento (já tem rejeição por profundidade/normal) |
| S2 | `rtScale` 2 (1/4 dos pixels por eixo... na verdade 1/16) só para GI/AO, mantendo o reflexo em meia | 2 a 4x só nesses efeitos | Perde detalhe fino; o bilateral esconde. Hoje o escalonamento é único para o passe fundido, exigiria dois passes |
| S3 | Alcance por efeito: GI/AO só até N metros da câmera (ex. 20 m) e `giDist` menor; o orçamento 30/150 m não serve para interior | 1,3 a 2x em cena grande | Baixo |
| S4 | Não rodar o RT na vista que não está em foco (ou a 15 Hz) | até 2x com Scene+Game | Baixo; a vista inativa fica "congelada" |
| S5 | Desligar AO por RT quando GTAO ou GI está ligado (aviso no inspector) | remove até 11 a 32 raios | Nenhum |
| S6 | `ACCEPT_FIRST_HIT` e `FORCE_OPAQUE` já existem nos raios de sombra; adicionar `RAY_FLAG_CULL_BACK_FACING_TRIANGLES` só quando o material for de face única (ver 2) | pequeno | Cuidado: muda o vazamento (ver 2) |

Médias:

| # | Mudança | Ganho esperado | Risco |
|---|---|---|---|
| M1 | **Pilha curta em LDS** (8 a 12 entradas por thread, `groupshared`) + descarte do filho mais distante quando cheia (short stack) em vez de 64 `uint` + 64 `float` privados | **1,5 a 3x** na travessia [H]; é o item de maior retorno no shader | Médio: laço de travessia mais complexo; paridade com `IntersectFlat` (testes `Rt`) |
| M2 | **Caixas dos dois filhos no nó pai** (nó de 64 B com `bmin/bmax` de c0 e c1): uma carga por nível em vez de duas dependentes | ~1,3x [H] | Médio: muda `ExportFlat`, `BvhNode` e o shader |
| M3 | Material **por id de material** (4 B por triângulo ou por nó folha) em vez de 48 B por triângulo; tabela de materiais pequena | -14 MB de upload/RAM/VRAM e menos pressão de cache | Baixo/médio |
| M4 | Reaproveitar a cor da tela também no GI (como o reflexo faz) quando o acerto é visível e a profundidade confere | corta 1 a 2 dos 3 raios por amostra nos acertos visíveis | Médio: viés de energia fora da tela |
| M5 | Reordenar pixels: grupos 8x8 → ladrilhos por direção, ou amostrar GI com a mesma direção dentro de um bloco 2x2 (reduz divergência) | 1,2 a 1,5x [H] | Médio |
| M6 | Tabuleiro (checkerboard) 1 de 2 pixels por quadro com reconstrução temporal | 2x | Médio: depende de S1 |

Complexas:

| # | Mudança | Ganho esperado | Risco |
|---|---|---|---|
| C1 | **BVH4/BVH8 com nós quantizados** (16 a 32 B por 4 filhos, caixas em 8 bits relativas) e triângulos comprimidos (índices de 32 bits + pool de vértices; ~18 B por triângulo em vez de 48) | Cabe no Infinity Cache de 16 MB (34 MB → ~8 a 10 MB) [E]; 2 a 4x [H] | Alto: formato novo no Light Prism (`third_party/LightPrism`), paridade e testes |
| C2 | BVH de dois níveis (BLAS por malha + TLAS por instância; doc 74 §9 P2c) | Remove o teto de 300 mil e deixa de retransformar triângulos | Alto (5 a 8 dias estimados no doc 74) |
| C3 | GI por sondas em espaço de tela / cascatas na GPU com RT só para o resto (Q-169, Q-178) | O RT de GI cai de por-pixel para por-sonda: ordens de grandeza | Alto |
| C4 | Metade dos efeitos em meia precisão (`min16float`) nas contas de cor | pequeno (o gargalo é memória) | Baixo; só depois de M1 a M3 |

**Medir antes de mexer:** `TOOL_GPU_TIMERS=1` e ler as zonas `rt_lightprism`, `rt_dxr_refl`/`rt_screen`, `rt_accum`, `ssr`, `gtao`, `opaque` na Bistro, com cada efeito ligado sozinho; repetir com `rtScale` 0/1/2 e com Scene+Game visíveis ou só Game; ler VRAM (DXGI `QueryVideoMemoryInfo`) e se o aviso `TOOL-W158` aparece. RGP: ocupação de ondas e spill de scratch do `RtLightPrismCS` (confirma ou derruba a Causa 1).

## 2. Problema 2: o GI do Light Prism vaza luz por malhas de face única

### 2.1 O que o código faz com faces de costas

- **Teste de acerto é de dupla face em tudo.** CPU: `std::fabs(det)` (`Bvh.cpp:213-214`). GPU compute: `abs(det)` (`rt_lightprism.hlsl:96`). DXR: `RayQuery` sem flag de cull (`rt_refl.hlsl:100-104`). Ou seja, um raio atinge o plano de face única tanto pela frente quanto por trás. **Nenhum** caminho ignora a orientação.
- **O shader de RT não conhece a orientação.** A normal geométrica existe na CPU (`RtTriInfo.normal`, `editor_state.hpp:2518`) mas **não é enviada à GPU** (`makeLeafMats` só copia albedo e emissão, `:2368-2375`). No acerto o shader inventa `hitN = normalize(lerp(-dir, up, 0.35))` (`rt_lightprism.hlsl:216,252`; `rt_refl.hlsl` análogo). Uma face "de trás" recebe sol/ambiente como se fosse frontal.
- **Probes (GI por sondas): backfaces classificam a sonda.** `UpdateOne` marca `isBack = Dot(geomN, dir) > 0` (`ProbeGrid.cpp:158`) e, se **mais de 25% dos raios** acertam por trás, a sonda é "dentro de geometria": tenta `FindExit` ou fica `dead` (`ProbeGrid.cpp:255-266`). O próprio cabeçalho diz: "exige malhas com faces para fora" (`ProbeGrid.hpp`, campo `classify`). `gi_probes.hpp:171` liga `g.classify = true` sempre.
- **Chebyshev e plano existem no leitor.** `ProbeSeen` (`ProbeGrid.hlsli:63-78`) combina `bf` (face), `plane` (atrás do plano da superfície não conta), momentos 8x8 e `maxVisSigma = 0,1 x espaçamento`. Com espaçamento 1,2 m (cena): `surfaceBias` 0,12 m, `maxVisSigma` 0,12 m. Uma parede de face única de espessura zero é invisível para os momentos quando ocupa só parte de um texel octaédrico (22°, ponderado por cos^128, `ProbeGrid.cpp:216-221`).
- **Colocação de sondas.** `FindExit` empurra a sonda **para fora pelo lado mais curto, atravessando** a superfície (`ProbeGrid.cpp:97-123`: `off = offset + dir*(t + 0.1*spacing)`), e `closestFrontDist < 0,2 x espaçamento` afasta a sonda da superfície (`:276-291`).
- **Geometria que não entra.** `giEachObject` pula `mr.opacity < 0.99` e `shape == 10` (`gi_sync.hpp:60`): vidro e translúcidos **não ocluem** (vazamento esperado). O teto `maxTriangles = 400000` é por **distância da câmera no momento da submissão** (`gi_probes.hpp:293-297`), e `d_.maxTriangles` pula malha inteira que passe do teto (`gi_sync.hpp:163`).
- O flag `doubleSided` do material **não é lido** em nenhum desses caminhos de GI (nem no BVH de RT, `pieces()` só entrega `Material`).

### 2.2 Causas ranqueadas

1. **Geometria ausente do BVH de GI (teto de triângulos). [V] mecanismo, [H] se a Bistro passa do teto.** Com a cena acima de 400 mil triângulos (sondas) ou 300 mil (RT), as malhas mais distantes **não existem** para os raios: viram "céu", luz entra por onde há parede. O corte das sondas é por distância na hora da submissão e **não é refeito quando a câmera anda** (ver 3.2), então qualquer área longe do ponto inicial pode estar sem paredes. Confirmar: aviso `TOOL-W157` (sondas) e `TOOL-W158` (RT) no console. No BVH de RT o corte nem é por distância: é pela ordem de visita das entidades (`editor_state.hpp:2476-2480`).
2. **Classificação "dentro de geometria" errada para malha aberta/de face única. [V] código, [H] caso do usuário.** Uma sonda atrás de um plano de face única vê o plano inteiro como "back" (>25% dos raios) e é movida **através** do plano ou desligada (`dead`). Movida: passa a amostrar o lado iluminado e entrega essa luz às células vizinhas do lado escuro (vazamento direto). Desligada: some o GI naquele lado (escuridão e salto).
3. **Normal e orientação falsas no RT de tela. [V]** Acerto por trás é sombreado como frontal e a sombra do sol no acerto parte de `hitP + hitN*0.03` com `hitN` inventada; sem a normal geométrica o shader não sabe se está "dentro". Efeito: luz do sol atribuída ao lado de dentro de uma parede de face única.
4. **Espaçamento maior que a espessura. [V]** `probeGiSpacing` 1,2 m: sondas dos dois lados de uma parede fina trilineares no mesmo ponto; só Chebyshev e `wallMask` seguram. Vazamento nas bordas/quinas (conhecido em DDGI).
5. **Translúcido e `shape 10` fora (esperado).** Não é bug, mas aparece como "luz passa".

### 2.3 Correções propostas

| # | Mudança | Esforço/risco |
|---|---|---|
| G1 | **Aviso e métrica**: mostrar na UI quantos triângulos entraram na BVH de GI/RT e quantos ficaram fora (hoje só o aviso `W157/W158`) | P, baixo; confirma a causa 1 |
| G2 | Teto por distância **refeito quando a câmera anda** (re-seleção das instâncias ao recentrar a grade, não só ao mudar a geometria) e teto maior com instâncias compartilhando BLAS (C2 do problema 1) | M a G |
| G3 | **Marcar malhas "fechadas"** (teste de aresta manifold uma vez por `GiMesh`, em cache) e só contar backface para classificar sonda quando a malha é fechada; para malhas abertas/de face única, **tratar como dupla face** (não conta como "dentro") | M, baixo: `GiMesh` ganha `closed`, `GiInstance` guarda flag por triângulo; `ProbeGrid` recebe um `std::function<bool(tri)>` ou bitset |
| G4 | `FindExit` nunca atravessa uma superfície de malha aberta; prefere afastar ao longo da normal sem cruzar | P a M |
| G5 | Enviar à GPU a **normal geométrica (octaédrica de 4 B) por triângulo/folha** e usar `sign(dot(n, dir))` para (a) sombrear só a face frontal, (b) descartar o acerto por trás para material de face única (casa com o raster, que não desenha costas), ou (c) manter dupla face quando `doubleSided` | M: aumenta `RtInstInfo` ou usa a tabela por id (M3 do problema 1) |
| G6 | Respeitar `doubleSided` do material e a espessura: adicionar às paredes finas um `thickness` de 1 a 3 cm no teste de sombra | P a M |
| G7 | Reduzir `probeGiSpacing` para 0,8 m perto da câmera (cascata, ver 3) | Custo de sondas x 3,4 |

Risco comum: o raster **não desenha** a face de trás de malha de face única, mas o GI a vê. A decisão (G5) precisa ser a mesma para RT e sondas, senão as duas luzes divergem.

**Medir:** cena mínima (um plano de face única entre uma luz/sol e uma área escura) com `probeGi` ligado e `Debug: show GI probes` (Q-174 feito) para ver sondas `dead`/deslocadas; contar sondas por estado (`ProbeGrid::DeadCount`, `GiPublished::dead`); repetir com o plano duplicado em dupla face; ligar `TOOL-W157` na Bistro e anotar triângulos incluídos.

## 3. Problema 3: o GI por sondas "congela e salta" quando a câmera anda

### 3.1 Cadência e estrutura (evidência) **[V]**

- Grade **relativa à câmera**: 16 x 8 x 16 sondas (`GiProbesDesc`, `gi_probes.hpp:98`), `spacing` da cena 1,2 m: cobre ~19 m x 9,6 m x 19 m em torno da câmera.
- `setView` (todo quadro, barato) só acorda a thread quando o centro desejado se afasta **mais de 1,5 célula** (`gi_probes.hpp:140-148`). A grade então salta de 2 a 3 células de uma vez (`Recenter` arredonda, `ProbeGrid.cpp:396-428`). As células novas nascem **vazias** (`valid_ = 0`, momentos = `2 x espaçamento`); as que sobram são copiadas.
- A thread roda `grid.Update(bvh, env, 32)` (32 sondas por volta, 64 raios cada, com multi-bounce que chama `Irradiance` por acerto: `ProbeGrid.cpp:192`), e **publica no máximo a cada 100 ms** enquanto não convergiu (`gi_probes.hpp:238-239`). A publicação é **substituição total do buffer**: `setProbeGi(..., &fresh)` faz `updateBuffer` do pacote inteiro (`gpu_renderer.hpp:1043-1055`). O shader (`gi_probes.hlsl`) declara "sem ruído e **sem histórico**".
- Sonda inválida é pulada no leitor (`if ((r0.x & 3u) != 1u) continue;`, `ProbeGrid.hlsli:119`); com todas as 8 vizinhas inválidas, `ProbeIrradiance` devolve `false` e o pixel volta ao ambiente fixo. O peso de borda mistura com o ambiente em duas células (`gi_probes.hlsl:46-48`).
- **Progressivo** (`maxSamples = 48`): cada sonda faz média de 48 atualizações e **para** (`IsConverged`). Qualquer pedido novo (luz, geometria ou câmera) chama `Touch(4)` (`gi_probes.hpp:224`): **todas** as sondas voltam a no máximo 4 amostras, e o peso da amostra nova volta a `max(1/(n+1), 0.25)`, ou seja, a imagem muda de verdade a cada reabertura.
- **Verificação de geometria a cada ≥ 250 ms**: `nextCheck = now + clamp(gastou x 400, 250 ms, 10 s)` (`gi_sync.hpp:195-196`). A geometria nova (hash soma `sig`) só vai à thread quando muda (`:166-167`). Objeto em movimento sai da grade e volta com espera crescente (`RestTracker`, `gi_probes.hpp:84-103`): quando volta, a grade inteira é reaberta.
- **A seleção de triângulos depende da câmera só na hora da submissão** (`buildScene`, `gi_probes.hpp:285-307`): mais perto primeiro até 400 mil. **Não** é refeita quando a câmera anda (a thread só chama `buildScene` se vier geometria nova).
- Thread com prioridade `-1` (abaixo do normal) (`gi_probes.hpp:177-179`); montar a BVH de até 400 mil triângulos com `BinnedSah` ocorre **na própria thread** e durante isso não há nenhuma publicação.
- `giReset()` (`gi_sync.hpp:15-19`) chama `gi_.probes.stop()`, que **faz `join` na thread na thread principal**. O comentário do próprio código: "Pior caso: o tempo de montar uma BVH que já tinha começado" (`gi_probes.hpp:117`). Mudar o espaçamento (`!(desc() == d)`, `gi_sync.hpp:86`) ou ligar/desligar o GI trava o editor por esse tempo.

### 3.2 Causas ranqueadas

1. **Troca total sem histerese entre publicações (substituição do buffer), com sondas novas inválidas, ao recentrar. [V]** A cada salto de 2 a 3 células nascem ~256 a 384 sondas que só ficam válidas depois de várias voltas de `Update(...,32)` (e só visíveis na próxima publicação de 100 ms). Nas bordas o leitor ignora as sondas novas, depois as inclui de uma vez: "congelou e pulou". Não há `lerp` por sonda entre a grade antiga e a nova.
2. **`Touch(4)` reabre a média de todas as sondas a cada mudança de luz/geometria. [V]** Qualquer objeto "voltando ao repouso" (`RestTracker`) ou luz que mude 2% (`giLightChanged`) reabre a grade inteira e a imagem reconverge ao longo de dezenas de publicações. Com geometria em movimento (física, Play), isso é quase contínuo.
3. **BVH reconstruída na thread (segundos) trava toda atualização e depois publica de uma vez. [V] mecanismo, [H] duração.** Para a Bistro truncada em 400 mil triângulos o SAH binado leva o tempo de uma construção grande; durante ele a imagem fica parada e, ao terminar, a primeira publicação já vem de sondas todas em `count <= 4`.
4. **Geometria de seleção por câmera não acompanha o movimento. [V]** Longe do ponto inicial as paredes podem faltar (ver 2.2 causa 1): quando a geometria é reenviada (objeto volta ao repouso), o conjunto muda para o perto da câmera e a iluminação das áreas distantes muda de repente.
5. **Disputa de CPU. [H]** A thread de sondas, o job assíncrono da BVH de RT e as threads do `parallelFor` competem com a thread principal; prioridade `-1` não impede o escalonador do Windows de ocupar núcleos de desempenho.
6. **Frequência de checagem de 250 ms a 10 s. [V]** Mudanças de luz/geometria entram atrasadas; o salto aparece junto com o resto.

### 3.3 Correções propostas

| # | Mudança | Ganho | Risco |
|---|---|---|---|
| J1 | **Histerese por sonda na publicação**: manter a grade publicada antiga na GPU e fazer `lerp` por sonda (SH + momentos) em ~0,3 s para a nova (dois buffers e um `blend` no `gi_probes.hlsl`, ou o blend na própria thread antes de `PackGpu`) | Remove o "pulo" visual | Baixo/médio: +655 KB de VRAM; shader com duas leituras |
| J2 | **Rolagem sem salto (scrolling clipmap)**: mover a grade de 1 em 1 célula (limiar < 1,5 célula) e **escurecer/desvanecer** as células novas pelo peso de `valid` em vez de ignorar; as novas herdam o SH do vizinho mais próximo como ponto de partida | Remove o congelamento nas bordas | Médio |
| J3 | **Orçamento round-robin determinístico**: `Update(bvh, env, budget)` com `budget` por quadro em ms e publicação a cada 33 ms; prioridade: células visíveis no frustum e perto da câmera primeiro | Menos latência, menos CPU | Baixo |
| J4 | **Não zerar tudo**: trocar `Touch(4)` por `Touch(keep)` com `keep` maior (16 a 24) para mudanças pequenas e invalidação **regional** (`InvalidateRegion`, já existe em `ProbeGrid`) para objeto que se move | Imagem estável durante o Play | Baixo |
| J5 | BVH das sondas **incremental**/em dois níveis: BLAS por malha e TLAS por instância (C2 do problema 1), ou reaproveitar a BVH de RT já existente (`syncRtBvh`) em vez de montar outra | Remove a reconstrução longa na thread e o duplo custo de memória | Alto |
| J6 | `stop()` assíncrono: sinalizar parada e **não** esperar na thread principal (o `giReset` deixa a thread antiga terminar e descarta o resultado) | Remove travada de segundos ao mexer no espaçamento | Baixo |
| J7 | Reselecionar triângulos por distância ao recentrar (G2) | Menos "paredes ausentes" | Médio |
| J8 | Afinidade: fixar a thread de sondas num núcleo de eficiência (Q-072) | Menos contenção | Baixo; ganho "pequeno" segundo a Neon (Q-072) |

**Medir:** gravar `gi_.pub.generation` e `request` por quadro, o tempo entre publicações, o número de sondas inválidas (`InvalidCount`) e `GiPublished::triangles/dead`; capturar o RGP/`probe_gi` zona na GPU; fazer um "passeio" scripted (`camera.orbit`/`perf.bench move=`) com `spikes.on 14`; gravar um vídeo e contar saltos de luminância média entre quadros (diferença > 5%).

## 4. Problema 4: "atrás da parede os draw calls não caem"

### 4.1 Como a visibilidade funciona (evidência) **[V]**

| Caminho | Quem decide | Onde |
|---|---|---|
| **Objetos no Entity Manager (EM)** (todos os 1415 desta cena, `entityManager:true`) | Compute `EmCullCS` (frustum, tamanho, LOD) e `EmOcclusionCullCS` (Hi-Z), que **escrevem a contagem de instâncias nos argumentos do draw indireto** | `gpu_renderer.hpp:1771-1779`, `entity_cull.hlsl:75,95`, `runEmGpuOcclusion` `:4424` |
| **Lista da CPU** (translúcido, selecionado, espelho planar, quem projeta sombra, emissivo, lote de dupla face) | `skipCulled` na CPU: frustum + buffer de oclusão por software (só `occlusionMode:"cpu"`) | `editor_state.hpp:2748-2751` |
| **CPU `OcclusionBuffer`** | Só quando `occCpu` (modo `cpu`, ou GPU sem suporte, e **sem** EM) | `editor_state.hpp:2750,2756-2793` |
| **Hi-Z na GPU** | Liga quando `occlusionCull && occlusionMode != "off" && !ortho && !gpuMotionLive_` **e há ao menos 64 renderizáveis** (`kOcclusionMinObjects`, `:2745`) | `editor_state.hpp:2738-2751` |

Está **ligada por padrão** (`occlusionCull=true`, `occlusionMode="gpu"`, `project.hpp:333,336`) e a cena do usuário a mantém ligada.

### 4.2 "Os draw calls ficam constantes" é por projeto

- O EM emite **um `drawIndexedIndirect` por (grupo, LOD)** (`gpu_renderer.hpp:4288`, `kEmMaxLods = 4`). O número de chamadas é função do **número de grupos/LODs ativos**, não de quantas instâncias estão visíveis. Oclusão e frustum só zeram `instanceCount` na GPU: a chamada continua sendo emitida (custo de CPU/comando ~µs, custo de GPU ~0 com 0 instâncias).
- Só a CPU poda chamadas, e apenas em **grupos de 1 instância** pelo teste de esfera/frustum (`:4278-4285`). Isso explica o relato: com a câmera atrás de uma parede os objetos de trás saem do **frustum** por vezes, mas por **oclusão** (Hi-Z) a chamada permanece.
- **A estatística também não reflete o culling da GPU.** `recordDraw(mr.lod[l].indexCount, gr.count)` registra `gr.count` (instâncias do grupo **antes** do culling), `gpu_renderer.hpp:4289`, e `++emDraws_` conta chamadas. O número visível de instâncias só existe por `readGpuVisibleCount` (`:2368`), usado em teste/bench. No `spikes.log` "draws 9" é a contagem de `drawIndexed` da CPU; o EM nem aparece nele.

### 4.3 Quando a oclusão realmente não corta (os objetos seguem desenhados)

1. **A parede não é oclusor.** Condições de oclusor do EM (`runEmGpuOcclusion`, `:4424-4490`): grupo **não** de dupla face, malha LOD0 com **no máximo 2048 triângulos** (`kOccluderMaxTris`, `occlusion.hpp:29`), `bounds.valid`, e raio projetado ≥ 8 px. A Bistro importada em nós grandes (paredes/estruturas com milhares de triângulos, materiais de dupla face em folhagem e toldos) fica fora.
2. **O teste é conservador** (`occlusion_cull.hlsl`): esfera → retângulo de tela → nível do Hi-Z; "na dúvida, visível"; só esconde se a esfera inteira está atrás do máximo do Hi-Z do retângulo. Objetos grandes e alongados (muito mais largos que a parede) quase nunca passam.
3. **O Hi-Z é construído no quadro com os oclusores desse quadro** (`occ_depth` → `hiz` → `occlusion`) e só vale para o passe opaco e o pré-passe: **sombra, pré-passe do GBuf para RT e emissão não usam Hi-Z** (Q-017 aberto), então as sombras desenham tudo.
4. **Cena com menos de 64 renderizáveis**, ortográfica, ou `gpuMotionLive_` (modo `--gpu-motion`): oclusão desligada.
5. **Sem medir, não há como afirmar o ganho:** Q-049 (medir oclusão CPU x GPU) continua aberto e sem números.

### 4.4 Separar "constante por projeto" de "não está cortando"

| Pergunta | Como saber | Interpretação |
|---|---|---|
| As chamadas permanecem iguais? | `emDraws_` do Profiler | **Esperado** (1 por grupo/LOD), não é bug |
| Os objetos estão sendo cortados? | Zona de GPU `opaque` e `prepass` com `--occlusion-mode off` x `gpu` (mesma câmera atrás da parede), ou `readGpuVisibleCount` | Se `opaque` cai ou o número visível cai: está cortando. Se não muda: a parede não é oclusor (causa 1/2) |
| O Hi-Z viu a parede? | Modo de debug do Hi-Z (a criar) ou RenderDoc/PIX no nível 0 do `hz->lvl[0]` | Parede ausente no Hi-Z = excluída como oclusor |

**Propostas** (simples primeiro): O1 expor no Profiler "instâncias visíveis após Hi-Z" (readback assíncrono de 1 `u32` por grupo, ou só o total) no lugar de `gr.count`; O2 subir `kOccluderMaxTris` ou escolher oclusores por **área projetada** e não por contagem de triângulos (usar um LOD de oclusor de ~200 triângulos, como o doc 34 sugere); O3 Hi-Z nos passes de sombra e emissão (Q-017, grande); O4 oclusão estática de luz/objeto parado (Q-062); O5 `multiDrawIndexedIndirect` com contador na GPU para tirar mesmo as chamadas vazias (doc 74 §2d; precisa de RHI novo). Risco: oclusor errado esconde objeto visível; a regra "na dúvida, visível" tem que continuar.

## 5. Problema 5: travadas e quedas de FPS

### 5.1 O que o `spikes.log` realmente mostra **[V]/[M]**

Das 306 linhas (limiar de 25 ms):

| Quadro | Total | Onde | Leitura |
|---|---|---|---|
| #63 a #65 | 100 ms | `wait` 82 a 92 ms (limitador/`UI draw`) | Abertura: quadros parados ~100 ms antes de renderizar |
| #66 | 130,8 ms | `Update (audio, pool)` **111,1 ms** | Primeiro quadro com cena: abertura do áudio (já movido de thread, Q-154) |
| #104 | 42,6 ms | `Present` 34 ms | Troca de vista |
| #1826 | 131,7 ms | `Game view render` **122,1 ms** | Primeiro uso da vista Game: pipelines, alvos e texturas na primeira vez (Q-154, Q-164) |
| #2114 | **1365,7 ms** | `work` 1346 ms mas as zonas listadas somam só ~110 ms (Game 73,9 + Present 19,6 + UI 17,2) | **~1,2 s fora de qualquer zona medida** |
| #2126 | 48,1 ms | `GPU readback` 15,5 ms | Leitura de volta síncrona (`WaitForIdle`) |
| resto (~295 linhas) | 48 a 70 ms | `Game view render` 32 a 40 ms de GPU + `Present` 15 ms | **Regime estável a ~55 ms**: GPU saturada, não "picos" |

O #2114 é a travada grande. Como `Q-156` já registrou: os próprios `spikes.log` na thread principal causavam picos de ~100 ms (corrigido: outra thread). **O de 1,2 s não está explicado por nenhuma zona.** Candidatos em ordem:

1. **`giReset()`/`stop()` com `join` na thread principal** esperando a BVH de sondas terminar (`gi_sync.hpp:15-19`, `gi_probes.hpp:117`): segundos em cena grande. **[V]** o mecanismo, **[H]** que foi isso.
2. **Primeira ligação do RT: construção de ~1400 BLAS** (`ensureBlas`, `gpu_renderer.hpp:2580`) + upload de malhas combinadas do EM (`upload(mr.combined)`, `:2644-2650`) no mesmo quadro. **[H]**
3. **`waitRtBvhAsync()` / `rtBvhFuture_.wait()`** (`editor_state.hpp:965-969`) ao desligar/trocar. Mais raro.
4. **Paginação de VRAM** (1,4 GB de texturas + BLAS + BVH + alvos em 8 GB; menos provavel). **[H]**
5. **Leitura de textura/modelo no primeiro uso, na thread principal** (`lib.texture()` e `lib.model()` são síncronos, `project.hpp:252-262`; DDS BC copia arquivo inteiro duas vezes: `std::string` + `vector`, `image_io.cpp:103-128`).
6. **Cobertura**: o `spikeDetail` só lista os `n` trechos mais caros; adicionar um relógio "tempo fora das zonas" torna isto detectável.

### 5.2 Outras fontes de travada achadas no código **[V]**

| Fonte | Onde | Efeito |
|---|---|---|
| Compilação de PSO/shader no primeiro uso, sem cache em disco | `diligent_device.cpp:330-352` (só fonte HLSL, "bytecode pré-compilado ainda não é suportado"), doc 74 7c "sem acertos" | Primeira vista Game/RT/volumétrica pausa |
| Mips por CPU e BC1/BC4 por CPU na primeira vez de TGA/NTBC | `gpu_renderer.hpp:1414-1446` (`generateMips`, `encodeBc1Fast`) | Pausa por textura não-DDS |
| `ctx->WaitForIdle()` em readback de textura/buffer | `diligent_device.cpp:936,980,1157` | CPU espera a GPU inteira |
| `std::async` + `get()` de BVH de RT e de recarga de shader | `editor_state.hpp:2400,2541,2570`; `gpu_renderer.hpp:2221,2233` | Assíncronos, mas o destrutor de `std::future` de `std::async` **bloqueia** se um futuro ainda corre ao ser substituído/destruído |
| Threads: sondas (prioridade `-1`), job de BVH, `parallelFor` | `gi_probes.hpp:177`; `editor_state.hpp:2541` | Contenção de CPU/memória |
| Upload da BVH de RT (30 MB pelo PCIe x4) | `gpu_renderer.hpp:1087-1096`; doc 74 §8b (medida: `Present` esperava ~10 ms) | Resolvido parcialmente (só blocos alterados) |
| Estado de energia da GPU ao abrir a vista | Q-162 (doc 62): "todos os passes 2 a 4x mais lentos por alguns quadros" | Espera de 10 a 41 ms no `Present` |
| `requestViews()` contínuo enquanto o GI não assenta | `gi_sync.hpp:218` | O editor nunca descansa; CPU/GPU ocupadas à toa |

### 5.3 Propostas

| # | Mudança | Ganho | Risco |
|---|---|---|---|
| T1 | **Relógio "fora das zonas"** no `spikes.log` e carimbo das chamadas bloqueantes (`join`, `wait`, `WaitForIdle`, `lib.model`, `lib.texture`, `buildBlas`) | Torna o #2114 explicável | Nenhum |
| T2 | `giReset()` sem `join` na thread principal (J6) | Elimina a travada ao mexer em GI | Baixo |
| T3 | Construir BLAS em fila, no máximo N por quadro (orçamento em ms), com RT em modo "aquecendo" | Elimina a travada de 1,2 s ao ligar RT | Médio |
| T4 | **Cache de shader/PSO em disco**: o `IRenderStateCache` já está em `third_party/DiligentCore/Graphics/GraphicsTools/interface/RenderStateCache.h` **[V]**; usar em `createShader/createPipeline` (D3D12 e Vulkan) | Abertura e primeiro uso: de segundos a centenas de ms | Médio: chave por versão do driver e do shader |
| T5 | Aquecer pipelines durante a carga da cena, não no primeiro uso (Q-164) | Remove #1826 | Baixo |
| T6 | Decodificar textura e mips em thread; fila de upload com orçamento (Q-027) | Remove pausas por textura | Médio |
| T7 | Monitorar VRAM (`QueryVideoMemoryInfo`), degradar mips/RT quando passa de 85% | Evita paginação | Médio |
| T8 | DRS (Q-013) para o regime de 55 ms | Mantém 60 fps | Médio |

**Medir:** `spikes.on 14` por 5 minutos com a Bistro, cada ação isolada (ligar RT, desligar RT, mudar espaçamento do GI, abrir vista Game, Play/Stop), anotando o quadro e o carimbo bloqueante; VRAM antes e depois do RT.

## 6. Problema 6: o editor trava e demora para abrir o projeto

### 6.1 Linha do tempo da abertura, tudo na thread principal **[V]**

`main.cpp:4907` (`int main`) → tela de início SpriteUI (`:5102-5120`) → `applyStartApi()` cria o dispositivo Diligent (D3D12/Vulkan; carrega `dxcompiler.dll` 14 MB, `dxil.dll`, `spv_dxcompiler.dll` 21 MB do disco) → `gpu.init` (`gpu_renderer.hpp:255-`) → `ed.projSettings.load`, `refreshScenes`, `openScene` (`main.cpp:5130-5136`) → `preloadSceneAssets` (`editor_state.hpp:1511-1517`) → primeiro quadro.

| Etapa | O que bloqueia | Evidência |
|---|---|---|
| Criação do dispositivo e carga de DLLs do DXC | Síncrono; `dxcompiler.dll` + `spv_dxcompiler.dll` ~35 MB | `diligent_device.cpp:122-140` (destrutor) e `createDevice` |
| `GpuRenderer::init`: **22 chamadas `createShader` e 63 `createPipeline`** (contagem do arquivo), HLSL compilado em execução, DXC SM 6.5 para os shaders de RT (`rt_refl.hlsl`, `sunvis.hlsl`) **mesmo com RT desligado** | Síncrono, sem cache | `gpu_renderer.hpp:255-815` (contagem por `grep`), `diligent_device.cpp:330-352`; o comentário em `:267` registra "~365 ms" só de um shader morto |
| `lib.model()` do FBX de 48,7 MB (e os outros FBX do projeto, 120 MB + 42 MB, se estiverem no `assets` da cena) | Síncrono, parser próprio (`engine/assets/fbx.hpp`) | `editor_state.hpp:1515`, `main.cpp:5130` |
| JSON da cena de 766 KB e criação de 1477 entidades; `ensureEntityManager`; `emReset` | Síncrono | `editor_state.hpp:1518-1545` |
| Texturas: 644 arquivos/1,4 GB, lidos no **primeiro desenho** de cada material, na thread principal, cada DDS copiado duas vezes na RAM | Síncrono, sob demanda, sem orçamento por quadro | `project.hpp:252-262`, `image_io.cpp:103-128` |
| Mips CPU + codificação BC de TGA/NTBC | Síncrono no primeiro uso | `gpu_renderer.hpp:1414-1446` |
| BLAS por malha ao ligar RT | Síncrono no 1º quadro com RT | `gpu_renderer.hpp:2580` |
| GI por sondas: construção de BVH de até 400 mil triângulos | **Em thread**, mas **a primeira imagem só sai com a grade inteira calculada** (`if (first && grid.InvalidCount() != 0) continue;`, `gi_probes.hpp:233`), e o `join` pode bloquear a UI | `gi_probes.hpp:233`, `gi_sync.hpp:15` |
| BVH de RT (`syncRtBvh`) em cena > 8 mil triângulos | Em `std::async`, mas a **coleta** de até 300 mil triângulos transformados é síncrona | `editor_state.hpp:2395-2620` |
| Primeiro quadro: `Update (audio, pool)` 111 ms | Abertura do áudio (já movida para outra thread, Q-154) | `spikes.log` #66 |

Não há **barra de progresso nem quadro de UI durante a abertura**: o editor "não responde" porque a thread principal só volta ao laço de eventos depois de tudo isso.

### 6.2 Causas ranqueadas

1. **Compilação síncrona de ~22 shaders e criação de ~63 PSOs sem cache em disco. [V] mecanismo, [H] tempo total.** Cada abertura repete tudo, incluindo DXC SM 6.5 para RT mesmo sem RT.
2. **Carga síncrona de FBX/cena/texturas na thread de UI.** A Bistro tem 48,7 MB de FBX, 1477 entidades e 1,4 GB de texturas lidas sob demanda.
3. **Primeira vista cria alvos, BLAS e PSOs sob demanda no primeiro quadro** (soma dos quadros de 100 a 1300 ms do log).
4. **GI por sondas e BVH montados pela primeira vez com a UI esperando o resultado (`join`).**
5. **Disco frio / antivírus**: o projeto está em `%TEMP%` e `Downloads` (Windows Defender varre 1,4 GB de DDS na primeira leitura). **[H]**

### 6.3 O que pode ser cacheado, adiado ou posto em thread

| # | Mudança | Ganho | Risco |
|---|---|---|---|
| A1 | **Cache de shader/PSO em disco** (`IRenderStateCache`, ver T4) | Segunda abertura em segundos; elimina o `createShader` do `init` | Médio |
| A2 | **Janela de abertura com progresso**: mostrar a tela imediatamente e fazer as etapas em passos por quadro (o laço de eventos continua) | O editor "responde" | Baixo |
| A3 | Compilar os shaders de RT, volumétrico, FSR etc. **só ao ligar o efeito** (preguiçoso) ou em thread de fundo depois do primeiro quadro | Menos 1 a 3 s de abertura [H] | Baixo/médio |
| A4 | `lib.model()` e JSON da cena em thread; criar entidades no quadro seguinte | Abertura sem travar | Médio |
| A5 | Pré-carga de texturas em fila com orçamento (N MB ou N ms por quadro), mips mais baixos primeiro | Sem pausa por textura; VRAM controlada | Médio |
| A6 | Cache de **malha pré-processada** (FBX → formato binário próprio, `.tmesh`) ao importar | Abertura de FBX de 48 MB: de segundos para centenas de ms | Médio |
| A7 | Sondas de GI: **bake em arquivo** (SH + momentos) por cena, carregado na abertura e atualizado em fundo | Primeira imagem imediata | Médio/alto |
| A8 | `ntbc` para TGA grandes (já existe, Q-024) e converter o resto para DDS BC com mips | Remove mips por CPU | Baixo |
| A9 | `stop()` de GI sem `join` e BLAS em fila (J6, T3) | Remove travadas de abertura de efeitos | Baixo/médio |

**Medir:** carimbos por etapa na abertura (janela criada, dispositivo, `gpu.init`, cena lida, FBX, entidades, 1º quadro, 1ª textura, 1ª imagem de GI), duas execuções (a 2ª com cache de driver, como pede o doc 74 P0); contagem e tempo de cada `createShader`/`createPipeline`; leitura de disco por MB.

## 7. Itens da fila (docs 62, 73 e 74) que ajudam cada problema

Legenda: **FEITO** (já no código), **ABERTO**, **[parcial]**.

| Item | Problema(s) | Situação | Como ajuda / observação |
|---|---|---|---|
| Q-004 (sem `WaitForIdle` em BLAS/TLAS) | 1, 5 | FEITO (resta o `WaitForIdle` de readback, `diligent_device.cpp:936,980,1157`) | O readback ainda serializa CPU e GPU |
| Q-005 (TLAS só reconstrói por assinatura) | 1 | FEITO | Confirmado em `gpu_renderer.hpp:2692-2696` |
| Q-008 (Refit do BVH + incremental, doc 74 §8, §8b) | 1 | FEITO | A cena do usuário é estática: não é o gargalo |
| Q-081 (RT em meia resolução com reprojeção temporal) | 1 | **ABERTO [parcial]**: `rtScale` e `rt_accum` existem; a cena grava `rtTemporal:false` e não há reconstrução com guia de profundidade | Fecha S1/S2 |
| Q-169 / Q-178 (sondas em espaço de tela / grade em cascatas pela GPU) | 1, 3 | ABERTO | Caminho para tirar o GI por pixel e a rolagem em saltos |
| P2c (BVH de dois níveis, doc 74 §9) | 1, 2, 3 | NÃO implementado | Remove o teto de 300 mil e a reconstrução longa (C2/J5/G2) |
| "Corrigir RT/GI da Light Prism (3,2 ms)" (doc 74 §5) | 1 | Recomendada como fase própria | Este estudo é o ponto de partida: M1, M2, M3 |
| Q-174 (GI por sondas, FEITO) / Q-177 (GTAO, FEITO) | 1, 2, 3 | FEITO | O GTAO e as sondas cobrem AO e GI difuso; o RT de GI/AO só deve ficar para o que eles não alcançam (S5) |
| Q-013 (DRS) | 1, 5 | ABERTO | Mantém 60 fps no regime de ~55 ms |
| Q-017 (Hi-Z em sombra, pré-passe e emissão), Q-062 (oclusão estática), Q-049 (medir oclusão), Q-016 (culling GPU de sombra), doc 74 P2 (EM3) | 4 | ABERTOS | Fazem a oclusão valer também para sombras e para a lista de pré-passe |
| Q-010 (picos D3D12), Q-018 (orçamento de quadro), Q-161, Q-162 (GPU 2 a 4x mais lenta ao abrir vista) | 5 | ABERTOS | Q-162 diagnosticada sem correção |
| Q-154 (quedas ao entrar no Play, FEITO, resta Q-162), Q-156 (`spikes.log` em outra thread, FEITO) | 5 | FEITOS | Os picos de 111 ms e 100 ms do log são dessa época |
| Q-157 / Q-158 / Q-159 (soak, transições, roteiro automático) | 5 | ABERTOS | Dão a medida contínua pedida em 5.3 |
| Q-164 (compilar pipelines na carga) + Q-023 (compilação em fundo e troca atômica) | 5, 6 | ABERTOS | A1/A3/T5 |
| Q-021 (sentinel no boot), Q-025 (boot com muitas instâncias), Q-026 (cache em disco), Q-027 (orçamento de upload + decodificação em threads) | 6 | ABERTOS | A2, A4, A5 |
| Q-024 / Q-171 (importação de textura com mips, FEITO), `.ntbc` v3/v4 | 5, 6 | FEITO (Q-171) | Mips pré-gerados: o custo restante é só TGA/NTBC antigos |
| Q-072 (afinidade de núcleo) | 3, 5 | ABERTO | Ganho pequeno segundo a Neon |
| Q-075 (culling hierárquico), Q-078 (LOD por grupo / impostores) | 4, 1 | ABERTOS | Menos triângulos para BLAS/Hi-Z/raster |
| Doc 74 P3 (pool de alvos), P4 (rendering paths) | 1, 5 | NÃO iniciados | VRAM de 2 vistas; ganho só com a medida de VRAM |
| Doc 73 A9 (monólitos) | 5 | Manutenção | Sem ganho de FPS |

Itens **novos** que não estão na fila e este estudo sugere abrir: G1/G3/G5 (vazamento e orientação), J1/J2/J4/J6 (histerese e rolagem do GI), T1 (relógio de tempo fora das zonas), O1 (estatística de instâncias visíveis após oclusão), T4 (cache de PSO via `IRenderStateCache`), T7 (monitor de VRAM), M1 a M3 (travessia do RT).

## 8. Ordem sugerida de trabalho (menor esforço e maior efeito primeiro)

1. **Medir** (sem tocar código): `TOOL_GPU_TIMERS=1` com cada efeito RT isolado na Bistro; VRAM; avisos `TOOL-W157/W158`; `spikes.on 14` com cada ação isolada; tempos de abertura por etapa (1.4, 3.3, 5.3, 6.3).
2. Mudar **padrões e a cena**: `rtTemporal` ligado, GI 1 e AO 2 com acumulação, sem AO por RT quando há GTAO ou sondas, RT só na vista em foco (S1, S4, S5).
3. **J6/T2** (sem `join`) e **T1** (relógio fora das zonas), baratos e explicam o #2114.
4. **G1** (aviso de triângulos fora do BVH) e depois **G3** (malha fechada x aberta) para o vazamento.
5. **J1/J2/J4** para o salto do GI.
6. **A1/T4** (cache de PSO) e **A2** (abertura com progresso).
7. Shader de RT: **M1 → M3 → M2**, medindo no RGP a cada passo; só então C1 (BVH quantizado) e C2 (dois níveis).

## 9. Limites deste estudo

- Nada foi executado: os tempos acima ou vêm de outros documentos **[M]**, do `spikes.log` **[V]**, ou são **[E]/[H]**. A conta de Mraios/s da RX 6500 XT em 1.3 é uma ordem de grandeza e deve ser substituída pela medida de `rt_lightprism`/`rt_dxr_refl`.
- O `spikes.log` é de 06/12 (build anterior às correções Q-154 e Q-156); o ritmo estável de 55 ms pode já ter mudado.
- Não confirmei o número de triângulos da Bistro importada nem que o corte de 300/400 mil está ativo; os avisos `TOOL-W157` e `TOOL-W158` dizem isso em um quadro.
- A hipótese de classificação "dentro de geometria" para malha aberta (2.2 causa 2) é lida do código; falta reproduzir com a cena mínima de 2.3.
- `gpu_renderer.hpp`, `editor_state.hpp`, `main.cpp`, `selftest.hpp` e outros arquivos têm mudanças não commitadas de outro agente; as linhas citadas podem ter se deslocado poucas posições.

## 10. Adendo: o que bloqueia a CPU dentro de "GPU render/submit" (pedido do coordenador, evidência do `spikes.log`)

Fatos do log **[V]**: 295 das 306 linhas têm `views 1 draws 9`, `Game view render` 33 a 50 ms **igual** a `GPU render/submit` (a zona de submissão contém praticamente toda a vista), `Present (VSync)` 15 a 29 ms e `UI draw` 5,8 a 17 ms. Com 9 draws, 36 ms de CPU dentro da vista **não é** custo de desenho: é espera ou trabalho síncrono. O projeto é o mesmo `Meu Jogo2` (cena `teste`), e o `Project/Scenes` no Desktop é a Bistro de 1477 entidades; o `Projeto Final` é um projeto à parte. O "draws 9" é o `drawIndexed` da CPU: o EM (draws indiretos) não entra nessa conta, então **9 draws não prova cena vazia**.

Suspeitos dentro de `gpu.begin/render/end`, ranqueados por evidência:

| # | Suspeito | Evidência (arquivo:linha) | Probabilidade |
|---|---|---|---|
| 1 | **GPU saturada empurrando a CPU para dentro da submissão.** Com `kMaxFramesInFlight = 2` (`diligent_device.cpp:112`) e `Flush()` no meio do quadro (`flushCommands`, `:780`; `readTextureAsync` termina com `ctx->Flush()`, `:1070`; FFX `:1780,1801,1879`), o D3D12 bloqueia dentro do `Flush`/`Map` quando o anel de alocadores de comando ou o heap dinâmico enche. O `Present` só espera o fence N-2 (`:827`, medido em `Present (VSync)`), então o resto da espera cai na zona de submissão. O padrão `render = tempo de GPU` com 9 draws é o que se vê quando a GPU leva ~35 ms por quadro (regime estável de ~55 ms): a CPU não tem trabalho, ela espera. **[H] forte** | Alta |
| 2 | **TLAS/BLAS reconstruídos de forma síncrona (build antigo).** O doc 62 (seção A) lista como hipótese (b) "rebuild BVH/TLAS com RT", Q-004 (`WaitForIdle` em `buildBlas/buildTlas`, `diligent_device.cpp:508,561` na época) e Q-005 (D3D12 reconstruía o TLAS todo quadro): ambos marcados FEITO em 06/12, **o dia do log** (arquivo de 06/12 19:09). Hoje `buildTlas` não tem `WaitForIdle` (grep em `diligent_device.cpp`: só `:936,980,1157`) e o TLAS só reconstrói por assinatura (`gpu_renderer.hpp:2692-2696`). Se o log foi gravado antes dessas correções, a espera de 35 ms por quadro **é** esse bloco. Conferir a data/hora do build do `ToolEditor.exe` (arquivo atual de 09/12 14:22) contra o do log | Alta para o log; já corrigida no código |
| 3 | **RT/GI/volumétrica na resolução cheia da vista.** Rodam no mesmo `render()`, e `interfaceScale 1,26`, `renderScale 1,0036`, `resMode 3` em `editor_settings.json` indicam vista grande. Sem RT dá ~6 ms (doc 74 §7); a diferença para 36 ms é GPU, vista como espera de CPU (suspeito 1) | Média |
| 4 | **Leitura de volta (`GPU readback`) na vista Scene.** Só ocorre quando o zero-copy não vale: o caminho `readbackAsync` roda em `editor_state.hpp:3123-3128`. Ele copia a textura (`CopyTexture`), grava o fence, **faz `Flush` mid-frame** (`diligent_device.cpp:1070`) e depois, em quadros seguintes, mapeia o staging e **copia/troca BGRA→RGBA pixel a pixel na CPU** (`:1030-1040`; 1080p = 8 MB, alguns ms). O quadro #2126 (`GPU readback 15,5 ms`) é esse caminho. É por vista, a cada quadro, mas só entra com `canZeroCopyView` falso (Q-003, Q-019 FEITOS em 06/12; o log pode ser anterior). Também existe a leitura **síncrona** `readTexture` com `WaitForIdle` (`:936,980`), usada em screenshots/CPU e `fallbackToCpu` | Média (quadro isolado) |
| 5 | **Upload completo de buffers no caminho de RT.** `setLightPrismBvh` envia ~30 MB por mudança (`gpu_renderer.hpp:1093-1095`, só blocos alterados desde 09/12; o doc 74 §8b mediu `Present` esperando ~10 ms por causa disso). Emissores: `uploadEmitters` por assinatura. Só aparece com RT ligado e cena que muda | Baixa/média |
| 6 | **`std::future::get/wait`** em `syncRtBvh` (`editor_state.hpp:2400`) só quando o futuro já está `ready` (sem bloqueio); `waitRtBvhAsync` (`:965`) só no destrutor/transição. **Não** é causa de submissão lenta | Baixa |
| 7 | **BVH síncrona abaixo do limiar assíncrono** (<= 8000 triângulos, `editor_state.hpp:2619-2630`): trivial nessa escala | Baixa |
| 8 | **Compilação de PSO no primeiro uso** explica #66/#1826 (`Game view render` 122 ms), **não** o regime de 36 ms | Só quadros isolados |

**Leituras por frame no Scene view:** não há leitura de oclusão, seleção por cor, histograma de auto-exposição nem leitura de sondas de GI no caminho normal. As únicas leituras de GPU para CPU no código são: `readbackAsync` da imagem da vista (`editor_state.hpp:3127`), `readBuffer` em `readGpuVisibleCount`/`readGpuVisiblePositions`/`benchSync` (`gpu_renderer.hpp:2368-2418`, só teste/bench) e o screenshot. Ou seja, o "GPU readback" recorrente é **a própria imagem da vista** quando o zero-copy está desligado ou impedido.

**O quadro #2114 (1346 ms de `work`, ~1,2 s sem zona).** Entre os suspeitos de 5.1, o que mais combina com "fora de qualquer zona medida" e acontece uma vez só é **trabalho síncrono dentro de `Update`/`Events`/`Panels`** ou do próprio fim de quadro, por exemplo `giReset()` com `join` da thread de sondas (`gi_sync.hpp:15-19`) ou a criação em lote de BLAS. Para decidir sem adivinhar: ligar `passCpuLog().perFrame` (`main.cpp:6416`) e as zonas `cpu:*` (`cpu:probe gi`, `cpu:rt bvh`, `cpu:accel`, `cpu:begin`, já existentes em `CpuPassScope`) no `spikes.log`, e acrescentar o carimbo "tempo fora das zonas" (T1).

**`UI draw` de 6 a 17 ms contra ~1 ms do bench.** Evidências: (a) o bench do doc 74 §7 mede 1,0 ms com o painel padrão, cena parada e janela limitada a 53 fps; (b) o log mostra `UI draw` estável em **5,8 ms** com saltos para **8,0 ms** a cada poucos quadros, o que é periódico, como o refresh do Profiler (Q-151: "Profiler e Settings: picos de até ~6 ms", `ui:Profiler` 0,5 ms mediana) e o cache de texto do Settings esvaziado inteiro a cada ~1431 quadros (Q-155, FEITO); (c) com a GPU saturada, a UI no mesmo dispositivo (`present()` faz o flush único, `diligent_device.cpp:808-816`) herda a espera do anel de comandos. Ranking: **1)** Profiler/Settings abertos com texto recalculado **[H]**; **2)** espera de GPU absorvida pela UI **[H]**; **3)** cache de texto vazio (frio). Medir com as zonas `ui:*` (`zones.ps1`, doc 74 §3) com e sem o Profiler aberto.

### Perguntas pontuais do coordenador, respostas curtas

- **GI "congela e pula":** sim, o resultado das sondas é trocado **de uma vez** (`setProbeGi` faz `updateBuffer` do pacote inteiro, `gpu_renderer.hpp:1043-1055`) sem histerese entre publicações; e a grade **recentra com salto** de 2 a 3 células quando a câmera passa de 1,5 célula (`gi_probes.hpp:140-148`, `ProbeGrid.cpp:396-428`), com as células novas inválidas até a thread as calcular (3.1 e 3.2).
- **Teste de face de trás no GI:** **não existe** em nenhum raio de GI (CPU `Bvh.cpp:213-214`, compute `rt_lightprism.hlsl:96`, DXR sem flag de cull, `rt_refl.hlsl:100-104`): acerto por trás conta como superfície **iluminada** (no RT, normal inventada `rt_lightprism.hlsl:216,252`; nas sondas, a normal é invertida e iluminada, `ProbeGrid.cpp:160`). Acerto por trás de triângulo de face única deveria ocluir (ou ficar preto), mas hoje ilumina.
- **Sondas dentro de paredes:** são classificadas (`ProbeGrid.cpp:255-266`: >25% de backfaces → `FindExit` ou `dead`), **mas** isso assume malha fechada e, para malha aberta/face única, **move a sonda através da superfície** (2.2 causa 2).

## 11. Implementado em 09/12/2026 (sem build nem medicao; o coordenador compila e mede)

| Item | O que mudou | Onde |
|---|---|---|
| T4/A1 cache de shader/PSO | `IRenderStateCache` do Diligent ligado em Vulkan e D3D12: `createShader`, `createGraphicsPipeline` e `createComputePipeline` passam pelo cache. Arquivo `%LOCALAPPDATA%/ToolEngine/shadercache/<api>_v<versao>_<diligent>.bin` (a chave de cada objeto ja inclui fonte, driver e GPU). Carrega ao criar o dispositivo, grava depois do `gpu.init`, depois de compilar RT e ao fechar (so se houve compilacao nova; grava em `.tmp` e renomeia). Arquivo ausente ou invalido: compila normal. `TOOL_SHADER_CACHE=0` desliga. Sem mudanca de CMake: `Diligent-GraphicsTools` ja era linkado. | `diligent_device.cpp`, `rhi.hpp` |
| A3 RT preguicoso | `setLazyRt(true)` no editor; ver Q-023. Aquecimento por `IDevice::precompileShader` (thread de fundo, so cache) e criacao final dos pipelines na thread principal. | `gpu_renderer.hpp` |
| T1 tempo fora das zonas | `untracked` no `spikes.log` (quadro - espera - Events/Update/Hierarchy/Scene/Game/UI/Present) e historico `untrackedHist` no profiler. Os escopos `cpu:*` ja saiam na linha (`topFrame(20)`). | `profiler.hpp`, `spike_log.hpp` |
| Leitura da vista Scene | O zero-copy ja existe; o log agora diz por que ele esta desligado (`Scene view: GPU readback in use, zero-copy off: <motivo>`). Corrigido: a falha da copia GPU entre vistas era permanente, agora tenta de novo apos 60 quadros. A leitura por CPU ja era em anel de 2 copias, sem espera da GPU: os ~15 ms sao o `Flush` (envio dos comandos) mais a troca BGRA->RGBA. | `editor_state.hpp` |
| T8 DRS | `drs.hpp`, `drs.on`/`drs.off`, ver Q-013. | `apps/editor` |
| A2 abertura | Em cada etapa (dispositivo, projeto, cena, cada FBX/som): carimbo `Startup: ...` no log, titulo da janela com a etapa e `SDL_PumpEvents` (Windows nao marca "nao responde"); um quadro escuro no SDL antes do dispositivo. Nao ha barra de progresso nem decodificacao em thread (A4/A5 seguem abertos). | `main.cpp`, `editor_state.hpp` |

**Limites:** o DRS sem `TOOL_GPU_TIMERS=1` usa o tempo do quadro, que com VSync fica preso em 16,6 ms (nao sobe a escala sozinho). O RT preguicoso tem 1 a 2 quadros sem RT ao ligar o efeito. O que mede o ganho: `Startup:` no log (1a e 2a execucao), `spikes.log` com `untracked`, tamanho de `shadercache/*.bin`.
