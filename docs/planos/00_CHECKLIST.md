# Checklist do ToolEngine

> Lista detalhada por versão. Para prioridade atual e critérios de conclusão consolidados, veja
> [`00_ROADMAP.md`](00_ROADMAP.md). Não trate itens antigos como bloqueadores atuais sem conferir o roteiro.

Legenda: [x] feito · [~] parcial · [ ] pendente. Versões em `../referencia/CHANGELOG.md`.

### SpriteUI (migracao incremental em andamento)
- [x] Painel experimental de diagnostico em `Window > SpriteUI diagnostics` (layout, input e extracao de FramePacket)
- [x] Camada (`Layer`) no acerto de ponteiro, no visual e nos itens de desenho (`a98825e`)
- [x] Arraste de janela so pelo grip (14 px a esquerda do titulo); grip tem prioridade sobre a borda (`a98825e`)
- [x] Limiar de 16 px para sair do dock (`undockThreshold`), 6 px para janela solta (`a98825e`)
- [x] `UIEventRouter::TopmostAt`: alvo mais alto sem estado, mesma regra do clique (`21b15ac`)
- [x] Teste `SpriteUI.LayersAndInput` registrado no CMake: 39/39 testes da SpriteUI passam nesta maquina
- [x] Menu e Settings roteados pelo `PanelRouter` (`f2cdd24`): lista aberta bloqueia cliques atras dela
- [~] Geometria solida pelo SDL existente; ainda falta backend SpriteUI de producao e migracao de telas do editor
- [~] Texto, imagens/fontes e primeira tela principal migrada (tela inicial); demais janelas em ImGui
- [ ] Grip desenhado (icone) em cada janela do editor
- [ ] Janela solta acima das encaixadas e barra de titulo sempre visivel: validar em janela real (depende da migracao das janelas)
- [x] Remocao do ImGui por etapas (ROADMAP, Fase C) (verificado em 2026-12-09: sem ocorrencia de imgui em apps/ nem engine/; docs/planos/arquivo/06_REMOCAO_IMGUI_CONCLUIDA.md)

## Estado verificado (2026-12-03)

Conferido no codigo e no `git log` de `main` (`3ea7d1d`). Marcas: **[x]** feito com codigo ligado ao editor ou engine;
**[~]** parcial; **[c]** so codigo (nao ligado a UI, CLI ou ao editor); **[ ]** pendente. Testes que cobrem o item
aparecem quando foram localizados; "sem teste localizado" nao quer dizer que o item esta errado.

### Engine e renderizacao
- [x] Espelho planar: passe, composicao e camera refletida (`a5e8503`). Limites: particulas nao aparecem no reflexo; chao escurece com forca 1.0; sem teste visual.
- [x] Sombras CSM, pontuais e spot; Hi-Z no Entity Manager e culling em GPU (`EM3`).
- [~] Culling por oclusao da vista Scene roda na CPU; a versao em GPU existe no Entity Manager (`OcclusionCullCS`).
- [x] Escala por elemento de canvas (`Layout.scale`, `canvas_layout.hpp`), exposta no Inspector. Escala do canvas inteiro nao existe.
- [x] Image em canvas e UI: tipo `Image`, campo `image`, fundo de botao, adicionado pela Hierarquia (`9a9860e` e anteriores).
- [x] Exportacao Windows x64 e Linux x64 (codigo; build Linux nao verificado).
- [ ] Ray tracing: `RtTier`, `--rt-caps` e `TOOL_RT_TIER` nao existem. Plano em `56_RAYTRACING_POS_EFEITOS_E_GIZMOS.md`.
- [c] Ray tracing: deteccao de DXR/VK na RHI (`rhi.hpp`, `diligent_device.cpp`), sem UI nem CLI.
- [ ] Ray tracing: nucleo Light Prism (BVH de RT e efeitos).
- [~] Post-FX: motor completo (cromatica, grao, filtro, P&B, mira; `combinePostFx`), mas o painel expoe so enabled, exposure, contrast, saturation, tint, vignette e sharpen.

### Cena 2D
- [x] Tipo de cena 2D, camera ortografica e criacao de cena (`307690f`).
- [~] Grade e gizmo 2D: ramo ortografico em `game_grid.hpp`. Falta pivo do sprite no gizmo, ordenacao 2D e validacao visual.
- [x] Modos de projeto 3D, 2D e Hybrid.

### Mesh Editor
- [x] Gizmo de mover, girar e escalar com sessao de arraste (`GizmoDrag`, `aafea6a`).
- [x] Rotacao de 15 graus, extrude e salvar OBJ.
- [c] Selecao por caixa (`boxSelectIds`): a funcao existe, mas nao esta ligada a UI.

### Particulas
- [x] Editor usa a biblioteca `engine/particles` (emissores, formas, turbulencia, presets).
- [c] `engine/particles_ecs`: pool, emissor, campos (fluido, nuvens, faiscas), backend CPU, backend GPU por compute e `json_io`. Nao ha nenhum include no editor. Testes: 19 da CPU e 2 de GPU.
- [ ] Integracao do `particles_ecs` no editor e medicao de tempo na GPU (`55_PARTICULAS_ECS.md`).

### Fisica (newtoon)
- [x] Sono e interpolacao (`newtoon_2d.hpp`, `newtoon_world.hpp`); 65 testes de fisica em Release.
- [x] Agrupamento por ilha (`enableIslands`, `SolveIslandsHybrid`) existe no codigo. Os docs nao citam isso.
- [c] `Stats.restingBodies`: so observador, sem leitor em `apps/`.
- [x] Faixa lenta de passo adaptativo removida (`03db397`); motivo em `50_ESTUDO_OTIMIZACAO_FISICA.md`, secao 8.6.
- [ ] Escopo C do estudo (estado de ilha para reduzir iteracoes): pendente; ver `51_DESIGN_FAIXA_LENTA_FISICA.md`.

### Scripts
- [x] `setMaterialValue` (`editor_scripts.hpp`), com verificador e ajuda.
- [~] Versao da ABI e biblioteca de scripts: a ABI existe em `script_host.hpp`, sem constante localizada.

### Editor e interface
- [x] Presets graficos 0 a 5, menu e `--preset`; console `preset: N` (`a5e8503`).
- [x] Color picker com canal alpha (`color_popup.hpp`), usado no Inspector e em Settings.
- [x] Scrollbars com recuo unico (`kInset`, `e0dd42a`).
- [~] Migracao SpriteUI: Scene e Game ainda em host ImGui; demais janelas tambem.
- [ ] Cor do sol nas configuracoes: sem alteracao localizada em `settings_model` nem `settings_panel`.
- [ ] Fontes do projeto (`.ttf` na pasta do projeto, escolha por elemento): nao existe em `main`; WIP em `claude/optimistic-shamir-c11104` (N01).
- [~] Tema: cores fixas em amostra (`coding_panel.hpp`, cores de sintaxe, provavelmente intencionais). Revisao completa pendente.
- [x] Narrativa com 30 fluxos de exemplo (`NARRATIVE_30_FLUXOS.md`).

### Testes e verificacao (2026-12-03)
- [x] Build Release de todos os alvos: 0 erros.
- [x] 104 executaveis de teste rodados: 102 passaram antes das correcoes de `3ea7d1d`; as duas falhas (canvas e dock) foram corrigidas.
- [x] Selftest do editor: 582 checks, 0 falhas em Vulkan, OpenGL e D3D12 (`3ea7d1d`).
- [~] Teste de tempo de particulas (`ParticlesEcs.Core`, limite de 16,67 ms) e watchdog de debug (`test_debug.cpp`) podem falhar sob carga.

## Feito

### 0.7.19-beta (em andamento: janelas, roteamento e estabilidade do teste ECS)
- [x] Guarda de memoria no teste ECS: captura de `bad_alloc`, para controlado e aviso de memoria estimada (`e16b7f2`)
- [x] Captura de excecao no topo do editor; grava `crash_report.txt` (`e16b7f2`)
- [x] Regras de janela do editor (`window_manager.*`): 30 verificacoes, `Editor.WindowManager` (`e16b7f2`)
- [x] Checador de bindings HLSL/GLSL (`Shaders.Bindings`) e `Instances` em `t17` (`f974d2f`)
- [x] Profiler: secao Priority com destaque (`profiler_model.hpp`, `profiler_panel.hpp`)
- [x] Troca de API: pedido responde no quadro; troca aplicada no quadro seguinte (`requestApi`, `applyPendingApi`)
- [x] Aviso C4324 desligado no MSVC (`1048fa7`)
- [x] Roteador de paineis do editor (`Editor.PanelRouter`) (`89254f8`)
- [~] Roteador ligado ao menu e as Configuracoes (`f2cdd24`); aguardando teste visual
- [ ] T7 D3D12: captura de `ppCompilerOutput` e DLLs do compilador
- [~] T8 fontes HLSL movidas para `assets/shaders/hlsl` e GLSL em `assets/shaders/glsl`; caminhos de runtime e ferramentas atualizados, aguardando compilacao/validacao
- [x] T10 timestamps de GPU no RHI (verificado em 2026-12-09: apps/editor/dev_flags.hpp:47 TOOL_GPU_TIMERS; gpu_renderer.hpp:196 GpuZoneScope; so Vulkan/D3D12)
- [ ] T11 CRT e `_ITERATOR_DEBUG_LEVEL` do Diligent (LNK C4743); avisos C4456/C4457 do projeto
- [ ] T12 teste ECS com janela (`test ECS: 10000` e cargas maiores)
- [ ] T13 ligar as demais janelas ao roteador (depende da Fase C)

### 0.7.17-beta (AO, hierarquia e multi-material, projeto enxuto)
- [x] SSAO (Light Prism `Post/Ssao`) na CPU e na GPU; AO so no ambiente; gpu_test compara GPU x CPU (Vulkan)
- [x] Importacao de glTF e FBX preserva a hierarquia de nos (pai, TRS local) e cria objetos filhos no editor
- [x] Multi-material: cada parte com o proprio material (glTF por primitive, FBX por LayerElementMaterial)
- [x] Inspector: sobrepor material por parte (PartOverrides), salvo no projeto
- [x] Limpeza medida: registry do Vulkan, FormatValidation, capturas nao citadas e recompressao PNG sem perda
- [~] Textura por parte: override manual no Inspector e persistido por parte; mapas embutidos do importador ainda nao sao aplicados, aguardando compilacao/validacao
- [ ] Animacao e skins (ainda ignorados no importador)
- [ ] D3D12: compilar e testar na maquina Windows (nao verificado neste ambiente Linux)
- [ ] SSAO: meia resolucao exposta e medida de custo da CPU em resolucoes altas

### 0.7.16-beta (sombras de luzes pontuais e spot, CPU e GPU)
- [x] Sombra de point light (cubo de 6 faces) e de spot (1 face) no SoftRenderer, ate 4 luzes por distancia da camera
- [x] Settings > Lighting: luzes com sombra (0 a 4) e resolucao por face; salvas no project
- [x] Testes: sombra atras do bloco, orcamento e numero de faces (tool_tests: 131, 0 falhas)
- [x] gpu_test: sombra pontual GPU x CPU (1586 x 1584 pixels escurecidos), Vulkan OK
- [x] Sombras de pontual/spot na GPU (faixa R x 6R por luz, viewport por face, PointShadow.hlsli); CPU e GPU batem no teste (Vulkan/lavapipe)
- [x] Sol respeita receiveShadow na GPU (paridade com a CPU)
- [ ] D3D12: compilar e testar na maquina Windows (nao verificado neste ambiente Linux)
- [x] SSAO: feito na 0.7.17-beta
- [x] Ray tracing: Light Prism `Rt/Bvh` e `RtEffects` (sombra de contato, AO), CPU primeiro; GPU depois (verificado em 2026-12-09: third_party/LightPrism/include/LightPrism/Rt/Bvh.hpp e RtEffects.hpp existem)
- [ ] Demais recursos da Light Prism: VSM, SDF, fog volumetrico, probes, PRT, SSR, VPL emissivo, planar shadows, CascadeCache, MemoryBudget
- [~] Pagina de ajuda Light Prism no editor atualizada em EN/PT-BR/es; aguardando compilacao/validacao visual
- [ ] Um so caminho de iluminacao para CPU e GPU (hoje a fachada e o LightRig, mas o AO/RT ainda nao passam por ela)

### 0.7.15-beta (iluminacao pela Light Prism)
- [x] Light Prism integrada (third_party/LightPrism) como unica iluminacao da engine
- [x] CPU (SoftRenderer) com BRDF, sombras CSM e ambiente SH9 da Light Prism
- [x] GPU (Diligent, Vulkan) com clusters da Light Prism no mesmo dispositivo do RHI
- [x] Settings > Lighting: presets, personalizado, orcamento de luzes, sombras do sol, ambiente
- [x] Cenas antigas (`render.shadow`) convertidas ao abrir
- [x] Profiler mostra cascatas ativas e luzes descartadas
- [x] Textos da interface em pt-BR e es
- [x] Testes: tool_tests (129), gpu_test vulkan, editor_selftest
- [ ] OpenGL: iluminacao em GLSL (hoje cai para a CPU)
- [ ] D3D12: teste na GPU real (so Vulkan/lavapipe foi testado)
- [ ] Point Light e Global Light como tipos proprios (hoje sao componentes do editor sobre a Light Prism)

### 0.7.14-beta (desempenho com muitos objetos e chunks opcionais)
- [x] Benchmark headless: `--ecs N` e `--voxel N` (exige `--project` de teste)
- [x] Esfera com nivel de detalhe acima de 25 m (sombra e culling coerentes)
- [x] Hierarquia com mais de 300 objetos em lista achatada com ImGuiListClipper
- [x] Malha com revisao: GPU reenvia os buffers quando a malha muda
- [x] BVH: pilha de 128 sem descarte silencioso (ajuste de corretude)
- [x] Chunks de blocos: componente, malha de faces visiveis, culling entre chunks, RLE na cena
- [x] Chunks: Inspector com grade por camada, pincel e terreno de teste
- [x] Traducoes pt-BR e es dos textos novos
- [x] Selftest do editor: 207 checks, 0 falhas
- [~] Chunks no caminho da GPU: compila, nao executado nesta maquina
- [~] Esfera distante e hierarquia achatada: nao vistas na tela
- [~] Colisao de fisica por chunk: proxies estaticos em colunas de voxels; aguardando compilacao/validacao
- [~] Undo para edicoes de blocos do Inspector: paint, fill e clear em uma etapa; aguardando validacao
- [ ] Selecao de chunk no viewport
- [ ] Sombra dos chunks em mundos grandes (area do mapa de sombra)

### 0.7.13-beta (exportacao Windows x64 e Linux x64, Editor info, modo jogador, Newtoon)
- [x] Exportacao Windows x64 e Linux x64 com launcher
- [x] Janela Editor info (salva em project.json)
- [x] Modo jogador (`--player`)
- [x] Integracao do Newtoon como arquivos e patch
- [x] Selftest do editor: 196 checks, 0 falhas
- [ ] Android, WebGL, UWP
- [ ] Versao do executavel no Windows

### 0.7.12-beta (particulas e correcoes do editor)
- [x] Particulas escuras corrigidas (cor e alfa reais, sem iluminacao)
- [x] Delete e F2 nao agem sobre o objeto enquanto um campo de texto esta ativo
- [x] Particulas: formatos (bolinha, quadrado, triangulo, estrela, anel, risco)
- [x] Particulas: area de nascimento aleatoria (caixa e esfera)
- [x] Particulas: 4 cores ao longo da vida
- [x] Particulas: opacidade ao longo do tempo e atraso da opacidade
- [x] Particulas: trajetoria com curva suave (Trace route) e desenho no editor
- [x] Particulas: tornado (giro em funil)
- [x] Selftest do editor: 188 checks, 0 falhas
- [~] Texto apagando sozinho no console/renomear: nao reproduzido; precisa de tecla e campo exatos
- [~] Aparencia das particulas e da trajetoria: nao vista na tela
- [ ] Particulas com teste de profundidade (passe com mistura alfa no renderizador)
- [ ] Gravidade e quique para trajetoria e tornado

### 0.7.11-beta (formas 3D, interface travada, bloco da cena, Inspector)
- [x] Formas 3D: cilindro, cone, capsula, roda, prisma triangular e hexagonal (menu e Mesh Renderer)
- [x] Interface: travar layout (sem desencaixar nem dividir), encaixe so com Shift, Redefinir layout
- [x] Narrative: bloco padrao da cena com o nome da cena, indestrutivel
- [x] Inspector: Transform X/Y/Z, Active e Locked na mesma linha, rodape (Adicionar componente, Recolher/Abrir tudo)
- [x] Selftest do editor: 182 checks, 0 falhas
- [~] Inspector: secoes de Fisica, Ferramentas e Script ainda no formato antigo
- [~] Aparencia do Inspector e do menu Interface: nao vista na tela, conferir
- [ ] Copiar componente e Remover componente no Inspector
- [ ] Colisor exato para cilindro, cone, capsula, roda e prismas (hoje caixa envolvente)
- [ ] Build Windows/MSVC desta versao: nao compilado nesta maquina

### 0.7.10-beta (profiler do sistema e revisao de iluminacao)
- [x] Profiler: CPU total, nucleos em uso, CPU por nucleo e do editor
- [x] Profiler: RAM do sistema e do editor
- [x] Profiler: VRAM do processo (DXGI no Windows, amdgpu no Linux) ou motivo
- [x] Profiler: tamanhos de cache (L1, L2, L3)
- [x] Help: "Casts shadows" em luz pontual corrigido (nao existe)
- [x] Revisao da iluminacao em ../estudos/REVISAO_ILUMINACAO.md
- [x] Selftest do editor: 172 checks, 0 falhas
- [~] Caminho Windows do Profiler (DXGI, NtQuerySystemInformation): nao compilado nesta maquina
- [ ] Taxa de acerto do cache (exige contadores de hardware)
- [ ] VRAM do motor (recursos criados pelo renderizador)
- [x] Tempo de GPU do passe de sombra (timestamps) (verificado em 2026-12-09: gpu_renderer.hpp:1619 GpuZoneScope "shadow")
- [ ] Sombra de luz pontual (mapa de cubo) e spot
- [x] Cascatas de sombra (CSM) para o sol; remover ou ligar `cascadeSplits` e `assignLights` (verificado em 2026-12-09: engine/render/include/tool/render/lighting.hpp:63 csmCascades, :144; gpu_renderer.hpp usa csm.gpu.cascadeCount)

### 0.7.9-beta (erros de script e console)
- [x] Verificador de scripts enquanto digita (Inspector), com linha e trecho
- [x] Verificacao ao salvar, ao dar Play e pelo botao "Check scripts" / comando `scripts`
- [x] Sintaxe com linha e coluna (QuickJS, sem executar)
- [x] Regras: obj.position, class, this, import, console.log, funcao desconhecida com sugestao, argumentos, teclas, maiusculas
- [x] Erro de execucao com funcao, linha e coluna; try/catch funciona no script
- [x] Argumento invalido lanca TypeError (nao vira NaN em silencio)
- [x] Aviso para objeto inexistente (S005) e valor invalido no Transform (S006)
- [x] debug.warn e debug.error; snippet ttry
- [x] Console: filtros por nivel e texto, Copy, clique seleciona o objeto
- [x] Help: secao Erros e try/catch (EN e PT); ../referencia/ERROS_SCRIPT.md
- [x] Help: tutoriais de FPS e de portas com E (EN e PT), codigo testado no selftest
- [x] Selftest do editor: 166 checks, 0 falhas
- [~] Lista de problemas no Inspector e filtros do Console: nao verificados visualmente
- [~] Verificador no editor de texto para arquivos .tool.js, com debounce e diagnosticos; aguardando compilacao/validacao visual

### 0.7.8-beta (usabilidade do editor e scripts)
- [x] Cache da lista de assets e dos combos (sem varredura de pasta a cada quadro)
- [x] Escala padrao da UI em 125% (migracao de temas antigos)
- [x] Icones de olho (ocultar) e cadeado (travar) na Hierarchy
- [x] Duplicar filho mantem o pai
- [x] Menu de botao direito na cena: Editar e Excluir
- [x] Barra flutuante na Cena com Mover, Girar, Escalar, ima e "Encostar no contato"
- [x] Campo de comando no Console com historico
- [x] Scripts: `position`, `setRotation`, `setColor`, `input`, `instantiate` com posicao e nome
- [x] Template de script em funcoes (start, update, OnEventTrigger)
- [x] Help: API e 12 exemplos testados (selftest roda todos)
- [x] Autocomplete do VS Code: `toolengine.d.ts`, snippets e `jsconfig.json` gerados ao abrir o projeto
- [x] Selftest do editor: 146 checks, 0 falhas
- [~] Verificacao visual (icones, barra flutuante, escala 125%, console): nao feita neste ambiente
- [~] Ganho de desempenho do editor: nao medido (usar Profiler, zona "Panels")
- [ ] Propriedades de shader expostas aos scripts
- [ ] Biblioteca SpriteUi (plano em `06_SPRITEUI.md`; implementacao com o usuario)

### Etapa 1 (0.7.1-beta)
- [x] Partículas com teste de profundidade (ficam atrás de objetos da frente, continuam emitindo)
- [x] Economia de GPU com o editor ocioso (renderiza só quando há mudança)
- [x] Console com comandos (`help`, `clear`, `test ECS: N`)
- [x] Teste de eficiência do ECS (`test ECS: N`, até 1 000 000 esferas com Newtoon)
- [x] Documentação do ECS (`../referencia/ECS.md`)

### Etapa 2 (0.7.2-beta)
- [x] Upscaling por software: Bilinear, Bicubic (Catmull-Rom), Lanczos2 (Settings → Graphics)
- [x] Antisserrilhado por software: FXAA simplificado
- [x] Testes de upscaling e FXAA (`tests/test_render.cpp`)
- [x] Partículas em lotes por cor (≤ 64 chamadas por vista) em vez de uma chamada por partícula
- [x] Orçamento global de partículas (`particleBudget`)
- [x] Simulação de partículas em paralelo por emissor
- [x] Cache de malhas da GPU corrigido (validação, eviction, malhas dinâmicas)
- [x] Limite de `meshBounds` e limpeza ao abrir cena
- [x] ASan + UBSan: selftest sem erros de memória nem de UB; uso após liberação corrigido
- [x] Documentação: `arquivo/08_PARTICULAS.md`, `../estudos/AUDITORIA_DESEMPENHO.md`, `../estudos/ESCALONAMENTO_RENDER.md`

### Etapa 3 (0.7.3-beta)
- [x] Janela de início: nome do projeto, autor e pasta onde salvar
- [x] Abrir pasta de projeto existente e abrir o último projeto
- [x] Todos os arquivos do projeto ficam na pasta escolhida
- [x] Espaço reservado para o logo da engine
- [x] `--project <pasta>` (linha de comando)

### Etapa 5 (0.7.5-beta)
- [x] Texturas de albedo em MeshRenderer (PNG, JPG, BMP, TGA): campo "Texture" no Inspector, salvo na cena
- [x] Texturas no software e na GPU (Vulkan) com o mesmo resultado; teste GPU x CPU em `gpu_test`
- [x] UV nas formas primitivas (plano, cubo, esfera)
- [x] Textura de exemplo: `assets/samples/textura_xadrez.png`
- [~] Texturas no OpenGL/GLES: desligadas com aviso (ver Pendente). Direct3D 12: mesmo HLSL do Vulkan, mas NAO testado aqui

### Desempenho (0.7.7-beta)
- [x] Partículas sem stutter no editor parado (vista não reaproveita imagem com emissor vivo)
- [x] Espera ociosa de 16 ms (antes 100 ms) e fora da zona "Events + input"
- [x] Zona própria do skybox ("Skybox (images)"), separada de "Post-processing"
- [x] Dynamic heap do Vulkan em 64 MB, configurável (`TOOL_DYNAMIC_HEAP_MB`)
- [x] Validação de camadas desligada por padrão; `TOOL_GPU_VALIDATION=1` liga; avisos TOOL-W201/W202/W203
- [x] Fallback de formato de textura com aviso (TOOL-W200)
- [x] ECS: `resetTo` sem `std::find`; guarda de overflow em `nextComponentId`
- [x] Skybox de 6 slots de imagem (substitui o procedural)

### Correções (0.7.6-beta)
- [x] Build Windows Direct3D 12: caminho dos `.tlog` acima de 260 caracteres (pasta de build encurtada para `out\`)

### Etapa 4 (0.7.4-beta)
- [x] Split screen: opção "Fill each half" (sem barras pretas com resolução 16:9)
- [x] Câmera 2D (projeção ortográfica, altura visível em unidades do mundo)
- [x] Skybox procedural de 6 lados (montanhas, mar, gradiente, cor sólida), padrão em cena nova
- [x] Opções de split e skybox salvas na cena
- [x] Testes: 131 checks no selftest do editor, 131 testes na engine, ctest 4/4

### 2026-12-04 a 2026-12-05 — Ray Tracing (DXR + Light Prism GPU BVH + Híbrido), Denoiser, SSR/SSP/RCI e Partículas
- [x] Ray Tracing GPU completo em **D3D12 (DXR 1.1)** e **Vulkan (`VK_KHR_ray_query`)**: sombras suaves do sol (`sunvis.hlsl`), reflexos híbridos com fallback de face oculta/fora da tela, GI (1 rebatimento), AO e sombras locais (Point/Spot) em `rt_refl.hlsl`
- [x] **Light Prism RT na GPU** (`rt_lightprism.hlsl`): travessia do `FlatBvh` em compute padrão (sem exigir hardware DXR) + **Modo Híbrido (`DXR + Light Prism`)** trabalhando juntos no mesmo quadro
- [x] Controle de desempenho e qualidade RT: `RT backend` (4 modos), `RT resolution scale` (Full / Half 4× / Quarter 16×), **Denoiser matemático bilateral edge-aware** (3×3 depth+normal em `rt_refl_comp.hlsl`), filtro de Render Layers (`rtLayerMask`) e cache do BVH da Light Prism (`lpBvhSig_`). O TLAS do DXR é reconstruído a cada quadro (o cache `tlasSig_` foi removido: quebrava o D3D12)
- [x] Categoria **Raytracing** na janela Settings, logo abaixo de Quality (antes de Light and Shadows), com presets (Off, Low, Medium, High, Ultra, Custom); menus de Opções passaram a usar constantes `kTab...` em vez de números fixos
- [x] **Tyndall** (feixes de luz em espaço de tela, `tyndall.hlsl`): usa o sol da Global Light, disco amarelo com halo sobre o céu, e pula o cálculo do feixe fora do raio do sol
- [x] **Orçamento de raios por distância** no `rt_refl.hlsl`: GI e AO usam todos os raios até 30 m e caem para um quarto a partir de 150 m (`budgetParams` no `RtReflCB`)
- [x] Estudo de técnicas de otimização de RT (subagente, somente leitura): orçamento por distância, meia resolução com reprojeção, acumulação temporal/ReSTIR, denoiser SVGF e refit do TLAS. Ordem recomendada em `docs/estudos/RAYTRACING.md`
- [x] Luz dinâmica em partículas (`ParticleFxComp`: `emitLight`, cor, intensidade, alcance, ruído de flicker, velocidade e micro-deslocamento posicional para fogo/chamas)
- [x] SSR avançado (steps, maxDist, thickness, roughCutoff, blur, ignoreCullDist + Render Layers Receive/Emit), SSP local por objeto (`SssLocalComp`) e RCI (distância, intensidade, gizmo, filtro de camadas)
- [x] Janela `Settings` reorganizada em 13 categorias + correção do vazamento de scroll para a câmera da cena
- [x] Auditoria GPU concluída: Light Probes com 0 draw calls 3D (`IblCB` + overlay em lote único) e objetos opacos da cena agrupados automaticamente em lotes GPU no `EntityManager`
- [x] Testes: `ToolEditor.exe --selftest` com **693 checks, 0 falhas** (D3D12 + Vulkan)

### 2026-12-06 — Auditoria GPU/RT/ECS, Correções Críticas, Otimizações e Console Interativo (Etapas A–C)
- [x] Fix crítico DXR: evitado fallback GPU→CPU por `lpEmBuf_` nulo quando GI está desligado (`gpu_renderer.hpp`)
- [x] Fix `rt_lightprism.hlsl`: corrigida redefinição FXC SM 5.0 e aplicado orçamento de raios por distância
- [x] Fix modo Híbrido RT: GI/AO (Light Prism) executam antes de Reflexos DXR (`gpu_renderer.hpp`)
- [x] Fix Motion Vectors: vista ortográfica não limpa mais `mvHist_` de todas as vistas (`gpu_renderer.hpp`)
- [x] Cache `lpGpuSentSig_` em `editor_state.hpp` eliminando `ExportFlat` por quadro em cena estática
- [x] Otimizações ECS/GPU/C++20: hoist de `findStorage<Ts>()` + `eachRead` zero-copy (`world.hpp`), remoção de `initializer_list` por vértice + `groupsScratch_` (`gpu_scene.hpp`), skip de rescan de `VoxelChunk` + `unordered_map` + `extraSpecs` reutilizado (`em_sync.hpp`), `makeInstanceGPU` direto + `packVertices` + `tlasSig_` (`gpu_renderer.hpp`)
- [x] Console Interativo Etapas A, B e C (`console_cmd.hpp`, `console_commands.hpp`, `ecs_test.hpp`, `editor_state.hpp`, `main.cpp`, `selftest.hpp`): parser/registro, leitura (`scene.list`, `obj.info`, `settings.get`, `profiler.stats`) e controle para testes (`play`, `stop`, `camera.move`, `camera.orbit`, `settings.set`, `profiler.export`, `wait <quadros>`)

## Pendente

### Ray Tracing e Otimizações
- [ ] Denoiser temporal (SVGF / reprojeção com motion vectors) para reduzir ruído em movimento com 1–2 raios/pixel
- [ ] Meia resolução com reprojeção temporal do RT (exige vetores de movimento e histórico)
- [x] Reflexos RT que passam para SSR além de uma distância: SSR e RT rodam juntos; o RT faz até 60 m, o SSR assume a partir de 120 m (faixa em `ssr.hlsl` e `rt_refl.hlsl`). Com RT de reflexo ligado, o SSR liga sozinho. Não validado visualmente.
- [x] `Bvh::Refit()` dinâmico na Light Prism em vez de rebuild completo quando apenas transformações mudam + compactação de BLAS (verificado em 2026-12-09: Refit em third_party/LightPrism/src/Rt/Bvh.cpp:279 e apps/editor/editor_state.hpp:495-498,2323; a compactacao de BLAS nao foi conferida)
- [x] Eliminar `WaitForIdle()` síncrono em `buildBlas`/`buildTlas` (verificado em 2026-12-09: engine/rhi_diligent/src/diligent_device.cpp:666, Q-004)
- [ ] Cache de BLAS por `EmMeshId` em `buildSunAccel()` para cenas com dezenas de milhares de instâncias
- [ ] Validação visual interativa em janela real (D3D12, Vulkan e OpenGL) dos modos DXR, Light Prism GPU BVH, Híbrido e Particle Light
- [x] Tyndall em point e spot (sem sol): as 4 luzes locais mais fortes visíveis viram halo/feixe radial em tela, com teste de profundidade do GBuf (selftest D3D12/Vulkan); a causa era `fr.hasSun` na condição do passe
- [x] Luz volumétrica no lugar do Tyndall: sol, ponto, cone do spot, interiores e Light Window, em meia resolução (`volumetric.hlsl`, doc 66)
- [x] GI por sondas da Light Prism com raios na CPU, sem RT, em D3D12 e Vulkan (doc 68): código pronto
- [x] GTAO em meia resolução no lugar do SSAO, em D3D12 e Vulkan (doc 68): código pronto
- [x] SSAO de volta como opção ao lado do GTAO; custo dos dois medido (doc 70)
- [x] Reflexos DXR mostram todos os objetos de novo; a opção "Shows in SSR" vale só para o SSR (doc 70)
- [x] Settings: "Light and Shadows" dividida em **Light** e **Shadows**, com cabeçalhos novos (doc 70)
- [x] Velocidade da poeira na luz volumétrica (doc 70)
- [x] Renderizador de CPU com escala negativa (`Q-181`, doc 70): `Render.CameraMath` (`tool_camera_math_tests.exe`) resolvido com **33/33 aprovados** (2026-12-07)
- [x] GI por sondas (`Q-174`, doc 68): medido na RX 6500 XT 4 GB (`0,30 ms` D3D12; Play FPS D3D12/Vulkan `321/254`, `253/206` com volumetrica, `216/182` com RT+sondas+volumetrica vs `190/161` sem sondas; `p99` D3D12 `3,1–5,9 ms`) + **Debug: show GI probes** (`probeGiDebug`, esferas 3D em 1 draw call instanciada)
- [x] Engine Book (`docs/livro/Engine_Book.docx`): capítulo 24, gráficos e figuras montados via `mkbook.py` em 2026-12-07 (247 títulos, 20 figuras/gráficos, `checks.txt = 979`, 0 avisos nos trechos novos)
- [x] `gpu_test` em D3D12 e Vulkan (`Q-152`, doc 70): resolvido com cópia de `spv_dxcompiler.dll`/`dxcompiler.dll`/`dxil.dll` em `POST_BUILD` + `WORKING_DIRECTORY` (`draws=3000 ok=1`)
- [x] Fix `[ERROR] TOOL-E135 RHI: setScissor fora do alvo`: `IDevice::backbufferSize` (`rhi.hpp`/`diligent_device.cpp`) + sincronização e clamp em `ui_gpu_backend.hpp`
- [x] Verificações em 2026-12-07: `ToolEditor.exe --selftest` **979/0** (`check_bindings.py` sem conflito), `tool_tests.exe` **293/0**, `Editor.NtbcImport` **45/45**, `Editor.ConsoleSettings` **OK**
- [ ] RT no OpenGL, WebGL2 e WebGPU (estado: ver `docs/estudos/RAYTRACING.md`, seção "Plataformas"): RayQuery não existe nesses backends; o caminho Light Prism GPU BVH precisa de compute (falta no WebGL2)

### Renderização
- [~] Reestruturação arquitetural inversa GPU -> Cena ([`72_REESTRUTURACAO_GPU_PARA_CENA.md`](72_REESTRUTURACAO_GPU_PARA_CENA.md)): Fase 1 concluída; Fase 2 parcial (SRB cache, `viewImageKept`, `present:gpu wait`, `eachRead<GlobalLight>`, Zero-Copy sem flush mid-frame, `syncRtBvh` assíncrono + fast-path DXR `setLightPrismEmitters`); pendentes SSBO único, `pickByRay` BVH, `emStaticBatches_` e Fases 3–4 (`ExecuteIndirect`+Bindless+SSR half-res, `Prefab`+`BC3`/`BC4`/`BC5`)
- [ ] `BatchCB` por `(group, LOD)` e eliminar `runMotionVectors` 1-instância/draw
- [ ] Evitar recriação de texturas single-slot (`sunVisTex_`, `fxaaOut_`, `postFxOut_`, `fsr4*`, `tyndallOut_`) com Scene+Game em tamanhos diferentes
- [ ] Readback assíncrono com anel de staging (principal custo que sobrou; ver 03_DESEMPENHO_EDITOR.md, etapa 2)
- [ ] Apresentação sem cópia para a CPU (zero-copy, etapa 3 do plano)
- [x] FXAA e nitidez na GPU (`fxaa.hlsl` + `postfx.hlsl`)
- [ ] Opção de validação em Settings > Graphics (hoje só variável de ambiente)
- [~] Texturas no OpenGL/GLES: a textura nao chega ao shader (cinza no teste). Investigar o binding de `AlbedoMap` no Diligent GLES; hoje fica desligada com aviso
- [x] Filtragem de textura e mipmaps (`Q-171`, doc 71): `Settings > Graphics > Texture filtering` (7 níveis `Sharp pixel`..`Anisotropic 16x`, padrão `Anisotropic 8x`), mipmaps CPU (linear sRGB, renormalização de normais, preservação de cobertura alfa), `.ntbc` v3 (BC1+mips) e v4 (BC4+mips) mantendo leitura de v1/v2, `GPUDescriptorHeapDynamicSize[0] = 131072` no D3D12, `gpu_test` D3D12/Vulkan `draws=3000 ok=1`
- [~] Espaço de cor sRGB para texturas: redução dos mipmaps na CPU já opera em espaço linear sRGB (doc 71); pipeline de cena em HDR linear (`Q-172`) segue como próximo passo visual
- [ ] `Q-172`: Cor da cena em HDR linear (`RGBA16F`) e passe final com tonemappers (ACES, AgX, PBR Neutral e GT)
- [ ] `Q-173`: Cubemap do céu dinâmico para reflexo do ambiente por rugosidade
- [ ] Shaders por objeto (`.tmat`)
- [x] Skybox com imagens (6 slots, 0.7.7)
- [ ] Cache da imagem do skybox enquanto a câmera não muda
- [~] Grid e gizmos adaptados à câmera 2D: grade ortográfica existe (`game_grid.hpp`); falta validação visual e pivô do gizmo
- [x] Culling por oclusão Hi-Z na GPU (`hiz_reduce.hlsl` + `occlusion_cull.hlsl`)
- [~] FSR: FSR 1 (EASU + RCAS) ativo na GPU; FSR 4 pendente de motion vectors
- [x] Sombras de luz pontual e spot (shadow maps + RT local shadows na GPU e Light Prism)
- [ ] Avaliação das amostras do DirectX (documento de análise)

### 2D
- [ ] Biblioteca de sprites (importar imagens) — agora possivel (texturas prontas)
- [x] Entidade Sprite (verificado em 2026-12-09: apps/editor/components.hpp:158 SpriteRenderer)
- [x] Janela Sprite Editor (desativada e bloqueada por padrão) (verificado em 2026-12-09: apps/editor/sprite_editor_panel.hpp:184; abre como aba de Scene em dock_host.hpp:826; o estado "bloqueada por padrao" nao foi conferido)
- [ ] Newtoon com configurações 2D (travar eixo Z, colisores 2D)

### Interface
- [x] Tela inicial (criar/abrir projeto) no SpriteUI, com fonte Xmind (OFL); dialogo ImGui com `--imgui-start`
- [x] Migracao do resto do editor de ImGui para SpriteUI (verificado em 2026-12-09: sem imgui em apps/)
- [ ] Teste do botao Browse e do encaixe (docking) em janela real
- [ ] Fontes `.ttf` importadas para o projeto e escolha de fonte da UI
- [x] Imagens na UI: elemento `Image` e fundo de botão (`9a9860e`)
- [ ] Aninhamento de elementos de UI

### Partículas (do documento de referência)
- [~] Estrutura SoA — parcial (listas por emissor); completar quando houver simulação em GPU
- [ ] Simulação em compute shader — depende de compute no RHI e de zero-copy
- [ ] Indirect draw e culling na GPU — depende de compute no RHI
- [ ] Vento por campo de vetores 3D
- [ ] Espirais parametrizadas
- [ ] Emissão por malha (vértices/triângulos)
- [ ] Sub-emitters, fraturamento e áudio espacial (dependem de eventos do Newtoon e de áudio por fonte)

### Núcleo e desempenho
- [ ] Zero-copy de apresentação (ver Renderização)
- [x] `World::eachRead` zero-copy e hoist de `findStorage<Ts>()` em `world.hpp` (2026-12-06)
- [ ] Console Interativo Etapa D: canal local (pipe/TCP) com token por sessão e log de auditoria (`61_CONSOLE_INTERATIVO.md`)
- [x] Índice por tag (`eachTagged`) (verificado em 2026-12-09: engine/ecs/include/tool/ecs/world.hpp:342)
- [ ] Hierarquia com muitos filhos (medir com `test ECS: 100000`)
- [ ] Lote de instancing para meshes repetidas
- [ ] Arquétipos/chunks no ECS
- [ ] Um contexto de script por arquivo (hoje um por objeto)

### Projeto e editor
- [ ] Editar nome e autor pela aba Projeto das Configurações
- [ ] Logo da engine na janela de início (o espaço já existe)

## Observações
- As medições de desempenho deste projeto foram feitas em 2 núcleos; os números reais na sua máquina são outros.
- O skybox e a câmera 2D foram verificados por teste e por imagem gerada pela CPU. O caminho da GPU foi verificado sem erros, mas a orientação da imagem na GPU precisa de conferência visual na sua máquina.
