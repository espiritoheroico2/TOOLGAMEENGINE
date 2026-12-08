# 70 - Reflexos DXR, SSAO opcional, Light e Shadows, velocidade da poeira

Estado em 2026-12-07: **pronto, compilado e testado.** Nada commitado.

Analise, plano e codigo: Gemini Hydrogen. Causa dos reflexos, revisao, correcoes, build, testes e medidas: Opus.

## Resultado

| Pedido | O que mudou | Onde |
|---|---|---|
| Objetos sumidos nos reflexos DXR | O raio ignorava camadas com "Emit SSR" desligado. Agora so a lista do ray tracing decide | Settings > Raytracing > Ray Tracing - Render Layers |
| SSAO e GTAO | O usuario escolhe; o padrao e GTAO. OpenGL e CPU so tem SSAO | Settings > Shadows > Ambient occlusion method; Console `aoMethod` |
| Light e Shadows | Categoria dividida em duas, com cabecalhos novos; a oclusao saiu de Advanced Light para Shadows | Settings > Light e Settings > Shadows; menu Options |
| Velocidade da poeira | 0 (parada) a 10; 1 e a velocidade de antes | Settings > Advanced Light > Dust speed; Console `volDustSpeed` |

A opcao "Receives reflections" da camada continua valendo para SSR e RT: superficie em camada com ela desligada nao mostra reflexo.

## Medidas (copia da cena do usuario, RX 6500 XT, Play, vista Game)

| Passe | D3D12 | Vulkan |
|---|---|---|
| GTAO | 0,40 ms | 0,40 ms |
| SSAO | 0,70 ms | 0,80 ms |
| RT por DXR/RayQuery, com reflexos | 1,70 ms | 1,70 ms |

Custo do passe de reflexo antes da correcao: nao medido. O raio passou de ate 4 trechos para 1.

## Testes

- Selftest: **979 verificacoes, 0 falhas** em D3D12 e Vulkan (`check_bindings.py`: sem conflito).
- `tool_tests`: **293 testes, 0 falhas**.
- `Render.CameraMath` (`tool_camera_math_tests.exe`): **33/33 aprovados** (`Q-181` resolvido).
- `gpu_test` em D3D12 e Vulkan: **OK** (`Q-152` resolvido ao copiar `spv_dxcompiler.dll`, `dxcompiler.dll` e `dxil.dll` em `POST_BUILD` + `WORKING_DIRECTORY`).
- Correcao extra (`TOOL-E135`): `[ERROR] TOOL-E135 RHI: setScissor fora do alvo` corrigido com `IDevice::backbufferSize` em `rhi.hpp`/`diligent_device.cpp` + sincronizacao e clamp de recorte em `apps/editor/ui_gpu_backend.hpp`.
- Imagem: na copia da cena, sem mudar as camadas, a bola roxa, a outra esfera e a plataforma voltaram ao reflexo em D3D12 e Vulkan, como na Light Prism.

## Corrigido na revisao

- O plano apontava a reutilizacao do TLAS como causa mais provavel; o teste na cena mostrou que era o filtro de camada.
- Se o GTAO falhasse num quadro, o SSAO rodaria com parametros velhos.
- A poeira usa uma fase acumulada na CPU: mudar a velocidade nao a faz saltar, e o shader nao mudou.
- "Light" era tambem o nome do tema claro e seria traduzido como "Claro" no Settings. O tema passou a se chamar "Light theme".

---

## A. Reflexos DXR — Causa Confirmada e Hipóteses Descartadas

### 1. Causa confirmada: filtro de camada do SSR (`RtInst[inst].layer.x & 2u`) aplicado no `rt_refl.hlsl`
- **Onde estava:** `assets/shaders/hlsl/rt_refl.hlsl` (linhas 131–158, entrado em `360f9ac`) e `engine/render/include/tool/render/gpu_renderer.hpp` (`buildSunAccel`, preenchimento de `RtInstInfo::layer[0]`).
- **Comportamento observado:** Na cena do usuário, a camada `Default` tinha `visibleInReflections = false` ("Emit SSR" / "Shows in SSR"). Como `rt_refl.hlsl` atravessava instâncias sem o bit `2u` (até 4 trechos), os objetos sumiam dos reflexos DXR enquanto apareciam no Light Prism.
- **Decisão:** Reflexos por raio obedecem apenas à lista própria do ray tracing (`rtLayerMask`, "Ray Tracing - Render Layers"). `visibleInReflections` ("Shows in SSR") vale só para o SSR; `reflects` (`reflBits & 1`) continua valendo nos dois.

### 2. Hipóteses descartadas para este defeito
- **Hipótese 1 (reutilização do TLAS `tlasSig_` / falta de `WaitForIdle()` no D3D12):** Descartada para este defeito — ligar `visibleInReflections` na cena do usuário fez o DXR refletir tudo normalmente sem mexer em TLAS ou RHI.
- **Hipótese 2 (culling `skipCulled` / malhas dinâmicas):** Descartada para este defeito — os objetos que sumiam estavam na cena e no TLAS, mas eram atravessados no `rt_refl.hlsl`.

---

## B. O que foi feito nos reflexos

1. **`assets/shaders/hlsl/rt_refl.hlsl` (`RtReflCS`):** Substituído o laço de 4 trechos com filtro `RtInst[inst].layer.x & 2u` por um único `TraceRayInline` (`TMin = 0.002`, `TMax = max(1.0, fwd.w)`), mantendo `isHit` / `hitInst` / `hitT`.
2. **`RtInstInfo::layer` (`gpu_renderer.hpp`, `rt_refl.hlsl`, `rt_lightprism.hlsl`):** Mantido o layout de 48 bytes com `layer` marcado como reservado; removido o preenchimento de `layer[0]` e sua mistura na assinatura em `buildSunAccel`.
3. **Rótulos e traduções (`inspector_panel.hpp`, `render_layers.hpp`, `pt-BR.json`, `es.json`):** Renomeado `"Shows in reflections"` para `"Shows in SSR"` (`"Aparece no SSR"` / `"Aparece en SSR"`) e atualizado o comentário em `render_layers.hpp`.
4. **Selftest (`apps/editor/selftest.hpp`):** Adicionado teste em D3D12/Vulkan usando `EntityManager` (`rtBackend = 2`, `rtReflections = true`) com cubo vermelho emissivo sem bit `2u` (`reflBits = 1`), validando que ele reflete no chão espelhado e respeita `rtLayerMask`.

A lista de opcoes por categoria esta em `docs/SETTINGS_INVENTARIO.md`.
