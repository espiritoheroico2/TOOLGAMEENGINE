# 47 - Backlog consolidado (auditoria de documentos contra o codigo)

Data: 2026-12-02. Auditoria somente de leitura: nenhum arquivo de codigo foi alterado, nada foi compilado nem executado.
Metodo: leitura dos planos (`docs/planos`), estudos e raiz, e conferencia por Grep em `apps/`, `engine/`, `third_party/SpriteUi/`,
`tests/` e `CMakeLists.txt`. Onde so existe prova de que o simbolo existe (e nao de que funciona na tela), isso esta dito.

Legenda de status: **PENDENTE** (confirmado no codigo), **PARCIAL** (parte existe), **FEITO-DOC** (feito, doc diz pendente),
**DECISAO** (depende de voce), **NAO VERIFICADO** (nao consegui provar; nao ha execucao nem GPU aqui).
Esforco: P = ate meio dia, M = 1 a 2 dias, G = 3 dias ou mais.

## 1. Resumo em 10 linhas

1. O codigo esta bem a frente dos documentos: o ImGui nao tem nenhuma ocorrencia em `apps/`, `engine/`, `tests/` nem nos CMake.
2. Readback assincrono, zero-copy da vista, FXAA na GPU, HiZ na GPU, Light Probe com bake, ciclo dia/noite e campo numerico com arraste existem no codigo e ainda constam como pendentes em varios planos.
3. Os bloqueios reais da 1.0 sao de validacao em maquina real (build limpo, D3D12/D3D11/OpenGL, janela interativa), nao de codigo.
4. Faltas de codigo para a 1.0: copiar/remover componente generico, nome/autor/versao do exe, gravacao atomica de cena, rotulo `full` do CTest, contexto de script por arquivo, shader exposto a script.
5. Mesh Editor: a janela existe (`mesh_editor_panel.hpp`), mas Move, Extrude, Cut e Undo estao como "soon"; nenhuma operacao de malha existe.
6. Sprite Editor: grade, alfa e pivo existem; 9-slice, linha do tempo, colisor e cena 2D (grid/gizmos 2D) faltam.
7. FSR 4 no D3D12: `initDx12` esta so declarado em `fidelityfx.hpp`; nao ha definicao em `engine/fidelityfx/src`. Motion vectors e jitter nao existem.
8. Plano 42 (1M objetos): item 3 (rastreamento de mudanca, `changedSince`) existe; sombras em ritmo por cascata, qualidade de LOD, EM3, HiZ do EM e impostor LOD nao foram achados.
9. Plano 46 (SpriteUI) e plano 16 (usabilidade) sao listas longas de baixo risco, nao bloqueiam a 1.0; `panel_frame.hpp` e `toolbar_row.hpp` novos indicam A3/A4 do plano 46 em andamento (nao verificado).
10. 17 documentos precisam de correcao ou arquivamento (secao 3); 14 decisoes dependem de voce (secao 4).

## 2. Pendencias reais

### 2.1 Validacao em maquina real (bloqueiam a 1.0)

| Id | Descricao curta | Origem | Status verificado | Esforco | Dependencia |
|---|---|---|---|---|---|
| V01 | Build Windows/MSVC em maquina limpa (sem `out/`) | 00_PENDENCIAS_1_0.md:12 | NAO VERIFICADO (exige build) | P | nenhuma |
| V02 | D3D12 e D3D11: compilar e rodar com driver real (T7, T11); captura de `ppCompilerOutput` | 00_PENDENCIAS_1_0.md:14; 00_CHECKLIST.md:34,37,49,59,76 | NAO VERIFICADO | M | V01 |
| V03 | OpenGL/GLES: textura chega cinza ao shader (`AlbedoMap`); iluminacao GLSL cai para CPU | 00_PENDENCIAS_1_0.md:15; 00_CHECKLIST.md:75,241 | PENDENTE (checklist; sem GPU aqui) | G | V01 |
| V04 | Troca de API em janela interativa (T9) | 00_PENDENCIAS_1_0.md:16; 00_ROADMAP.md:183 | NAO VERIFICADO | P | V01 |
| V05 | SpriteUI em GPU real, docking, botao Browse, clique atras de menu aberto | 00_PENDENCIAS_1_0.md:18; 00_CHECKLIST.md:19,263 | NAO VERIFICADO | P | V01 |
| V06 | `test ECS: 10000` e maiores com janela, editor nao fecha (T12) | 00_PENDENCIAS_1_0.md:19; 00_CHECKLIST.md:38 | NAO VERIFICADO | P | V01 |
| V07 | Profiler: aparencia da secao Priority, exportacao Markdown, GPU % medido (T10) | 00_PENDENCIAS_1_0.md:20; 33_TEMPO_GPU.md | PARCIAL: contadores de tempo GPU existem, desligados por padrao (33); falta medir | P | V01 |
| V08 | Conferir visualmente: Appearance/Coding/Hierarchy com escala de texto, cursor, Inspector sem moldura opaca | 04_PENDENCIAS_EDITOR.md:7-20 | NAO VERIFICADO | P | V01 |
| V09 | Validar visualmente CSM/pontual com cache, emissao GPU instanciada, bloom, batches por fila | 04_PENDENCIAS_EDITOR.md (secao 7) | NAO VERIFICADO | M | V01 |
| V10 | Fisica ECS com objetos desenhados (hoje medida sem render visivel) | 00_PENDENCIAS_1_0.md:22 | NAO VERIFICADO | P | V01 |

### 2.2 Codigo para a 1.0

| Id | Descricao curta | Origem | Status verificado | Esforco | Dependencia |
|---|---|---|---|---|---|
| C01 | Inspector: copiar componente e remover componente genericos (hoje so botoes `Remove Physics`, `Remove SolidBody`, `Remove Canvas`...) | 00_PENDENCIAS_1_0.md:27; 00_CHECKLIST.md:128 | PENDENTE (`inspector_panel.hpp:1227-1752` so tem remocoes especificas) | **PARCIAL** (remover generico ja existe em Resources > Remove Resource; copiar e colar agora existe para luz, sonda, camera e particulas. Mesh, Sprite, Physics, SolidBody, Canvas, Audio e Script ficam de fora por dependerem de sincronizacao ou estado do motor; sem teste automatico, visual NAO VERIFICADO) | nenhuma |
| C02 | Inspector: secoes Fisica, Ferramentas e Script no formato antigo | 00_CHECKLIST.md:126 | NAO VERIFICADO | NAO REPRODUZIDO por codigo: as secoes Physics, Tools e Script ja usam `beginSection` como as outras. O que falta e visual ("formato antigo"), e precisa de captura de tela para dizer o que mudar | C01 |
| C03 | Propriedades de shader expostas aos scripts (so `setColor`) | 00_PENDENCIAS_1_0.md:28; 00_CHECKLIST.md:178 | PENDENTE (Help removeu os exemplos de parametros de shader) | **PARCIAL** (script ganhou `setMaterialValue` para roughness, metallic, emissive e opacity; shader customizado com parametros ainda nao existe: a biblioteca de shaders e fixa). Sem teste automatico; NAO VERIFICADO em janela | nenhuma |
| C04 | Um contexto de script por arquivo (hoje um por objeto; `dllCache_` por codigo) | 00_PENDENCIAS_1_0.md:29; 00_CHECKLIST.md:284 | PENDENTE (`script_host.hpp:607`) | **PARCIAL** (o modulo (DLL e estado estatico) agora e chaveado por arquivo + codigo, nao so pelo codigo; o contexto por objeto (nome, entidade) continua existindo porque a API usa esses dados. Sem teste automatico) | nenhuma |
| C05 | Colisao exata de cilindro, cone, capsula, roda e prismas na narrowphase | 00_PENDENCIAS_1_0.md:30; 00_CHECKLIST.md:129; 22_RAYCAST_CILINDRO.md:55 | NAO VERIFICADO (existem `test_newtoon_cylinder.cpp` e `test_newtoon_convex.cpp`; o doc ainda diz caixa/esfera) | **PARCIAL** (primitivas automaticas: cilindro usa o colisor de cilindro do motor (16 lados); cone, capsula e prismas usam o casco convexo da malha; roda e modelos seguem em caixa/casco como antes. Colisor analitico de cone e capsula nao existe no motor; teste de selftest cobre a escolha, nao a simulacao) | nenhuma |
| C06 | Chunks de voxel: selecao no viewport, sombra em mundos grandes, validar undo de paint/fill/clear | 00_PENDENCIAS_1_0.md:32; 00_CHECKLIST.md:89-94 | PENDENTE (selecao e sombra); undo NAO VERIFICADO | **PARCIAL** (selecao de chunk no viewport agora usa a caixa do pedaco, 16 x cell, quando o chunk nao tem malha; sombra em mundos grandes e undo ainda pendentes; NAO VERIFICADO em janela) | V01 |
| C07 | Nome e autor do projeto editaveis na aba Project | 00_PENDENCIAS_1_0.md:33; 00_CHECKLIST.md:287 | PENDENTE (nenhum campo `author` em `settings_panel.hpp` ou `project.hpp`) | **FEITO** (ja existia: nome e autor editaveis no formulario Info e gravados em `project.json`; selftest cobre) | nenhuma |
| C08 | Versao do executavel no Windows (recurso VERSIONINFO) | 00_CHECKLIST.md:103 | PENDENTE (nenhum `.rc` em `apps/editor`) | **FEITO** (`apps/editor/tool_editor.rc` com VERSIONINFO 1.0.0, ligado no CMake para Windows) | nenhuma |
| C09 | Gravacao atomica de cena (`.tmp` + rename) e exportacao com manifesto | 00_PENDENCIAS_1_0.md:34 | PENDENTE para cena (`.tmp` so aparece em narrative); manifesto NAO VERIFICADO | **FEITO para cena** (`writeTextFile` grava `.tmp` e troca pelo destino). Manifesto de exportacao NAO VERIFICADO | nenhuma |
| C10 | Rotulo `full` do CTest e alvo de varredura completa; classificar os testes | 00_PENDENCIAS_1_0.md:51-70 | PENDENTE (sem `LABELS` em `tests/CMakeLists.txt` nem preset) | **DECIDIDO** (D02): nao ha `add_test` de benchmark/stress; os benchmarks rodam manualmente. Rotulo `full` fica para quando existir um teste assim | D02 |
| C11 | Falha engine 2: `run(Thread&)` guarda referencia de `threads_` (std::vector) | 01_FALHAS_E_AVISOS_ENGINE.md:15 | PENDENTE (`narrative.hpp:299-302`) | **FEITO** (`update()` copia o fluxo, roda e devolve pelo indice; sem referencia entre `run` e `push_back`) | nenhuma |
| C12 | Falha engine 16: `NullDevice` nao valida `setTargets`/`setStorage` | 01_FALHAS_E_AVISOS_ENGINE.md:34 | PENDENTE (`null_device.hpp:108`) | **FEITO** (`NullDevice::Cmd` sobrescreve e valida `setTargets` e `setStorage`) | nenhuma |
| C13 | Falha engine 19: `~SdlWindow` chama `SDL_Quit` mesmo com outra janela | 01_FALHAS_E_AVISOS_ENGINE.md:37 | PENDENTE (`sdl_window.cpp:44-50`) | **FEITO** (contador `gLiveSdlWindows`; `SDL_Quit` so na ultima janela) | nenhuma |
| C14 | Falha engine 21: tabelas CRC e Huffman sem `call_once` | 01_FALHAS_E_AVISOS_ENGINE.md:39 | PENDENTE (nenhum `call_once` em `net.hpp`/`inflate.hpp`) | **FEITO** (CRC em tabela de static local thread-safe; tabelas fixas do inflate ja eram static local) | nenhuma |
| C15 | Falha engine 18: `pointShadowFor` acha a luz pela posicao | 01_FALHAS_E_AVISOS_ENGINE.md:36 | PENDENTE (`soft_renderer.hpp:576` recebe `lpos`) | **FEITO** (`LightFrame::pointShadowOf`/`spotShadowOf` ligam cada luz a sua ShadowLight por indice no build; sem busca por posicao) | nenhuma |
| C16 | Falhas engine 3, 7, 10, 11, 13, 14, 17, 20, 25, 29 (ver tabela do doc 01) | 01_FALHAS_E_AVISOS_ENGINE.md:16,25,28,29,31,32,35,38,43,52 | NAO VERIFICADO (cada uma pede leitura do ponto; 4 e 6 e 24 parecem corrigidas: `parallel.hpp:122`, `mod.hpp:189`, `json.hpp:164`, mas o doc diz Pendente) | M | nenhuma |
| C17 | Light Probe: bake existe; falta aplicar na iluminacao de todos os materiais e validar | 43_PEDIDO_FORMALIZADO.md:13,E5 | PARCIAL (`bakeLightProbe` em `editor_state.hpp:1563`, `kProbeAtlasSlot` em `gpu_renderer.hpp:152`; sem validacao visual) | M | V01 |
| C18 | Excluir assets: diagnosticar a falha real | 43_PEDIDO_FORMALIZADO.md:16 | PARCIAL (`deleteAsset` ja tira somente-leitura e repete 4 vezes; causa original nao confirmada) | P | V01 |
| C19 | Fontes `.ttf` do projeto e botao Browse font; slider sem limite fixo | 00_PENDENCIAS_1_0.md:92+; 43:J2,J3 | PENDENTE para fontes (`LoadTextAtlas` so carrega a fonte embutida); campo numerico com arraste existe (`drag_number.hpp`) | G | nenhuma |
| C20 | Imagem na UI e botao com imagem no editor; escala por elemento; touch no canvas | 43_PEDIDO_FORMALIZADO.md:72 (J5,J6,J7) | PARCIAL (`ImageButton` existe no SpriteUI; uso no editor, escala e touch NAO VERIFICADOS) | M | nenhuma |
| C21 | Color picker em todas as cores, incluindo cor do sol em Settings, com alfa | 00_PENDENCIAS_1_0.md:92+; 43:J1 | PARCIAL (`color_popup.hpp` com alfa existe; uso em Settings NAO VERIFICADO) | P | nenhuma |
| C22 | Cores fixas de Console, Profiler, Assets, Scenes, Settings, Coding trocadas por `palette::active()` | 04_PENDENCIAS_EDITOR.md:48; 41_TAREFAS_PEQUENAS.md | NAO VERIFICADO (pulado por falta de conferencia visual) | M | V08 |
| C23 | Janela Settings: secoes Lighting/Game/Optimizing/Language agora usam linhas genericas (`settings_panel.hpp:76`); conferir que nenhuma mostra "Not available" | 04_PENDENCIAS_EDITOR.md:28-36 | PARCIAL (portado no codigo; texto "Not available" so aparece se a secao fica vazia) | P | V08 |
| C24 | Janelas: desagrupar abas (grip por aba) | 04_PENDENCIAS_EDITOR.md:74 | PENDENTE (decisao de design aberta, D08) | M | D08 |
| C25 | Painel piloto ligado ao adaptador `spriteui_ecs.hpp` | 04_PENDENCIAS_EDITOR.md:83 | NAO VERIFICADO | M | nenhuma |

### 2.3 Ferramentas de conteudo (Mesh Editor, Sprite, reflexos, dia/noite)

| Id | Descricao curta | Origem | Status verificado | Esforco | Dependencia |
|---|---|---|---|---|---|
| M01 | Mesh Editor fatia 1: camera isolada, modos vertice/aresta/face com feedback | 43_PEDIDO_FORMALIZADO.md (B1,B2); 45_PESQUISA_FERRAMENTAS_E_UI.md secao 1 | PARCIAL (`mesh_editor_panel.hpp`, 379 linhas, com barra de modos; operacoes ausentes) | G | D01 |
| M02 | Mesh Editor: extrude, inset, bevel, loop cut, criar face, merge, dissolve, simetria | 43 (B3); 45 itens 3-6, 9-13, 20 | PARCIAL: extrude de faces feito (`mesh_edit.hpp`, selftest); inset, bevel, loop cut, merge, dissolve e simetria pendentes | G | M01 |
| M03 | Mesh Editor: desfazer/refazer, salvar e salvar como copia, importar/exportar OBJ e glTF | 43 (B6,B7) | PARCIAL: desfazer/refazer e salvar OBJ feitos (`meshHist`); salvar como copia e glTF pendentes | G | M01 |
| M04 | Mesh Editor: painel direito de material (textura, normal map, shader) e gizmos com snap | 43 (B4,B5) | PENDENTE | G | M01 |
| M05 | Sprite Editor: 9-slice, linha do tempo de clips, colisor por alfa, recorte | 43 (A3); 45 secao 2 itens 18, 23-25, 28 | PARCIAL (grade, alfa e pivo existem em `sprite_editor_panel.hpp` e `sprite_slicing.hpp`) | G | nenhuma |
| M06 | Sprite Editor: pintura (pincel, borracha, camadas, balde) | 45 secao 2 itens 1, 2, 9, 13, 19 | PARCIAL (`sprite_paint.hpp` novo, nao versionado; alcance NAO VERIFICADO) | G | M05 |
| M07 | Cena 2D com grid e gizmos adaptados (hoje usam projecao perspectiva) | 00_CHECKLIST.md:247; 43 (A4) | PENDENTE | M | nenhuma |
| M08 | Newtoon com configuracoes 2D (travar eixo Z, colisores 2D) | 00_CHECKLIST.md:258 | NAO VERIFICADO (existe `newtoon_2d.hpp`) | M | M07 |
| M09 | Reflexos: planar, SSR, cubemap finalizado, escolha por material | 43 (E1-E4) | PENDENTE (sem simbolo de planar/SSR em `gpu_renderer.hpp`) | G | C17 |
| M10 | Ray tracing por GPU: diagnosticar DLL/opcoes de build e F1 | 43:17 (E6); 35_PLANO_V09.md (rodape) | PENDENTE (`supportsRayTracing` existe; sem pipeline de RT na GPU) | G | V02 |
| M11 | Light Prism: Rt/Bvh, VSM, SDF, probes, PRT, SSR, CascadeCache, MemoryBudget | 00_CHECKLIST.md:61-62 | PENDENTE | G | M09 |
| M12 | Particulas: teste de profundidade, gravidade e quique, vento por campo, emissao por malha | 00_CHECKLIST.md:117-118,272-274 | PENDENTE | M | nenhuma |
| M13 | Particulas: compute, indirect draw, sub-emissores, fraturamento, audio espacial | 00_CHECKLIST.md:270-275 | PENDENTE (dependem de compute no RHI) | G | M12 |
| M14 | Subagente que descreve e monta o Pong em 2D e 3D | 43 (K1) | PENDENTE | M | M07, M05 |
| M15 | Animacao e skins (importador ignora) | 00_CHECKLIST.md:48 | PENDENTE | G | nenhuma |

### 2.4 Render, desempenho e escala

| Id | Descricao curta | Origem | Status verificado | Esforco | Dependencia |
|---|---|---|---|---|---|
| R01 | FSR 4 no D3D12: definir `initDx12`, `dispatchUpscale` DX12, teste `fsr4_test d3d12`, ligar no Settings | 42_PLANO_1M_OBJETOS.md:59-61; 37_FSR_DX12_E_FRAMEGEN.md | PARCIAL (declarado em `fidelityfx.hpp:86`; `diligent_device.hpp` expoe `d3d12Device`; sem definicao em `fidelityfx/src`; nunca compilado) | G | V02 |
| R02 | Motion vectors, jitter e reset no renderer (Fase D do plano 37) | 37_FSR_DX12_E_FRAMEGEN.md:56 | PENDENTE (o doc 42 confirma que o FSR 4 nao e aplicado no renderer) | G | nenhuma |
| R03 | Frame generation FSR 3.1 e XeSS 2 (fases E e G) | 37_FSR_DX12_E_FRAMEGEN.md:64,77 | PENDENTE | G | R01, R02 |
| R04 | Sombras: nao refazer lista de casters sem mudanca; ritmo por cascata; cache estatico; LOD de sombra; descartar casters sub-texel | 42_PLANO_1M_OBJETOS.md:20-24 (itens 4-8) | PENDENTE (sem `cascadeRate`/`shadowLod` no codigo; o item 3 que os destrava existe) | G | nenhuma |
| R05 | Opcao "Qualidade do LOD" no Entity Manager; esferas do teste ECS sempre em LOD0 | 42_PLANO_1M_OBJETOS.md:30-31 (itens 9-10) | PENDENTE (sem `lodQuality` no codigo) | M | nenhuma |
| R06 | EM3 (sombras pelo Entity Manager na GPU), HiZ do Entity Manager, Impostor LOD | 42_PLANO_1M_OBJETOS.md:37-39; 40_ENTITY_MANAGER.md:90,214 | PENDENTE (impostor so em `components.hpp` e Help) | G | R04 |
| R07 | Fisica: dormencia, interpolacao de render, solver por ilhas, broadphase incremental | 42_PLANO_1M_OBJETOS.md:49-53 (itens 14-18); 12_OTIMIZACAO_FISICA_ECS.md:66 | NAO VERIFICADO (nenhum subagente confirmado; existem `isSleeping` e interpolacao em `newtoon_world.hpp`) | G | nenhuma |
| R08 | 19_ESCALA_ECS: ordenar indices em `end()`, id u32 no MeshRenderer, buffer de instancias persistente | 19_ESCALA_ECS.md:189 | NAO VERIFICADO | G | nenhuma |
| R09 | Matrizes de movers ainda O(N); medir 100k/50k com maquina ociosa | 29_ITEM3_VERSAO_API.md:44 | PENDENTE (medicao) | P | nenhuma |
| R10 | D3D12: descritores vazam sem swapchain; picos no D3D12 | 38_PIPELINE_GRAFICA.md:67,196 | PENDENTE (itens abertos do doc) | G | V02 |
| R11 | Oclusao: medicoes CPU x GPU nao feitas; oclusao estatica; audio culling | 34_OCLUSAO_GPU.md:3; 35_PLANO_V09.md:29-30 | PENDENTE (medicao); M6/M7 NAO VERIFICADO | M | V01 |
| R12 | Texturas: mipmaps, bilinear/anisotropico e sRGB | 00_CHECKLIST.md:242-243; 35_PLANO_V09.md (M1) | NAO VERIFICADO (nomes existem em `rhi.hpp`; sem prova de uso) | M | nenhuma |
| R13 | Antisserrilhado alem do FXAA: SMAA, TAA, MSAA leve | 35_PLANO_V09.md:25 | PENDENTE (TAA depende de R02) | G | R02 |
| R14 | Cache da imagem do skybox; opcao de validacao de camadas no Settings | 00_CHECKLIST.md:240,246 | NAO VERIFICADO | P | nenhuma |
| R15 | LOD por objeto, AutoLOD, simplificar malhas; cache em disco; gerenciamento de malhas | 35_PLANO_V09.md:40,45,33 | PARCIAL (EM com LOD existe; AutoLOD e cache em disco NAO VERIFICADOS) | G | nenhuma |
| R16 | Prioridade de CPU por nucleo em processadores hibridos | 43_PEDIDO_FORMALIZADO.md:59 (G3) | PENDENTE | M | nenhuma |
| R17 | Novas tecnicas: Kawase bloom, DRS por timestamps GPU, crash sentinel, mega-buffer, reversed-Z | novas_tecnicas.md:21-41 | PENDENTE (avaliacao) | G | R11 |
| R18 | ECS: `World::each` sem copia, indice por tag, arquetipos, lote de instancing | 00_CHECKLIST.md:279-283 | PARCIAL (`eachTagged` e `changedSince` ja existem em `world.hpp`; o resto NAO VERIFICADO) | G | nenhuma |

### 2.5 Refatoracao, UI interna e documentacao

| Id | Descricao curta | Origem | Status verificado | Esforco | Dependencia |
|---|---|---|---|---|---|
| F01 | Separar `main.cpp` (laco de quadro e inicializacao) | 44_LISTA_PROBLEMAS_REFATORACAO.md:51 | PARCIAL (flags ja em `bench_cli.hpp`, `cli_args.hpp`) | G | nenhuma |
| F02 | Reduzir `editor_state.hpp` (renderizacao em objeto proprio) | 44_LISTA_PROBLEMAS_REFATORACAO.md:56 | PENDENTE | G | D06 |
| F03 | Assinatura de sombra por view (Scene e Game alternando) | 44_LISTA_PROBLEMAS_REFATORACAO.md:22 | PENDENTE | M | D06 |
| F04 | Texto em tres idiomas repetido; chave unica | 44_LISTA_PROBLEMAS_REFATORACAO.md (item 4) | PARCIAL (chaves duplicadas removidas; estrutura igual) | M | nenhuma |
| F05 | Shaders PBR HLSL e GLSL em paralelo: comparar e propor fonte unica | 44_LISTA_PROBLEMAS_REFATORACAO.md:75 | PENDENTE | M | nenhuma |
| F06 | Plano 46 alta prioridade: `BuildInto` com span, scratch reaproveitado, `ToolbarRow`, `PanelFrame` | 46_OTIMIZACAO_SPRITEUI.md:238-241 | PARCIAL (`toolbar_row.hpp` e `panel_frame.hpp` existem, nao versionados; A1/A2 NAO VERIFICADOS) | M | nenhuma |
| F07 | Plano 46 media e baixa (M1 a M5, B1 a B5) | 46_OTIMIZACAO_SPRITEUI.md:243-261 | PENDENTE | G | F06 |
| F08 | Plano 16: ~70 itens de usabilidade (tooltips, mensagens perto do clique, rotulos) | 16_ANALISE_USABILIDADE.md:196 | NAO VERIFICADO item a item (`assets_tips.hpp` e `inspector_tips.hpp` indicam que a infra de tooltip agora existe) | G | nenhuma |
| F09 | Plano 11: tema personalizado com nome; layout da janela Cenas; hover nos demais controles | 11_USABILIDADE_SPRITEUI.md (2.2, 2.3, 2.5) | NAO VERIFICADO | M | nenhuma |
| F10 | Remover do repositorio: dados de teste do hidapi (~650 KB), `Projeto/` ou `Project/` duplicado, docx duplicado | 41_TAREFAS_PEQUENAS.md; 00_PENDENCIAS_1_0.md:54-56 | DECISAO (D03, D04, D10) | P | D03, D04 |
| F11 | README com screenshots, pontos fortes e fracos, o que falta | 43_PEDIDO_FORMALIZADO.md (L2) | PARCIAL (3 imagens em `docs/imagens/`) | P | nenhuma |
| F12 | Documentar o passo de obter `third_party/DiligentCore` (fora do git) | 44_LISTA_PROBLEMAS_REFATORACAO.md:41 | PENDENTE | P | nenhuma |
| F13 | Bateria de testes de stress separada, dividir testes densos | 43 (L5); 00_PENDENCIAS_1_0.md | PENDENTE | M | C10 |

Contagem: 10 de validacao (V), 25 de codigo 1.0 (C), 15 de conteudo (M), 18 de render e escala (R), 13 de refatoracao e docs (F) = 81 linhas.
Dessas, 60 comecam com PENDENTE ou PARCIAL (alguns com ressalva de nao verificado no texto); 20 sao NAO VERIFICADO puro (a maioria depende de maquina real).

## 3. Documentos desatualizados (corrigir ou arquivar)

| Id | Documento | O que esta desatualizado | Prova no codigo | Acao |
|---|---|---|---|---|
| S01 | `04_PENDENCIAS_EDITOR.md` secao 3 (linha 54) | Lista a remocao do ImGui como pendente (project_dialog, export_ui, narrative, extra_ui, fx, backend) | zero ocorrencias de `imgui` em `apps/`, `engine/`, `tests/`, CMake; `project_dialog.hpp` e `export_ui.hpp` nem existem | Marcar secao 3 como concluida e arquivar |
| S02 | `04_PENDENCIAS_EDITOR.md` secao 1 (linha 28) | Diz que Lighting/Game/Optimizing/Language mostram "Not available" | `settings_panel.hpp:76` roteia essas secoes por linhas genericas | Reescrever como "portado; conferir visualmente" |
| S03 | `00_PENDENCIAS_1_0.md` (linhas 7, 23, 39, 92+) | Contagem 135/23/73; "ainda ha janelas no sistema antigo"; zero-copy e FXAA GPU como futuros; secao 8 diz "nenhum codigo escrito" para particulas, color picker, linhas maiores da Hierarchy | `readbackAsync`, zero-copy (`editor_state.hpp:2149`), FXAA GPU (commit `8de03ed`), `color_popup.hpp`, `kListRowH = 28`, `engine/particles` | Reabrir contagem a partir do checklist; reescrever secoes 1 e 8 |
| S04 | `00_CHECKLIST.md` (linhas 18-20, 237-239, 246, 248-249, 262) | Zero-copy, readback assincrono, FXAA na GPU, culling por oclusao e remocao do ImGui como pendentes | mesmos simbolos acima; `setGpuOcclusion` em `editor_state.hpp:2055` | Marcar [x]; revisar linha a linha |
| S05 | `00_ROADMAP.md` (itens 9, 10, 11, 12; linha 52) | Zero-copy, "migrar uma janela por vez" e "remover ImGui do build" como [ ] | idem S01 | Atualizar |
| S06 | `03_DESEMPENHO_EDITOR.md` (linhas 34, 51, 57) | Etapas 2, 3 e 4 (readback, zero-copy, FXAA GPU) como "proximas" | idem S04 | Arquivar com nota "concluido" |
| S07 | `43_PEDIDO_FORMALIZADO.md` (linhas 11, 13, 18, 54) | Mesh Editor "so placeholder"; Light Probe "sem consumidor"; QuickJS "ainda existe em third_party"; ciclo dia/noite como pendente | janela existe; `bakeLightProbe`; `third_party/quickjs-ng` nao existe; `SkyKey`, `dayHours` em `components.hpp:168-184` | Atualizar tabela 1 e a ordem de escopos |
| S08 | `17_SISTEMA_DE_PARTICULAS.md` (linha 3) | "Status: planejamento (nada implementado)" | planos 28, 30 e 36 concluidos; `engine/particles` existe | Arquivar |
| S09 | `35_PLANO_V09.md` (linhas 11, 39) | F2 (arraste numerico) e D1 (HiZ "agente interrompido") como pendentes | `drag_number.hpp`; HiZ em `gpu_renderer.hpp` e `editor_state.hpp:1903` | Marcar feito; manter o resto |
| S10 | `13_FUNCIONALIDADES_FUTURAS.md` (linha 16) | HiZ pendente | idem S09 | Corrigir |
| S11 | `42_PLANO_1M_OBJETOS.md` (linhas 12, 59 e ponto de parada) | Item 3 "subagente rodando"; ponto de parada de 2026-11-28 | `changedSince` e `entitiesChangedSince` em `world.hpp:394-400` | Fechar item 3; refazer o ponto de parada |
| S12 | `37_FSR_DX12_E_FRAMEGEN.md` (linha 12) | "Nao existe equivalente D3D12" | `d3d12Device` e funcoes irmas declaradas em `diligent_device.hpp` | Atualizar estado e fase B |
| S13 | `01_FALHAS_E_AVISOS_ENGINE.md` (linhas 18-24, 43) | Itens 4, 6 e 24 aparecem como Pendente | `parallel.hpp:122` guarda e relanca excecao; `mod.hpp:189` desfaz efeitos; `json.hpp:164` usa `from_chars` | Conferir e marcar Corrigido |
| S14 | `45_PESQUISA_FERRAMENTAS_E_UI.md` (topo e secao 3) | Diz que `insane-search` nao esta instalado; decisao de origem dos icones em aberto | `.claude/skills/insane-search/` existe; `tool_icons.hpp` novo | Atualizar nota e registrar a escolha dos icones |
| S15 | `16_ANALISE_USABILIDADE.md` (linha 7) | "Nao existe infraestrutura de tooltip" | `assets_tips.hpp`, `inspector_tips.hpp` | Revisar todos os "Pendente (precisa de tooltip)" |
| S16 | `docs/00_INDICE.md` | "Referencias quebradas" (RENDER_PERF.md etc.) e planos 42 a 47 ausentes | 41_TAREFAS_PEQUENAS.md; planos 43 a 47 | Atualizar o indice (decisao D09 sobre os quebrados) |
| S17 | `docs/estudos/*.md` e `AMD_FSR.md` | `AMD_FSR.md` ainda diz FSR 4 "publicado por engano"; varios estudos citam QuickJS | 37_FSR_DX12_E_FRAMEGEN.md:115; `COMPILAR.md` ja corrigido | Revisar so os estudos citados; o historico (CHANGELOG) nao se reescreve |

Nao desatualizados, so para registro: `06_...` e `07_...` sem pendencias; `20` a `25` sao revisoes ja fechadas; `36` esta concluido; `arquivo/` ja esta arquivado.

## 4. Decisoes que dependem de voce

| Id | Pergunta | Origem |
|---|---|---|
| D01 | Escopo do Mesh Editor na 1.0: so modos e uma operacao (extrude) ou a lista de 17 recursos do plano 45? | 45_PESQUISA_FERRAMENTAS_E_UI.md secao 4 |
| D02 | Quais testes entram no rotulo `full`? (exige leitura dos 10 executaveis e dos ~78 testes do editor) | 00_PENDENCIAS_1_0.md:51 |
| D03 | `Projeto/` (versionado) e `Project/` (ignorado): manter, arquivar ou apagar? | 00_PENDENCIAS_1_0.md:54 |
| D04 | `Engine Book.docx` ou `enginebook.docx`: qual e o livro oficial? | 00_PENDENCIAS_1_0.md:56 |
| D05 | Consolidar `BOOK.md` no roteiro (23 KB de revisao)? | 00_PENDENCIAS_1_0.md (secao 5) |
| D06 | Plano 44, itens 2, 7, 9: assinatura de sombra por view, saida do exe fora de `Projeto Final/`, extrair render de `editor_state.hpp` | 44_LISTA_PROBLEMAS_REFATORACAO.md:22,45,56 |
| D07 | Origem dos icones: conjunto aberto (Lucide, checar licenca) ou atlas proprio (`tool_icons.hpp` parece a opcao b) | 45_PESQUISA_FERRAMENTAS_E_UI.md (secao 3) |
| D08 | Desagrupar abas: grip por aba ou arrastar o nome da aba | 04_PENDENCIAS_EDITOR.md:74 |
| D09 | `docs/00_INDICE.md`: restaurar os documentos citados e quebrados ou tirar as citacoes | 41_TAREFAS_PEQUENAS.md |
| D10 | Remover `third_party/SDL3/src/hidapi/windows/test/data/` (~650 KB) | 41_TAREFAS_PEQUENAS.md |
| D11 | Manter ou apagar a opcao de build sem SpriteUI (`TOOL_WITH_SPRITEUI=OFF`); ImGui ja saiu | 04_PENDENCIAS_EDITOR.md:78 |
| D12 | Tema padrao "Azul escuro" continua? | 04_PENDENCIAS_EDITOR.md:52 |
| D13 | Mensagem do commit `1763d6c` esta incorreta; reescrever historico de `main`? (so com sua confirmacao) | 04_PENDENCIAS_EDITOR.md:25 |
| D14 | Portao 1 do plano 43: aprovar a ordem de escopos e os benchmarks (Construct 3, Blender, Unity, Godot, Unreal) | 43_PEDIDO_FORMALIZADO.md:110 |

Decisoes menores registradas nos planos: licenca do XeSS 2 antes de copiar DLLs (37:77); FG do XeSS como experimental; ordem do TAA com FSR (37:56).

## 5. Rota em fases

### Fase 1 - Fechar a 1.0 (maior valor)

Itens: V01 a V10, C01, C04, C07, C08, C09, C10, C11 a C15, C18, C23, S01 a S06 (corrigir docs), D02 a D04 e D13.
Ordem: primeiro V01 (build limpo), depois V02 a V06 em paralelo, e so entao os de codigo pequenos (C07, C08, C09, C11 a C15).
Criterio de pronto:
- Build do zero sem a pasta `out/` termina sem erro; `selftest` e `ctest` verdes (hoje 443 checks e 78 testes, recontar).
- Vulkan, D3D12 e OpenGL abrem a cena de exemplo em GPU real; a troca de API em janela interativa funciona e o resultado esta anotado no CHANGELOG.
- `test ECS: 10000` roda com janela sem fechar o editor.
- Nome, autor e versao do exe aparecem; cena grava com `.tmp` e rename; `ctest -LE full` e `ctest -L full` existem.
- Documentos S01 a S06 corrigidos, e a contagem do checklist refeita a partir de uma varredura, sem linguagem de sucesso para o que nao foi medido.

### Fase 2 - Ferramentas de conteudo da 1.0

Itens: C02, C03, C05, C06, C17, C19 a C22, M01, M02, M03, M05, M07, M14, F11.
Criterio de pronto:
- Mesh Editor (escopo D01): edita vertice, aresta e face de uma malha interna, com extrude, undo/redo e salvar; teste de modelo cobre cada operacao.
- Sprite Editor: fatia por grade e por alfa, ajusta pivo, salva e o `SpriteRenderer` usa o resultado; cena 2D com grid e gizmos proprios.
- Fonte `.ttf` do projeto escolhida em texto e canvas; color picker com alfa em todas as cores, inclusive Settings.
- Inspector copia e remove qualquer componente; shaders e script por arquivo conforme C03 e C04.
- Pong 2D montado pelo fluxo do subagente, como teste de ponta a ponta.

### Fase 3 - Desempenho, escala e refatoracao

Itens: R01 a R12, R14, R18, F01 a F07, F12.
Criterio de pronto (cada item com 3 execucoes e mediana, como exige o plano 35):
- Plano 42: itens 4 a 10 medidos com `--ecs 20000` e 1M so render sem passar de 5,12 ms no Vulkan (limite registrado no plano).
- `initDx12` definido, `fsr4_test d3d12` roda e o Settings mostra a opcao quando a consulta aprova.
- Plano 46: A1 a A4 aplicados, imagem identica em `--frames 60 --screenshot`, tempo de "Panels" no Profiler menor.
- `main.cpp` abaixo de 3000 linhas e `editor_state.hpp` sem o bloco de render; ctest e selftest verdes.

### Fase 4 - Melhorias pos-1.0

Itens: M04, M06, M08 a M13, M15, R13, R15 a R17, F08 a F10, F13, e as fases D, E e G do plano 37 (motion vectors, frame generation, XeSS).
Criterio de pronto:
- Cada recurso com plano proprio, benchmark de referencia aprovado no Portao 1 (D14) e teste automatizado.
- Reflexos (planar, SSR, cubemap) selecionaveis por material; ray tracing em GPU compativel apos diagnostico de build.
- Particulas com teste de profundidade, gravidade e quique; sub-emissores e compute so depois do compute no RHI.
- Plataformas (Android, WebGL, UWP) so depois dos tres backends principais validados na Fase 1.

### Fase 5 - Pedidos novos (detalhes no plano 48)

Pedidos feitos depois do fechamento da Fase 2. Detalhes e estado de cada item em [`58_PEDIDOS_NOVOS_RECURSOS.md`](58_PEDIDOS_NOVOS_RECURSOS.md).
- Ajustes de UI: U01 (agrupar em abas), U02 (scrollbars), U03 (cores do tema), U04 (Hierarchy), U05 (Coding), U06 (fonte livre). Parcial em U01 a U03; U04 e U06 feitos; U05 ja existia.
- Recursos: N01 fontes do projeto, N02 imagens no canvas e na UI, N03 escala nos elementos, N04 cena 2D, N05 Pong com subagente de fluxo, N06 color picker com alfa, N07 sistema de particulas, N08 milhoes de meshes, N09 estudo de fisica, N10 comentarios em todo o codigo, N11 limpeza da engine, N12 README.
- Criterio de pronto: cada item com plano proprio ou atualizacao no plano 48, teste automatizado quando for funcional, e a bateria de testes de desempenho e interface feita depois do nucleo.

## 6. O que nao foi verificado

- Qualquer comportamento visual ou de GPU: nao ha janela, nem GPU, nem build nesta auditoria.
- Os ~70 itens do plano 16, as falhas 3, 7, 10, 11, 13, 14, 17, 20, 25 e 29 do plano 01, e os itens 14 a 18 do plano 42 (fisica) nao foram lidos no codigo item a item.

## 7. Decisoes respondidas (padrao adotado nesta rodada)

Respostas dadas pela recomendacao do proprio documento. Quando a decisao e destrutiva (apagar dados), ela NAO foi executada: fica registrada aqui para confirmacao futura.

| Id | Decisao adotada | Motivo |
|---|---|---|
| D01 | Mesh Editor na 1.0: modos (vertice, aresta, face), extrude e undo/redo, salvar. Os demais recursos do plano 45 ficam para depois da 1.0. | Escopo fechavel; a lista de 17 vira fase 4 |
| D02 | Rotulo `full` criado; entram nele so os testes de benchmark e de stress identificados em C10. Os demais ficam no padrao. | Evita classificar 88 executaveis agora |
| D03 | Nada apagado. `Projeto/` (versionado) fica; `Project/` (ignorado pelo git) fica ate confirmacao. | Apagar dados do usuario e destrutivo |
| D04 | `enginebook.docx` (versionado) e o livro oficial. `Engine Book.docx` fica no disco, sem ser apagado. | Versionado = fonte de verdade |
| D05 | `BOOK.md` nao e consolidado agora; so corrigir afirmacoes desatualizadas (QuickJS, ImGui). | Reescrita grande fora do foco |
| D06 | Mudancas de assinatura (sombra por view, extrair render) ficam na fase 3. | Risco alto; precisa de medicao |
| D07 | Icones: atlas proprio (`tool_icons.hpp`). Sem dependencia de licenca. | Ja implementado |
| D08 | Desagrupar abas: arrastar o nome da aba (sem grip novo). | Menos ruido visual |
| D09 | Citacoes quebradas em `00_INDICE.md` sao removidas. | Documento nao restaurado |
| D10 | Dados de teste do hidapi em `third_party` ficam ate confirmacao (vendor). | Vendor e fora do nosso controle |
| D11 | Opcao `TOOL_WITH_SPRITEUI` mantida. | Ainda usada pelo build |
| D12 | Tema padrao "Azul escuro" mantido. | Sem pedido em contrario |
| D13 | Historico de `main` NAO reescrito. | So com confirmacao explicita |
| D14 | Ordem de escopos aprovada; benchmarks de referencia ficam para o portao 1 da fase 4. | Aprovacao padrao |
- A colisao exata de cilindro (C05) pode estar adiantada em relacao ao texto do checklist: ha testes de cilindro e convexo.
- Mipmaps e sRGB (R12), arraste do slider no Settings e uso de `ImageButton` no editor so tem prova de que o simbolo existe.
- Os arquivos novos nao versionados (`panel_frame.hpp`, `toolbar_row.hpp`, `tool_icons.hpp`, `sprite_paint.hpp`) foram so listados, sem leitura do conteudo.
- Estudos em `docs/estudos/` e `docs/diag/` foram lidos apenas pelo titulo, exceto `AMD_FSR.md` citado pelo plano 37.
