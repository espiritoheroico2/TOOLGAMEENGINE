# 05 — Plano de Ferramentas do Editor, Editores Especializados & Recursos Futuros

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

- **Gizmo interativo + Caixa de seleção (`P3a`):** reutilizar `scene_view_model.hpp` (`Mode`, `Handle`, `hitTest`, `dragEdit`) dentro de `mesh_editor_panel.hpp`; adicionar seleção por retângulo (arrasto > 4 px fora do gizmo, com `Shift` soma / `Ctrl` subtrai / `Esc` cancela); aplicar prévia em memória durante o arrasto (`ed.meshPreview`) e gravar **exatamente 1 arquivo de histórico** (`meshEditCommit`) ao soltar. Teclas `G/R/S` trocam o modo do gizmo.
- **Ferramentas mortas e bugs da `1.0` (`P3b`):**
  - ligar casos faltantes: `Select None` (`Alt+A`), `Hide/Unhide/Isolate` (`H`/`Alt+H`/`Shift+H` com máscara `meshHidden[3]`), `Dissolve` (`X`);
  - corrigir `Link/More/Less` para atuar em Arestas e Faces (não apenas vértices), `Delete` no modo Aresta apagando faces ligadas à aresta, e `Loop Cut` orientado pela seleção em vez de plano fixo em `Y = 0`;
  - fazer `Wireframe` (desenhar todas as arestas no overlay em qualquer modo), `X-Ray` desligado (ocultar elementos de faces de costas no overlay) e `UV Checker` (textura xadrez na prévia, ou desabilitar com tooltip caso o renderer não permita override local) funcionarem de fato;
  - suportar `Cursor 3D` como pivô real em `computePivot` em vez de `(0,0,0)` fixo.
- **Reforma visual das 4 zonas & Ícones (`doc 53 sec. 6.5`):** aplicar hierarquia visual nas janelas *Edit Sprite* e *Edit Mesh* (topo `34 px`, trilho esquerdo `42 px` com botões `28×28 px`, painel direito `228 px`, painel inferior recolhível `26/96 px`) e substituir traços simples em `apps/editor/tool_icons.hpp` por ícones geométricos legíveis em `16–24 px`.

### 2.2 Evolução `pós-1.0` e `depois` — Mesh Editor (doc 53 sec. 1)

- **Migração de topologia para Half-Edge / BMesh:** habilitar operações que exigem conectividade arbitrária — *Knife* (`K`), *Bisect*, *Bridge*, *Spin*, *Screw*, *Triangulate / Tris to Quads*, *Extrude Individual*, edição proporcional com queda, *Align to Normal*, *Flatten* e seleção por contorno/similares.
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
- **Materiais (`.tmat`) & Pós-Processamento (`13.g`, `15.2.5`):** biblioteca de materiais compartilhados com edição/preview (conectando texturas e shaders customizados do Plano 03 Bloco 4) e volumes/pilha configurável de pós-processamento por zona.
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
