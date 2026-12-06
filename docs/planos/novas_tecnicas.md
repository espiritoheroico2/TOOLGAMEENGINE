# Novas Técnicas — Análise do Abyssal Garden para a ToolEngine

**Fonte analisada:** `Noniv/abyssal-garden` (WebGPU / Single-File Engine)  
**Status:** Backlog técnico (avaliar após conclusão das tarefas atuais: `EM3` sombras GPU-driven e compactação de `MeshRenderer`)  
**Critério:** Apenas técnicas que agregam ganho real de desempenho, qualidade visual ou estabilidade **sem quebrar** o suporte genérico multi-API (Vulkan, D3D12, OpenGL) da ToolEngine.

---

## 1. O que a ToolEngine já possui (não precisa reimplementar)

- **Fullscreen Triangle:** `fsVb_`/`fsIb_` (3 vértices) em `engine/render/include/tool/render/gpu_renderer.hpp`.
- **GPU Timestamps com Ring Buffer:** `QUERY_TYPE_TIMESTAMP` + anel `kGpuSlots` em `engine/rhi_diligent/src/diligent_device.cpp`.
- **GPU Culling + Indirect Draw + LOD por grupo:** `EntityManager` + `GpuScene` (`em_cull.hlsl`, `drawIndexedIndirect`).
- **Animação 100% GPU (experimental):** `--gpu-motion` + `motion_cull.hlsl`.
- **Zero-alloc por frame:** reutilização de scratch buffers nos passes do `GpuRenderer`.

---

## 2. Técnicas recomendadas para avaliação futura (ordem de ROI)

### 2.1 Dual Kawase Bloom com Karis Average + Dithering Triangular (IGN)
- **Problema que resolve:** *Fireflies* (pixels especulares muito brilhantes piscando no bloom) e *banding* em gradientes escuros de 8 bits.
- **Como encaixa na ToolEngine:** Ajuste direto nos shaders de bloom (`assets/shaders/hlsl/bloom*.hlsl`) usando peso de luminância inversa (`1 / (1 + max(r, g, b))`) no primeiro downsample e dithering baseado em *Interleaved Gradient Noise (IGN)* no passe final de tone mapping.
- **Risco:** Muito baixo (drop-in em shaders de pós-processamento, compatível com Vulkan/D3D12/OpenGL).

### 2.2 Resolução Dinâmica (DRS) via GPU Timestamps
- **Problema que resolve:** Quedas bruscas de FPS quando a carga de fragment shader ou resolução aumenta.
- **Como encaixa na ToolEngine:** Conectar o tempo real de GPU já medido por `QUERY_TYPE_TIMESTAMP` em `DiligentDevice` ao `renderScale` + `FSR 1` já existentes no `GpuRenderer` (modo opt-in nas configurações gráficas, com histerese para evitar oscilação de resolução).
- **Risco:** Baixo (infraestrutura de timestamps e upscaling já existe).

### 2.3 Crash Sentinel no Boot (Downgrade Automático de Qualidade)
- **Problema que resolve:** Travamentos de driver (TDR/OOM/Device Lost) durante a inicialização gráfica deixarem o editor preso em um preset/API que sempre falha ao abrir.
- **Como encaixa na ToolEngine:** Gravar um arquivo sentinela temporário antes da inicialização do RHI/GPU e removê-lo após alguns segundos de frames estáveis; se o sentinela ainda existir no próximo boot, reduzir automaticamente o preset gráfico ou abrir com aviso seguro.
- **Risco:** Muito baixo.

### 2.4 Mega-Buffer Unificado no `EntityManager` (feito; verificado no código em 2026-12-06: engine/render/include/tool/render/gpu_scene.hpp:99-115)
- **Problema que resolve:** Trocas repetidas de Vertex/Index Buffer (`setVertexBuffer`/`setIndexBuffer`) entre grupos de malhas distintas.
- **Como encaixa na ToolEngine:** Hoje o `GpuScene` já concatena os 3 LODs dentro de cada malha registrada (`EmMeshRecord::combined`). Evoluir para concatenar **todas** as malhas do `EntityManager` em um único VB e um único IB globais (`baseVertex` + `firstIndex` por LOD), reduzindo trocas de estado na GPU e preparando o terreno para **Multi-Draw Indirect (MDI)**.
- **Risco:** Baixo/Médio (requer realocação/compactação do mega-buffer quando novas malhas são registradas ou removidas).

### 2.5 Reversed-Z Depth Buffer (`D32F`, clear `0.0`, `GREATER_EQUAL`) (feito; verificado no código em 2026-12-06: engine/render/include/tool/render/gpu_renderer.hpp:272)
- **Problema que resolve:** *Z-fighting* em mundos amplos (centenas de metros / quilômetros) com 100k–1M objetos.
- **Como encaixa na ToolEngine:** Inverter o mapeamento de profundidade na projeção (`near -> 1.0`, `far -> 0.0`), trocar `DepthFunc` para `GREATER_EQUAL` e clear de depth para `0.0`.
- **Pontos de atenção multi-API:**
  - **Vulkan / D3D12:** profundidade `[0, 1]` nativa.
  - **OpenGL:** exige `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)` (verificar comportamento no backend Diligent GL).
  - Revisar **todos** os pontos que leem profundidade: `Mat4::perspective`, reconstrução de profundidade linear no SSAO/soft particles, pirâmide Hi-Z (`occ_depth`/`hiz`/`occlusion`), e skybox/debug overlays.
- **Risco:** Médio (toca múltiplos passes e todos os backends; exige regressão visual completa).

### 2.6 Compactação Segura de Vértices (20 bytes, mantendo UV) — *Opcional*
- **Nota:** O formato de 16 bytes do *Abyssal Garden* **não** serve direto porque remove UVs (usando Triplanar Mapping).
- **Alternativa compatível com a ToolEngine:** `pos (float32x3, 12 B) + normal (snorm8x4, 4 B) + uv (float16x2, 4 B) = 20 bytes` (redução de 37,5% sobre os 32 bytes atuais, preservando texturas e normal maps de glTF/OBJ).
- **Risco:** Médio (altera layout de vértice nos pipelines e empacotamento em `GpuRenderer` e `GpuScene`).

---

## 3. Técnicas descartadas (não se adequam à ToolEngine)

- **Vértice de 16 bytes sem UV + Triplanar obrigatório:** quebraria modelos glTF/OBJ texturizados e normal maps.
- **Instancing de 36–48 bytes com Quatérnio + escala escalar única:** quebraria escala não-uniforme (`scale.x/y/z`) e hierarquias com shear. O gargalo real de memória hoje está na CPU (`sizeof(MeshRenderer) == 652 B`), não no `InstanceGPU`.
- **Grid 2D `16×16` + Run-Length Batching na CPU:** redundante e inferior ao `GpuScene` (compute culling 3D + indirect draw).
- **Pipeline SDF 3D + Surface Nets + Sparse Brick-Map + Volume 3D de AO/Sky + Shaders subaquáticos:** específicos de terreno procedural/oceano; só fariam sentido em um futuro módulo dedicado de terreno com cavernas, não como otimização geral da engine.
