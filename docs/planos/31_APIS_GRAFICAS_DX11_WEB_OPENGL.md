# 31. APIs graficas: Direct3D 11, OpenGL e Web

Data: 2026-12-31. Estado: DX11 e GTAO no OpenGL tem codigo pronto, **ainda nao compilado nem visto na tela**. Web e so estudo.

> **Decisão do João (31/12/2026):** a exportação para a web será em **WebGPU**. WebGL2 fica fora: não tem compute e pediria um segundo renderizador. Nada implementado ainda.

## Resposta curta

- **DX11:** da. O backend ja existia; faltava ligar na compilacao (`TOOL_WITH_D3D11`, preset `editor-gpu-dx11`).
- **Web:** da, em **WebGPU** (decidido), so para o jogo exportado. E um porte, nao uma opcao para ligar.
- **OpenGL:** ganhou o GTAO. O resto precisa de trabalho por recurso (tabela abaixo).

## 1. Direct3D 11

Feito (nao muda D3D12, Vulkan nem OpenGL):

- `diligent_device_init.cpp`: o D3D11 nao pedia os recursos de textura (`requestTextureFeatures`), entao a compressao BC ficava desligada.
- `diligent_resources.cpp`: o buffer de indices visiveis (`gpu_scene.hpp:406`, `gpu_renderer_passes_aux.cpp:566`) e estruturado e pedia bind de vertex buffer. O D3D11 nao aceita isso (spec 11.3). Ele so e lido por SRV.

Conferido fora da engine: `fxc` 5.0 sobre os HLSL de `assets/shaders`: 101 pontos de entrada compilaram e 4 falharam. Tres sao de ray tracing (`rt_refl`, `sunvis`, `DdgiTraceDxr`), que so sao criados em D3D12/Vulkan. O quarto, `ProbeUpdateSH.compute.hlsl` (erro X4026), nao e citado por nenhum codigo. O teste nao usa os macros que o Diligent injeta.

O que no D3D11 fica no caminho simples (esperado):

| Item | Onde |
|---|---|
| Sem ray tracing (RT, RTAO, reflexo RT por hardware) | `gpu_renderer_init.cpp:522`, `:656` |
| Sem tempo de GPU (profiler mostra 0) | `diligent_device_init.cpp:233`, `rhi.hpp:400` |
| Sem cache de shader em disco: compila tudo a cada abertura | `diligent_pipeline_cache.cpp:6-73`, `diligent_device.cpp:208` |
| Sem bindless | `diligent_device.cpp:213` |
| Sem pre-criacao de textura em outra thread | `diligent_resources.cpp:65` |
| Multi-draw indireto vira um laco de draws (o Diligent faz) | `DeviceContextD3D11Impl.cpp`, `DrawIndexedIndirect` |

Falta verificar na tela: criacao dos pipelines, Entity Manager e culling na GPU, oclusao Hi-Z, DDGI, interface do editor, troca de API em uso, tempo de abertura (o FXC e lento nos shaders grandes, como `rt_lightprism.hlsl`) e FSR 1.
Nao ha selftest de D3D11: os testes por backend cobrem D3D12 e Vulkan.

Etapas: (1) compilar `editor-gpu-dx11`; (2) abrir com `--api d3d11` e ler o log atras de `TOOL-E`/`TOOL-W`; (3) comparar a imagem com o D3D12; (4) acrescentar D3D11 ao selftest.

## 2. OpenGL (contexto 4.3; GLSL 430 gerado por `tools/shaders/build_glsl.py`)

Ja funciona pelo codigo: PBR forward, sombras, transparentes, clusters de luz (compute), SSAO, bloom, FXAA, pos-efeitos, SSR, volumetrica, particulas, skybox, espelho, SpriteUI.

| Recurso | No OpenGL hoje | Motivo | GL 4.3 basta? | Tamanho |
|---|---|---|---|---|
| GTAO | ligado neste lote | so faltava o GLSL; sao 3 pixel shaders | sim | pequeno (feito) |
| SSS separavel | nao | `gpu_renderer_init.cpp:194`; sem GLSL | sim | pequeno a medio |
| Vetores de movimento | nao | `:242`; sem GLSL | sim | medio |
| FSR 1 | nao verificado | `fsr1.hpp` nao exclui o GL, mas nao ha GLSL em `glsl/` | sim | pequeno se faltar so o GLSL |
| Culling por frustum na GPU | nao | `:328`; compute + draw indireto | sim | medio |
| Oclusao Hi-Z na GPU | nao | depende do culling acima | sim | medio a grande |
| Entity Manager na GPU | nao | `:97` | sim | grande |
| DDGI (GI por sondas) | nao | dentro de `if (!gl)` | sim | grande |
| Deferred | nao | `:386` | sim | medio |
| Light Prism RT por compute | nao | `:618` | sim (muitos buffers: medir limites) | grande |
| RT por hardware | nao | so D3D12/Vulkan | nao: nem 4.6 tem ray tracing padrao | fora |
| Bindless | nao | `diligent_device.cpp:213` | nao: extensao ARB; o Diligent nao expoe no GL | fora |
| Tempo de GPU | nao | o renderer nao liga no GL | sim (timer query) | pequeno, precisa medir |
| Hot reload do PBR | nao | `gpu_renderer_resources.cpp:200`; GLSL e gerado fora | sim | medio |
| Cache de PSO/bytecode | nao | so D3D12/Vulkan | sim (program binary) | medio |

Nada disso pede 4.6. O gargalo e gerar e validar GLSL dos shaders de compute, nao a versao do GL.

GTAO, o que mudou: 3 entradas em `build_glsl.py`, 3 arquivos `gtao*.ps.430.glsl`, criacao do passe fora do `if (!gl)`, e a opcao deixa de ficar cinza no OpenGL (`editor_settings_rows.cpp`). `glslangValidator`, `check_bindings` e `check_mirror` passam.
Falta: ver no driver real (canto escurece, chao aberto nao, igual ao Vulkan) e rodar o `testDdgiAndGtao` tambem com OpenGL.
Para voltar: desfazer esses arquivos; o OpenGL volta ao SSAO.

Ordem sugerida: SSS, vetores de movimento, culling na GPU. Um por lote, com captura comparada ao Vulkan.

## 3. Web

Provas:

- O Diligent local compila para Emscripten com GLES e WebGPU (`third_party/DiligentCore/CMakeLists.txt:213-216`).
- WebGL2 e GLES 3.0. O Diligent so liga compute com GLES 3.1 ou extensao (`RenderDeviceGLImpl.cpp:908`): no WebGL2 nao ha compute.
- O backend WebGPU do Diligent converte HLSL para SPIR-V e depois WGSL (`ShaderWebGPUImpl.cpp:70` e `:206`): os HLSL da engine sao o ponto de partida.
- Hoje o projeto desliga o WebGPU (`cmake/Dependencies.cmake:107`), o RHI so tem o nome `Backend::WebGPU` (sem inicializacao) e nao ha `__EMSCRIPTEN__` em `engine/`. `emcc` nao esta no PATH desta maquina.
- Navegadores (web.dev, 25/11/2025, https://web.dev/blog/webgpu-supported-major-browsers): Chrome/Edge em Windows, macOS, ChromeOS e Android 12+; Firefox em Windows e macOS ARM; Safari 26. Linux ainda com lacunas.

**Caminho unico: WebGPU**, so para o jogo exportado (nao o editor).

- Tem compute, entao clusters de luz, descarte na GPU e DDGI podem ser levados. Os HLSL sao reaproveitados, conferidos um a um.
- O navegador traduz WebGPU para Vulkan, Direct3D 12 ou Metal; nao passa por OpenGL.
- **Ray tracing por hardware fica fora:** o padrao WebGPU nao tem. Os recursos que dependem dele usam o caminho sem RT.
- Alcance: navegadores recentes (lista acima). Sem WebGPU, o jogo mostra um aviso claro em vez de tela preta.
- Risco: diferencas de WGSL (formatos de UAV, limites de binding).

Etapas pequenas, cada uma com prova antes da proxima:

1. Instalar o Emscripten e compilar so `core`, `math` e `ecs` para wasm (sem graficos).
2. Triangulo SDL3 + Diligent WebGPU num alvo separado, sem tocar no editor.
3. Passar cada HLSL pelo conversor SPIR-V para WGSL e anotar o que falha.
4. `initWebGPUDevice` no RHI, atras de opcao de CMake desligada por padrao. Tirar `Backend::GLES` da lista da Web em `backendPriority` (`rhi.hpp:33`) e ajustar `tests/test_render.cpp:91`, que hoje espera a queda para GLES.
5. Renderer minimo (PBR, sombras), depois clusters e efeitos.
6. Carregar assets sem disco, audio (miniaudio), threads (exigem cabecalhos COOP/COEP) e rede.

Riscos: `std::thread`/`std::async` na engine; leitura sincrona de arquivos; laco principal precisa virar callback do navegador; tamanho do wasm. Nada disso foi medido.

Testes: nenhum foi feito para a web. A etapa 1 e o primeiro.
