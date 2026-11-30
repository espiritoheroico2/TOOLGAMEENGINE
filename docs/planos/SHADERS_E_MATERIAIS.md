# Plano Arquitetural — Shaders Básicos, Materiais Customizados e Live Shader Editor

**Protocolo:** `/system-auto-builder` (análise de lacunas, pré-requisitos e escopos atômicos)  
**Objetivo:** Permitir que a ToolEngine compile shaders em segundo plano, ofereça uma biblioteca pronta de shaders básicos (reflexo, brilhante/clearcoat, emissão/bloom, holograma/fresnel, vidro/refração, água) e permita editar shaders com visualização em tempo real (hot-reload).

---

## 1. O que a ToolEngine já possui (Reuso Primeiro)

- **PBR base (`assets/shaders/hlsl/pbr.hlsl`)**: Albedo, Metallic, Roughness, Normal Map, Emissive (`EmissionPS` + Dual Kawase Bloom com Karis Average + IGN Dithering), Alpha Cutoff, Double-Sided, CSM + Point/Spot Shadows, SSAO.
- **Materiais como assets (`apps/editor/material_asset.hpp`)**: já salva/carrega `.json` em `Materials/` com miniaturas no painel Assets.
- **Editor de texto/código em SpriteUI (`apps/editor/coding_panel.hpp`, `assets_spriteui.hpp`)**: já edita e salva arquivos de texto/código dentro do projeto.
- **RHI multi-API (`engine/rhi/include/tool/rhi/rhi.hpp`, `engine/rhi_diligent/src/diligent_device.cpp`)**: compila HLSL em tempo de execução via `createShader` + `createPipeline` para Vulkan, D3D12, D3D11 e OpenGL.

---

## 2. Pré-requisitos e Lacunas Identificadas (O que falta antes de cada shader)

Para implementar um **Editor de Shaders + Biblioteca de Shaders Básicos** sem travar o editor nem quebrar o `EntityManager`, precisamos preencher 5 lacunas arquiteturais:

| # | Lacuna / Pré-requisito | Por que é obrigatório | Onde encaixa |
|---|---|---|---|
| **G1** | **Compilação de Shaders em Segundo Plano + Cache de Pipeline** | Compilar HLSL→SPIR-V/DXIL na thread principal trava o editor (50–300 ms por shader). | Worker thread em `ShaderLibrary` (`engine/render`) + troca atômica do `PipelineId` no início do próximo frame (mantendo o shader anterior ou magenta de erro enquanto compila). |
| **G2** | **Hot-Reload + Painel de Erros em Tempo Real** | Editar um shader e ver o resultado instantaneamente na Scene/Game sem reiniciar. | File-watcher (`last_write_time`) em `Assets/Shaders/*.hlsl` + botão `Apply / Compile` no editor de código + log de erro de compilação com número da linha direto no Console/Editor. |
| **G3** | **Interface de Superfície (`SurfaceShader` include)** | Evitar que o usuário tenha que reescrever CSM, luzes do Light Prism, SSAO e neblina em cada shader novo. | Incluir `surface_common.hlsl`: o usuário escreve apenas `void SurfaceMain(SurfaceIn IN, inout SurfaceOut OUT)` (igual Unity Surface / Godot Spatial), e a engine injeta toda a iluminação/sombras/EM automaticamente! |
| **G4** | **Environment Map / Reflection Probe (IBL)** | Shaders **reflexivos** (espelho, metal cromado, vidro, água) precisam de uma cubemap do céu/cena (`TextureCube`) além da luz direcional. | Pré-filtrar o Skybox atual em uma Cubemap de irradiância/especular (`IBL` 6 faces + mips de roughness) ligada num slot fixo do `pbr.hlsl`. |
| **G5** | **Uniforms Customizados por Material (`MaterialParamsCB`)** | Cada shader precisa de parâmetros próprios editáveis no Inspector (ex.: intensidade de Fresnel, velocidade da onda da água, força do clearcoat). | Bloco de 16 floats (`float4 userParams[4]`) no `Material` + parser de anotações `// @param name min max default` no `.hlsl` para gerar sliders automaticamente no Inspector! |

---

## 3. Catálogo de Shaders Básicos (Implementação por Fases)

### Fase 1 — Shaders prontos sem novos passes de render (usam o pipeline PBR + Bloom atual)
1. **Emissão / Neon (`emissive_glow.hlsl`)**: cor HDR multiplicada por `emissionStrength` (alimenta o Dual Kawase Bloom automaticamente) + pulso opcional por `time`.
2. **Brilhante / Verniz / Clearcoat (`glossy_clearcoat.hlsl`)**: camada especular secundária (GGX com roughness baixa `0.04` + Fresnel Schlick `F0 = 0.04`) sobre o material base — ideal para pintura automotiva, cerâmica e plástico polido.
3. **Holograma / Fresnel Rim (`fresnel_hologram.hlsl`)**: borda luminosa baseada em `pow(1.0 - saturate(dot(N, V)), power)` + scanlines animadas por `worldPos.y` e `time`.
4. **Toon / Cel Shading (`toon_cel.hlsl`)**: quantização da iluminação difusa em 3 bandas suaves + contorno especular rígido.

### Fase 2 — Shaders que usam Environment Map (requer G4: Skybox Cubemap IBL)
5. **Reflexo Metálico / Espelho (`reflective_mirror.hlsl`)**: amostra `EnvMap.SampleLevel(reflect(-V, N), roughness * maxMip)` com Fresnel físico.
6. **Vidro / Cristal (`glass_refract.hlsl`)**: passe translúcido com Fresnel (reflexo nas bordas + transparência no centro) + distorção de normal.

### Fase 3 — Shaders com cópia de fundo (`SceneColorCopy`) e profundidade (`PrepassDepth`)
7. **Água Estilizada / Realista (`water_surface.hlsl`)**: ondas de Gerstner no Vertex Shader + espuma nas bordas via diferença de profundidade (`prepassDepth - fragDepth`) + reflexo IBL + refração de tela.

---

## 4. Network Graph (Escopo Futuro — Live Shader System)

```mermaid
flowchart LR
  A["Assets/Shaders/*.hlsl\n(SurfaceMain)"] --> B["ShaderCompilerWorker\n(Background Thread)"]
  B --> C["ShaderCache / PipelineMap\n(Troca Atomica por Frame)"]
  C --> D["GpuRenderer\n(pbr.hlsl + surface_common.hlsl)"]
  E["MaterialAsset (.json)\n+ @param Sliders"] --> F["Inspector Panel\n(Edicao em Tempo Real)"]
  F --> D
  G["Coding / Shader Editor\n(Hot-Reload ao Salvar)"] --> B
  B -. "Erro de linha" .-> H["Console / Status Bar"]
```

---

## 5. Rotas de Utilização
- **Criar e editar shader ao vivo:** `Assets (botão direito) -> New File (.hlsl) -> Abrir no Editor -> Escrever SurfaceMain -> Salvar (Ctrl+S) -> Compilação em background -> Hot-reload instantâneo na Scene/Game (erro mostra linha sem travar)`.
- **Aplicar shader básico em objeto:** `Inspector -> Material -> Selecionar Shader (Standard / Emissive / Glossy / Reflective / Hologram / Glass) -> Ajustar sliders automáticos -> Ver resultado em tempo real`.
