> **Versão antiga, guardada em 23/12/2026 antes da reestruturação. Não usar.** O plano atual é [docs/planos/05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md](../../planos/05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md). Os links do texto abaixo são os originais e partem de `docs/planos/`.

# 05 — Plano de Ferramentas do Editor, Editores Especializados & Recursos Futuros

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - Feito: Mesh Editor com PolyMesh (`apps/editor/mesh_poly.hpp`, teste `test_mesh_poly.cpp`); ponte MCP; busca no Dropdown (entrou no build depois deste texto); ordem de desenho de sprite (`components.hpp`, `editor_state.hpp:2611`).
> - Falta: decal (não há `DecalComp`); exemplo Pong (`samples/` tem só `Animator/` e `Projeto/`); animação esqueletal (ver [plano 10](10_PLANO_ANIMACAO.md)).
> - Áudio: a engine usa a Principia Sound System desde 22/12. HRTF, oclusão, Doppler e reverb já existem na biblioteca, mas o editor ainda não os oferece.

> **Escopo:** Consolidação concisa de todos os itens pendentes (não obsoletos) de UI/Canvas, modo 2D e fluxo Pong, Mesh Editor e Sprite Editor (`1.0` bugs + `pós-1.0`/`depois`), Level Maker, pipeline de assets/animação/áudio/scripting/navegação, limpeza/documentação e ferramentas de IA 100% locais.
>
> **Fontes consolidadas:** `13_FUNCIONALIDADES_FUTURAS.md`, `15_RECURSOS_DE_REFERENCIA_E_LEVEL_MAKER.md`, `45_PESQUISA_FERRAMENTAS_E_UI.md`, `49_FLUXO_CRIACAO_PONG.md`, `53_PLANO_FERRAMENTAS_MESH_E_SPRITE_EDITOR.md`, `56_RAYTRACING_POS_EFEITOS_E_GIZMOS.md` (seção 6), `58_PEDIDOS_NOVOS_RECURSOS.md` e `77_PLANO_IA_LOCAL.md`.

---

## 1. UI de Jogo (Canvas), Modo 2D, Pong & Polimento do Editor

### 1.1 Pendências de Canvas, Fontes, Cores e SpriteUI (docs 13, 15, 38, 45, 58)

| Item | O que falta implementar | Critério de Fechamento |
|---|---|---|
| **Fontes do Projeto (`N01` / `13.a`)** | Registro multi-fonte (`project_fonts.hpp`, `text_atlas_set.hpp` indexado por `(fonte, tamanho)` com orçamento/despejo), campo `font[160]` em `UiElem`/`CanvasComp`, botão `Browse font`, inclusão no exportador e fallback seguro para fonte embutida. | Trocar fonte em Runtime/Scene/Game sem reiniciar; fonte ausente/corrompida avisa sem travar; `Profiler` mostra memória dos atlas. |
| **Color Picker Completo (`N06` / `13.h`)** | Garantir popup único RGBA (`color_popup.hpp`) em todos os campos com efeito real de alfa (materiais, partículas, Canvas), paleta salva em `project.json` e retrocompatibilidade de JSON antigo sem alfa. | Hex de 6 e 8 dígitos nos dois sentidos; zero barras RGB residuais sem motivo. |
| **Escala Individual & Texto Dinâmico (`13.d`, `49`, `58`)** | Escala por elemento individual dentro do Canvas sem refazer layout vizinho (`hit-test` na área escalada), setter de texto de UI no ABI de script (`native_script_api.hpp`), ação de narrativa para texto e substituição de variáveis (`{score}`). | Animar escala de elemento via script com zero reconstruções de layout; placar atualiza ao vivo em Play. |
| **UI Madura de Jogo (`15.2.3`)** | Layout groups automáticos (horizontal, vertical, grade), texto rico (negrito/cor/ícone inline), data binding de variáveis, tooltips de jogo e localização in-game (estender `i18n.hpp` além do editor). | Menus/inventários responsivos em múltiplas resoluções e troca de idioma em runtime no jogo exportado. |
| **Polimento da UI do Editor (`38`, `45`, `58`)** | Verificação visual no editor aberto do tema claro (`theme_colors::Active()`), docking por abas (`U01`) e scrollbars (`U02`); exibir `spriteui_diagnostics` no modo GPU; evitar reupload completo do atlas (4 MB) em `uploadMaterialThumb`; adotar atlas de ícones tintáveis (`IconButton`/`ImageButton`, 9-slice, header padrão — doc 45 sec. 3). | Zero regressão visual no tema claro; miniaturas sem pico de upload. |
| **Reordenar abas arrastando (lote 2026-12-17)** | Arrastar uma aba na horizontal dentro da barra da leaf muda a ordem (ao vivo, cruzando o meio da célula vizinha); sair da faixa do cabeçalho devolve ao arraste de destacar/re-docar. `dock_host.hpp` + método `moveTabTo` no modelo de dock (`DockInteraction.hpp`). **Em andamento neste lote** (não buildado). | Reordenar sem destacar/fechar por engano; ordem persiste na serialização do layout. |
| **Busca + scrollbar + ícones nos dropdowns; contorno de seleção desligável; ícones de asset (lote 2026-12-17)** | FEITO (não buildado): busca com filtro nos combos (Settings + Inspector), scrollbar visível, nota musical/boneco para som/animação, toggle do contorno de seleção, 2 correções de texto sobreposto (Shader Nodes, barra de status). | Validar no build único do lote. |
| **Toggle MCP / janela MCP Server** | **Feito (lote 2026-12-20):** janela `Window > MCP Server` (`mcp_panel.hpp`) com estado do servidor do Console, Start/Stop, "ligar ao abrir o editor" salvo nas configurações, ferramentas expostas e blocos JSON (Claude Desktop/Claude Code e Antigravity/Gemini CLI) com botão Copiar (sem exibir o token da sessão). | Release compilado; selftest 1134 checks, 0 falhas; ctest 136/137 (so o gpu_test_opengl, falha antiga); occlusion_test vulkan passou 3/3 (pose frente: GPU 72/72, antes 0/72) e d3d12 passou |
| **Dropdowns com rolagem e busca; nomes na janela Scenes (lote 2026-12-20)** | **Feito:** `Dropdown` da SpriteUI ganhou altura máxima de 12 linhas, barra de rolagem arrastável, roda do mouse, teclado e campo de busca acima de 12 itens (Settings, `+ Create` da Hierarchy, combos do Inspector e menu de criar nó do Shader Nodes). Janela Scenes corta nomes de assets com `"..."` e mostra tooltip com o nome inteiro. | Release compilado; selftest 1134 checks, 0 falhas; ctest 136/137 (so o gpu_test_opengl, falha antiga); occlusion_test vulkan passou 3/3 (pose frente: GPU 72/72, antes 0/72) e d3d12 passou |

### 1.2 Modo 2D & Fluxo Completo Pong 2D/3D (docs 13, 49, 58)

- **Fechamento do modo 2D (`N04`):** aplicar `SpriteRenderer::order` no renderizador para controle de camadas 2D, implementar pivô de sprite no gizmo, impedir criação/processamento de entidades de luz quando em perfil 2D, e escolher explicitamente modo 2D/3D na criação de nova cena.
- **Fluxo completo do Pong (`N05`, doc 49):**
  - Tool `Move` com escolha de plano (`XY` vs `XZ`);
  - troca de cena e reinício de partida acessíveis via script/narrativa;
  - validar colisor `Auto` de `Sprite` e confirmar/documentar se jogos exportados com scripts `.tool.cpp` exigem MSVC ou carregam apenas as DLLs pré-compiladas;
  - versionar projetos de exemplo **Pong 2D** e **Pong 3D** acessíveis por botão de exemplos com teste automatizado de roteiro (`abrir -> Play N frames -> conferir placar -> exportar`).

---

## 2. Mesh Editor & Sprite Editor — Correções `1.0` e Backlog `pós-1.0`

### 2.1 Reparos Obrigatórios da `1.0` — Mesh Editor & Visual (doc 56 sec. 6, doc 53 sec. 6.5)

> **Mesh Editor em 23/12:** Link/More/Less nos três modos, Delete no modo Aresta e Loop Cut pela seleção foram corrigidos no [processo 001](../../processos/001_MESH_EDITOR.md), junto com as operações que abriam a malha. Hide/Unhide/Isolate, `Alt+A`, prévia de modificadores e a conferência na tela estão no [processo 002](../../processos/002_MESH_EDITOR_FLUXO.md).

- **Gizmo interativo + Caixa de seleção (`P3a`):** reutilizar `scene_view_model.hpp` (`Mode`, `Handle`, `hitTest`, `dragEdit`) dentro de `mesh_editor_panel.hpp`; adicionar seleção por retângulo (arrasto > 4 px fora do gizmo, com `Shift` soma / `Ctrl` subtrai / `Esc` cancela); aplicar prévia em memória durante o arrasto (`ed.meshPreview`) e gravar **exatamente 1 arquivo de histórico** (`meshEditCommit`) ao soltar. Teclas `G/R/S` trocam o modo do gizmo.
- **Ferramentas mortas e bugs da `1.0` (`P3b`):**
  - ligar casos faltantes: `Select None` (`Alt+A`), `Hide/Unhide/Isolate` (`H`/`Alt+H`/`Shift+H` com máscara `meshHidden[3]`), `Dissolve` (`X`);
  - corrigir `Link/More/Less` para atuar em Arestas e Faces (não apenas vértices), `Delete` no modo Aresta apagando faces ligadas à aresta, e `Loop Cut` orientado pela seleção em vez de plano fixo em `Y = 0`;
  - fazer `Wireframe` (desenhar todas as arestas no overlay em qualquer modo), `X-Ray` desligado (ocultar elementos de faces de costas no overlay) e `UV Checker` (textura xadrez na prévia, ou desabilitar com tooltip caso o renderer não permita override local) funcionarem de fato;
  - suportar `Cursor 3D` como pivô real em `computePivot` em vez de `(0,0,0)` fixo.
- **Reforma visual das 4 zonas & Ícones (`doc 53 sec. 6.5`):** aplicar hierarquia visual nas janelas *Edit Sprite* e *Edit Mesh* (topo `34 px`, trilho esquerdo `42 px` com botões `28×28 px`, painel direito `228 px`, painel inferior recolhível `26/96 px`) e substituir traços simples em `apps/editor/tool_icons.hpp` por ícones geométricos legíveis em `16–24 px`.

### 2.2 Evolução `pós-1.0` e `depois` — Mesh Editor (doc 53 sec. 1)

- **Migração de topologia para Half-Edge / BMesh:** habilitar operações que exigem conectividade arbitrária — *Knife* (`K`), *Bisect*, *Bridge*, *Spin*, *Screw*, *Triangulate*, *Tris to Quads* (feito em 23/12, falta conferir na tela), *Extrude Individual*, edição proporcional com queda, *Align to Normal*, *Flatten* e seleção por contorno/similares.
- **Modificadores, UV, Pintura & LOD:** *Subdivision Surface* (Catmull-Clark), *Solidify*, *Array*, *Bevel* modificador, *Weld*, *Simple Deform*, *Lattice*, *Displace*, *Shrinkwrap*; *Auto Smooth* por ângulo; régua, ângulo, área/volume e imagens de referência ortográficas; *Mark/Clear Seam*, *Unwrap*, *Smart UV Project*, *Pack Islands*, *Texel Density*; pintura por vértice, pintura de textura UV em camadas com máscaras, *weight paint* (pós-skinning) e geração de LOD na aba Estatísticas.

### 2.3 Evolução `pós-1.0` e `depois` — Sprite Editor (doc 53 sec. 2)

- **Fatiamento, Pivô & Colisão 2D:** fatiamento por componentes conectados, dividir/mesclar recortes, *Trim* de borda transparente, pivô por quadro e âncoras de UI; geração de colisor poligonal pelo contorno do alfa (Douglas-Peucker + edição manual de vértices + casco convexo + múltiplos colisores + *tight mesh* + validação de polígonos degenerados).
- **9-Slice, Animação & Atlas:** editor interativo de bordas *9-slice* com preview e tiling; linha do tempo de clipes (duração por quadro, loop/ping-pong, *onion skin*, preview ao vivo, tags de animação, exportação JSON de clipes e importação de sequência PNG); pintura avançada (formas, *dithering*, simetria, *pixel perfect*, modos de mesclagem, *lock alpha*, ajustes de cor e contorno automático); empacotamento em **Atlas** (padding, potência de 2, mapa JSON).

---

## 3. Level Maker, Mundo, Pipeline de Assets & Partículas Avançadas

### 3.1 Prefabs, Level Maker & Ferramentas de Cena (docs 15, 72, 77)

1. **Prefabs, Variantes & `StaticModelAsset` (`P0`, doc 15 & 72):** arquivo de prefab reutilizável com herança/overrides e representação compacta de modelos estáticos importados para evitar explosão de centenas/milhares de entidades ECS por arquivo FBX.
2. **Snapping Configurável & Edição em Lote (`P0`, doc 15):** passo de grade configurável, snap por vértice/superfície, multisseleção completa entre Hierarchy e Viewport com edição conjunta no Inspector e painel de histórico visual de Undo.
3. **Level Maker V1 (`doc 15 sec. 3`):**
   - Medir primeiro no profiler custo de triangulação, geração de colisão estática e *ray picking* (1k–50k faces, usando BVH se necessário).
   - Criar componente próprio de malha editável (separado de `VoxelChunk`, reusando padrão de `revision` e colisão estática): primitivas paramétricas (**caixa, rampa, cilindro, cunha**), seleção por face, mover/extrudir com snap à grade, colisão cozida ao vivo em segundo plano, undo integrado e exportação para malha final.
   - V2: pilha de modificadores não destrutivos, edição simétrica, kits modulares alinhados à grade (sobre Prefabs), arcos, boolean, edição de vértice/aresta e UV manual.
4. **Terreno, Streaming, Decals & LOD Automático (`doc 15`, `77`):**
   - Terreno contínuo por *heightmap* + pintura de camadas de textura + vegetação + erosão hidráulica na GPU;
   - Level streaming / cenas aditivas por distância; Decals projetados em superfícies;
   - **LOD Automático na Importação (`Q-200`, doc 77):** gerar cadeia `100/50/25/12%` via `mesh_simplify.hpp` dentro do cache `.tmc`, com troca por tamanho projetado na tela + histerese e controles no Inspector.

### 3.2 Pipeline de Assets, Materiais & Sistema de Partículas (docs 13, 15, 58)

- **Assets (`15.2.4`):** IDs estáveis (**GUID** + arquivos `.meta`) imunes a renomeação/movimentação, grafo de dependências entre assets (para exportação mínima e remoção segura), configurações de importação por textura (compressão BCn, sRGB, mipmaps, filtro), importação completa de texturas embutidas no glTF/FBX.
- **Materiais (`.tmat`) & Pós-Processamento (`13.g`, `15.2.5`):**
  - **Feito (lote 2026-12-20 — Shader Nodes em materiais):** material ganhou `"shaderGraph"` e `"bakeRes"` (padrão `512`). O grafo é assado na CPU (`shader_bake.hpp`, `BakeCache`, `Time = 0`) em texturas de albedo+opacidade e normal, com rugosidade/metálico/emissão pela média do grafo, valendo em todos os backends, RT e GI. Inspector ganhou campo de arquivo, resolução e botão para abrir no editor de nós. "Shader Graph" renomeado para "Shader Nodes" (`.shadernodes.json`, mantendo leitura de `.shadergraph.json`).
  - **Próximos passos (item 3):** mapas por pixel de rugosidade, metálico e emissão no PBR; grafo animado (`Time`) com pipeline dedicado por grafo na GPU; biblioteca de materiais compartilhados e volumes/pilha configurável de pós-processamento por zona.
- **Partículas Avançadas (`N07` / `13.f`):** evoluir além dos passos atuais (quads/cubos/esferas com `drawMany` e `mat` por efeito) para material compartilhado com textura, pool SoA ECS para milhões de partículas, tipos dedicados (faíscas com rastro, fumaça/nuvens ordenadas com alfa, fluidos em grade espacial), simulação/ordenação na GPU e VFX Graph.

---

## 4. Animação, Navegação/IA, Áudio, Scripting, Export & Manutenção

- **Animação Esquelética (`Q-201`, P0 doc 15 & 77):** importar esqueletos, pesos de *skin* e clipes de animação de FBX/glTF; *skinning* na GPU (vertex shader / compute), componente `Animator`, máquina de estados de animação (FSM), *Blend Trees*, animação por keyframes de propriedades, *Timeline/Sequenciador* para cutscenes e *IK*.
- **Navegação & IA Clássica (`15.2.10`, `77`):** geração e consulta de *Navmesh*, agentes com desvio local, árvore de comportamento / FSM para NPCs e módulo de pedestres/tráfego (*flow field* + RVO no ECS).
- **Áudio (`15.2.7`):** evoluir áudio 3D com HRTF, oclusão simples, efeito Doppler, eventos sonoros, *reverb* e filtros por zona.
- **Scripting & Coding (`15.2.8`):** depurador (breakpoints / inspeção passo a passo), hot reload multiplataforma (Linux além do MSVC Windows), expor `InputMap` (`ed.axis`), gerador automático de documentação da API de scripts e *Visual Scripting* (P2 futuro).
- **Build, Distribuição & Acessibilidade (`15.2.12–14`):** empacotamento comprimido de assets em arquivo único, suporte a gamepad verificado/completado, remapeamento de entrada funcional no jogo exportado, opções de acessibilidade (escala de UI, filtros de daltonismo, legendas), sistema de plugins, integração VCS / merge determinístico de `.scene.json` e plataformas adicionais (Web/Mobile).
- **Qualidade, Documentação & Limpeza do Repositório (`58 N10–N12`):** varredura por diretório removendo código morto/arquivos duplicados (`N11`), revisão de comentários PT-BR em arquivos pendentes (`N10`), e atualização do `README` com capturas recentes e matriz honesta do que funciona (`N12`).

---

## 5. Ferramentas de IA 100% Locais (doc 77)

> **Regra de arquitetura:** O Google Colab / PyTorch serve **exclusivamente** para treinar ou ajustar pesos; toda inferência roda **localmente na engine** (alvo de hardware de referência: RX 6500 XT 8 GB, sem núcleos dedicados de matriz, ~144 GB/s).

1. **Denoiser Neural de Ray Tracing (`Q-199` — experimento com portão de corte estrito):**
   - **Pipeline:** capturar pares noivos via comando `rt.dump` (`GI/AO ruidoso 1 frame + normal + profundidade + albedo` vs referência multi-frame acumulada em múltiplas câmeras) -> treinar KPN minúscula (3 convs 3×3 de 8 canais, ~3,2k MAC/px, FP16 fundida em um único dispatch na meia resolução `960×540`) -> exportar pesos binários -> inferência em **HLSL compute puro** atrás de `Settings` (`rtDenoise = Neural`).
   - **Portão de corte obrigatório (não integra se falhar qualquer critério):** qualidade superior ao bilateral atual (`PSNR`/`SSIM` sobre referência acumulada), custo GPU **`<= 1.0 ms` em 1080p** na RX 6500 XT e **zero *ghosting*** em órbita (`perf.bench`).
2. **Mocap Local por Câmera ou Vídeo (`Q-202` — depende de `Q-201` Animação Esquelética):**
   - Entrada via webcam (Media Foundation) ou arquivo de vídeo -> modelo leve de pose 3D (família MediaPipe/RTMPose via ONNX Runtime DirectML ou HLSL compute) -> *retarget* com IK simples + suavização temporal para esqueleto humanoide -> modos **"ao vivo"** e **"gravar clipe"** no projeto.
3. **Outras Ferramentas Locais Registradas (sem data):**
   - Geração local de mapas PBR (*normal*, *roughness*, *AO* sem emenda) a partir de foto;
   - conversor **imagem -> modelo 3D** em janela dedicada (modelos abertos compatíveis com 8 GB de VRAM);
   - **autocomplete local de código** no painel Coding (modelo pequeno quantizado com LoRA ajustado no Colab).

---

## 6. Lote 2026-12-16 — Pedidos do Usuário (Editores, Mesh na Cena, Referências, Animação, Rigging, MCP)

> Planejado com Opus em 2026-12-16. Execução por subagentes Sonnet (lógica) / Haiku (mecânico), cada prompt iniciando pela skill `ponytail`. Regra de build mantida: editar tudo, **um** build Release por onda no PowerShell (`cmake --build out --config Release --parallel 5 -- /nr:false /v:m /p:CL_MPCount=2`), editor fechado, nunca dois builds juntos — por isso a execução é em **ondas sequenciais com conjuntos de arquivos disjuntos**. Testes de estresse ficam para uma bateria após o core (regra do usuário); cada onda fecha com `--selftest` + teste pequeno direcionado (baseline `1110 checks, 0 failed`; `gpu_test_opengl` é falha pré-existente conhecida).

### 6.1 Referências pesquisadas (base do design)

- **ProBuilder (edição de malha na cena):** modos Object vs Element (Vértice / Aresta / Face); as ferramentas mudam conforme o tipo de seleção; *Extrude* = `Shift`+arrastar o gizmo; também *Bevel*, *Insert Edge Loop*, *Smart Subdivide*, *Inset* (`Shift`+escala).
- **Aseprite (sprite):** linha do tempo de quadros/cels, *onion skin*, grupos de camadas, *tags* de animação, *slices*, exportação de *sheet*/GIF, modos RGBA/Indexado.
- **Unity Animator (animator graph):** *State* contém um clipe **ou** uma *Blend Tree*; *Transition* define duração do blend + condições por parâmetro + *exit time*; *Any State* replica uma transição para todos os estados; *Blend Tree* 1D/2D mistura movimentos similares por peso.
- **Rigging esquelético:** malha (skin) + árvore de ossos (cada osso = transform relativo à *bind pose* + pai); *skin weights* por vértice (<=4 ossos, normalizados para 1.0); *skinning* linear na GPU por *matrix palette* no vertex shader; FK vs IK (efetor final). Fluxo: terminar malha -> montar ossos -> *bind* -> *weight paint* -> testar.
- **MCP embutido:** `stdio` para subprocesso local, *Streamable HTTP* para servidor embutido no app; registrar ferramentas por handler; sob `stdio` o stdout e o protocolo (logs vao para stderr/arquivo). **Na build usaremos stdio + o pipe nomeado existente do console (SEM TCP), por politica de seguranca do projeto** — ver o comentario de topo de `console_server.hpp` (pipe com DACL por usuario; TCP em loopback deixaria qualquer processo do PC bater na porta).

### 6.2 Mapeamento pedido -> documento -> arquivos

| # | Pedido do usuário | Já nos docs? | Arquivos-base (reúso) | Onda |
|---|---|---|---|---|
| 4 | Sinalização clara do selecionado **na cena** (contorno/cor) | **Novo** (Hierarchy já tem `rowSel`; falta na viewport) | `view_overlays.hpp`, `scene_view_panel.hpp` | 1 |
| 5 | Olho oculta os **filhos** junto | **Novo** (hoje `ToggleHidden` por objeto) | `hierarchy_model.hpp`, `mesh_visibility.hpp`, host (apply) | 1 |
| 6 | Campos de **referência** por arrastar (objeto/material/imagem) | Parcial (3.2 Assets GUID; `DragDrop` já existe) | `inspector_panel.hpp`, `inspector_model.hpp`, `components.hpp`, `assets_panel.hpp` | 2 |
| 9 | **MCP na build** (IA p/ usuário final) | **Novo** (hoje só `--console-server` no dev) | `console_server.hpp`, `console_proto.hpp`, `cli_args.hpp`, `main.cpp`, Settings, novo `mcp_bridge.hpp` (stdio) | 3 |
| 1 | Melhorar **Sprite Editor** (visual + uso) | Sim (2.1 + 2.3) | `sprite_editor_panel.hpp`, `sprite_slicing.hpp`, `sprite_paint.hpp`, `sprite_anim.hpp`, `tool_icons.hpp` | 4 |
| 2 | Melhorar **Mesh Editor** (visual + uso) | Sim (2.1 + 2.2) | `mesh_editor_panel.hpp`, `mesh_edit.hpp`, `mesh_poly.hpp`, `tool_icons.hpp` | 4 |
| 3 | Editar **mesh na cena** (ProBuilder) | Parcial (2.1 P3a + 3.1.3) | `mesh_editor_panel.hpp`, `scene_view_model.hpp`, `view_overlays.hpp`, `viewport_tools.hpp` | 5 |
| 7 | **Animator Graph** (nodes + arquivo + componente) | Parcial (seção 4 — Q-201) | `shader_graph_panel.hpp`/`shader_graph.hpp` (reúso), novo `engine/anim`, novo painel | 6 |
| 8 | **Rigging** esquelético + skinning | Parcial (seção 4 — Q-201) | novo `engine/anim` (skeleton, skinning GPU), integração mesh editor | 7 |

### 6.3 Design dos itens novos/afinados

**(3) Editar mesh na cena (MVP feito — Onda 5).** Botões *Object / Vertex (1) / Edge (2) / Face (3)* na barra da Scene (com um objeto de malha selecionado). Em Vertex/Edge/Face a malha é editada na posição real, com a câmera da Scene: os elementos são projetados por `buildMeshOverlay` (mesmo cálculo do Mesh Editor isolado, que continua igual), clique/caixa (`Shift` soma, `Ctrl` subtrai), gizmo `G/R/S` e `Shift`+arrastar a alça = *Extrude* de faces (operador modal `meshOp`). `ScenePanel` só acha os gestos; `applyMeshRequests` aplica (prévia em memória, passo no anel `meshRing`, **um** `meshEditCommit` ao sair/salvar via `meshPolyFlush`). `Esc` cancela o gesto, ou sai do modo. Adiado: *Extrude* de aresta, ferramentas novas de half-edge (Knife/Bisect/Bridge), UV, modificadores; verificação visual em janela.

**(4) Contorno de seleção na cena.** Indicador visual claro do objeto selecionado na viewport (contorno por aresta ou realce de cor), reusando o desenho de overlay de `view_overlays.hpp`. Custo zero quando nada selecionado; não atrapalha no Play. Escolher a opção mais barata que leia claro em tema claro e escuro.

**(5) Olho oculta filhos.** Visibilidade efetiva = próprio visível **e** nenhum ancestral oculto (modelo do Unity — não perde o estado individual do filho). Preferir calcular na consulta de visibilidade (uma função) a propagar flag; se a visibilidade for só flag armazenada, propagar para descendentes. O ícone do olho reflete o resultado.

**(6) Campos de referência (arrastar asset/objeto).** Alvos de *drop* no Inspector com o widget `DragDrop` do SpriteUI (já usado na Hierarchy). *Payloads*: `hier-entity`, `asset-material`, `asset-image`, `asset-mesh`. Arrastar um material da pasta de assets sobre um objeto/campo aplica a referência. Serialização por GUID/nome estável (casa com 3.2).

**(9) MCP na build.** Transporte **stdio** (`ToolEditor.exe --mcp`), uma **ponte fina** que reusa o **pipe nomeado + token** do `console_server` já existente (o projeto rejeita TCP de propósito; o pipe tem DACL por usuário). O modo `--mcp` não abre janela: fala MCP JSON-RPC 2.0 por linhas no stdout (logs em arquivo/stderr), descobre o editor em execução pelo `session-<pid>.json` em `%LOCALAPPDATA%\ToolEngine\console`, lê pipe+token e relaya cada `tools/call` como uma linha de comando do console (`{"id","token","cmd"}`), devolvendo `data`/`error` como resultado da ferramenta. Ferramentas MVP: `run_console_command` (expõe toda a superfície de comando) e `list_console_commands`. Reusa `console_proto.hpp` — não duplica lógica nem abre porta de rede. Uma opção em Settings liga o `console_server` (desligado por padrão). O usuário final aponta o cliente de IA para `ToolEditor.exe --mcp`. O jogo exportado fica para depois.

**(7) Animator Graph.** Reusa a infra de nodes do Shader Nodes (`shader_graph_panel.hpp`): tipos de node de animação — *State* (clipe ou Blend Tree), *Transition* (duração + condições de parâmetro + exit time), *Blend Tree* 1D/2D, *Parameter* (float/int/bool/trigger), *Entry*/*Any State*/*Exit*. Grafo salvo como **arquivo único** (`.toolanim`) e referenciado por um componente `Animator` na entidade. Runtime da FSM em `engine/anim` (data-driven, sem alocação por tick). IK depois.

**Onda 6b (parte 1 feita).** Componente `AnimatorComp` (Inspector: campo `.toolanim` por arrasto `asset-anim`, velocidade, valores dos parâmetros), `apps/editor/anim_play.hpp` (adaptador pose -> `Transform`: pos/rot Euler/escala) e instâncias no Play (`startAnimators`/`tickAnimators`). Exemplo: `samples/Animator/bob_spin.toolanim`. **Editor de nós (parte 2) adiado na época; hoje existe `animator_graph_panel.hpp`**: `shader_graph_panel.hpp` é monolítico e acoplado a pinos tipados/`sg::Op`/avaliação/exportação HLSL; só `node_layout.hpp` (autoLayout/fitView) é reaproveitável. Plano: painel novo `animator_graph_panel.hpp` com modelo puro `animator_graph_model.hpp` (Graph <-> posições/seleção), caixas State/Entry/Any/Exit arrastáveis, arestas = Transition (condições, duração, exit time), lista de parâmetros, abrir/salvar via `tool::anim::serialize` + `Editor::dropAnimGraph`. Fora de escopo: esqueleto/skinning/IK (Onda 7), blend tree 2D avançada, quaternion, floats expostos (ex.: variáveis de script).

**(8) Rigging + skinning.** Novo em `engine/anim`: `Skeleton` (árvore de ossos, bind pose), `SkinBinding` (pesos <=4/vértice normalizados), *skinning* linear na GPU (matrix palette no vertex shader) com fallback CPU. Autoria no editor: criar/editar hierarquia de ossos, *bind*, *weight paint* simples. Importação de esqueleto/pesos de glTF/FBX (casa com Q-201). O `Animator` (7) dirige o `Skeleton`.

### 6.4 Ondas de execução (sequenciais; 1 build cada; arquivos disjuntos)

| Onda | Conteúdo | Modelo | Risco |
|---|---|---|---|
| **1** | (4) contorno de seleção + (5) olho->filhos | Sonnet | baixo |
| **2** | (6) campos de referência drag-drop no Inspector | Sonnet | médio |
| **3** | (9) MCP na build (isolado: rede + ponte de comando + Settings) | Sonnet | médio |
| **4** | (1)+(2) reforma visual/ícones/usabilidade Sprite+Mesh Editor | Sonnet (lógica) + Haiku (ícones/mecânico) | médio |
| **5** | (3) edição de mesh na cena (ProBuilder) | Sonnet | médio-alto |
| **6** | (7) Animator Graph (`engine/anim` + painel de nodes) | Sonnet | alto (grande) |
| **7** | (8) Rigging + skinning GPU (pareia com animação) | Sonnet | alto (grande) |

Cada onda: subagente edita tudo -> **um** build Release (PowerShell) -> `--selftest` -> relato. A verificação visual (contorno, editores, gizmos na cena) em janela real fica registrada e é conferida no editor aberto antes de marcar a onda como concluída.

## 7. Lote 2026-12-18 — Estabilidade: Sprite Editor, Tela Inicial, Abertura de Projeto, Decal

Pedido do usuário (foco total em estabilidade): Sprite Editor não mostrava/pintava a imagem, câmera do Mesh Editor invertida,
abertura de projeto lenta, tela inicial feia e dividida em duas, objeto decal ("Stencyl") que se deforma com o mesh.
Ordem aprovada: Sprite Editor -> tela inicial -> abertura em segundo plano -> decal -> build + selftest + verificação visual.

### 7.1 Feito (código; buildado e conferido na tela onde indicado)

| Item | Causa raiz | Correção | Estado |
|---|---|---|---|
| **Sprite Editor: imagem branca, pintura invisível** | A vista usava o slot 4, mas `kViewSlots = 4`: `setView`/`bindView` descartavam o slot sem aviso (a pintura funcionava; o PNG salvo estava certo). | `kViewSlots = 5` (`spriteui_host.hpp`) + `static_assert(kSpriteSlot < kViewSlots)` (`sprite_editor_panel.hpp`). | Conferido em D3D12 (imagem nova + pincel ao vivo). |
| **Sprite Editor: cores tingidas ao pintar** | Véus translúcidos (célula atual amarela, slice verde) cobriam a imagem toda em modo pintura. | Véus só fora do modo pintura. | Código; entra no próximo build. |
| **Tela inicial quebrada/feia** | Larguras `Flex` em linha não são repartidas pela SpriteUI: cartão "Criar" vazava, campo de abrir sumia, segmentos espalhados. | Larguras calculadas (colunas, campos, segmentos); redesenho (skill unslop): cantos 16/12/8, campos com contorno e foco em acento, um único primário "Create project", cartão "Continuar de onde parou" com nome do projeto + filete de acento; textos curtos com tradução pt-BR/es; fundo da janela segue o tema. | Conferido na tela. Pendência: faixa vazia no rodapé do painel (reservada ao erro). |
| **Abria em CPU (quadros de 1,2 s)** | A tela inicial grava as configurações antes de a API subir; `apiRequested` padrão 0 gravava "Software". | `main.cpp`: `apiRequested` recebe a API de partida (ou -1 = automática). `editor_settings.json` do usuário corrigido para D3D12 (cópia em scratchpad). | Código. |
| **Shaders da Light Prism recompilavam a cada abertura** | Os 5 compute de clusters criavam o shader do HLSL direto (`LightPrism/.../DiligentDevice.cpp`), fora do cache de bytecode do RHI. | Cache de bytecode próprio (`DiligentDeviceOptions::bytecodeCacheDir`, chave = hash de todos os `.hlsl/.hlsli` + arquivo + entry + tipo de device), ligado pela ponte (`lightprism_bridge.cpp`) em `%LOCALAPPDATA%/ToolEngine/shadercache/lightprism`; `TOOL_SHADER_CACHE=0` desliga. | Medido: `cpu:lighting` do 2º quadro 775 -> 99-136 ms; quadro 1979 -> ~1240 ms. |
| **"Quadro 1" de ~1 s no spikes.log** | Era o tempo da criação do editor até o 1º quadro (abertura), não uma travada. | `profiler.hpp`: não registra o frameIndex 1. | Código. |
| **LODs da Entity Manager na thread principal** | `buildMesh` simplificava 3 níveis por malha de forma síncrona. | `EntityManager::setAsyncLods(true)` no editor: LOD0 imediato, cadeia em `std::async`, integrada em `takeUpdates` (`finishLods`). Teste `em_async_lods_arrive_later`; selftest do terreno espera com `finishLods(true)`. | Código ok, mas **não era o gargalo medido** desta cena (malhas fora da faixa de simplificação). Mantido por ser correto para cenas grandes. |

### 7.2 Abertura: resolvido o `em:material`, restante em aberto

- **Causa dos 640 ms de `em:material`:** um objeto simples da cena `Main` usa como normal map um PNG 4096x4096 de 26 MB
  (`Furey...baseColor.png`), decodificado na thread principal por `lib.texture` dentro de `materialFor`.
- **Correção (final, não workaround):** `AssetLib::textureAsync` decodifica em segundo plano (fila, até 4 threads) e devolve
  `nullptr` até chegar; `pollTextures()` integra uma vez por quadro em `prepareScene`; `textureArrivals()` entra na chave do `em_sync`
  (força sincronização completa, sem recriar a EM) e na assinatura da GI. `materialFor` usa o caminho assíncrono. Só com janela
  (`setAsyncTextures(!noWindow)`); selftest e benchmarks headless continuam síncronos. Selftest: 3 checks `async texture`.
- **Medido (D3D12, `Meu Jogo2`):** `em:material` 640 -> 1,9 ms; 2º quadro 1240 -> 655 ms; sem queda visível quando a textura chega.
- **Crash achado no caminho (pré-existente desde 17/12):** estouro de pilha no `amdvlk64.dll` ao criar pipelines Vulkan na troca de
  API do selftest. `/STACK:8388608` no `tool_editor`. Selftest 1130/0.
- **Restante do 2º quadro (655 ms):** `ui:Scenes` 134 ms, `cpu:lighting` 129 ms, `cpu:lighting to end` 173 ms, ~276 ms sem zona.

### 7.3 Próximos passos

1. Medir e atacar o restante do 2º quadro: `ui:Scenes` (1ª montagem da janela Scenes), `cpu:lighting` e a parte sem zona.
2. Objeto decal: `DecalComp` (textura, caixa, opacidade, tint) coletado como `LightComp`; `StructuredBuffer` de decais + atlas no
   `pbr.hlsl` (`PSMain`, antes da luz, projeção em caixa — acompanha a forma do mesh); setter no `GpuRenderer`; paridade GLSL (OpenGL).
3. Build único + selftest + verificação visual (tela inicial, Mesh Editor câmera+gizmo, Sprite Editor pintar sem tinta dos véus).
4. Remover os medidores `em:model/tex/register/material` se ficarem sem uso (os de fase podem ficar).

## 8. Lote 2026-12-20 — Shader Nodes nos Materiais, MCP Server, UI e Oclusão Vulkan

> Planejado pelo Gemini Neon, programado pelo Gemini Hydrogen (agentes em paralelo com arquivos separados) e revisado pelo Neon e pelo Claude. Verificação final: Release compilado; selftest 1134 checks, 0 falhas; ctest 136/137 (so o gpu_test_opengl, falha antiga); occlusion_test vulkan passou 3/3 (pose frente: GPU 72/72, antes 0/72) e d3d12 passou.

### 8.1 Feito no lote

- **Oclusão GPU no Vulkan (`occluder.hlsl`, `gpu_renderer.hpp`):** corrigida a soma dupla do início do lote (`SV_InstanceID` no Vulkan já inclui `firstInstance`). A parede caía no 2º lote, não entrava no depth e nada era escondido (`0/72`), com intermitência ligada ao endereço da malha na ordem dos lotes. Agora usa `ATTRIB3` + `identityInstBuf`, igual aos demais pipelines.
- **Renomeação "Shader Graph" -> "Shader Nodes":** aplicada em menus, janelas, ajuda e documentos. Novos arquivos usam `.shadernodes.json`, mantendo compatibilidade para abrir `.shadergraph.json`. Identificadores e chaves JSON não mudaram.
- **Shader Nodes em materiais (`shader_bake.hpp`, `BakeCache`):** adicionados `"shaderGraph"` (caminho) e `"bakeRes"` (padrão `512`) ao material. O grafo é assado na CPU com `Time = 0` em texturas de albedo+opacidade e normal; rugosidade, metálico e emissão entram como média do grafo (`Material` só tem `albedoMap` e `normalMap`). Funciona em todos os backends, RT e GI; o cache confere a data do arquivo (1x/s) e invalida ao salvar o grafo. O Inspector ganhou campo do arquivo, resolução e botão para abrir no editor de nós (antes o grafo só recoloria partículas porque o HLSL/GLSL gerado não era compilado).
- **Janela `Window > MCP Server` (`mcp_panel.hpp`):** exibe estado do servidor do Console, Start/Stop, "ligar ao abrir o editor" salvo nas configurações, ferramentas expostas e blocos JSON para Claude Desktop/Claude Code e Antigravity/Gemini CLI com botão Copiar. O token da sessão nunca é exibido.
- **UI (Dropdown e janela Scenes):** `Dropdown` da SpriteUI limitado a 12 linhas de altura, com barra de rolagem arrastável, roda do mouse, teclado e campo de busca quando há mais de 12 itens (Settings, `+ Create` da Hierarchy, combos do Inspector e menu de criar nó do Shader Nodes). Janela Scenes passou a cortar nomes longos com `"..."` e exibir tooltip com o nome completo.

### 8.2 Próximos passos (Shader Nodes em materiais)

1. Suportar mapas por pixel de rugosidade, metálico e emissão no shader PBR.
2. Criar pipeline por grafo na GPU para suportar grafos animados (`Time` em tempo real).
3. Registrar resultados de build, `--selftest` e `ctest`: Release compilado; selftest 1134 checks, 0 falhas; ctest 136/137 (so o gpu_test_opengl, falha antiga); occlusion_test vulkan passou 3/3 (pose frente: GPU 72/72, antes 0/72) e d3d12 passou.
