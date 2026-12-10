# 75 - Plano de desempenho da cena Bistro (Meu Jogo2), apos a rodada de 09/12

Origem: TASK-17 (doc 74), o estudo `docs/estudos/ESTUDO_DESEMPENHO_RT_GI_INICIALIZACAO.md` e a revisao INTJ (skill `intj-architecture-reviewer`) feita sobre as medidas abaixo. Maquina: RX 6500 XT **8 GB**, PCIe 4.0 x4.

## 1. O que entrou nesta rodada (4 frentes em paralelo, um build so)

| Frente | Entregue | Fila 62 |
|---|---|---|
| Console | `feature.*`, `preset.perf`, `perf.snapshot/sweep/soak`, `cull.stats`, `--console-script`, `tools/perf_roteiro.py`, chave `rt.scale` | Q-157, Q-158, Q-159 |
| RT | meia resolucao + temporal como padrao; GI 1 raio, AO 3; so a vista em foco traca; sem AO/GI por raio quando SSAO/GTAO/sondas ja fazem; acerto pelas costas de face unica = preto (Light Prism; DXR atras de `TOOL_RT_DXR_BACKFACE`) | Q-081 |
| GI por sondas | histerese por sonda (~0,4 s), rolagem de 1 celula, invalidacao local, `FindExit` removido (sonda presa = desligada), `stop()` sem join (threads juntadas so no destrutor) | Q-047 |
| Abertura/engasgos | cache em disco de shaders/PSO (`IRenderStateCache`), RT compilado so quando ligado (em segundo plano), aquecimento da Game aos 6 quadros, tempo "fora das zonas" no spikes.log, motivo do readback logado, DRS opcional, etapas da abertura com eventos bombeados | Q-023, Q-164 (parcial), Q-013 |

Correcoes do lider no build: 3 `\n` partidos em `selftest.hpp`, uma `}` comida por comentario em `main.cpp`, pilha do Light Prism devolvida a 64 (32 poderia descartar geometria numa LBVH funda), threads do GI juntadas na saida.

## 2. Medidas (cena `teste`, 1280x720, uma vista Game, `--console-script`)

| Caso | D3D12 fps / avg / p99 | Vulkan fps / avg / p99 | GPU (ms) |
|---|---|---|---|
| Base (config da cena) | 80,6 / 12,4 / 18,4 | 55,1 / 18,1 / 30,2 | 9,5-9,9: shadow 4,1, opaque 2,9, prepass 1,35, ssao 0,75 |
| RT tudo ligado, DXR, cheia, sem temporal | 64,3 / 15,5 / 22,3 | 67,0 / 14,9 / 29,6 | rt_screen 2,7-3,2 |
| RT tudo ligado, DXR, meia + temporal | 71,2 / 14,0 / 20,5 | 77,7 / 12,9 / 24,7 | rt_screen 1,2-1,4 + accum 0,2-0,4 |
| RT tudo ligado, Light Prism | 57,4 / 17,4 / 29,5 | 67,6 / 14,8 / 33,9 | rt_lightprism 0,8; **CPU work 5,5-6 ms** |
| + GI por sondas | 57,1 / 17,5 / 28,9 | 66,8 / 15,0 / 33,4 | probe_gi 0,23 |

Abertura da cena (FBX de 1,3 M triangulos): ~0,2 s ate o FBX, editor inteiro em poucos segundos. Selftest 1033/0 em D3D12 e Vulkan; ctest 111/113 (selftest so estoura o limite de tempo do ctest: leva ~200-225 s; `gpu_test_opengl` falha por GLSL da luz volumetrica que nunca existiu, anterior a esta rodada).

Limite da medida: uma vista de 720p, sem Scene + Game juntas nem 1080p. Os ~4 fps relatados vinham do editor com as duas vistas e os raios antigos; o caso das duas vistas ainda precisa de medida na janela real.

## 3. Diagnostico (causa raiz, por custo medido)

```mermaid
flowchart LR
  A[Quadro 12-17 ms] --> B[Sombra do sol CSM 4,1 ms - maior custo]
  A --> C[Opaco + prepass 4,3 ms]
  A --> D[RT 1,4-3,2 ms]
  A --> E[CPU Light Prism 6 ms: BVH achatada de 1,3 M tris]
  A --> F[p99 Vulkan 30 ms e cpu work 7,6 ms na base]
```

1. **Sombra do sol e o maior custo de GPU (4,1 ms)**, nao o RT. Corrijo o estudo: os itens de sombra (Q-011/012/016/048) importam nesta cena, porque o sol esta ligado, mesmo com as 2 luzes pontuais inativas.
2. **Light Prism custa CPU, nao GPU**: 0,8 ms de GPU mas 6 ms de CPU (reunir e enviar a BVH achatada de 1,3 M triangulos). A causa e a BVH de um nivel; a cura e P2c (BLAS por malha + TLAS), nao afinar a coleta.
3. **p99 do Vulkan na base (30 ms, CPU 7,6 ms)** sem RT: suspeita de compilacao/aquecimento no meio da janela medida ou espera no Present (Q-162). Precisa do `untracked` novo do spikes.log para nomear.
4. Opaco + prepass (4,3 ms) com 1,3 M triangulos: o Hi-Z ja funciona (cull.stats: 14 visiveis de 91 na CPU), o ganho restante e LOD e oclusao de sombra.

## 4. Plano priorizado (cruzado com a fila 62)

| # | Item | Gargalo que ataca | Ganho esperado | Criterio de aceite |
|---|---|---|---|---|
| 1 | Q-011/012/016/048: sombras do sol (cache de cascatas estaticas, culling por cascata com Hi-Z, cascata distante a cada N quadros) | shadow 4,1 ms | -2 a -3 ms GPU | `perf.sweep`: shadow <= 1,5 ms com imagem igual em cena parada (diff selftest) |
| 2 | Q-162 + medir p99 do Vulkan com `untracked` | p99 30 ms | p99 <= 20 ms | `perf.soak 120` sem quadros > 25 ms apos o aquecimento |
| 3 | **IMPLEMENTADO E TESTADO, NAO MEDIDO NO BISTRO (2026-12-09)**: P2c, BVH em dois niveis no Light Prism (BLAS por malha, TLAS por instancia, refit so do TLAS); detalhes no doc 74 secao 9. Falta rodar o selftest (Q-008c) e medir Bistro/100 mil instancias com `TOOL_RT_PROF=1`; comparar com `TOOL_RT_FLAT=1` | CPU 6 ms do Light Prism | CPU < 1,5 ms; upload por quadro so do TLAS | bench 100 mil instancias e Bistro: cpu work <= 2 ms com RT Light Prism ligado |
| 4 | Q-017/062/049: Hi-Z para sombra e prepass, oclusao estatica, medir oclusao | opaco/prepass 4,3 ms e sombra | -1 ms | `cull.stats` atras de parede: instancias visiveis caem > 80 % |
| 5 | Q-027: orcamento de upload + decodificacao de textura em thread | engasgos de primeira visita (1,4 GB DDS) | sem picos > 50 ms ao andar | `perf.soak` com camera orbitando: 0 picos > 50 ms |
| 6 | Q-169/178: sondas em espaco de tela ou em cascata na GPU | GI por sondas na CPU (thread) e alcance de 16x8x16 | GI sem limite de grade, CPU livre | soak com sondas ligadas: sem saltos visiveis (diff entre quadros < limiar) |
| 7 | Volumetric em GLSL (corrige `gpu_test_opengl`) | teste vermelho no OpenGL | ctest 113/113 | `gpu_test_opengl` verde |
| 8 | Q-182: malhas estaticas no caminho GPU-driven do test crowd (materiais por indice, cull/LOD/sombra na GPU, MultiDrawIndirect) | CPU por objeto (fila de desenho, troca de material) e draw calls | draw calls de milhares para dezenas; cpu ms do render perto de 0 | Bistro com `cull.stats`/`perf.snapshot` antes/depois; testar depois do P2c |

Ordem: 1 e 2 primeiro (maior custo medido e cauda), 3 em seguida (maior custo de CPU e pre-requisito do RT com muitas instancias), 4-6 depois, 7 quando tocar em shaders.

## 5. Pendencias e riscos desta rodada

- DXR: a regra de face de tras esta desligada por padrao (`TOOL_RT_DXR_BACKFACE=1|2`): a convencao de frente do DXR nao foi confirmada. A cena do usuario usa `rtBackend` DXR, entao o vazamento por raio ainda vale ali ate escolher o valor.
- O teste de face de tras passa por margem pequena (soma da imagem difere ~0,1 %): fortalecer com uma cena onde o raio so tenha a parede.
- Malha espelhada (determinante negativo) inverte a ordem dos vertices: acerto conta como costas.
- Vista sem foco nao reaproveita o ultimo RT (cai para SSR).
- DRS com VSync sem `TOOL_GPU_TIMERS=1` nao volta a subir.
- Duas vistas em 1080p na janela real: medir com `perf.snapshot` pelo Console do editor.
- P2c (dois niveis) escrito sem compilar nem rodar: o primeiro build pode ter erros de compilacao; o shader (`rt_lightprism.hlsl`, agora com TLAS/BLAS e 2 buffers novos) precisa compilar em D3D12 e Vulkan, e o custo de GPU do traversal de dois niveis na RX 6500 XT nao foi medido. O teto de 300 mil triangulos (TOOL-W158) deixa de existir no caminho GPU; o novo teto e de 6 M triangulos de BLAS (TOOL-W159).

## 6. Metas do proximo ciclo

| Meta | Agora | Alvo |
|---|---|---|
| Bistro base, 720p, D3D12 | 80 fps | 110 fps (sombra) |
| p99 Vulkan base | 30 ms | 20 ms |
| RT tudo ligado, meia + temporal | 71-78 fps | 90 fps |
| CPU work com Light Prism | 6 ms | 2 ms |

## 7. Sombras do sol (2026-12-09, depois do plano)

**Causa raiz achada:** `Editor::cameraFor` (editor_hier.hpp) lia o `Transform` da camera do Game pelo `get` MUTAVEL. Isso subia a versao do `Transform` a cada quadro e derrubava todo cache por versao: o mapa de sombra do sol era refeito sempre (4,1 ms) e a Light Prism recoletava a BVH de 1,3 M triangulos (6 ms de CPU). Correcao: leitura const (uma linha) e um selftest que falha se a versao subir.

Depois, cache por cascata (Q-012) e descarte de casters menores que um texel (Q-048): cada cascata so e redesenhada se a matriz dela mudou, se os casters mudaram ou se o alvo mudou; cadencia 1/2/4 para as cascatas 0/1/2+ quando os casters nao mudaram e a vista e a mesma (Scene e Game dividem os alvos, entao alternando vistas nao adia). Cascata adiada envia ao shader a matriz com que foi desenhada. Contadores: `csmCascadesRendered/Reused/Deferred`.

| Cena Bistro, 720p | Antes D3D12 / Vulkan | Depois D3D12 / Vulkan |
|---|---|---|
| Base | 80 / 55 fps | 120 / 122 fps |
| RT tudo ligado, DXR meia + temporal | 71 / 78 | 104 / 108 |
| Light Prism (CPU work) | 57 / 68 fps (6 ms) | 108 / 116 fps (1 ms) |
| `perf.soak 20` | - | D3D12 0 quadros > 16,7 ms; Vulkan 103 quadros entre 16,7 e 21 ms, 0 > 25 ms |

Selftest 1041/0 em D3D12 e Vulkan. Nao verificado: o `perf.soak` gira a camera do editor, e o bench desenha a vista Game (camera parada), entao a cadencia com a camera do jogo andando so foi coberta pelo selftest. Vulkan usa ~2,7 GB de RAM contra ~1,4 GB do D3D12: a investigar.

## 8. Rodada 2026-12-09 (noite): P2c testado, fisica, abertura

- P2c compilou e passa o selftest (Q-008c) em D3D12 e Vulkan. O teste achou um defeito: depois de qualquer movimento, `rtSignature` deixava de conferir a revisao das malhas (`meshesValid` zerado), e malha editada nunca chegava ao RT. Corrigido (confere a lista sempre que existe). Pendente Q-184: a edicao refaz 5 BLAS e 2 coletas, nao 1.
- Q-008b/Q-008c eram pulados calados desde o RT preguicoso (`rtLightPrismReady()` falso antes do 1o quadro com RT); agora chamam `ensureRtPipelines(true)`.
- Fisica: `keepRealTime` (Newtoon) estica o passo ate 3x quando o orcamento de 4 ms nao cabe; milhares de corpos deixam de rodar em camera lenta (Q-183).
- Console: `perf.snapshot`/`perf.bench`/`profiler.stats` com BLAS/TLAS, cache de cascatas e fisica; `rt.flat on|off`.
- Volumetrica com RT: teste com parede e fresta, sol por raio ativo, feixe igual ao sem RT (101,7). O defeito relatado nao reproduz na cena sintetica; falta testar na cena do usuario com camera interna.
- Proximo: medir P2c no Bistro (`perf.snapshot` com `rtFlat` on/off) e depois Q-182.

## 9. P2c medido no Bistro (2026-12-10)

Cena `teste` da copia `mj2_rt` (a `Main` nao tem o Bistro), 720p, vista Game, `settings.set rtBackend 1` (Light Prism), 1415 instancias, `perf.snapshot 300` + `perf.bench 300` parado e orbitando.

| Bistro, Light Prism | D3D12 fps / cpu work / rt_lightprism GPU | Vulkan fps / cpu work / rt_lightprism GPU |
|---|---|---|
| Dois niveis (padrao) | 115-117 / 0,95 ms / 0,44 ms | 114-119 / 1,0-1,4 ms / 0,46 ms |
| Plana (`rt.flat on`) | 112-118 / 0,95 ms / 0,31 ms | 120 / 1,1 ms / 0,37 ms |

- Cena parada e camera orbitando: nenhuma BLAS/TLAS refeita nos dois modos, entao a CPU e igual (~1 ms; antes da correcao da sec. 7 eram 6 ms). O ganho do P2c e com objetos andando (refit so do TLAS), coberto pelo selftest Q-008c e nao por este bench.
- GPU: a travessia em dois niveis custa +0,13 ms; a plana mostra 300000 tris (teto da BVH plana), entao cobre menos geometria. Diferenca dentro do ruido em fps.
- O quadro e de GPU: opaque 2,8-3,1 ms, prepass 1,34, ssao 0,8-1,0; draw calls 238, cpu work ~1 ms. Q-182 (GPU-driven) ataca CPU e draw calls, que ja estao baixos aqui: ganho esperado pequeno no Bistro. O caminho para mais fps e reduzir o custo de pixel (opaque/prepass/ssao).
- Vulkan usa ~3,4 GB de RAM contra ~1,75 GB do D3D12 (ja anotado); p99 do Vulkan 19-20 ms contra 13-15 no D3D12 (Q-162).

## 10. Custo de pixel do Bistro (2026-12-10)

Isolando no D3D12 (Light Prism): AO, volumetrica, bloom e sombra por raio desligados levam a GPU de 5,8 para 3,0 ms; o prepasso (1,34 ms) so existe para AO/RT e some junto; o opaque (2,76 ms) e o nucleo.

- Q-186: o opaco limpava o depth que o prepasso acabara de gravar. Agora reaproveita (`rhi::kDepthLoad`, `precise`/`invariant` na posicao). Ganho medido pequeno: opaque 2,76 -> 2,52-2,62 ms. Conclusao: o overdraw nao era o custo; prepasso (PS trivial, 1,34 ms) e opaque sao dominados pela geometria (~1,3 M triangulos desenhados duas vezes) e pelo sombreamento.
- Q-187: `rt.gi` com a BVH de dois niveis travava a GPU (leitura de `BvhTriMat[tri]` fora do buffer de 1 entrada). Corrigido; GI no Bistro custa 2,6 ms (D3D12) / 2,8 ms (Vulkan), 90 fps com GI ligado.
- Depois: 114-116 fps sem GI, 90 fps com GI, nos dois backends. Selftest 1075/0, ctest 113/114 (so `gpu_test_opengl`, Q-185).
- Proximo passo de maior alavanca: reduzir geometria por quadro (LOD/culling por cluster nas malhas grandes do Bistro) e tirar o segundo desenho da geometria (normais do AO gravadas pelo proprio opaco ou AO aplicado depois do opaco). O quadro medio (8,7 ms) e maior que GPU + CPU (~6,8 ms): falta achar onde vai o resto (Present/espera).

- Continua no doc 76 (grafo de passes, GI por sondas, protocolo 1080p/720p, regras dos subagentes). Q-182 rebaixado: CPU do Bistro ja ~1 ms.
