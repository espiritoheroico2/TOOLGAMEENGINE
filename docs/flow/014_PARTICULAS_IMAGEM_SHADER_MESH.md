# PLANO 014 — Partículas com Imagem, Shader e Meshes Customizadas

**Plano completo:** [docs/planos/24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md](../planos/24_PLANO_PARTICULAS_IMAGEM_SHADER_MESH.md)  
**Autos:** [docs/processos/045_FLOW_PARTICULAS_IMAGEM_SHADER_MESH.md](../processos/045_FLOW_PARTICULAS_IMAGEM_SHADER_MESH.md)

## RESUMO
Hoje o criador só vê um seletor de forma básica (`Dot`, `Square`, `Star`, etc.) que na GPU nem muda o desenho, e não consegue colocar uma imagem PNG, um Shader Nodes ou um modelo 3D seu nas partículas.
O Plano 24 divide isso em 4 etapas pequenas e seguras: (1) imagem/flipbook, (2) Shader Nodes no Inspector + GPU/3D, (3) malha customizada com rotação e orçamento, e (4) paridade entre os dois motores de partículas e Help.

## HOJE
- No Inspector (`apps/editor/inspector_panel_components.cpp:204`), só existe `Shape` (`fx.form = 0..6`), que segundo `effect.hpp:77` só é desenhado na vista por software — na GPU usa sempre o sprite padrão.
- `ParticleFxComp` (`components.hpp:412`) e `Effect` (`effect.hpp:66`) **não** têm campo de imagem/textura, e `ParticlePass` (`particle_pass.cpp:29`) só liga `GBuf`, sem textura de sprite.
- `useShaderGraph` existe em `ParticleFxComp` (`components.hpp:422`), mas não aparece no Inspector, só roda na CPU por quad (`fx_particles.cpp:269`) e é ignorado quando a partícula usa malha 3D (`fx_particles.cpp:358, 419`).
- `MeshKind` (`effect.hpp:32`) só tem `Sprite`, `Cube` e `Sphere` (também escondido do Inspector), mesmo `GpuRenderer::drawParticleEcsMeshes` (`gpu_renderer.hpp:1406`) já aceitando qualquer `tool::Mesh`.

## PROPOSTA
No Inspector de `Particle FX` (`FX rendering`), o usuário escolhe:
1. **Render as:** `Sprite (Billboard)` | `Cube` | `Sphere` | `Custom Mesh` (com campo/arraste de `.obj`/`.gltf`/`.glb`/`.fbx` e limite de instâncias).
2. **Image / Texture:** campo/arraste de PNG/JPG/TGA/DDS (+ grade opcional de flipbook `cols x rows` e `fps`).
3. **Shader Nodes:** campo/arraste de `.shadernodes.json` com botão *"Open in Shader Nodes"* e atualização ao vivo em billboards e malhas 3D.

## ITENS

1. **Etapa 1 — Imagem / Textura e Flipbook** — **mudar**
   - **1. Ajuda?** Sim: resolve direto colocar folha, fumaça desenhada, faísca ou moeda como imagem na partícula.
   - **2. Funciona hoje?** Não existe campo de textura nem slot de textura em `ParticlePass` (`components.hpp:412`, `particle_pass.cpp:29`, `particles.hlsl:34`).
   - **3. Limita expansão?** Não: manter textura 1x1 branca de fallback preserva 100% o modo procedural atual.
   - **4. Mexe em outros sistemas?** Toca `Effect` (`effect.hpp`), `ParticlePass` (`particle_pass.hpp/.cpp`), `particles.hlsl`, `fx_particles.cpp` e Inspector. `gpu_renderer.hpp` (4.831L) não cresce (Lei 13).
   - **5. Desempenho:** `ParticlePass::run` (`particle_pass.cpp:108`) precisa quebrar o merge de lotes quando `tex` mudar; custo esperado `< 0,2 ms` para 2.000 quads.
   - **6. Documentado?** Será documentado no Help do editor na Etapa 4.
   - **7. Blocos x código:** Alinhado via `Effect` + JSON.

2. **Etapa 2 — Shader Nodes (`.shadernodes.json`)** — **mudar**
   - **1. Ajuda?** Sim: hoje `useShaderGraph` está escondido e não roda em malha 3D nem por pixel.
   - **2. Funciona hoje?** Em parte: `components.hpp:422` e `fx_particles.cpp:269` existem, mas sem UI e sem suporte a malha 3D (`fx_particles.cpp:419`).
   - **3. Limita expansão?** Não: usa os pinos `ParticleColor` e `ParticleTemp` que já existem em `shader_graph.hpp:52-53`.
   - **4. Mexe em outros sistemas?** Toca `ParticleFxComp`, `scene_io_misc.hpp`, `fx_particles.cpp`, `shader_bake.hpp` / `particle_pass.cpp` e Inspector.
   - **5. Desempenho:** Cache por hash/revisão evita recompilar shader ao arrastar sliders.
   - **6. Documentado?** Será documentado com exemplo de fogo/dissolve na Etapa 4.
   - **7. Blocos x código:** Shader Nodes e runtime ficam alinhados pelo mesmo `.shadernodes.json`.

3. **Etapa 3 — Meshes Customizadas (`.obj`/`.gltf`/`.fbx`)** — **mudar**
   - **1. Ajuda?** Sim: permite destroços, pedras, flechas ou moedas 3D como partículas.
   - **2. Funciona hoje?** Não: `effect.hpp:32` trava em `Sprite`/`Cube`/`Sphere` e `fx_particles.cpp:420` só escolhe `cube` ou `sphere`, sem aplicar `q.rot`.
   - **3. Limita expansão?** Não: reutiliza o carregador de modelos do `MeshRenderer` e `MeshLibrary` do `particles_ecs`.
   - **4. Mexe em outros sistemas?** Toca `Effect`, `fx_particles.cpp`, `particles_ecs/mesh.hpp` e helper de lote (sem crescer `gpu_renderer.hpp`).
   - **5. Desempenho:** Risco de excesso de triângulos; mitigado com limite padrão de `1.024` instâncias + aviso de triângulos + LOD via `mesh_simplify.hpp`.
   - **6. Documentado?** Será documentado na Etapa 4.
   - **7. Blocos x código:** Alinhado via `Effect::mesh` e `meshPath`.

4. **Etapa 4 — Paridade Clássico x ECS (`035`) e Help** — **documentar e alinhar**
   - Garante que `bridge.hpp` propague textura/shader/mesh no modo `useEcs`, exibe avisos dos módulos não suportados no ECS (conforme `010_SISTEMA_DE_PARTICULAS_DUPLO.md`) e adiciona Help + exemplos.

## DEVOLVIDO AO PLANEJADOR
- Aguarda decisão do João sobre: (1) Straight Alpha padrão nas imagens de partícula e (2) teto padrão de `1.024` instâncias para malhas customizadas.
- Aguarda `SENTENÇA: APROVADO` do Juiz-2 no Processo `045` antes de qualquer edição em C++/HLSL.

## MUDANÇAS FEITAS
Nenhuma nesta rodada (somente leitura em código; formalização do plano e autos).

## ENSINO
Quando implementar as etapas, o Help do editor vai ensinar com 3 receitas curtas de jogo:
1. **Folhas caindo (Imagem):** arraste `folha.png` para `Image / Texture` e ligue rotação aleatória.
2. **Fogo estilizado (Shader Nodes):** arraste `fogo.shadernodes.json` para `Shader Nodes` usando `ParticleColor` e `ParticleTemp`.
3. **Destroços de parede (Mesh):** mude `Render as` para `Custom Mesh` e arraste `pedra.glb`.

## NÃO VERIFICADO
- Compilação, shaders HLSL/GLSL em GPU real e medição de FPS (proibido executar builds/binários nesta rodada).

## COMO REVERTER
- Nenhuma alteração de código foi realizada; apenas os 3 documentos `.md` (`docs/planos/24_*`, `docs/flow/014_*`, `docs/processos/045_*`) foram criados.
