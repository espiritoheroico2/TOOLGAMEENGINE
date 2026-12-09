# Ray tracing: estado atual e planejamento

Estudo somente de leitura. Nenhum codigo foi alterado.

Legenda: **CONFIRMADA** (com caminho:linha ou URL lido) ou **ESTIMATIVA** (raciocinio, sem medicao). Numeros de desempenho nao medidos aparecem como "a medir".

## 1. Estado atual

### 1.1 O que a opcao "Enable ray tracing" faz hoje

Resumo: o ray tracing do projeto e so CPU, restrito ao AO por raios no renderizador por software (SoftRenderer). Na GPU, as opcoes de RT nao fazem nada.

- **Defaults**: `rayTracing` = true e `rtAo` = false, lidos com `ser::flag` em `apps/editor/project.hpp:381-382`. `rtAoRays` (padrao 16, faixa 1 a 64) em `project.hpp:383`; `rtAoRadius` (padrao 0.6 m) em `project.hpp:384`. Struct em `engine/render/include/tool/render/lighting.hpp:80-87`. **CONFIRMADA**.
- **Rotulos da UI**: "Enable ray tracing", "Ray-traced ambient occlusion (CPU)", "RT AO rays per pixel", "RT AO radius (m)" em `apps/editor/main.cpp:2143-2148` e `apps/editor/settings_panel.hpp:711-714`. O rotulo ja diz "(CPU)". **CONFIRMADA**.
- **Unica consumidora**: o bloco `if (lset.rayTracing && lset.rtAo)` em `apps/editor/editor_state.hpp:1348`. Fora dele, `rayTracing` so e lido na serializacao. **CONFIRMADA** (busca por `rayTracing` no repositorio).
- **Onde o RT AO entra**: `renderer.setRayTracedAo(...)` em `apps/editor/editor_state.hpp:1369`. O metodo existe so em `engine/render/include/tool/render/soft_renderer.hpp:282`. A GPU (`GpuRenderer`, `gpu_renderer.hpp`) nao tem nenhuma chamada a RT. **CONFIRMADA**.
- **Porque o usuario ve "nao funciona"**:
  1. Com a vista na GPU (Diligent -> readback, `editor_state.hpp` cabecalho, linha 6), o RT AO nao e aplicado. O AO visivel e o SSAO da GPU (`gpu_renderer.hpp:263, 378`).
  2. Na CPU, o caminho funciona, mas e caro. Medicao registrada no proprio projeto: RT AO com 24 raios ~230-300 ms por quadro a 640x360 em maquina de 2 nucleos (`docs/referencia/CHANGELOG.md:161`). **CONFIRMADA** (medicao anterior do autor, nao refeita aqui).
  3. A opcao "Enable ray tracing" vem ligada por padrao, mas, sozinha, nao muda nenhum pixel. O usuario ve a caixa marcada e nenhum efeito.

### 1.2 CPU x GPU no caminho atual

| Parte | Onde roda | Referencia |
|---|---|---|
| BVH da cena (`LightPrism::Rt::Bvh`) | CPU, reconstruido so quando a assinatura da cena muda (`rtSignature()`) | `editor_state.hpp:1350-1364`, membro `rtBvh_` em `editor_state.hpp:264` |
| Triangulos enviados ao BVH | CPU; so objetos visiveis (voxels de fora ficam de fora, "por enquanto") | `editor_state.hpp:1345-1358` |
| Raio de AO por pixel (`RtAmbientOcclusion`) | CPU, multithread por faixas de pixel | `soft_renderer.hpp:742`; `third_party/LightPrism/include/LightPrism/Rt/RtEffects.hpp:22, 70`; CHANGELOG `docs/referencia/CHANGELOG.md:159` |
| Shadow RT (`RtShadowConfig`) | So existe na biblioteca (CPU); nao esta ligado na engine | `RtEffects.hpp:15` |
| Probe grid de GI por raios (`ProbeGrid`) | So existe na biblioteca; nao ligado | `third_party/LightPrism/include/LightPrism/Rt/ProbeGrid.hpp:45` |
| AO na GPU | SSAO por kernel (nao e ray tracing) | `gpu_renderer.hpp:263, 378` |

Nota: `RtAmbientOcclusion` recebe o indice do pixel para o gerador de amostras (`RtEffects.hpp:70`). O resultado e igual com mais threads (CHANGELOG 159).

## 2. O que falta no RHI

### 2.1 Interface atual

`engine/rhi/include/tool/rhi/rhi.hpp`:
- `IDevice` (`rhi.hpp:169`): cria buffer, textura, shader, pipeline; `beginCommands`, `submit`, `present`. Capacidades: so `supportsCompute()` e `supportsIndirect()` (`rhi.hpp:221-222`). **CONFIRMADA**.
- `ICommandList` (`rhi.hpp:120`): `drawIndexed`, `dispatch` (vazio por padrao, `rhi.hpp:158`), `drawIndexedIndirect` (vazio, `rhi.hpp:162`). **CONFIRMADA**.
- `Backend` (`rhi.hpp:15`): Null, Vulkan, D3D12, WebGPU, GLES, D3D11. **CONFIRMADA**.

### 2.2 O que falta

Nenhum destes conceitos existe no RHI do projeto (busca por `RayTrac|RayQuery|AccelerationStructure|BottomLevel|TopLevel|ShaderBinding` em `engine/` so acha `newtoon_bvh.hpp`, que e fisica). **CONFIRMADA**.

Falta, em ordem:
1. Capacidade: `supportsRayTracing()` e, se necessario, `supportsRayQuery()` em `IDevice`, default `false`, como `supportsCompute`.
2. Acceleration structures: BLAS por malha (geometria triangular, buffers de vertice/indice), TLAS por quadro (instancias com transformacao).
3. Acesso a AS no shader: ou ray query (`RayQuery` em HLSL/GLSL, inline, no pixel shader) ou pipeline de RT (ray gen, hit, miss) com shader binding table.
4. Build e refit de AS, com barreiras e scratch buffer, no `ICommandList`.
5. Novos tipos de buffer/bind para AS no `BufferUsage` (`rhi.hpp:59`) e no descritor de bind.

### 2.3 O que o Diligent ja tem (a camada de baixo)

O DiligentCore instalado tem a API completa; o RHI do projeto nao a expoe.

- Interfaces: `third_party/DiligentCore/Graphics/GraphicsEngine/interface/BottomLevelAS.h`, `TopLevelAS.h`, `ShaderBindingTable.h`. **CONFIRMADA**.
- Build de AS: `BuildBLASAttribs` (`DeviceContext.h:1378`), `BuildTLASAttribs` (`DeviceContext.h:1499`). **CONFIRMADA**.
- Pipeline de RT: `CreateRayTracingPipelineState` (`RenderDevice.h:200`). **CONFIRMADA**.
- Backend Vulkan: `third_party/DiligentCore/Graphics/GraphicsEngineVulkan/src/BottomLevelASVkImpl.cpp`, `TopLevelASVkImpl.cpp`, `include/ShaderBindingTableVk.h`, `RenderDeviceVkImpl.cpp:577`. **CONFIRMADA**.
- Caps: `RayTracingProperties` (`GraphicsTypes.h:2236`), com `MaxInstancesPerTLAS`, `ShaderGroupHandleSize`, etc. (`GraphicsTypes.h:2248-2250`). Flags `RAY_TRACING_CAP_FLAG_INLINE_RAY_TRACING` (ray query) e `STANDALONE_SHADERS` (pipeline RT) em `GraphicsTypes.h:2216-2232`. **CONFIRMADA**.
- Backend D3D12 (DXR) tem testes de BLAS/TLAS/SBT em `third_party/DiligentCore/Tests/IncludeTest/GraphicsEngineD3D12/`; implementacao nao lida aqui. **a confirmar**.
- D3D11 e GLES: sem API de RT. **ESTIMATIVA** (nao foi buscado nos headers dos backends; o projeto assume isso em `docs/estudos/DIRECTX12_DXR.md`).

### 2.4 Ponto bloqueante: RT esta desligado na criacao do dispositivo

- `DeviceFeatures::RayTracing` tem default `DEVICE_FEATURE_STATE_DISABLED` (`GraphicsTypes.h:1662-1663`). **CONFIRMADA**.
- O Vulkan so habilita as extensoes de RT se `EnabledFeatures.RayTracing != DISABLED` (`third_party/DiligentCore/Graphics/GraphicsEngineVulkan/src/EngineFactoryVk.cpp:956, 972-1032`). **CONFIRMADA**.
- A engine cria o dispositivo Vulkan em `engine/rhi_diligent/src/diligent_device.cpp:817-824` e nao define `Features.RayTracing`. Logo, hoje, o Vulkan nao carrega VK_KHR_ray_query nem VK_KHR_acceleration_structure. **CONFIRMADA** (a leitura do default do `EngineVkCreateInfo` nao foi feita; se o default for OPTIONAL, o efeito e o mesmo porque o driver ainda precisa aceitar).
- Consequencia: a F0 pode consultar as capacidades sem mudar o dispositivo. Pedir `OPTIONAL` ou `ENABLED` so comeca na F1, pois muda a criacao para todos os usuarios.
- Mapeamento util: `RAY_TRACING_CAP_FLAG_INLINE_RAY_TRACING` = ray query (`EngineFactoryVk.cpp:221-222`), que e o caminho escolhido para a F1.

## 3. Hardware: RX 6500 XT

- **CONFIRMADA (resultado de busca, paginas nao abertas)**: Navi 24 (RDNA 2), 16 CUs, com um acelerador de raios por CU, portanto 16 aceleradores. Ray tracing via DirectX Raytracing. Fontes: https://en.wikipedia.org/wiki/RDNA_2 ; https://www.tomshardware.com/reviews/amd-radeon-rx-6500-xt-review-xfx ; https://videocardz.com/newz/amd-entry-level-rdna2-radeon-rx-6500xt-to-feature-1024-stream-processors-rx-6400-with-768 .
- Ressalva da mesma fonte: a Tom's Hardware descreveu o RT do cartao como "mostly just a checkbox feature", e a VRAM de 4 GB limita o RT. Isso e opinião de reviewer, mas e um aviso real para o planejamento de custo.
- Extensoes Vulkan necessarias (CONFIRMADA pelo codigo do Diligent, `EngineFactoryVk.cpp:980-1032`): VK_KHR_ray_query e VK_KHR_acceleration_structure (ambas exigidas pelo Diligent para RT), mais VK_KHR_buffer_device_address, VK_KHR_deferred_host_operations e SPIR-V 1.4.
- Driver AMD: Mesa/RADV habilita ray query e build de AS por padrao em RDNA 2 (Phoronix, Mesa 22.2: https://www.phoronix.com/scan.php?page=news_item&px=RADV-Ray-Queries-Default). Navi 24 nao e citado pelo nome. **ESTIMATIVA** para Navi 24 no RADV.
- Driver Windows (Adrenalin): **a confirmar nesta maquina**. Comando sugerido: `vulkaninfo --summary` (ou `vulkaninfo | findstr ray_query`) e checar `VK_KHR_ray_query` e `VK_KHR_acceleration_structure` na lista de extensoes do dispositivo "AMD Radeon RX 6500 XT".

**Veredito de hardware**: a RX 6500 XT tem aceleracao de raios por hardware (confirmado por fonte de review). Se o driver Windows expoe VK_KHR_ray_query, a F1 e viavel nesta placa. Isso precisa ser verificado na maquina do usuario antes da F1.

## 4. Planejamento em fases

### F0: diagnostico honesto (pequena, sem risco de desempenho)

- Entrega: a opcao "Enable ray tracing" mostra o estado real. Textos possiveis: "Sem suporte RT no RHI" (estado atual) ou "RT via ray query disponivel" (quando o dispositivo tem a capacidade). A caixa de RT AO fica desabilitada e explica "RT AO so na CPU" quando a vista esta na GPU.
- Como: `IDevice::supportsRayTracing()` (default false, como `supportsCompute`, `rhi.hpp:221`); implementacao no Diligent lendo `GetDeviceInfo().Features.RayTracing` e `RayTracing.CapFlags`. Ponto de extensao: `rhi_diligent/src/diligent_device.cpp:476` (ja faz isso para compute).
- Aceite: com backend Null/GL/D3D11, a UI mostra "sem suporte". Com Vulkan na RX 6500 XT (apos verificar a extensao), mostra "ray query disponivel" sem alterar o render. Sem mudar nenhum pixel. Teste novo em `apps/editor/selftest.hpp` para o texto do estado.
- Risco: baixo. O texto pode enganar se o driver expuser a extensao mas o build nao a habilitar. Por isso o F0 deve checar tambem `Features.RayTracing` (habilitado no dispositivo), nao so o driver.

### F1: RT AO por ray query na GPU (primeira entrega real)

- Escopo: AO por raio no fragment shader (ray query inline), substituindo o SSAO quando a opcao esta ligada e o dispositivo suporta. Sem pipeline de RT, sem SBT.
- Componentes:
  1. Ligar `Features.RayTracing = OPTIONAL` em `diligent_device.cpp:818-824`, para que a extensao entre so se o driver a tiver.
  2. BLAS por malha: construida uma vez por malha (ao carregar), com `BuildBLASAttribs`. Sem reconstrucao por quadro.
  3. TLAS por quadro: uma instancia por objeto visivel. Reconstrucao completa ou refit quando so as transformacoes mudam.
  4. Shader: `assets/shaders/hlsl/` novo passe de AO, usando `RayQuery` (SM 6.5+ / DXC) ou o equivalente SPIR-V; alimentado por TLAS e pelo mesmo buffer de normais/posicoes que o SSAO usa.
  5. Substituir o SSAO quando `rtAo` e `rayTracing` estao ligados e a capacidade existe; senao, mantem o SSAO. Fallback obrigatorio.
- Custo da TLAS (ESTIMATIVA, a medir):
  - Cada instancia Vulkan tem 64 bytes (struct VkAccelerationStructureInstanceKHR, conhecimento do spec, a conferir no header do SDK). 5.000 instancias = ~320 KB por quadro se for reenviada; 100.000 = ~6,4 MB por quadro. Reenvio por quadro com 100k e caro e deve ser evitado com refit.
  - Build de TLAS e aproximadamente O(N log N) para build completo e O(N) para refit. Nenhuma medicao feita.
  - Limite: `RayTracingProperties::MaxInstancesPerTLAS` (`GraphicsTypes.h:2249`) mostra o teto real do driver; a F1 deve ler esse valor e recusar a cena acima dele com aviso.
  - Para 100k objetos, a engine precisa de culling antes da TLAS (so o que a camera ve e o que entra). A TLAS deve conter so objetos visiveis em um raio de AO.
- Aceite (medido, a definir): (a) com RT AO desligado, o tempo de quadro e o mesmo de hoje (regra: RT desligado nao custa nada); (b) com 5.000 instancias, custo de TLAS por quadro dentro de um orcamento a definir (ex.: X ms na RX 6500 XT, medido no Windows); (c) imagem de AO na GPU bate com a CPU (`RtAmbientOcclusion`) em cena de teste, dentro de tolerancia; (d) `gpu_test vulkan` continua passando.
- Riscos:
  - Ruido: 1 raio por pixel e ruidoso. Precisa de filtro (bilateral ou temporal) e, com TAA/FSR, de reprojecao.
  - Custo de TLAS com 100k: pode nao caber no orcamento da RX 6500 XT (8 GB de VRAM). Medir antes de prometer.
  - Sem RT em GL/D3D11: o fallback SSAO tem que ser o caminho padrao desses backends.
  - Ordem de passes: AO precisa das normais e da profundidade do G-buffer ou do depth pre-pass; hoje o PBR e forward (`pbr.hlsl`). Verificar antes.

### F2: sombras por raio (opcional)

- Escopo: sombra do sol e de pontuais por ray query (1 raio por pixel e luz), para substituir o CSM ou o cubemap de pontual (`shadow_point.hlsl`).
- Componentes: mesma TLAS da F1; filtro de ruido (PCSS-like ou temporal); manter o CSM como fallback.
- Aceite: borda de sombra e contato melhores que o CSM em cena de teste; custo por luz medido; desligado = zero custo.
- Riscos: sombra com 1 raio e muito ruidosa; custo cresce com o numero de luzes; a LightPrism tem `RtShadowConfig` (CPU) que serve de referencia, nao de pronto para GPU.

### F3: reflexos por raio (por ultimo)

- Escopo: reflexo especular de superficies lisas (rugosidade baixa), com ray query ou pipeline RT (o pipeline so entra aqui, porque reflexo com recursao pede ray gen/hit/miss e SBT).
- Aceite: reflexo correto em superficie plana de teste; custo medido; fallback para IBL (`Ibl.hlsli`) quando desligado.
- Riscos: pipeline RT e SBT somam uma camada grande no RHI; e o efeito mais caro. Fazer por ultimo ou nao fazer.

## 5. Relacao com FSR e temporal

- O FSR nao esta no repositorio (`docs/estudos/UPSCALING_FSR_XESS.md:7` confirma que nao ha SDK de FSR/XeSS em `third_party/`). Para usar FSR, antes precisa de SDK ou de implementacao propria. **CONFIRMADA** (documento e busca).
- RT AO e RT sombra por 1 raio por pixel sao ruidosos. Um filtro temporal precisa de **motion vectors** (vetores de movimento) por pixel. O renderer atual nao os expoe ao passe de AO (busca nao feita em detalhe; ESTIMATIVA: precisam ser criados).
- Upscaling e denoise juntos exigem reprojecao consistente. Se o FSR entrar antes do RT AO, o denoise deve rodar antes do upscale (na resolucao nativa).

## 6. Recomendacao

1. Fazer F0 agora: e barato, honesto e corrige a principal confusao (a caixa marcada que nao faz nada na GPU). Adicionar `supportsRayTracing()` no `IDevice`.
2. Antes de F1, verificar na maquina do usuario: `vulkaninfo` com `VK_KHR_ray_query` e `VK_KHR_acceleration_structure` para a RX 6500 XT.
3. F1 com ray query, RT AO apenas, com fallback SSAO. Medir TLAS com 5k e 100k instancias antes de definir o limite de cena.
4. F2 e F3 so depois de F1 medida. F3 pode nao ser feita.

## 7. Pontos em aberto

- Verificar em qual backend o editor abre por padrao (`apps/editor/settings_panel.hpp` / `Settings > Graphics`), porque isso define se o usuario ve o RT AO.
- Confirmar o default do `EngineVkCreateInfo::Features` lendo `EngineFactoryVk.h` (nao lido aqui).
- Verificar `Features.RayTracing` no D3D12 (DXR) em `third_party/DiligentCore/Graphics/GraphicsEngineD3D12/`.
- Medir custo real de TLAS e de RT AO na GPU (nenhum numero deste arquivo e medido na GPU).

## 8. Plataformas (estado verificado no código)

| Backend | Reflexos/GI/AO/sombra por RayQuery | Light Prism GPU BVH (compute) | Observação |
|---|---|---|---|
| D3D12 | sim (DXR 1.1, SM 6.5 via DXC) | sim | Testado no selftest |
| Vulkan | sim (`VK_KHR_ray_query`) | sim | Testado no selftest (lavapipe) |
| D3D11 | não (`Features.RayTracing` desligado) | sim (`rt_lightprism.hlsl`) | Só o caminho Light Prism |
| OpenGL 4.3+ (desktop) | não | possível, precisa de GLSL do `rt_lightprism.hlsl` (não existe hoje) | Não há RayQuery no GL |
| WebGL2 (GLES) | não | não: sem compute shader | Só CPU ou fragment shader (mais caro) |
| WebGPU | não (sem ray query no WebGPU) | possível via WGSL e compute; não existe hoje | Backend `Backend::WebGPU` existe no enum, sem caminho RT |

Conclusão: o RT por hardware fica só em D3D12 e Vulkan. O Light Prism GPU BVH pode chegar ao OpenGL e ao WebGPU com um port do `rt_lightprism.hlsl`; o WebGL2 não tem compute e precisaria de um caminho de fragmento ou da CPU. Nada disso foi testado nos navegadores.

## 9. Ordem recomendada das otimizações (estudo por subagente, somente leitura)

1. **Orçamento de raios por distância e rugosidade** (feito: GI e AO caem para um quarto a partir de 150 m). Sem buffers novos.
2. **Meia resolução com reprojeção temporal** (pendente). Exige vetores de movimento no prepass e histórico. Ganho de até 4x com reprojeção.
3. **Acumulação temporal e ReSTIR** para luzes locais (pendente). Ver Bitterli et al., SIGGRAPH 2020.
4. **Denoiser SVGF** (Schied et al., 2017) depois do histórico. Permite 1 amostra por pixel.
5. **Refit ou atualização parcial do TLAS** (último). O bug D3D12 documentado em `gpu_renderer.hpp` ainda não está isolado.

## 10. MIS (Multiple Importance Sampling) para o RT de GI: estudo e plano

Fonte: vídeo "The Algorithm That Makes Ray Tracing 10x Faster" (canal ComputationallyBased) e a anotação de estudo que o usuário enviou (`otimiza_o_de_ray_tracing_com_mis.md`).

### 10.1 O que o artigo ensina (resumo)
- Path tracing puro sorteia direções na semi-esfera (amostragem pelo BRDF). Para fontes pequenas a chance de acertar a luz é quase zero, e a imagem fica ruidosa.
- **Amostragem direta de luz**: um raio de sombra vai até um ponto sorteado no emissor. Para área, a PDF do ponto é `P(luz) * P(triângulo) / área`, e o fator geométrico é `cosθ / d²`.
- **MIS com heurística de balanço** (Veach): cada estratégia recebe o peso `w_i = p_i / (p_1 + p_2)`. Em parede difusa a luz direta vence; em espelho o BRDF vence. Nenhuma das duas fica enviesada.

### 10.2 Mapa no motor (verificado em `rt_refl.hlsl`)
- **GI** (`RtReflCS`, bloco `nGi`): só amostra cosseno (`CosineHemisphere`). Quando o raio acerta um emissor, soma `emissiveMetal.rgb` com peso fixo `1/nGi`. Não existe amostragem direta de emissor de área. É o caso exato em que o MIS ajuda.
- **Luzes locais** (`RtLights`, bloco de sombra local): já usa raio de sombra direto até a luz. Ou seja, a amostragem direta existe para sombra, mas não para o GI indireto.
- **Sol**: sombra por raio direto na TLAS, sem MIS.
- **Reflexo**: amostra cone rugoso (`rough`). Espelho (`rough <= 0.02`) segue só o raio refletido, que é o caso em que o artigo diz que o BRDF deve vencer.

### 10.3 Plano de implementação (em ordem, uma mudança por vez)
1. **Luz direta no GI (MIS, etapa 1)**: para cada amostra de GI, além do raio de cosseno, sortear um emissor da lista `RtLights` (ou de malhas emissivas do Light Prism) e lançar um raio de sombra. A PDF da luz é `d² / (cosθ_luz * área)`, e a do cosseno é `cosθ / π`. Combinar com `w = p / (p_luz + p_cos)` nos dois casos.
   - Luz pontual e spot não têm área: não entram no MIS. Ficam só com o raio de sombra direto (já existe).
2. **Reduzir raios**: com MIS a variância cai, então dá para baixar `RT GI rays per pixel` de 2 para 1 mantendo a qualidade. Isso é o ganho de desempenho pedido.
3. **Espelho e reflexo rugoso**: manter só o BRDF no espelho (`rough <= 0.02`). Para reflexo rugoso, avaliar MIS depois do passo 1.
4. **Medição**: GPU zone `rt_refl` e `rt_lightprism` no Profiler, e comparação de ruído (desvio entre quadros parados) antes/depois.

### 10.4 Pontos de atenção
- Hoje o GI do caminho híbrido (DXR + Light Prism) ainda fica preto com reflexos ligados. O caminho não-híbrido (SSR + RT) funciona. Essa falha já existia no `HEAD` (não veio do SSR por distância, que foi abortado). Antes de mexer no MIS, o híbrido precisa ser corrigido ou desligado.
- MIS adiciona um raio de sombra por amostra. O ganho só aparece se o passo 2 reduzir raios; senão fica mais caro.
- Fora do artigo: ReSTIR (reuso espacial/temporal de amostras de luz) é a próxima opção para ganho grande com muitas luzes. Fica como estudo futuro, sem implementação.
### 10.5 Estado da implementação (passo 1)
- **Feito (Light Prism GI):** `setLightPrismBvh` monta a lista de triângulos emissores na ordem das folhas da BVH (`RtEmTri`, 64 bytes, `LpEm` em t6). Cada amostra de GI sorteia um emissor e um ponto nele, com raio de sombra. A emissão por acerto saiu do termo do cosseno.
- **Interruptor de depuração:** bit 5 da flag da CB (`eye.w`). Desligue com `TOOL_RT_GI_DIRECT=0` (variável de ambiente) ou `setRtGiDirectLight(false)`.
- **Testes automatizados (selftest, 705 checks, 0 falhas):** contagem da lista de emissores (vazia sem emissão; uma entrada por triângulo emissor) e o estimador da amostragem direta, comparado com a integral calculada por grade no mesmo triângulo (tolerância 2%).
- **Pendente (visual):** comparação de ruído com a amostragem direta ligada e desligada, na mesma câmera.
- **Não coberto:** DXR (`rt_refl.hlsl`) continua com a emissão por acerto; escolha de emissor uniforme; custo de reconstruir a lista quando a BVH muda.

### 10.6 Próximos passos
1. Teste visual A/B do passo 1 (pendente, pelo usuário).
2. Passo 2: padrão de raios de GI reduzido de 4 para 2 (feito; ver 10.8). Comparação visual do ruído ainda pendente.
3. Passo 3: MIS no DXR e escolha de emissor por potência.
### 10.7 Medição automatizada (selftest, 717 checks, 0 falhas)
- Mesma geometria de emissor (triângulo de área 0,5 a 1 m), 4000 repetições por estimador:
  - Amostragem direta com 1 amostra tem variância menor que só cosseno com 1 e com 4 amostras.
  - As médias dos dois estimadores batem em 5%.
- Conclusão: para o termo de emissores, a amostragem direta permite reduzir os raios de GI de 4 para 1 sem perder ruído. Isso vale só para a parte de emissão. Sol, céu e ambiente continuam com amostras de cosseno.
- Ainda não mudei o padrão de raios de GI do projeto: falta a comparação visual com o interruptor `TOOL_RT_GI_DIRECT`.

### 10.8 Padrão de raios de GI: 4 → 2
- Decisão do usuário: reduzir o padrão de 4 para 2 raios por pixel, com a comparação visual feita depois.
- Alterados: `rtGiRays` em `engine/render/include/tool/render/lighting.hpp` (duas structs), `rtGiRays_` em `gpu_renderer.hpp` e o valor padrão ao ler o projeto em `apps/editor/project.hpp` (`"rtGiRays"`, 2 quando ausente). Cenas que já salvaram `rtGiRays` mantêm o valor gravado.
- Verificação: build Release e selftest com 717 checks, 0 falhas, em D3D12 e Vulkan.
- Para comparar com o modo antigo, use 4 raios na janela de Lighting, ou `TOOL_RT_GI_DIRECT=0` para desligar a amostragem direta.

### 10.9 Escolha de emissor por potência (MIS passo 3, parte do Light Prism)
- Antes: o emissor era sorteado com probabilidade 1/N, sem olhar o brilho nem o tamanho.
- Agora: `weightEmitters` (em `gpu_renderer.hpp`) dá a cada triângulo emissor a probabilidade `p = lum(emissão) × área / soma`. Guarda a CDF em `v0.w` e `p` em `e1.w` (o layout de 64 bytes não muda).
- O shader (`rt_lightprism.hlsl`) escolhe o emissor por busca binária na CDF e divide a contribuição por `p`, então o estimador continua sem viés.
- Testes automáticos (4 novos, 725 checks, 0 falhas em D3D12 e Vulkan): probabilidade proporcional à emissão (3:1 → 75%/25%), proporcional à área (1:4 → 20%/80%), sorteio por CDF acerta 75% do emissor forte (1%) e o estimador `f/p` soma o valor correto (1%).
- Não coberto: DXR (`rt_refl.hlsl`) ainda usa emissão por acerto; o ganho visual precisa de comparação com a cena real.

### 10.10 Draw calls da sombra de ponto (análise, sem mudança)
- Cada face suja da sombra de ponto faz um desenho de tela cheia para limpar a faixa de cor (`pointClearPipe_`, `gpu_renderer.hpp` ~1389). São 1 draw por face suja, não o motivo principal dos +30 draw calls.
- Remover esse desenho exige um `clearColor` nas passagens `beginKeep` do RHI (null, Diligent e Vulkan). É mudança de interface, deixada para depois.
- O cache de faces (com luz parada) já foi testado. A redução maior vem de limitar `pointShadowLights` (padrão 2).
### 10.11 Amostragem direta de emissor no DXR (MIS passo 3 no RtReflCS)
- O que mudou em `rt_refl.hlsl` (`RtReflCS`, GI, bit 1):
  - Novo SRV `LpEm` (`t5`), com o mesmo layout de `RtEmTri` (64 bytes) do Light Prism.
  - Com a flag 32 em `eye.w` e `budgetParams.z > 0`, cada raio de GI sorteia um emissor por potência (busca binária na CDF em `v0.w`), um ponto nele e faz um raio de sombra any-hit contra o TLAS. O estimador é o mesmo do Light Prism, dividido por `p` (`e1.w`).
  - A emissão por acerto só entra quando a amostragem direta está desligada (flag 32 ausente ou sem emissores), para não contar duas vezes.
- `rt_lightprism.hlsl`: a emissão por acerto antes não existia no caminho sem amostragem direta (`TOOL_RT_GI_DIRECT=0` perdia toda a emissão do GI). Agora ela entra quando a amostragem direta está desligada.
- `gpu_renderer.hpp` (bloco RT): `rtGi` do DXR recebe `lpEmBuf_` no slot 2 (`storageNames` com `"LpEm"`). A flag 32 e `budgetParams.z` passam a valer para os dois passes. `rtDxrDirectEmitters()` informa se o último passe DXR usou a amostragem direta (usado pelo selftest).
- `editor_state.hpp`: a BVH do Light Prism (e portanto a lista de emissores) também sobe quando o backend é Auto ou DXR e o GI está ligado. Sem isso o DXR não teria emissores. Custo: a BVH é montada na CPU quando a cena muda (já era o caso no Light Prism).
- Custo: cada raio de GI ganha um raio de sombra extra quando há emissores; a emissão por acerto some. Não encontrei uma redução de custo que fosse segura sem mudar o resultado; o orçamento por distância (`budgetParams.x/y`) já cobre a parte longa.
- Testes automáticos: selftest "GI DXR com amostragem direta de emissor" (D3D12 e Vulkan). Build Release OK. Selftest D3D12: 728 checks, 0 falhas (2 execuções). Vulkan: 728 checks, 1 ou 2 falhas em 3 execuções, todas em "gpu api transitions + fxaa: zero RHI/shader/sampler errors" (erros de importação de `piramide.gltf`/`caixa_azul.glb` e de script C++ gerado, não de shader RT). Não verifiquei se isso já acontecia antes destas mudanças.
- Não verificado visualmente: o ruído e o brilho com `TOOL_RT_GI_DIRECT=1` contra `=0` no DXR, e o custo em FPS no hardware. Também não medi a diferença de custo entre DXR com e sem emissores.
- Limite: emissores vêm da BVH do Light Prism. Se a BVH não incluir um objeto que está no TLAS, a luz desse objeto entra sem o teste de oclusão daquele emissor.

### 10.12 Estado final das otimizações de RT (o que fica para depois)
- **Feito:** MIS passo 1 (amostragem direta de emissor no Light Prism), passo 2 (padrão de GI de 4 para 2 raios), passo 3 (escolha de emissor por potência no Light Prism e no DXR), e a seção 9, item 1 (orçamento por distância).
- **Parcialmente feito:** seção 9, itens 2 a 4. Os vetores de movimento estão prontos (`docs/planos/motion_vectors.md`, passos 1 a 6) e a meia resolução com acumulação de GI/AO foi feita na seção 10.13 (`rtTemporal`, padrão desligado). ReSTIR e SVGF seguem não feitos.
- **Não feito, por risco:** atualização parcial do TLAS (seção 9, item 5). O bug de D3D12 documentado em `gpu_renderer.hpp` ainda não está isolado.
- **Não feito, por mudança de interface:** remover o desenho de tela cheia por face da sombra de ponto (seção 10.10), que exige `clearColor` no RHI.
- **Sem verificação visual:** comparação de ruído com `TOOL_RT_GI_DIRECT=1` contra `0`, no Light Prism e no DXR. O custo de RT em hardware foi medido depois com `TOOL_GPU_TIMERS=1` (seções 10.11 e 10.13).
- **Verificação automática atual:** selftest com 844 checks e 0 falhas em D3D12 e Vulkan, com o executável compilado às 03:03.

### 10.13 Acumulação temporal do GI/AO do RT (passo 6a de `docs/planos/motion_vectors.md`)
- **O que é:** passe de compute `rt_accum.hlsl`, na resolução do RT, entre o passe de raios e o composite. Reprojeta a história pelos vetores de movimento (`motion.hlsl`), rejeita vizinhos por profundidade (8% + 2 cm) e normal (dot < 0,8), faz blend exponencial com contagem de amostras (`alfa = max(1/(n+1), 0,1)`; teto de contagem 16) e entrega o resultado ao composite (`rt_refl_comp.hlsl`), que mantém o denoiser bilateral por cima. Matemática espelhada em `engine/render/include/tool/render/rt_accum.hpp`.
- **Semente por quadro:** `RtReflCB.budgetParams.w` (campo que estava livre; o cbuffer continua com 176 bytes) vale 0 sem acumulação e `1 + frame % 64` com ela. Os dois shaders RT somam `5,588 * w` ao pixel nas sementes de GI, AO e amostragem de emissor (`rot`, `r1..r3`). O sorteio do cone de reflexo rugoso (`u1`, `u2`) continua fixo. Sem acumulação o ruído segue fixo por pixel (sem cintilação), como antes.
- **O que é acumulado:** só `giAo` (GI, AO, sombra local, penumbra do sol do Light Prism). O reflexo passa sem acumular: a velocidade é a da superfície, não a da imagem refletida, e reprojetar o reflexo deixaria rastro em espelhos com a câmera em movimento.
- **Config:** `LightingSettings::rtTemporal` (padrão **false**, salvo em `rtTemporal` no JSON do projeto, caixa "RT temporal accumulation" ao lado do denoiser). Ligada, o renderer pede os vetores sozinho (`rtTemporalWanted()`), sem depender de `TOOL_MOTION_VECTORS`.
- **História por vista (Scene/Game), em ping-pong, descartada quando:** o passo de velocidade não teve quadro anterior (`MotionHistory::hadPrev`: primeiro quadro, `resetMotionHistory()`, troca de cena, salto de câmera > 25 m ou giro > 60 graus), mudou o tamanho do RT, mudou backend/escala/conjunto de efeitos, ou a vista ficou mais de 4 quadros sem acumular.
- **Testes (selftest, 844 checks, 0 falhas em D3D12 e em Vulkan):** matemática espelhada (6 checks, CPU); GPU em Light Prism meia resolução, 1 raio de GI e 1 de AO, câmera e cena paradas, 16 quadros. Variação temporal média por canal (bytes, diferença entre quadros consecutivos): desligada 0,0000 (ruído fixo), semente sem blend 0,6138, acumulada 0,0618 (cerca de 10 vezes menor). Média da imagem 148,73 (sem blend) contra 148,88 (acumulada): 0,1% de diferença. Primeiro quadro sem história, seguintes usam; após salto de câmera de 40 m o primeiro quadro não usa história.
- **Medição (D3D12, RX 6500 XT, 1080p, cena de teste com GI de 2 raios, `--bench-scene`, 200 quadros, duas rodadas por config; o ECS avg não distingue: o quadro é limitado por outra coisa, e havia outro processo usando a GPU):**

| Config | ECS bench avg (ms) | zona RT (ms) | rt_accum (ms, dentro da zona RT) |
|---|---|---|---|
| LP cheia, sem acumulação | 7,99 / 7,61 | rt_lightprism 0,522 / 0,552 | - |
| LP meia, com acumulação | 7,60 / 7,72 | rt_lightprism 0,498 / 0,451 | 0,256 / 0,210 |
| DXR cheia, sem acumulação | 9,11 / 13,34 (2a rodada com clock inflado) | rt_screen 0,512 / 1,635 | - |
| DXR meia, com acumulação | 8,98 / 8,74 | rt_screen 0,418 / 0,404 | 0,215 / 0,214 |

  `gpu motion` com a acumulação ligada: 0,032 a 0,048 ms. A zona `rt_accum` fica aninhada na zona do RT (não somar).
- **Leitura:** neste estado da cena o RT em resolução cheia do Light Prism custa 0,52 a 0,55 ms (o planejamento tinha medido 0,95 ms; não repeti o estado daquela medição). Meia resolução com acumulação fica em 0,45 a 0,50 ms: quase não ganha no LP porque o passe de acumulação (0,21 a 0,26 ms) come o ganho; no DXR o ganho existe (0,40 a 0,42 contra 0,51, e contra 1,6 na rodada inflada). O passe de acumulação está limitado por largura de banda (cerca de 130 bytes por pixel RT: lê Cur 32 B, história 32 B e meta 16 B, escreve 48 B). Próximo passo barato se for preciso: não copiar o reflexo para a saída (o composite lê o reflexo do buffer original), guardar a história de GI/AO em fp16 empacotado (8 B) e a meta em 8 B: cerca de metade do tráfego.
- **Não verificado:** qualidade visual (nenhuma captura de tela comparada, só números do selftest em cena parada); comportamento com objetos em movimento e com luz em movimento (a história atrasa cerca de 1/alfaMin = 10 quadros; não há grampo de vizinhança); giro rápido de câmera (a normal do GBuf é em view space: giro maior que ~36 graus por quadro rejeita a história); câmera que se aproxima rápido da superfície (a tolerância de profundidade é relativa, 8%); OpenGL (sem compute: o passe nem é criado); modo Híbrido na GPU real (só o selftest com `rtBackend=3` rodou, sem medir ruído); `rtScale` 2 (um quarto); jitter do FSR 4 com a acumulação ao mesmo tempo (a velocidade já descarta o jitter; não testei os dois juntos). O padrão de `rtTemporal` e de `rtScale` não foi alterado.

## Reducao de custo do RT na cena grande (Bistro, 2026-12-09; Q-081 e estudo ESTUDO_DESEMPENHO_RT_GI_INICIALIZACAO.md secoes 1 e 2)

Nada disto foi compilado nem medido: os testes foram escritos (`selftest.hpp`, bloco "Q-081 + backface + vista unica") e ainda nao rodaram.

- **Padroes novos** (`lighting.hpp`, presets e carga de projeto em `project.hpp`): `rtScale` = 1 (meia resolucao por eixo, 1/4 dos pixels), `rtTemporal` = true, `rtGiRays` = 1, `rtAoRays` = 3. Os presets de RT passam a ligar `rtTemporal`, usar meia resolucao tambem no Ultra e AO de 2/2/3/4/4 raios. Projeto salvo com chaves explicitas mantem os valores do usuario; so a chave ausente usa o padrao novo.
- **Raios por pixel** (GI 1, AO 3, reflexo 1+1, sol 1): ~26 -> ~8 por pixel RT; com meia resolucao, ~14 Mraios -> ~4 por vista a 1080p. Em conjunto com o item de vista unica, ate ~6x menos raios por quadro com Scene e Game abertas **[E]**, nao medido.
- **Alcance por efeito:** ja existia: `rtAoRadius` (AO, 0,6 m), `rtGiDistance` (GI, 8 m), `rtReflectionDistance` (reflexo, 50 m). Nada novo.
- **Upsample:** o composite (`rt_refl_comp.hlsl`) ja e bilateral 3x3 em espaco RT ponderado por profundidade e normal do GBuf cheio, com mistura minima de 0,75 quando o RT esta abaixo da resolucao cheia; `rt_accum` reprojeta em resolucao RT. Nao mudei o shader: so os padroes. Limite conhecido: cada pixel RT amostra sempre o mesmo pixel cheio do bloco 2x2 (sem jitter por quadro).
- **Vista unica** (`Editor::rtViewShouldTrace`, `GpuRenderer::setRtViewActive`): com Scene e Game desenhadas nos ultimos 300 ms, so a vista em foco (`rtFocusView`, segue o ponteiro; Play/--player = Game) despacha RT. A outra vista nao reaproveita o resultado do RT: sai sem RT (reflexo cai no SSR se estiver ligado). `GpuRenderer::rtDispatchCount()` conta os dispatches para o teste.
- **AO/GI duplicados:** o AO por raio nao roda quando SSAO/GTAO (`ssao`) ou GI por sondas estao ligados; o GI por raio ja nao rodava com sondas. Estado efetivo: console `feature.list` (rt.ao.effective) / `rt.gi.effective`, rotulo "inactive" nas linhas de Settings, `GpuRenderer::rtAoActive()/rtAoSkipped()`. Consequencia: com `ssao` ligado (padrao do projeto) o RT AO nao tem efeito; para usa-lo desligue o AO de tela.
- **Vazamento por costas no GI (Light Prism):** `rt_lightprism.hlsl` calcula a normal geometrica `cross(e1,e2)` do triangulo atingido (mesmo enrolamento que `xformTri` usa na CPU) e, se `dot(raio, normal) > 0` e o material nao e de dupla face, o acerto conta como oclusor preto. Dupla face: `RtTriInfo.dbl` (de `Material::doubleSided`) vai em `RtInstInfo.layer.x` por triangulo. **Nao** apliquei ao AO nem a sombra: ignorar costas ali deixaria passar sol/luz por telhados e paredes de face unica. Malha espelhada (determinante negativo) inverte o enrolamento e seria tratada como costas: risco aberto.
- **DXR (backend usado pela cena do usuario):** o mesmo teste existe em `rt_refl.hlsl` via `CommittedTriangleFrontFace()`, mas so liga com `TOOL_RT_DXR_BACKFACE=1` (sentido normal) ou `=2` (invertido), porque a convencao de face frontal do DXR depende do backend e as instancias nao setam `TRIANGLE_FRONT_COUNTERCLOCKWISE`. Falta medir qual valor serve e entao tornar padrao; o `RtInstInfo` por instancia ainda nao carrega o flag de dupla face (o teste DXR usa `layer.x`, hoje sempre 0).
- **Travessia:** pilha do Light Prism de 64 -> 32 (menos memoria privada por thread; se a BVH passar de 32 niveis pendentes o irmao e descartado, como antes com 64). Parada antecipada em raios de sombra/AO (`BvhOccluded`) e ordem filho-proximo-primeiro ja existiam. Pilha curta em LDS, nos de 64 B e BVH4 ficam como no estudo (M1/M2/C1).
- **Testes escritos (nao rodados):** meia resolucao + temporal vs cheia (diferenca media < 10 bytes, soma dentro de 8%), acerto por tras escuro e dupla face igual a frente, vista inativa = 0 dispatches / ativa = 1 por quadro, e a decisao de foco do editor.
