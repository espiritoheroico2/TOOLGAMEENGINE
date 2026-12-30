# 03 — Renderizador: passes próprios, render graph, cache de geometria e shaders

> Reestruturado em 23/12/2026, só por leitura do código (commit-base `a0d1326` mais mudanças sem commit). Nada foi compilado, testado ou visto na tela. Texto anterior: [versão antiga](../finalizados/planos_antes_2026-12-23/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md). Ordem entre planos: [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). Formato: [modelo](MODELO_DE_PLANO.md).

# Capa

## 1. Objetivo

Mexer em um passe de desenho sem recompilar nem arriscar os outros. O quadro inteiro declara o que lê e o que escreve, e roda só o que alguém usa. Os shaders compilam sem avisos conhecidos.

## 2. É necessário?

| Prova no código de hoje | Se nada for feito |
|---|---|
| `gpu_renderer.hpp` tem 5.021 linhas; a [lei 13](../140_LEIS_DE_ENGENHARIA.md) limita a 1.200 | Toda mudança de desenho volta ao mesmo arquivo |
| Sombras, prepasso, espelho, opacos, ray tracing e sunvis ficam dentro de `end()` e vizinhos | Não há teste por passe |
| `end()` decide o prepasso com uma condição de dez termos escrita à mão | Um consumidor novo esquecido lê imagem velha |
| `upload()` guarda a malha pela chave `const Mesh*` | Malha nova no mesmo endereço pode reaproveitar dado velho (não reproduzido) |
| O [plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) registra que faltam os avisos X3571, X3577, X4000 e X4714 | Ruído de compilação esconde aviso novo |

## 3. Estado real

| Item | Situação | Onde |
|---|---|---|
| Alvos sob demanda | Feito | `lazy_target.hpp`; `acquireEffectTargets` |
| Plano dos passes de tela | Feito | `screen_plan.hpp`, `planScreenPasses` |
| Núcleo do grafo | Feito | `render_graph.hpp`, `RenderGraph::compile` |
| Emissão, SSS, tela, partículas, volumétrico, bloom, upscale, FXAA e pós declarados | Feito | `engine/render/src/frame_graph.cpp`, `planFrame` |
| Bloom, emissão, partículas, volumétrico, FXAA, pós, AO, SSS e SSR em arquivo próprio | Feito | `engine/render/src/*_pass.cpp` |
| Bloom lendo e escrevendo a mesma imagem quando o SSR falha | Feito | `bloom_pass.cpp`, escolha de `out` contra `img.source` |
| Ray tracing de tela | **Em parte:** declarado ao grafo como passe genérico; o corpo segue no renderizador (`dispatchRtPass`, `recordRtAccum`) | `gpu_renderer.hpp` |
| DDGI | **Em parte:** `ddgi_pass.*` existe; não é declarado ao grafo (`runDdgi2` roda antes) | `gpu_renderer.hpp` |
| Sunvis, prepasso, movimento, sombras, espelho, céu, opacos, transparentes | Não saíram | `gpu_renderer.hpp` |
| Sombra do sol: cascatas ou raios | Feito | `sun_shadow_plan.hpp`, `planSunShadow` |
| Reúso de face de sombra pontual | Feito | `pointFaceCache_`, `pointShadowFaceSignature` |
| Sombra do Entity Manager na GPU | Feito (lista na CPU só como reserva) | `emShadowReady_`; `editor_state.hpp` |
| Cache de geometria com id e geração | Não existe | `GpuMesh& upload(const Mesh&)` |
| Fonte única de shaders | Feito | teste `Shaders.Mirror` |
| OpenGL (textura preta) | Feito | [CHANGELOG](../referencia/CHANGELOG.md) |
| Seletor de caminho (Forward, Forward+, Deferred, Prism+) | Feito | `lighting.hpp`, `RenderPath` |
| Compensação de múltiplo espalhamento e oclusão especular | Feito | `assets/shaders/hlsl/pbr.hlsl` (`IblSpecularOcclusion`) |
| Formatos BC no RHI e resolução dinâmica | Feito | `rhi.hpp`, `Format`; `apps/editor/drs.hpp` |
| Cor da cena em HDR, TAA | Não existe: `colorFmt_ = RGBA8_SRGB`, tonemap dentro de `pbr.hlsl` | ver "A medir" |
| `pbr_object` | Morto no editor, ainda gerado para GLSL | `tools/shaders/build_glsl.py`, lista `JOBS` |

## 4. Fora do escopo

- Todo o GI: [plano 08](08_PLANO_GI_LIGHTPRISM_V2.md).
- Editor: [plano 01](01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md). ECS e física: [plano 04](04_PLANO_ECS_FISICA_E_ESCALA.md).
- Geração de quadros, path tracing completo e animação avançada: proibidos por enquanto (lei 5).

## 5. Depende de

- Olhar na tela o build de 23/12. O CHANGELOG diz que ele não foi olhado.
- Commit do usuário ao fim de cada etapa.
- `TextureDesc` não tem Texture3D nem Texture2DArray (Diligent v2.5.6 aqui). Nenhuma etapa abaixo depende disso.
- `DILIGENT_NO_ARCHIVER` fica como está. NTBC desativado.

## 6. Etapas

| Ordem | Etapa | Situação | Tamanho | Libera |
|---|---|---|---|---|
| 1 | Imagens de referência que faltam | Não começou | M | Prova de "imagem igual" nas etapas 3 a 7 |
| 2 | Cache de geometria com id e geração | Não começou | M | Etapas 5 e 6 sem ponteiro como chave |
| 3 | Ray tracing de tela e sunvis em passe próprio; DDGI no grafo (passo 6) | Em parte | M | Etapa 7 |
| 4 | Sombras em passe próprio | Não começou | G | Etapa 6 |
| 5 | Espelho em passe próprio | Não começou | P | Etapa 6 |
| 6 | Geometria: prepasso, movimento, céu, opacos, transparentes (passo 7) | Não começou | G | Etapa 7 |
| 7 | Corte automático no quadro inteiro (passo 8) | Depende de 3 a 6 | M | Medir o passo 9 |
| 8 | Avisos de shader | Não começou | P | Compilação limpa |
| 9 | Remover `pbr_object` | Não começou | P | Menos artefatos e uma exceção a menos |
| 10 | Sombra de luz pontual por ray tracing, de verdade | Existe uma aproximação, que não serve | M | Luzes internas sem mapas de 6 faces |

As etapas 8 e 9 não dependem das outras. O passo 9 do grafo (reaproveitar memória) está em "A medir".

Números de "antes" (Bistro, RX 6500 XT; resolução não registrada nos documentos): Vulkan 4,47 a 4,54 ms e D3D12 4,02 a 4,05 ms por quadro ([plano 15](../finalizados/15_PLANO_PASSES_DO_RENDERIZADOR.md), 300 quadros); Vulkan sol por ray tracing 4,65 ms ([CHANGELOG](../referencia/CHANGELOG.md)). Cada etapa mede de novo antes de começar, a 1080p, e anota a resolução.

## 7. Decisões do usuário

| Decisão | Recomendação | Consequência |
|---|---|---|
| Névoa froxel como padrão | Não decidir agora. Medir depois do renderizador dividido | Exige textura 3D no RHI ou outro formato de grade; o volumétrico atual continua |
| XeSS | Não agora | Biblioteca e licença novas; hoje não há nenhum código de XeSS |
| Geração de quadros | Não fazer (lei 5) | Fica fora do plano |
| ReSTIR (`rt_restir.hlsl`) e atlas de sombras da Light Prism: ligar ou remover | Ligar só depois desta divisão, um por vez, com medição (regra do plano 14) | Hoje só os testes os chamam |
| FSR 4 em D3D12 | Manter só Vulkan até alguém precisar | Há `initDx12` em `fidelityfx.hpp`; se o caminho está completo não foi verificado |

# Etapas

## Etapa 1 — Imagens de referência que faltam (M)

| Campo | Conteúdo |
|---|---|
| Objetivo | Cada passe que vai mudar de arquivo tem uma imagem de referência tirada antes. |
| Por que agora | `pass_snapshot_test` não cobre ray tracing, movimento, espelho, céu, modo diferido, recarga de shader nem mudança de tamanho (plano 15, "Falta"). Sombra de cascata e pontual: conferir se há cena; se não, entra. |
| Arquivos | Muda `apps/gpu_test/pass_snapshot_test.cpp`. Consome o renderizador pela interface pública. Se passar de 1.200 linhas, as cenas novas vão para `apps/gpu_test/pass_snapshot_scenes.hpp`. |
| Passos | 1. Listar as cenas que o teste já gera.<br>2. Uma cena por item: cascata, sombra pontual, espelho, céu, diferido, sunvis, reflexo por raio, movimento (textura lida de volta).<br>3. Uma cena que muda o tamanho e volta.<br>4. Onde a API não suporta, o teste imprime "não suportado" com o nome.<br>5. Gravar a referência nas três APIs, fora do Git. |
| Testes | `pass_snapshot_test`, cenas `shadow_csm`, `shadow_point`, `mirror`, `sky`, `deferred`, `sunvis`, `rt_refl`, `motion`, `resize`. Hoje não existem. Cada uma é comparada com "efeito desligado": se as duas saírem iguais, a cena não prova nada e reprova. |
| Medição | Não se aplica: não muda o motor. |
| Aceite | Duas rodadas seguidas dão diferença 0 (cena instável é registrada com a tolerância medida); as imagens foram abertas e olhadas. |
| Riscos | Ray tracing com ruído entre rodadas. Percebe-se na segunda rodada. |
| Como reverter | Commit único, só de teste. |
| Leis | 47, 48, 56 |

## Etapa 2 — Cache de geometria com id e geração (M)

| Campo | Conteúdo |
|---|---|
| Objetivo | Cada malha tem identidade própria; a GPU nunca confunde duas malhas pelo endereço. |
| Por que agora | `upload()` usa `meshes_[&m]` e reaproveita se ponteiro de posições, tamanhos e `revision` baterem. `Mesh` não tem identidade. `forget()` cobre só quem lembra de chamar. É o item 2 do bloco F do plano 14. |
| Arquivos | Produz: `Mesh` (`soft_renderer.hpp`), com `id` novo na criação e na cópia; `revision` segue como geração. Consome: `upload`, `updateInPlace`, `forget`, `setPersistentScene`, `apps/editor/project.hpp`, `gi_sync.cpp`. Novo: `geometry_cache.hpp` e `src/geometry_cache.cpp` (dono de buffers, BLAS e expiração). |
| Passos | 1. Escrever o teste que falha.<br>2. `MeshId`: número único; copiar ou atribuir gera outro; mover leva o número.<br>3. Extrair `GpuMesh`, `upload`, `freeMesh`, `ensureBlas` e a expiração para o cache.<br>4. Chave do mapa passa a ser o `id`.<br>5. `git grep "const Mesh\*"`: trocar onde for chave de cache; ponteiro só de uso dentro do quadro pode ficar. |
| Testes | `geometry_cache_does_not_reuse_a_new_mesh_at_the_same_address` (troca o conteúdo no mesmo objeto, sem subir `revision`; hoje reaproveita). `geometry_cache_copy_gets_its_own_buffers`. `geometry_cache_frees_after_unused_frames`. Novos em `tests/test_geometry_cache.cpp`, com o dispositivo de `tests/recording_device.hpp`. |
| Medição | Bistro, D3D12 e Vulkan: ms por quadro (antes: capa) e `cachedMeshes()`. Meta: dentro do ruído, mesma contagem. |
| Aceite | Testes verdes; `pass_snapshot_test` sem diferença; na tela, editar uma malha, salvar, desfazer e trocar de cena mostra a malha certa. |
| Riscos | Cópia escondida de `Mesh` passa a subir de novo. Percebe-se por `cachedMeshes()` crescendo. |
| Como reverter | Commit único. |
| Leis | 13, 47, 74 |

## Etapa 3 — Ray tracing de tela e sunvis em passe próprio; DDGI no grafo (M)

| Campo | Conteúdo |
|---|---|
| Objetivo | Fecha o passo 6: todo passe de tela tem arquivo próprio e está no grafo. |
| Por que agora | O grafo já vê o ray tracing, mas não o DDGI nem o sunvis; `runDdgi2` e `dispatchSunVis` rodam dentro do bloco do prepasso, fora do plano. |
| Arquivos | Novos: `rt_screen_pass.hpp/.cpp` (`dispatchRtPass`, `recordRtAccum`, pipelines `rt_lightprism`, `rt_refl`, `rt_accum`, `rt_refl_comp`) e `sunvis_pass.hpp/.cpp`. TLAS, BVH e luzes continuam com o renderizador e entram por uma estrutura `Scene`, como em `DdgiPass`. Muda `frame_graph.hpp/.cpp`: entradas `FramePass::SunVis` e `FramePass::ProbeGi`. Consome: `screen_plan.hpp`. |
| Passos | 1. Teste do grafo que falha.<br>2. Extrair o sunvis; comparar imagens.<br>3. Extrair o ray tracing de tela; comparar.<br>4. `DdgiPass::declare(g, ...)` e o mesmo para sunvis, lendo GBuf e profundidade.<br>5. O renderizador passa a executar esses dois pelo resultado de `planFrame`. |
| Testes | `frame_graph_declares_probe_gi_and_sunvis` (hoje `FramePass` não os tem). `frame_graph_drops_sunvis_without_reader`. `rt_screen_pass_records_no_rhi_errors`. |
| Medição | Bistro, Vulkan: 4,65 ms com sol por raio; D3D12: medir antes. Meta: dentro do ruído, por zona (`sunvis`, `rt_lightprism`, `probe_gi`). |
| Aceite | `gpu_renderer.hpp` menor; imagens da etapa 1 iguais (até 1/255); na tela, sol por raio, reflexo por raio e GI ligados juntos, sem erro de RHI. |
| Riscos | Limite de 8 buffers dinâmicos no Vulkan (`RtLightPrismCS` já está em 8). `check_bindings.py` acusa. Ordem de barreiras: rodar com validação. |
| Como reverter | Um commit por passe. |
| Leis | 13, 46, 47, 74 |

## Etapa 4 — Sombras em passe próprio (G)

| Campo | Conteúdo |
|---|---|
| Objetivo | Cascatas e sombras pontuais fora do renderizador, declaradas ao grafo. |
| Por que agora | Item 5 do bloco F do plano 14. É o maior trecho de `end()` ("1) sombras CSM" e "1b) sombras Point/Spot"). |
| Arquivos | Novos: `shadow_pass.hpp/.cpp` (alvos, pipelines, filas, cache de face, `cascadeRender_`). Produz mapas `shColor_` e `pointStrip_`. Consome: opacos (`pbr.hlsl`), `volumetric_pass`, espelho, `sun_shadow_plan.hpp`. Muda `frame_graph.*`. |
| Passos | 1. Mapear quem lê cada mapa e cada constante (`csmCb_`, `pointCb_`).<br>2. Mover alvos e pipelines.<br>3. Mover a montagem das filas; a lista de objetos entra por parâmetro.<br>4. Mover a gravação, incluindo o caminho do Entity Manager.<br>5. Declarar ao grafo; `planSunShadow` continua decidindo se há cascata. |
| Testes | `shadow_pass_reuses_unchanged_point_faces`. `shadow_pass_skips_cascades_when_plan_says_so`. `frame_graph_keeps_cascades_for_sun_beams`. Novos; hoje essa lógica só roda dentro do renderizador, sem teste próprio. |
| Medição | Bistro, câmera parada e em movimento, D3D12 e Vulkan: zona `shadow` e ms por quadro. Antes em movimento: **não medido**; medir no passo 1. Meta: dentro do ruído. |
| Aceite | Imagens `shadow_csm` e `shadow_point` iguais; contadores de faces reaproveitadas iguais; na tela, luz pontual parada e andando, e sol girando. |
| Riscos | Sombra velha por cache invalidado errado: aparece ao mover luz ou objeto. |
| Como reverter | Um commit. |
| Leis | 13, 46, 74 |

## Etapa 5 — Espelho em passe próprio (P)

| Campo | Conteúdo |
|---|---|
| Objetivo | `drawMirror`, alvos e composição do espelho fora do renderizador. |
| Por que agora | Item 5 do bloco F ("reflexos"). O espelho decide se há cascata (`planSunShadow`, campo `mirrors`), então precisa de dono claro. |
| Arquivos | Novos: `mirror_pass.hpp/.cpp` (`ensureMirrorTargets`, `renderMirrorComposite`, `mirrors_`). Consome: a geometria do quadro e os mapas da etapa 4. `planar_mirror.hpp` continua com a matemática. |
| Passos | 1. Separar o que desenha a cena refletida (usa a geometria) do que compõe.<br>2. Mover composição e alvos.<br>3. Passar a lista de desenho por parâmetro.<br>4. Declarar ao grafo. |
| Testes | `mirror_pass_releases_its_targets`. `frame_graph_drops_mirror_when_strength_is_zero`. |
| Medição | Cena com um espelho, D3D12 e Vulkan: ms por quadro antes e depois. Sem número registrado. |
| Aceite | Imagem `mirror` igual; na tela, espelho com sombra do sol ligada por raio. |
| Riscos | Índice do objeto do espelho (`drawIndex`) muda na ordenação dos desenhos. Percebe-se pelo reflexo no objeto errado. |
| Como reverter | Um commit. |
| Leis | 13, 46 |

## Etapa 6 — Geometria: prepasso, movimento, céu, opacos, transparentes (G)

| Campo | Conteúdo |
|---|---|
| Objetivo | Fecha o passo 7 e o item 6 do bloco F. O renderizador vira orquestrador. |
| Por que agora | Depois das etapas 3 a 5, é o que resta dentro de `end()`. |
| Arquivos | Novos: `prepass_pass.hpp/.cpp`, `motion_pass.hpp/.cpp`, `sky_pass.hpp/.cpp`, `scene_pass.hpp/.cpp` (opacos, diferido e transparentes). Consome: cache da etapa 2, mapas da etapa 4, `giTex_`, AO e sunvis. Entity Manager, oclusão Hi-Z e culling por GPU acompanham quem os usa. |
| Passos | 1. Escrever a tabela lê/escreve de cada um no topo do cabeçalho.<br>2. Extrair um por vez: céu, movimento, prepasso, transparentes, opacos.<br>3. Depois de cada um, comparar imagens e declarar ao grafo.<br>4. Filas e lotes continuam no renderizador e entram por parâmetro. |
| Testes | `prepass_pass_writes_gbuf_and_depth`. `scene_pass_forward_and_deferred_declare_the_same_outputs`. Os `frame_graph_*` passam a partir só do que chega pronto de fora (hoje importam `kGBuf`, `kDepth` e `kColor`). |
| Medição | Bistro, D3D12 e Vulkan: antes na capa. Meta: dentro do ruído, mesmos draws em `renderStats()`. |
| Aceite | `gpu_renderer.hpp` abaixo de 1.200 linhas ou com a sobra explicada no [CONFORMIDADE](../referencia/CONFORMIDADE_LEIS.md) e baseline gravado; `pass_snapshot_test` igual; na tela, cena de referência nos quatro caminhos (`RenderPath`). |
| Riscos | Estado de barreira entre listas de comandos. Rodar com validação no Vulkan. |
| Como reverter | Um commit por passe. |
| Leis | 13, 46, 74 |

## Etapa 7 — Corte automático no quadro inteiro (M)

| Campo | Conteúdo |
|---|---|
| Objetivo | Passo 8: o grafo decide o que roda; a condição manual do prepasso some. |
| Por que agora | A condição de dez termos em `end()` repete o que o grafo sabe calcular. |
| Arquivos | `render_graph.hpp`, `frame_graph.hpp/.cpp`, `gpu_renderer.hpp`. |
| Passos | 1. Contar passes e imagens com tudo ligado. O limite é 32 e 32 (`kMaxPasses`, `kMaxImages`); o bloom sozinho já usa seis passes.<br>2. Aumentar o limite só se faltar.<br>3. Declarar o quadro na ordem de execução.<br>4. Trocar cada `if` manual por `runs(...)`.<br>5. Somar os bytes dos alvos por tempo de vida (`plan.first` e `plan.last`): é a medição que decide o passo 9. |
| Testes | `frame_graph_drops_prepass_without_reader` (hoje não há prepasso no grafo). `frame_graph_is_valid_for_every_combination_of_effects`, já existente, estendido aos passes novos. |
| Medição | Cena vazia e Bistro, efeitos todos desligados e todos ligados: passes executados, ms e MB de alvos. Meta: nenhum passe a mais que hoje. |
| Aceite | Imagens iguais; nenhum `TOOL-E149`; na tela, ligar e desligar cada efeito em Settings. |
| Riscos | Passe cortado por falta de declaração de leitura: imagem preta ou parada. Os testes por combinação pegam. |
| Como reverter | Um commit; o caminho "todos os passes ligados rodam" já existe quando o plano é inválido. |
| Leis | 46, 47, 74 |

## Etapa 8 — Avisos de shader X3571, X3577, X4000, X4714 (P)

| Campo | Conteúdo |
|---|---|
| Objetivo | Compilação sem esses quatro avisos. |
| Por que agora | Registrados como pendentes no plano 12, etapa 3. A lista atual **não foi verificada**: o passo 1 a refaz. |
| Arquivos | Candidatos: `rt_lightprism.hlsl` (X4714), `rt_restir.hlsl` (X3577, usa `isfinite`), `Common/Ibl.hlsli` (X3571, `pow`), `Common/Shadow.hlsli` e `engine_point_shadow.hlsli` (X4000). O que é da biblioteca muda em `third_party/LightPrism/shaders` e é copiado para `assets/shaders/lightprism`. |
| Passos | 1. Compilar cada entrada com `fxc` e guardar a saída fora do repositório.<br>2. X3571: base do `pow` com `max(x, 0)`. [`pow` com base negativa devolve NaN](https://learn.microsoft.com/windows/win32/direct3dhlsl/dx-graphics-hlsl-pow).<br>3. X4000: valor inicial antes dos desvios.<br>4. X3577: teste de finito por bits; **não verificado** se o FXC preserva esse teste.<br>5. X4714: reduzir a pilha ou o grupo; só se o passo 1 confirmar (a pilha já caiu para 48). |
| Testes | `Shaders.Warnings`, novo no `ctest`: compila a lista e reprova se um dos quatro códigos aparecer. Falha antes pelo aviso listado. Sem `fxc` na máquina, diz que não rodou. |
| Medição | Zonas `rt_lightprism` e `shadow`, Bistro, antes e depois. Meta: dentro do ruído. |
| Aceite | Teste verde; `Shaders.Mirror` e `Shaders.Bindings` verdes; imagens iguais (até 1/255); na tela, IBL e sombras sem mudança. |
| Riscos | Mudar a pilha do X4714 pode furar a travessia em cena funda. Percebe-se por buracos no reflexo. |
| Como reverter | Um commit por aviso. |
| Leis | 47, 56, 74 |

## Etapa 9 — Remover `pbr_object` (P)

| Campo | Conteúdo |
|---|---|
| Objetivo | Nenhum shader gerado que ninguém usa. |
| Por que agora | O renderizador diz que não o compila mais (comentário na inicialização de `gpu_renderer.hpp`), mas `build_glsl.py` gera três GLSL dele. |
| Arquivos | `tools/shaders/build_glsl.py` (`JOBS`), `tools/shaders/check_bindings.py`, `assets/shaders/hlsl/pbr_object.hlsl`, `assets/shaders/glsl/pbr_object.*`, comentário em `diligent_device.cpp`. |
| Passos | 1. `git grep pbr_object` e confirmar que nenhum código carrega o arquivo.<br>2. Tirar das duas ferramentas.<br>3. Pedir confirmação e mover os arquivos para `C:\Notused`, no mesmo caminho.<br>4. Recontar o pior caso de buffers dinâmicos e corrigir o comentário. |
| Testes | `check_bindings.py` passa a reprovar GLSL sem origem em `JOBS`. Falha antes: tirando só a linha de `JOBS`, os três arquivos ficam órfãos e nada acusa. |
| Medição | Não se aplica: nada em execução muda. |
| Aceite | `ctest` verde nas três APIs; o editor abre em OpenGL com material texturizado. |
| Riscos | Algum teste carregar o arquivo por nome montado em tempo de execução. O `ctest` acusa. |
| Como reverter | Devolver de `C:\Notused` e reverter o commit. |
| Leis | 39, 56 |

## Etapa 10 — Sombra de luz pontual por ray tracing (M)

| Campo | Conteúdo |
|---|---|
| Objetivo | Cada luz pontual ou spot pode ter sombra por raio, mesmo com o sol e o resto pelo Light Prism ou por mapas. |
| Por que agora | Pedido do João em 24/12. **Já existe** "Ray-traced local shadows (Point/Spot)" (`rtLocalShadows`), mas ela não calcula a sombra da luz: subtrai da imagem pronta um valor estimado (`rt_lightprism.hlsl`, bloco 4). |
| Defeitos lidos no código | 1. Subtrai no máximo 75% da luz e ignora a cor do material: a sombra fica clara ou escura demais. 2. Os mapas de sombra continuam ligados: onde os dois agem, escurece duas vezes. 3. Ignora a opção "projeta sombra" de cada luz. 4. Um raio por luz: borda dura. 5. Pega as 32 primeiras luzes, não as mais importantes. **Nada disso foi visto na tela ainda.** |
| Desenho | Como no sol: um passe calcula só a **visibilidade** de cada luz por pixel, e o shader de iluminação multiplica a luz por ela. Sem subtração. |
| Opção por luz | No Inspector: Sombra = nenhuma, mapa, ray tracing ou automática. Automática usa raio quando o ray tracing está ligado. |
| Arquivos | Novo: `local_shadow_pass.hpp/.cpp` e shader próprio (`gpu_renderer.hpp` não cresce). Muda: `LightComp`, `lighting.hpp`, `rt_lightprism.hlsl` (sai o bloco 4), Settings. |
| Passos | 1. Captura do defeito numa sala de teste. 2. Passe de visibilidade para até 4 luzes por pixel, escolhidas pela força. 3. A iluminação usa a visibilidade. 4. Luz por raio deixa de desenhar as 6 faces. 5. O tamanho da luz define a borda suave, com o filtro temporal que já existe. |
| Testes | `gpu_test`: ponto na sombra recebe zero daquela luz e tudo das outras, comparado ao `SoftRenderer`; luz sem "projeta sombra" não faz sombra. Os dois devem falhar hoje. |
| Medição | Bistro com 1, 2 e 4 luzes no bar: mapas de 256 e 1.024 contra raio, em resolução cheia e meia, Vulkan e D3D12. Meta proposta: até 2 ms com 2 luzes na RX 6500 XT. |
| Aceite | ☐ Sol por mapa e lâmpada por raio na mesma cena. ☐ Luz e objeto em movimento sem rastro. ☐ OpenGL cai no mapa, com aviso. |
| Riscos | Placa de entrada: muitos raios custam caro. Objeto fora da estrutura de hardware não faz sombra; anotar quais. |
| Como reverter | A opção "mapa" é o caminho atual. |
| Leis | 28, 47, 61, 67, 74. |
| Depende de | G4 do [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md), para medir antes. |

# A medir

Sem prova de que o problema existe. Só vira etapa com a medição indicada.

| Item | Medição que decide |
|---|---|
| Passo 9: reaproveitar memória entre alvos | MB que a etapa 7 mostrar como reaproveitáveis em 1080p, contra os 8 GB da placa |
| Cor da cena em HDR (tonemap no pós) | Cena com emissor forte, volumétrico, SSR e bloom: capturas de um protótipo ligado e desligado. Hoje os passes de tela misturam cor já com tonemap |
| AO com cor rebatida (várias reflexões, de Jimenez) | Captura de canto claro que fique escuro demais; conferir os coeficientes no artigo antes |
| TAA | Cena de bordas finas em movimento; decisão D5 do [plano 17](17_PLANO_CABELOS.md) |
| Vetores de movimento no prepasso (MRT), AO e sunvis num só disparo, fila de compute assíncrona | Zonas `motion`, GTAO e `sunvis` no Bistro a 1080p: só se somarem parte relevante do quadro |
| Multi-draw bindless e um buffer de constantes por quadro | Tempo de CPU por draw no Bistro e na cena de 20 mil objetos |
| Vazamento de descritores D3D12 sem swapchain; RAM maior e picos p99 no Vulkan | Reproduzir no código atual; os números antigos (cerca de 3,4 GB contra 1,75 GB) são anteriores ao corte de memória de texturas |
| Compilação de `sunvis.cs` durante o uso (`TOOL-W206`) | Ficha G2 do [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md), que é a dona deste item |
| IBL especular por cubemap pré-filtrado, PCF B-spline na sombra pontual, Dual Kawase, LUT 3D | Captura de tela do defeito que cada um resolveria, a pedido do usuário |
| `SamplerState` de comparação nas cascatas (a versão com `Texture2DArray` está travada: o RHI não a tem) | Zona opaca com muitas sombras; mudança no RHI só se houver ganho |
| Culling de clusters em uma passada e saída antecipada nas sombras quando a luz não alcança | Zonas de cluster e opaca numa cena com muitas luzes |
| `--console-script` ligar sozinho a interface na GPU (ferramenta de medição) | Reproduzir a espera falsa de apresentação no roteiro |
| Espelho: partículas no reflexo, chão escurecido, OpenGL e D3D12 | Conferência na tela |
| Edição de malha refazendo 5 BLAS; LOD0 nas esferas do teste ECS | Contadores numa sessão limpa |
| Visibility buffer, sombra e AO assados, impostores, auto-exposição, recuperação após queda do driver, vértice compacto, partículas simuladas na GPU | Pedido do usuário ou cena que mostre a falta |

Editor de shader ao vivo e aba própria de ray tracing são ferramentas do editor: [plano 05](05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md).
