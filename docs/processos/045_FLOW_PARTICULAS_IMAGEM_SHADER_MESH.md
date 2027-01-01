# PROCESSO 045 — FLOW: Partículas com Imagem, Shader e Meshes Customizadas

**Autor:** Professor Flow  
**Juiz:** Juiz-2 (`f914a5ba-d4c3-47ff-99ef-870ee5b0720b`)  
**Plano de referência:** `docs/planos/24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md`  
**Parecer de referência:** `docs/planos/24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md`  
**Status:** plano **aprovado** em 26/12; nenhum código editado; espera decisões do João

---

## 1. Objeto da Demanda (Pedido Literal do João)
> "quero que seja possivel colocar imagem na particula, no momento só da pra escolher formatos primitivos e formas, quero poder criar particulas e colocar imagens, shaders ou gerar particulas com meshes. coloca isso em algum lugar, formalize um plano"

---

## 2. Provas Coletadas no Código Vivo (`arquivo:linha`)
1. **Formas procedurais sem imagem:**
   - `apps/editor/inspector_panel_components.cpp:204-206`: expõe apenas `Shape` (`Dot`, `Square`, `Triangle`, `Star`, `Ring`, `Streak (motion)`, `Smoke` -> `fx.form = 0..6`).
   - `engine/particles/include/tool/particles/effect.hpp:77`: *"forma do sprite: 0 bolinha, 1 quadrado... (so a vista por software a desenha; o shader da GPU usa o sprite padrao)"*.
   - `apps/editor/components.hpp:412-448`: `ParticleFxComp` **não** possui campo `texture` (quem possui `texture` é `PartOverride` em `inspector_panel_object.cpp:419,435` e `MeshRenderer::texturePath()`).
   - `engine/render/include/tool/render/particle_pass.hpp:21`, `engine/render/src/particle_pass.cpp:29`, `assets/shaders/hlsl/particles.hlsl:34`: `ParticleDraw` não tem `TextureId`; `ParticlePass` só declara `q.textureNames = {"GBuf"};`.
2. **Shader Nodes (`useShaderGraph`) escondido e parcial:**
   - `apps/editor/components.hpp:422-423`: `bool useShaderGraph = false; shader_graph::Graph graph;` existem, com serialização em `apps/editor/scene_io_misc.hpp:223,248` e pinos `ParticleColor`/`ParticleTemp` em `apps/editor/shader_graph.hpp:52-53`.
   - `apps/editor/inspector_panel_components.cpp:169-416`: não há controle nem `dropZone("asset-shadergraph")` na seção `Particle FX`.
   - `apps/editor/fx_particles.cpp:269-282, 358, 419-433`: `applyParticleGraph` roda na CPU por quad (sem efeito por pixel) e é ignorado quando `mesh != Sprite` (`Cube`/`Sphere`).
3. **Meshes travadas em primitivas e sem UI:**
   - `engine/particles/include/tool/particles/effect.hpp:32`: `enum class MeshKind : u8 { Sprite, Cube, Sphere };` (sem `Custom`/`Model` e sem `meshPath`).
   - `apps/editor/fx_particles.cpp:420, 443`: escolhe apenas `cube` ou `sphere`, e `world` só aplica escala e posição (sem rotação `q.rot`).
   - `engine/render/include/tool/render/gpu_renderer.hpp:1406-1427` (`drawParticleEcsMeshes`): já aceita qualquer `const Mesh& shape`, provando que o renderer suporta malhas customizadas sem precisar reinventar o passe.
   - `engine/particles_ecs/include/tool/particles_ecs/mesh.hpp:21`: `MeshLibrary` só embute `"quad"`, `"cube"` e `"sphere"`.

---

## 3. Estrutura do Plano (`docs/planos/24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md`)
Seguindo `docs/planos/MODELO_DE_PLANO.md` (capa + fichas <= 2 páginas por etapa):
- **Etapa 1 (M):** Imagem / Textura e flipbook opcional (`Effect::texture`, `ParticleDraw::tex`, `ParticlePass` com fallback 1x1 branco + quebra de merge por textura, `particles.hlsl`, UI com `assetRowStr` + `dropZone("asset-image")`).
- **Etapa 2 (G):** Shader Nodes (`.shadernodes.json`) no Inspector (`dropZone("asset-shadergraph")` + "Open in Shader Nodes" + hot-reload), avaliação por pixel na GPU quando usar UV/Time/Texture e suporte a malhas 3D.
- **Etapa 3 (G):** Meshes customizadas (`.obj`/`.gltf`/`.glb`/`.fbx`), `MeshKind::Model` + `meshPath`, rotação nas instâncias, cadastro na `MeshLibrary` do ECS, orçamento padrão (`1.024` instâncias) e LOD via `mesh_simplify.hpp`.
- **Etapa 4 (P):** Paridade Clássico vs ECS (`bridge.hpp` + `010_SISTEMA_DE_PARTICULAS_DUPLO.md`) e Help/exemplos.

---

## 4. Conformidade com as Leis
- **Lei 3 (<= 2 páginas por ficha):** Capa curta + 4 fichas independentes, cada uma abaixo de 2 páginas.
- **Lei 13 (arquivo > 1.200 linhas não cresce):**
  - `engine/render/include/tool/render/gpu_renderer.hpp` tem **5.020 linhas** — **saldo `<= 0L`** em todas as etapas; na Etapa 3, `drawParticleEcsMeshes` delega a montagem da matriz com rotação para helper externo (ex.: `particle_mesh_helper.hpp`), sem crescer `gpu_renderer.hpp`.
  - `apps/editor/inspector_panel_components.cpp` tem **1.093 linhas** — na Etapa 1, a UI de partículas será extraída para `apps/editor/inspector_panel_particles.cpp`, reduzindo `inspector_panel_components.cpp` para `< 900L` (bem abaixo de 1.200L).
- **Lei 34 (função <= 80 linhas — quebra explícita das 5 funções > 80L tocadas):**
  1. `InspectorPanel::particlesFx` (`apps/editor/inspector_panel_components.cpp:168`, **249L**) -> extrair na Etapa 1 para `inspector_panel_particles.cpp` em subfunções `<= 80L` (`particlesFxHeader`, `particlesFxEmitter`, `particlesFxMotion`, `particlesFxLife`, `particlesFxRender`, `particlesFxSubAndResidue`).
  2. `Editor::updateFx` (`apps/editor/fx_particles.cpp:8`, **255L**) -> quebrar na Etapa 2 em helpers `<= 80L` (`updateFxFluid`, `updateFxEcs`, `updateFxClassic`).
  3. `Editor::submitFx` (`apps/editor/fx_particles.cpp:284`, **214L**) -> quebrar na Etapa 1 em helpers `<= 80L` (`collectFxJobs`, `buildFxBatch`, `submitFxMeshes`, `submitFxQuads`).
  4. `effectFromJson` (`engine/particles/include/tool/particles/effect.hpp:174`, **218L**) -> quebrar na Etapa 1 em helpers `<= 80L` (`effectVisualFromJson`, `effectModulesFromJson`, `effectSubFromJson`).
  5. `effectToJson` (`engine/particles/include/tool/particles/effect.hpp:412`, **140L**) -> quebrar na Etapa 1 em helpers `<= 80L` (`effectVisualToJson`, `effectModulesToJson`).
- **Lei 47 (critérios objetivos de aceite):** Cada ficha define testes unitários específicos (antes falha / depois passa), medição e checklist de aceite na tela.
- **Lei 74 (clareza e ensino):** Etapa 4 e o parecer `014` trazem receitas simples de jogo sem jargão desnecessário.

---

## 5. Arquivos Liberados por Etapa (após `SENTENÇA: APROVADO` e decisão do usuário)
- **Etapa 1 (Imagem / Textura e Flipbook):**
  - `engine/particles/include/tool/particles/effect.hpp` (551L)
  - `apps/editor/inspector_panel_components.cpp` (1.093L -> encolhe) + novo `apps/editor/inspector_panel_particles.cpp`
  - `apps/editor/fx_particles.cpp` (488L)
  - `engine/render/include/tool/render/particle_pass.hpp` (44L) e `engine/render/src/particle_pass.cpp` (133L)
  - `assets/shaders/hlsl/particles.hlsl` (311L) (+ `tools/shaders/build_glsl.py` se necessário)
- **Etapa 2 (Shader Nodes `.shadernodes.json`):**
  - `apps/editor/components.hpp` (693L) e `apps/editor/scene_io_misc.hpp` (249L)
  - `apps/editor/inspector_panel_particles.cpp`, `apps/editor/fx_particles.cpp`
  - `apps/editor/shader_graph.hpp` (1.033L, sem passar de 1.200L), `apps/editor/shader_bake.hpp`
  - `engine/render/src/particle_pass.cpp`
- **Etapa 3 (Meshes Customizadas):**
  - `engine/particles/include/tool/particles/effect.hpp`
  - `apps/editor/inspector_panel_particles.cpp`, `apps/editor/fx_particles.cpp`
  - `engine/particles_ecs/include/tool/particles_ecs/mesh.hpp`
  - `engine/render/include/tool/render/gpu_renderer.hpp` (5.020L — **somente delegação para helper externo, saldo `<= 0L`**) + novo helper `engine/render/include/tool/render/particle_mesh_helper.hpp`
- **Etapa 4 (Paridade `035` e Help/Exemplos):**
  - `engine/particles_ecs/include/tool/particles_ecs/bridge.hpp`
  - `apps/editor/fx_particles.cpp`, `apps/editor/inspector_panel_particles.cpp`
  - `apps/editor/help/` (tópico de partículas) e `engine/particles/include/tool/particles/presets.hpp`

---

## 6. O Que Não Foi Verificado
- Compilação (`cmake --build`), execução de `ctest` / `selftest`, shaders HLSL/GLSL em GPU real (D3D12/Vulkan/OpenGL) e medição de FPS/tempo de passe (proibido executar builds ou binários nesta rodada).
- Contagem exata de linhas após a extração de `inspector_panel_particles.cpp` e dos helpers `<= 80L` (será conferida na entrega de cada etapa).

---

## 7. Pendências para Julgamento e Decisão
1. **Juiz-2:** Avaliar o Plano `24` e os presentes autos revisados (Leis 3, 13, 34, 47 e 74).
2. **João (usuário):** Confirmar as 2 decisões da capa do Plano 24 (Straight Alpha padrão + limite padrão de `1.024` instâncias para malhas customizadas).
