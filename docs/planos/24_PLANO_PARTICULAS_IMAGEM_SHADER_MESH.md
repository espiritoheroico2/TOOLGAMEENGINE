# Plano 24 — Partículas com Imagem, Shader e Meshes Customizadas

> Criado em 26/12/2026 pelo **Professor Flow**, a partir do pedido do João e da inspeção do código vivo.  
> **Status:** Formalizado — aguardando julgamento do Juiz-2 (Processo `045`) e decisão do usuário sobre o padrão de alpha/instancing antes de qualquer edição em C++/HLSL.

---

## Capa

### 1. Objetivo
Permitir que qualquer emissor de partículas (`ParticleFxComp`) use **imagens/texturas** (incluindo flipbook opcional), **shaders do Shader Nodes** (`.shadernodes.json`) e **malhas 3D customizadas** do projeto (`.obj`/`.gltf`/`.glb`/`.fbx`), tanto no motor clássico (`engine/particles`) quanto no motor de alta escala (`engine/particles_ecs`), com escolha direta e drag-and-drop no Inspector.

### 2. É necessário? (Provas no Código Vivo)
Sim. Hoje o usuário fica preso a formas procedurais simples na GPU e não tem controles visuais no Inspector para textura, shader ou malha:
- **`apps/editor/inspector_panel_components.cpp:204-206`:** a seção `Particle FX` só expõe `Shape` (`Dot`, `Square`, `Triangle`, `Star`, `Ring`, `Streak (motion)`, `Smoke` — `fx.form = 0..6`).
- **`engine/particles/include/tool/particles/effect.hpp:77`:** `fx.form` tem comentário explícito: *"so a vista por software a desenha; o shader da GPU usa o sprite padrao"*.
- **`apps/editor/components.hpp:412-448` e `effect.hpp:66-94`:** `ParticleFxComp` e `Effect` **não** possuem campo de imagem/textura nem flipbook; `ParticleDraw` (`engine/render/include/tool/render/particle_pass.hpp:21`) e `ParticlePass` (`engine/render/src/particle_pass.cpp:29`) só ligam `GBuf` (`t5`), sem slot de textura de sprite.
- **`apps/editor/components.hpp:422-423` e `apps/editor/fx_particles.cpp:269-282, 358`:** `useShaderGraph` e `graph` existem no componente, mas **não aparecem no Inspector**, avaliam o grafo na CPU por quad (sem efeito por pixel) e são ignorados em malhas 3D.
- **`effect.hpp:32` e `apps/editor/fx_particles.cpp:420`:** `MeshKind` só aceita `Sprite`, `Cube` e `Sphere` (e nem aparece no Inspector), embora `GpuRenderer::drawParticleEcsMeshes` (`gpu_renderer.hpp:1406`) já aceite qualquer `tool::Mesh`.

### 3. Estado Real
| Recurso | Situação | Onde está (arquivo e função) |
|---|---|---|
| Formas procedurais (`fx.form`) | Em parte (só CPU/software; GPU ignora) | `effect.hpp:77`, `inspector_panel_components.cpp:204` |
| Textura / Imagem / Flipbook na partícula | Não existe | `ParticleFxComp` (`components.hpp:412`), `ParticlePass` (`particle_pass.cpp:29`), `particles.hlsl` |
| Shader Nodes (`useShaderGraph`) | Em parte (existe na struct e serialização; sem UI, só CPU por quad, fora de malha 3D) | `components.hpp:422`, `scene_io_misc.hpp:223`, `fx_particles.cpp:269` |
| Meshes primitivas (`Cube`/`Sphere`) | Em parte (existe no runtime; sem UI no Inspector; sem rotação na malha) | `effect.hpp:32`, `fx_particles.cpp:419-448`, `gpu_renderer.hpp:1406` |
| Meshes customizadas (`.obj`/`.gltf`/`.fbx`) | Não existe | `fx_particles.cpp:420`, `particles_ecs/mesh.hpp:21` |
| Alinhamento Clássico vs ECS (`useEcs`) | Em parte (documentado no `010`, faltando paridade e avisos na UI) | `docs/flow/010_SISTEMA_DE_PARTICULAS_DUPLO.md`, `bridge.hpp:14` |

### 4. Fora do Escopo
- **Editor visual dedicado de flipbook/curve timeline** — fica como melhoria futura de UI se o campo numérico `cols/rows/fps` não bastar.
- **Simulação 100% sem `syncToCpu` no GPU Compute (`particles_ecs`)** — tratado no plano de otimização do `particles_ecs` (ver `docs/flow/010_SISTEMA_DE_PARTICULAS_DUPLO.md`).
- **Colisão por triângulo em malha de partícula** — física de partículas continua usando `Floor` / `particles_ecs` ou corpos do Newtoon (`04`).

### 5. Depende de
- Decisão do João no parecer `docs/flow/010_SISTEMA_DE_PARTICULAS_DUPLO.md` (recomendado: Opção 1 — Divisão Clara entre Artístico e Alta Escala).
- Aprovação do **Juiz-2** nos autos `docs/processos/045_FLOW_PARTICULAS_IMAGEM_SHADER_MESH.md` antes de editar C++/HLSL.

### 6. Etapas
| Ordem | Etapa | Situação | Tamanho | O que libera |
|---|---|---|---|---|
| 1 | Imagem / Textura e flipbook opcional | Planejada | M | Partículas com PNG/JPG/TGA/DDS, alpha/blend correto e flipbook animado |
| 2 | Shader Nodes (`.shadernodes.json`) na partícula | Planejada | G | Escolher/arrastar `.shadernodes.json` no Inspector, funcionando em billboards e malhas 3D |
| 3 | Meshes customizadas (`.obj`/`.gltf`/`.fbx`) | Planejada | G | Instanciar qualquer modelo do projeto como partícula com rotação, orçamento e LOD |
| 4 | Paridade Clássico x ECS (`035`) e Help/exemplos | Planejada | P | Mesma experiência nos dois motores, avisos claros, Help e presets prontos |

### 7. Decisões do Usuário
1. **Alpha das imagens de partícula:** usar **Straight Alpha** (padrão PNG comum) com opção de Premultiplied se necessário, ou forçar Premultiplied?  
   - *Recomendação:* **Straight Alpha** por padrão (compatível com `PSAlpha` e PNGs normais de jogos), multiplicando `rgb *= tex.rgb` e `a *= tex.a`.
2. **Orçamento padrão de malhas customizadas por emissor:** limitar em `1.024` instâncias por padrão (ajustável até `4.096` no clássico / `16.384` no ECS) com aviso de triângulos no Inspector?  
   - *Recomendação:* **Sim**, evita travamento acidental ao colocar um modelo de 20k triângulos em um emissor de 10.000 partículas.

---

## Etapa 1 — Imagem / Textura (e Flipbook Opcional) na Partícula

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Permitir escolher ou arrastar uma imagem do projeto (PNG/JPG/TGA/DDS) para desenhar cada partícula na GPU (com suporte opcional a grade de flipbook `cols x rows`). |
| **Por que agora** | Hoje `Effect` e `ParticleFxComp` não têm campo de textura, `ParticlePass` só lê `GBuf` (`particle_pass.cpp:29`) e o usuário só vê formas procedurais que na GPU viram o mesmo sprite padrão (`effect.hpp:77`). |
| **Arquivos** | **Produz:** `engine/particles/include/tool/particles/effect.hpp` (campos `texture`, `flipCols`, `flipRows`, `flipFps`, `flipByLife` + JSON), `apps/editor/inspector_panel_components.cpp` (ou helper `inspector_panel_particles.cpp` para não passar de 1.200 linhas pela Lei 13). **Consome:** `apps/editor/fx_particles.cpp`, `engine/render/include/tool/render/particle_pass.hpp`, `engine/render/src/particle_pass.cpp`, `assets/shaders/hlsl/particles.hlsl` (+ `tools/shaders/build_glsl.py` se houver build GLSL). **Wrapper sem crescer:** `engine/render/include/tool/render/gpu_renderer.hpp` (não aumentar além das 4.831 linhas; usar textura 1x1 branca de fallback no `ParticlePass`). |
| **Passos** | 1. **Pré-passo Lei 34:** Quebrar `effectFromJson` (`effect.hpp:174`, 218L) e `effectToJson` (`effect.hpp:412`, 140L) em helpers `<= 80L` (`effectVisualFromJson`/`ToJson`, `effectModulesFromJson`/`ToJson`), quebrar `particlesFx` (`inspector_panel_components.cpp:168`, 249L) extraindo a UI de partículas para `inspector_panel_particles.cpp` em funções `<= 80L` (mantendo `inspector_panel_components.cpp` abaixo de 1.200L), e quebrar `Editor::submitFx` (`fx_particles.cpp:284`, 214L) em helpers `<= 80L` (`collectFxJobs`, `buildFxBatch`, `submitFxQuads`).<br>2. Adicionar `std::string texture;` e parâmetros de flipbook (`u16 flipCols = 1, flipRows = 1; f32 flipFps = 0.f; bool flipByLife = true;`) em `tool::particles::Effect` (`effect.hpp`) com serialização retrocompatível.<br>3. Expor `Image / Texture` (`assetRowStr` + `dropZone("asset-image")`) e controles de flipbook no Inspector (`FX rendering`).<br>4. Estender `ParticleDraw` (`particle_pass.hpp`) com `rhi::TextureId tex = kNullHandle` e `u16 flipCols = 1, flipRows = 1; f32 flipFps = 0.f;` (ou em `PartCB`).<br>5. Em `ParticlePass` (`particle_pass.cpp`), criar textura 1x1 branca de fallback, adicionar `"SpriteTex"` em `textureNames`, quebrar merge de lotes quando `tex` ou flipbook diferir, e ligar `c.setTexture(1, texOuBranco)`.<br>6. Em `assets/shaders/hlsl/particles.hlsl`, amostrar `SpriteTex` com UV do quad (ajustado pelo quadro do flipbook usando `age/life` ou `time`), modulando `col` e mantendo o caminho procedural quando não houver imagem (`flipCols <= 1` e fallback branco).<br>7. Em `fx_particles.cpp`, carregar/cachear a textura de `fx.texture` via cache de imagens do renderer/editor e preencher `ParticleDraw::tex`. |
| **Testes** | `ParticleEffectTextureJsonRoundtrip` (salva e recarrega `texture` e `flipCols/flipRows` em `effectToJson`/`effectFromJson`; falharia antes por não existir o campo). `ParticlePassTextureMergeSplit` (dois `ParticleDraw` com `tex` diferentes não são fundidos em um único `drawIndexed`; falharia antes pois o merge em `particle_pass.cpp:108` só olha `shader`, `is2D` e `soft`). |
| **Medição** | Cena com 2.000 partículas em billboard (textura 256x256 vs sem textura): comparar tempo do passe `Particles` no `RenderViewStats`. Meta: overhead `< 0,2 ms` em 1080p. |
| **Aceite** | - [ ] Arrastar PNG com transparência no Inspector aplica a imagem nas partículas na viewport.<br>- [ ] Remover a imagem restaura o sprite procedural anterior sem artefatos.<br>- [ ] Flipbook 4x4 anima os quadros corretamente ao longo da vida.<br>- [ ] Cenas antigas sem `"texture"` abrem idênticas. |
| **Riscos** | Quebrar o visual procedural existente se a textura branca de fallback não for 1x1 `(255,255,255,255)` ou se o alpha da textura for aplicado duas vezes com a máscara radial procedural. Mitigação: flag/bit ou modo em `PartCB` indicando `hasTexture` para pular a máscara circular quando houver imagem customizada. |
| **Como reverter** | Deixar `fx.texture` vazio usa o fallback procedural; commit único por etapa permite `git revert` limpo. |
| **Leis** | **Lei 13:** `gpu_renderer.hpp` (5.020L) não cresce (saldo <= 0L); `inspector_panel_components.cpp` (1.093L) encolhe ao extrair a UI de partículas para `inspector_panel_particles.cpp`. **Lei 34:** `particlesFx` (249L), `submitFx` (214L), `effectFromJson` (218L) e `effectToJson` (140L) quebradas em funções `<= 80L`. |

---

## Etapa 2 — Shader (Shader Nodes `.shadernodes.json`) na Partícula

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Permitir escolher ou arrastar um arquivo `.shadernodes.json` no Inspector de partículas e executá-lo em tempo real tanto em billboards quanto em malhas 3D. |
| **Por que agora** | `ParticleFxComp::useShaderGraph` e `graph` já existem (`components.hpp:422-423`), e `shader_graph.hpp:52-53` já tem `ParticleColor` e `ParticleTemp`, mas o usuário não tem onde escolher um `.shadernodes.json` no Inspector e o `applyParticleGraph` (`fx_particles.cpp:269`) só roda na CPU por quad, sem efeito por pixel nem suporte a malha 3D. |
| **Arquivos** | **Produz:** `apps/editor/components.hpp` (`char shaderGraph[160] = ""`), `apps/editor/scene_io_misc.hpp` (salvar/carregar caminho `shaderGraphPath` mantendo retrocompatibilidade com `"graph"` embutido), `apps/editor/inspector_panel_components.cpp` (ou `inspector_panel_particles.cpp`). **Consome:** `apps/editor/fx_particles.cpp`, `apps/editor/shader_graph.hpp`, `apps/editor/shader_bake.hpp`, `engine/render/src/particle_pass.cpp`. |
| **Passos** | 1. **Pré-passo Lei 34:** Quebrar `Editor::updateFx` (`fx_particles.cpp:8`, 255L) em helpers `<= 80L` (`updateFxFluid`, `updateFxEcs`, `updateFxClassic`) antes de adicionar hot-reload de `.shadernodes.json`; garantir que `submitFx` e a UI de partículas sigam em helpers `<= 80L`.<br>2. Adicionar `char shaderGraph[160] = "";` em `ParticleFxComp` (`components.hpp`) e persistir em `scene_io_misc.hpp` (se houver caminho, recarregar o `.shadernodes.json` ao abrir a cena).<br>3. No Inspector (`FX rendering`), adicionar dropdown de `.shadernodes.json` + `dropZone("asset-shadergraph")` + botões `"Open in Shader Nodes"` e `"Clear"` (mesmo padrão de `materialShaderGraphRows` em `inspector_panel_object.cpp:177-218`).<br>4. Implementar cache/hot-reload leve em `fx_particles.cpp`: quando o `.shadernodes.json` for editado ou salvo no `ShaderGraphPanel`, atualizar `p.graph` automaticamente.<br>5. **Billboards:** manter `applyParticleGraph` na CPU para grafos simples (sem UV/Time/Texture) e adicionar caminho de shader compilado/bake na GPU (`ParticlePass` ou material customizado) quando o grafo usar `UV`, `Time` ou `Texture` por pixel.<br>6. **Malhas 3D:** quando `mesh != Sprite` e `useShaderGraph == true`, aplicar o `Material`/shader gerado do grafo no `base` passado a `gpu.drawMany` / `gpu.drawParticleEcsMeshes` (removendo a omissão atual de `fx_particles.cpp:358, 419-433`). |
| **Testes** | `ParticleShaderGraphPathRoundtrip` (atribui `"Materials/fogo.shadernodes.json"`, salva/carrega cena e verifica `useShaderGraph == true` e caminho preservado). `ParticleGraphMeshMaterialApplied` (garante que emissor com `MeshKind::Cube` e `useShaderGraph = true` propaga o material/shader para o lote de malhas; falharia antes porque `fx_particles.cpp:419` ignora `useShaderGraph`). |
| **Medição** | Cena com 1.000 billboards usando `.shadernodes.json` com `Time` + `Noise` por pixel vs `applyParticleGraph` na CPU. Meta: `<= 0,5 ms` no passe de GPU e sem queda de FPS ao editar o grafo no painel. |
| **Aceite** | - [ ] Arrastar um `.shadernodes.json` para a seção de partículas aplica o shader na viewport.<br>- [ ] Clicar em "Open in Shader Nodes" abre o grafo certo e edições refletem ao vivo.<br>- [ ] Funciona em billboards 2D/3D e em partículas de malha 3D (`Cube`/`Sphere`/custom).<br>- [ ] Grafo inválido falha fechado (mantém o visual padrão sem crash e mostra aviso). |
| **Riscos** | Compilação de shader a cada frame ao arrastar slider no Shader Nodes causar engasgo. Mitigação: compilar/atualizar somente quando `graphRevision` mudar e com debounce/cache por caminho + hash do grafo. |
| **Como reverter** | Desligar `useShaderGraph` (ou clicar "Clear") volta imediatamente ao shader padrão. |
| **Leis** | **Lei 13:** não crescer `gpu_renderer.hpp` (5.020L); manter `shader_graph.hpp` (1.033L) abaixo de 1.200L. **Lei 34:** `Editor::updateFx` (255L) quebrada em helpers `<= 80L`; nenhuma função nova/alterada > 80L. |

---

## Etapa 3 — Partículas com Meshes Customizadas (`.obj`/`.gltf`/`.fbx`)

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Permitir escolher qualquer modelo 3D do projeto (`.obj`, `.gltf`, `.glb`, `.fbx`) para ser instanciado como partícula, além das primitivas `Sprite`, `Cube` e `Sphere`. |
| **Por que agora** | Hoje `MeshKind` só tem `Sprite`, `Cube` e `Sphere` (`effect.hpp:32`), não é exposto no Inspector, e `fx_particles.cpp:420` faz `jb.mesh == Cube ? cube : sphere`, ignorando modelos do projeto. Além disso, `fx_particles.cpp:443` e `gpu_renderer.hpp:1414` não aplicam a rotação (`q.rot`) na matriz da malha. |
| **Arquivos** | **Produz:** `engine/particles/include/tool/particles/effect.hpp` (`MeshKind::Model`, `std::string meshPath`, `u32 meshMaxInstances = 1024`), `apps/editor/inspector_panel_components.cpp` (ou `inspector_panel_particles.cpp`). **Consome:** `apps/editor/fx_particles.cpp`, `engine/particles_ecs/include/tool/particles_ecs/mesh.hpp` (cadastro na `MeshLibrary`), `engine/render/include/tool/render/gpu_renderer.hpp` (`drawParticleEcsMeshes` / `drawMany`, sem crescer o arquivo — delegar para helper se precisar). |
| **Passos** | 1. Estender `MeshKind` em `effect.hpp` com `Model` (`"model"` no JSON) e adicionar `std::string meshPath;` + `u32 meshMaxInstances = 1024;` em `Effect` (nos helpers `<= 80L` criados na Etapa 1).<br>2. Expor no Inspector (`FX rendering`, em `inspector_panel_particles.cpp` `<= 80L`): dropdown `"Render as"` (`Sprite (Billboard)`, `Cube`, `Sphere`, `Custom Mesh`) e, quando `Custom Mesh`, `assetRowStr(..., AssetKind::Model, ...)` + `dropZone("asset-model")` + campo `"Max mesh instances"`.<br>3. Em `fx_particles.cpp`, resolver `fx.meshPath` usando o cache de modelos do editor (mesmo carregador do `MeshRenderer`), extraindo a `tool::Mesh` (com fallback seguro para `cube` se não carregar).<br>4. Extrair a montagem das matrizes `world` com rotação (`q.rot`) e cores para um helper externo (ex.: `particle_mesh_helper.hpp`), fazendo `drawParticleEcsMeshes` (`gpu_renderer.hpp:1406`) e `submitFxMeshes` (`fx_particles.cpp`) apenas delegarem para esse helper, mantendo saldo `<= 0L` em `gpu_renderer.hpp`.<br>5. Adicionar guarda de orçamento/LOD: calcular `triângulos * instâncias`; se passar do limite configurável (ex.: 500k triângulos/quadro), limitar instâncias ou usar versão simplificada via `mesh_simplify.hpp` e exibir aviso no Inspector. |
| **Testes** | `ParticleCustomMeshJsonRoundtrip` (`mesh = Model`, `meshPath = "Models/rock.glb"` salva e carrega corretamente). `ParticleMeshFallbackWhenMissing` (`meshPath` inexistente não crasha e usa `cube` como fallback). `ParticleMeshBudgetClamp` (respeita `meshMaxInstances` mesmo com `alive > meshMaxInstances`). |
| **Medição** | Cena com 1.000 instâncias de uma malha de ~500 triângulos (total 500k triângulos) via `drawMany` / `drawParticleEcsMeshes`: medir tempo de CPU na montagem de matrizes e FPS na GPU. Meta: montagem `< 0,5 ms` e `>= 60 FPS` em cena padrão. |
| **Aceite** | - [ ] Escolher `Custom Mesh` e arrastar um `.glb`/`.obj`/`.fbx` desenha várias cópias do modelo como partículas.<br>- [ ] Partículas em malha giram quando têm rotação/velocidade angular.<br>- [ ] Trocar de volta para `Sprite (Billboard)` volta ao modo 2D/billboard sem lixo na tela.<br>- [ ] Modelo apagado/inválido não trava o editor (usa fallback e avisa). |
| **Riscos** | Usuário colocar modelo de alta poligonagem (50k tris) com 4.000 partículas e derrubar a GPU. Mitigação: teto padrão `1.024` instâncias + aviso explícito no Inspector com contagem de triângulos estimada. |
| **Como reverter** | Trocar `"Render as"` para `Sprite` ou `Cube` desliga imediatamente a malha customizada. |
| **Leis** | **Lei 13:** `gpu_renderer.hpp` (5.020L) mantém saldo `<= 0L` (delegação de `drawParticleEcsMeshes` para helper externo). **Lei 34:** todas as funções novas/alteradas `<= 80` linhas. |

---

## Etapa 4 — Alinhamento com os Dois Sistemas (`035`) e Help / Exemplos

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Garantir que textura, Shader Nodes e malha customizada funcionem de forma previsível tanto no motor Clássico (`useEcs = false`) quanto no ECS/GPU (`useEcs = true`), com avisos claros na UI e documentação/exemplos no Help do editor. |
| **Por que agora** | Sem alinhar os dois motores (conforme `docs/flow/010_SISTEMA_DE_PARTICULAS_DUPLO.md`), o usuário que ligar `ECS Pool` pode perder silenciosamente a textura, o shader ou a malha configurada. |
| **Arquivos** | `engine/particles_ecs/include/tool/particles_ecs/bridge.hpp`, `apps/editor/fx_particles.cpp`, `apps/editor/inspector_panel_components.cpp` (ou `inspector_panel_particles.cpp`), `apps/editor/help/` (tópico de partículas) e `engine/particles/include/tool/particles/presets.hpp` (ou presets de exemplo). |
| **Passos** | 1. Atualizar `bridge.hpp` para propagar `texture`, `shader` e `meshPath` para `EmitterDesc` / `MeshLibrary` quando `useEcs = true`.<br>2. Em `fx_particles.cpp`, garantir que `useEcs = true` com `MeshKind::Sprite` use `ParticleDraw::tex` e `applyParticleGraph`, e com `MeshKind::Model` passe a malha resolvida para `drawParticleEcsMeshes`.<br>3. No Inspector, exibir aviso claro quando `useEcs = true` desativar algum módulo criativo (`Floor`, `Route`, `Swirl`, sub-emissor).<br>4. Atualizar o Help do editor (`apps/editor/help/`) explicando com exemplos práticos: (a) partícula com imagem PNG/flipbook, (b) partícula com Shader Nodes, (c) partícula com malha 3D customizada. |
| **Testes** | `ParticleEcsPreservesTextureAndMesh` (com `useEcs = true`, `ParticleFxComp` com `texture` e `meshPath` entrega os mesmos recursos ao caminho de renderização que `useEcs = false`). |
| **Medição** | Não se aplica (etapa de paridade de roteamento e documentação; o desempenho já é medido nas Etapas 1–3). |
| **Aceite** | - [ ] Alternar `useEcs` ligado/desligado mantém imagem, shader e malha customizada.<br>- [ ] Help do editor descreve os 3 fluxos com linguagem simples. |
| **Riscos** | Divergência de cor/tamanho entre Clássico e ECS se a conversão em `bridge.hpp` não copiar `tint` e `emissive`. Mitigação: teste unitário comparando os campos convertidos. |
| **Como reverter** | Alterações restritas a `bridge.hpp`, UI de aviso e arquivos de Help. |
| **Leis** | **Lei 3:** ficha <= 2 páginas. **Lei 74:** texto do Help claro, curto e sem jargão técnico desnecessário. |
