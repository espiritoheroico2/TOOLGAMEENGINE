# 56 - Documento de execução: o que não funciona, propostas e pendências

Este documento lista, em um lugar só, o que está quebrado ou incompleto, o que cada janela nova deveria fazer,
as causas já encontradas e a ordem sugerida para executar. Serve de guia para a próxima rodada de trabalho.

Legenda de status: **FEITO** (implementado e verificado no código/selftest), **PARCIAL** (existe, mas não
funciona como o pedido), **NÃO FEITO** (ainda não iniciado), **NÃO VERIFICADO VISUALMENTE** (compila e passa
no selftest, mas não foi conferido na tela).

---

## 1. Estado verificado em 2026-12-05

| Item | Status | Evidência |
|---|---|---|
| Build `editor-gpu-dx12` | FEITO | `ToolEditor.exe` linkado em `Projeto Final/` |
| Selftest (`--selftest`, `SDL_VIDEODRIVER=dummy`) | FEITO | **693 checks, 0 falhas** (D3D12 + Vulkan validados headless; OpenGL e inspeção visual em janela nativa requerem sessão normal) |
| GPU Ray Tracing completo (D3D12 DXR 1.1 + Vulkan `VK_KHR_ray_query`) | FEITO (coberto no selftest; visual pendente) | `sunvis.hlsl` (penumbra suave), `rt_refl.hlsl` (Reflexos híbridos + GI + AO + Sombras Locais Point/Spot), `gpu_renderer.hpp` (TLAS com `draws_` + `EntityManager`) |
| Light Prism RT na GPU (BVH compute sem DXR) + Modo Híbrido (DXR + Light Prism) | FEITO (coberto no selftest; visual pendente) | `rt_lightprism.hlsl`, `setLightPrismBvh()`, 4 modos em `rtBackend` (`Auto`, `Light Prism GPU BVH`, `DXR/RayQuery`, `Hybrid DXR+LightPrism`) |
| Controle de desempenho RT: Escala de Resolução + Denoiser Bilateral + Cache de TLAS | FEITO (coberto no selftest; visual pendente) | `rtScale` (Full/Half 4×/Quarter 16×), `rtDenoise` + `rtDenoiseStrength` (filtro 3×3 depth+normal edge-aware em `rt_refl_comp.hlsl`), `tlasSig_` e `lpBvhSig_` |
| Filtro de Render Layers no Ray Tracing (`rtLayerMask`) | FEITO | `lighting.hpp`, `gpu_renderer.hpp`, `editor_state.hpp`, `main.cpp`, `project.hpp` |
| Luz dinâmica em Partículas com ruído/flicker (fogo/chamas) | FEITO (coberto no selftest) | `ParticleFxComp` (`components.hpp`), `collectLights()` (`editor_state.hpp`), `inspector_panel.hpp` |
| Fix vazamento de scroll da janela Settings para a câmera Scene | FEITO | `apps/editor/main.cpp` (subtrai `e.wheel.y` quando UI consome scroll) |
| Auditoria GPU: Light Probes (0 draw calls 3D) e EntityManager (lotes automáticos) | FEITO | `view_overlays.hpp`, `gpu_renderer.hpp` (`IblCB`), `em_sync.hpp` (todos os opacos/modelos/voxels em grupos GPU) |
| SSR avançado (`ssrSteps`, `ssrMaxDist`, `ssrThickness`, `ssrRoughCutoff`, `ssrBlur`, `ssrIgnoreCullDist` + Render Layers) | FEITO | `lighting.hpp`, `gpu_renderer.hpp`, `ssr.hlsl`, `entity_cull.hlsl`, `main.cpp` |
| SSP local por objeto (`SssLocalComp` + rodapé + preservação de sombras) | FEITO | `sss_curve_panel.hpp`, `pbr.hlsl`, `soft_renderer.hpp`, `editor_state.hpp` |
| RCI (`rciDistance`, `rciIntensity`, `rciLayerMask`, exposição + gizmo) | FEITO | `components.hpp`, `inspector_panel.hpp`, `editor_state.hpp`, `view_overlays.hpp` |
| Settings reorganizado em 13 categorias + alinhamento de botões/dropdowns | FEITO | `settings_model.hpp`, `settings_panel.hpp`, `project_settings.hpp`, `main.cpp` |
| Fix `TOOL-E135 setScissor fora do alvo` + menus flutuantes Hierarchy | FEITO | `ui_gpu_backend.hpp`, `hierarchy_panel.hpp`, `panel_router.hpp`, `main.cpp` |
| Oclusão no picking do Mesh Editor (X-Ray desligado) | FEITO, NÃO VERIFICADO VISUALMENTE | `apps/editor/mesh_visibility.hpp` + `buildMeshOverlay` em `apps/editor/main.cpp` |
| Seleção de face inteira (não triângulo) | FEITO (coberto no selftest) | `coplanarFaceGroup` em `mesh_edit.hpp` + `applyMeshRequests` em `main.cpp` |
| Contorno da área selecionada | FEITO (coberto no selftest) | `selectionBoundaryEdges` em `mesh_edit.hpp` + `contourA/B` em `mesh_editor_panel.hpp` |
| Botões/checkboxes das janelas novas responderem | FEITO (Shader Graph, Fluid, SSS, Narrative + GPU text input + drag-scrub) | `shader_graph_panel.hpp`, `fluid_panel.hpp`, `sss_curve_panel.hpp`, `narrative_panel.hpp`, `main.cpp` |
| SSS Prismatic no Light Prism GPU + Settings | FEITO (Vulkan + D3D12 validados no selftest) | `pbr.hlsl`, `gpu_renderer.hpp`, `editor_state.hpp`, `main.cpp` |
| Bloom natural (soft-knee, 2 passadas, bilinear, rolloff) | FEITO | `bloom.hlsl`, `gpu_renderer.hpp` |
| SpriteUI padronizado + GPU UI padrão + menu Narrative | FEITO, NÃO VERIFICADO VISUALMENTE | `main.cpp`, `inspector_panel.hpp`, `settings_panel.hpp`, `narrative_panel.hpp` |
| SSP + RCI (`MeshRenderer` + Shader Graph) + Material Asset no Inspector | FEITO (coberto no selftest; visual pendente) | `shader_graph.hpp`, `shader_graph_panel.hpp`, `editor_state.hpp`, `inspector_panel.hpp`, `assets_spriteui.hpp` |

---

## 1.1 Atualização de 2026-12-06 (Auditoria, Correções Críticas, Otimizações e Console A–C)

- **Correções críticas aplicadas:**
  - Corrigido fallback GPU→CPU causado por `lpEmBuf_` nulo no DXR quando GI está desligado (`gpu_renderer.hpp`).
  - Corrigida redefinição FXC SM 5.0 e aplicado orçamento de raios por distância em `rt_lightprism.hlsl`.
  - Corrigida a ordem do modo Híbrido RT: GI/AO (Light Prism) agora executam antes de Reflexos DXR (`gpu_renderer.hpp`).
  - Corrigido o reset global de Motion Vectors (`mvHist_`) disparado por vista ortográfica (`gpu_renderer.hpp`).
  - Eliminado `ExportFlat` por quadro em cena estática via assinatura `lpGpuSentSig_` (`editor_state.hpp`).
- **Otimizações de ECS / GPU / C++20 aplicadas:**
  - `world.hpp`: hoist de `findStorage<Ts>()` fora do loop + `eachRead` zero-copy.
  - `gpu_scene.hpp`: eliminação de `initializer_list` por vértice + buffer reutilizável `groupsScratch_`.
  - `em_sync.hpp`: skip de rescan de `VoxelChunk` inalterado + `unordered_map` + `extraSpecs` reutilizado.
  - `gpu_renderer.hpp`: `makeInstanceGPU` direto + `packVertices` + cache `tlasSig_`.
- **Console Interativo retomado (Etapas A, B e C — FEITO):**
  - Parser, registro e comandos base (`console_cmd.hpp`, `console_commands.hpp`, `ecs_test.hpp`, `editor_state.hpp`, `main.cpp`, `selftest.hpp`).
  - Leitura: `scene.list`, `obj.info`, `settings.get`, `profiler.stats`.
  - Controle para testes: `play`, `stop`, `camera.move`, `camera.orbit`, `settings.set`, `profiler.export`, `wait <quadros>`.
- **Próximos gargalos identificados na auditoria (backlog priorizado):**
  1. `BatchCB` por `(group, LOD)` e `runMotionVectors` 1-instância/draw.
  2. Texturas single-slot (`sunVisTex_`, `fxaaOut_`, `postFxOut_`, `fsr4*`, `tyndallOut_`) recriadas quando Scene e Game têm tamanhos diferentes.
  3. `WaitForIdle()` síncrono em `buildBlas`/`buildTlas`.
  4. `Bvh::Refit()` dinâmico e compactação de BLAS.
  5. Etapa D do Console Interativo: canal local (pipe/TCP) com token por sessão + log de auditoria.

---

## 1.5 Processos e Pipelines Implementados (Ray Tracing, Iluminação e Lotes GPU)

### Fluxo de Ray Tracing na GPU (`D3D12` e `Vulkan`)
1. **Construção de Aceleração:**
   - **DXR / Vulkan RayQuery:** `GpuRenderer::buildSunAccel()` coleta `draws_` e proxies visíveis do `EntityManager` filtrados por `rtLayerMask`, monta `tlas_` e `rtInstBuf_` (albedo, roughness, emissive, metallic). Em cenas estáticas, o hash `tlasSig_` evita reconstruir o TLAS a cada quadro.
   - **Light Prism GPU BVH:** `editor_state.hpp` constrói `LightPrism::Rt::Bvh` (SAH binned) quando `rtSignature()` muda, exporta `FlatBvh` com materiais reordenados por `flat.triIndex` e chama `gpu.setLightPrismBvh()` (com cache `lpBvhSig_`).
2. **Roteamento de Backends (`Settings > Advanced Light > RT backend`):**
   - `0 = Auto`: usa DXR/RayQuery se a GPU suportar; caso contrário cai automaticamente para **Light Prism GPU BVH**.
   - `1 = Light Prism (GPU BVH)`: executa `rt_lightprism.hlsl` (compute padrão sem DXR — funciona em D3D12, Vulkan e D3D11).
   - `2 = GPU DXR / Vulkan RayQuery`: executa `sunvis.hlsl` + `rt_refl.hlsl` via SM 6.5 DXC.
   - `3 = Hybrid (DXR + Light Prism)`: **trabalham juntos no mesmo quadro** — DXR calcula Sombra do Sol (`sunvis.hlsl`) e Reflexos (`rt_refl.hlsl`, bit 0) enquanto Light Prism GPU BVH calcula GI, AO e Sombras Locais (`rt_lightprism.hlsl`, bits 1|2|3).
3. **Resolução Escalável + Denoiser Matemático Bilateral:**
   - O compute de RT despacha em `(rtW, rtH)` conforme `rtScale` (`Full 100%`, `Half 50%` = 4× menos raios, `Quarter 25%` = 16× menos raios).
   - `rt_refl_comp.hlsl` executa filtro bilateral 3×3 ponderado por espaço, profundidade e normal do `GBuf` full-res, removendo ruído Monte Carlo sem borrar bordas e fazendo upsampling limpo. Quando `RT Reflections` está desligado e `SSR` ligado, o passe RT escreve em `outFull_` e o SSR lê `outFull_` → `ssr_` (sem colisão com o Bloom).
4. **Luz Dinâmica em Partículas (`ParticleFxComp`):**
   - Em `collectLights()`, emissores ativos com `emitLight = true` geram uma luz pontual modulada por ruído multi-oitava contínuo (`lightNoise`, `lightNoiseSpeed`) e micro-deslocamento posicional (`lightJitter`), simulando chamas e faíscas orgânicas.
5. **Lotes GPU (`EntityManager`) e Light Probes:**
   - Todo objeto opaco criado na cena (primitivas, modelos 3D multi-material e `VoxelChunk`) entra automaticamente em grupos `(meshId, materialId)` no `EntityManager` (Mega-Buffer + culling GPU + MDI). Ficam na lista CPU instanciada apenas translúcidos, emissivos, espelhos planares, `MeshImportFix`/`PartOverrides` e o objeto selecionado.
   - Light Probes custam 0 draw calls 3D (coeficientes SH9 enviados em `IblCB` e gizmos agrupados no lote único de overlay 2D).

---

## 1.6 O que ainda falta no Ray Tracing e Otimizações Futuras

| Pendência | Prioridade | Detalhe |
|---|---|---|
| Denoiser Temporal (SVGF / Reprojeção com Motion Vectors) | Alta | Hoje o denoiser bilateral é espacial (single-frame 3×3). Com motion vectors no G-Buffer, GI pode cair para 1 raio/pixel e AO para 2 raios/pixel com estabilidade temporal. |
| `Bvh::Refit` dinâmico na Light Prism | Média | Quando apenas transformações mudam (sem trocar topologia), usar `Bvh::Refit()` em vez de `Bvh::Build()` completo para reduzir tempo de CPU em cenas dinâmicas. |
| Cache de BLAS por `EmMeshId` em `buildSunAccel()` | Média | Evitar consultar `upload(mr.combined)` por proxy quando há dezenas de milhares de instâncias no `EntityManager`. |
| Textura/UV na face oculta do fallback RT | Baixa | Hoje o fallback fora da tela/backface usa `albedo` + `emissive` + sol RT + ambiente (sem amostrar textura UV ou luzes pontuais na face oculta, para evitar bindless). |
| Inspeção visual em janela real (D3D12, Vulkan e OpenGL) | Alta | Validar visualmente reflexos RT, GI, AO, sombras locais, modo Híbrido, Half/Quarter-res + denoiser, e flicker de fogo em sessão gráfica nativa. |

---

## 2. Janelas novas: propostas originais

### 2.1 Shader Graph (inspirado em Blender e Unity)
- **Proposta:** janela de nodes para montar shaders, com visualização do resultado em tempo real.
- **Deve funcionar:** criar/conectar/remover nodes; pré-visualização atualizada ao mudar um node; exportar o grafo
  para código HLSL ou GLSL e aplicar o shader a um objeto.
- **Situação:** a janela abre e mostra botões, mas os botões não respondem ao clique.

### 2.2 Fluid Mechanics (sistema tipo Niagara, com vários emissores)
- **Proposta:** simulação de fluido SPH (partículas de fluido) integrada ao sistema de partículas atual, com
  emissores, suporte a shader por partícula e desenho de qualidade no Light Prism.
- **Deve funcionar:** marcar um `ParticleFxComp` como fluido (`Fluid (SPH)` no Inspector); o emissor gera
  partículas de fluido; a simulação roda quando o modo play está ativo e o resultado aparece na cena.
- **Situação:**
  - Integração ao `ParticleFxComp` feita (flag `fluid`, serialização, `buildFluidQuads`), coberta pelo selftest.
  - **Não confirmado visualmente.**
  - A janela Fluid Mechanics mostra botões que não respondem.
  - O checkbox `Fluid (SPH)` no Inspector não alterna ao clicar (ver seção 3).

### 2.3 Subsurface Prismatic (SSS estilizado no Light Prism)
- **Proposta:** curva de três tons (sombra, neutro, highlight) que mistura as cores de luz e sombra, configurável
  por material quando ativada no Settings, no estilo "Curves" de editores de imagem. Mais tarde, SSS matemático.
- **Deve funcionar:** editar os pontos da curva; ver a prévia; a curva ajustar o tom do material; ativar/desativar
  no Settings; cada material ganhar a opção de curva quando ativo.
- **Situação:**
  - Strip, prévia e alças da curva **FEITO** e verificados por captura: as alças ficam dentro da área do gráfico
    (`plotInset()` em `apps/editor/sss_curve_panel.hpp`).
  - Botões e checkbox de ativação ainda não respondem ao clique (seção 3).
  - Integração completa com os shaders CPU/GPU do Light Prism: **NÃO FEITO**.

### 2.4 Mesh Editor
- **Pedido:** ao selecionar, o X-Ray desligado não deve mostrar nem permitir selecionar elementos atrás da malha.
  Selecionar uma face deve selecionar a face inteira (não só um triângulo), com contorno visível da área.
- **Situação:** oclusão corrigida (seção 4.1). Face inteira e contorno **NÃO FEITOS** (seções 4.2 e 4.3).
  Botões da barra também sofrem do problema de clique da seção 3.

### 2.5 Sprite Editor
- **Situação:** o usuário relatou os mesmos botões que não respondem. Ainda não investigado separadamente; a causa
  provável é a mesma da seção 3 (roteamento de ponteiro/controles do SpriteUi).

---

## 3. Botões e checkboxes que não respondem (problema geral)

**Sintoma:** em Shader Graph, Fluid, Subsurface, Mesh Editor e Sprite Editor, e também no checkbox `Fluid (SPH)`
do Inspector, o clique não dispara a ação, mesmo com o elemento visível.

**O que foi verificado:**
- A lógica do `Elm::Checkbox` e do `PressGesture` (`third_party/SpriteUi/src/Elements/Checkbox.cpp`,
  `PressGesture.cpp`) está correta: Down dentro da caixa inicia o gesto; Up dentro da caixa com o mesmo
  `pointerId` dispara o clique.
- O caminho do Inspector (`inspector_panel.hpp`: `handleEvent` → `pointer` → `routePointer` → `Kind::Check`)
  foi lido e está consistente.
- Em uma execução, os eventos Down/Up chegaram à caixa com o ponto correto. Em outra execução, os cliques nem
  chegaram ao Inspector. Os logs de depuração foram removidos.
- O roteador de janelas está em `apps/editor/main.cpp` (~4919–5057): `gPanelRouter.add(...)` registra a moldura
  de cada janela nova e `framedMayReceive` / `mayReceive` decide quem recebe o clique de Down/Wheel. Uma janela
  que esteja registrada atrás de outra, ou uma moldura desatualizada, pode descartar o clique.

**Causa (encontrada para os 3 painéis novos — Escopo 18):** em `shader_graph_panel.hpp`, `fluid_panel.hpp` e
`sss_curve_panel.hpp`, `handleEvent` convertia o clique para coordenadas locais (`x = e.button.x - body_.x`) e
testava `if (!body_.contains(x, y))` contra `body_` em coordenadas de tela — descartando quase todo clique dentro da
janela. Além disso, `main.cpp` não impedia click-through nem pedia `ed.requestFrame()` ao consumir o evento. Ambos
foram corrigidos e os 3 painéis receberam polimento visual (toolbar, divisórias, cards, bordas, estados ativos e
cores `sui::Srgb`). **Pendente:** verificar na tela e investigar isoladamente o checkbox `Fluid (SPH)` no Inspector e
o roteamento de `MeshEditorPanel`/`SpriteEditorPanel`.

**Próximo passo para achar a causa:** registrar, para um único clique no checkbox `Fluid (SPH)`, qual
`mayReceive` retorna e qual handler recebe o evento. Isso precisa ser feito com a janela visível e o log
temporário removido depois.

---

## 4. Mesh Editor: detalhes

### 4.1 Oclusão com X-Ray desligado — FEITO (verificar na tela)
- **Causa:** `buildMeshOverlay` projetava todos os vértices, arestas e centros de triângulo sem teste de
  profundidade. O X-Ray só alterava o estado do botão, não o picking.
- **Correção:** `apps/editor/mesh_visibility.hpp` rasteriza os triângulos numa grade de meia resolução guardando o
  maior `1/w` por célula (1/w é afim em coordenadas de tela). Um elemento só entra no overlay se não estiver atrás
  da superfície mais próxima. Com X-Ray ligado, a grade não é construída.
- **Verificar:** abrir um cubo, X-Ray desligado, clicar em um vértice da face de trás: não deve selecionar.

### 4.2 Seleção de face inteira — NÃO FEITO
- **Causa:** a seleção é por triângulo (`ed.meshSel[2]`). Uma face quadrada é dois triângulos, então só um deles é
  selecionado.
- **Proposta:** agrupar triângulos coplanares e conectados por aresta (mesma normal) em uma "face lógica" e
  selecionar o grupo inteiro no modo face. Os índices de triângulo continuam existindo para as operações de
  `mesh_edit.hpp`.

### 4.3 Contorno da área selecionada — NÃO FEITO
- **Causa:** o modo face desenha só um ponto no centróide de cada triângulo. Não há desenho de contorno.
- **Proposta:** desenhar a borda das arestas que separam um triângulo selecionado de um não selecionado, em cor
  de seleção, para o modo face e o modo triângulo.

---

## 5. Padronização de UI (pedido do usuário)

O usuário pediu que a implementação da UI seja padronizada para evitar esses erros. Itens:

1. **Um único caminho de clique** para todas as janelas do editor (SpriteUi, dock, Inspector, janelas novas).
   Hoje cada janela tem o seu.
2. **Scrollbars padronizadas:** ainda há barras diferentes entre janelas. Usar um componente único.
3. **Cores que acompanham o tema:** algumas barras e janelas não mudam de cor ao trocar o tema.
4. **Checkboxes e botões com estilo único** (`CheckboxStyle` / cores do tema), sem cores fixas por janela.

---

## 6. Pedidos grandes ainda pendentes

Estado de cada pedido. Nenhum destes está concluído nesta rodada.

| Pedido | Status |
|---|---|
| Screenshots das features | NÃO FEITO |
| Pivot e eixos de objetos importados (Inspector) | NÃO FEITO |
| Multimaterial por face no MeshRenderer | NÃO FEITO |
| Editor de grafo de partículas (UI) | NÃO FEITO |
| Fluido → componente de partícula e desenho no Light Prism | PARCIAL (componente feito, não visual) |
| SSS por material com curva e toggle no Settings | PARCIAL (janela existe, botões não respondem) |
| SSS no shader CPU/GPU do Light Prism | NÃO FEITO |
| Fontes: adicionar na pasta do projeto, botão Browse, campo de tamanho livre ao lado do slider | NÃO FEITO |
| Hierarchy e lista do Coding com fonte maior e slider | NÃO FEITO |
| Imagem em canvas e UI, botão como imagem | NÃO FEITO |
| Parâmetro de escala nos elementos (animações) | NÃO FEITO |
| Cena 2D (gizmos e grid próprios) | NÃO FEITO |
| Agente que cria o diagrama do fluxo e o Pong (2D e 3D) | NÃO FEITO |
| Particle System remodelado (ECS, dados, meshes e materiais) | NÃO FEITO |
| Color picker com alpha em Settings (substituir barras da cor do sol) | NÃO FEITO |
| Comentários em todo o código | PARCIAL |
| README com prints, pontos fortes e fracos | NÃO FEITO |
| Limpeza de arquivos não usados, duplicados e pesados | NÃO FEITO |
| Renderização de milhões de meshes | EM SEGUNDO PLANO, NÃO FEITO |
| Estudo de otimização de física (interpolação, agrupamento de rigidbody) | NÃO FEITO |
| Dock: arrastar janela sobre a barra de abas ou o título de outra para agrupar | NÃO FEITO |
| Scrollbars padronizadas e cores que acompanham o tema | NÃO FEITO |
| Testes densos: separar em bateria própria, depois do núcleo | NÃO FEITO |

---

## 7. Ordem sugerida de execução

1. **Cliques (seção 3).** Sem isso, Shader Graph, Fluid, Subsurface, Mesh Editor e Sprite Editor não são
   usáveis. É o bloqueio principal.
2. **Padronização de UI (seção 5).** Fazer junto com o item 1, para não corrigir a mesma coisa em cada janela.
3. **Mesh Editor: face inteira e contorno (seções 4.2 e 4.3).**
4. **Verificação visual** de Fluid, Subsurface, Mesh Editor (oclusão) e checkbox do Inspector, com captura de tela.
5. **Pedidos da seção 6**, por área: UI/fontes/escala → Cena 2D → Particle System → SSS no Light Prism → Settings
   (color picker) → física → dock.
6. **Limpeza, comentários, README e baterias de teste**, ao final.

---

## 8. Como conferir

- Build: `cmake --build --preset editor-gpu-dx12 -j 8` na raiz do repositório. Feche o editor antes (LNK1104).
- Selftest: na pasta `Projeto Final`, com `SDL_VIDEODRIVER=dummy` e `SDL_AUDIODRIVER=dummy`, rodar
  `ToolEditor.exe --selftest`. Esperado: **693 checks, 0 falhas**.
- Visual: abrir o editor em janela real, testar `Settings > Advanced Light` (DXR, Light Prism GPU BVH, Hybrid, Half/Quarter res, Bilateral Denoiser), testar `Particle Light` em um emissor de fogo e validar os botões das janelas novas.
