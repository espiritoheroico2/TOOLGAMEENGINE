# 51 - Melhorias de iluminação (Light Prism)

Escopo: shaders de iluminação da engine em `assets/shaders/lightprism/` (Common, Cluster) e o PS/VS de `assets/shaders/pbr.hlsl`, que os usa. Nenhum código foi alterado; este documento só propõe mudanças. Não houve build.

Convenções: linhas conferidas no arquivo atual. "Custo" é estimativa de esforço de implementação e de custo de GPU por pixel/quadro; "Risco" é o risco de regressão visual ou de comportamento.

Contexto relevante (verificado no código):
- `pbr.hlsl` é o único PS de superfícies e chama `EvaluateClusteredLights` (ClusterLighting.hlsli) e o IBL de `Ibl.hlsli`.
- Os shaders de cluster são compilados a partir de `.compute.hlsl`, mas o OpenGL usa `lightprism/glsl/*.430.glsl`, gerados offline por `tools/shaders/build_glsl.py` (citado em `third_party/LightPrism/src/Backends/Diligent/DiligentDevice.cpp:219-230`). Qualquer mudança nos compute shaders exige regenerar esses GLSL.
- A luz ambiente vem de `MakeIblGPU(fr.ambient, 1.0f, 1)` (`engine/render/include/tool/render/gpu_renderer.hpp:632`), intensidade fixa em 1, e não há cubemap pré-filtrado ligado (`IblPrefiltered`, t16, não é usado por nenhum código C++ da engine).

---

## Melhorias de QUALIDADE VISUAL

### Q1. Oclusão especular: o AO do SSAO escurece também o especular

- **Tipo:** qualidade
- **Arquivo e linha:** `assets/shaders/pbr.hlsl`, linhas 146-154 (`ao`, `ambient`, `color = ambient * ao`)
- **Problema atual:** o AO de SSAO é aplicado uniformemente a todo o ambiente, difuso e especular:
  ```
  float ao = AoMap.Load(...);                       // l.146
  float3 ambient = kD * albedo * IblEvaluateIrradiance(N) + Fss * IblEvaluateIrradiance(R);  // l.153
  float3 color = ambient * ao;                      // l.154
  ```
  O termo especular ambiente (`Fss * ...`) é escurecido pelo mesmo `ao` do difuso. Isso faz superfícies polidas ficarem "sujas" em cantos onde o reflexo não deveria ser bloqueado. A Light Prism já tem o modelo correto em `Ibl.hlsli:40-41`, `IblSpecularOcclusion(NoV, ao, roughness)`, usado em `Ibl.hlsli:59`, mas ele não é chamado em `pbr.hlsl`.
- **Mudança proposta:** separar o AO por termo:
  ```
  float specOcc = IblSpecularOcclusion(NoV, ao, s.roughness);
  float3 ambient = (kD * albedo * IblEvaluateIrradiance(N)) * ao
                 + (Fss * IblEvaluateIrradiance(R)) * specOcc;
  float3 color = ambient;
  ```
  (remover o `* ao` global da linha 154). Não há cubemap, então o especular continua sendo a irradiância SH, como já é hoje.
- **Custo:** GPU desprezível (um `pow` e alguns `saturate` por pixel). Implementação pequena (cerca de 5 linhas).
- **Risco:** baixo. Muda só a luz ambiente; luzes diretas e sombras não são afetadas. Pode haver mudança perceptível em objetos metálicos ou polidos nos cantos. Conferir com a cena de referência antes de aceitar.

### Q2. Sombras de pontuais/spot com PCF 3x3 de pesos iguais (serrilhado nas bordas)

- **Tipo:** qualidade
- **Arquivo e linha:** `assets/shaders/lightprism/Common/PointShadow.hlsli`, linhas 64-73 (`PointShadowVisibility`)
- **Problema atual:** o PCF das luzes pontuais e spot é uma média simples de 9 texels com peso igual:
  ```
  lit += PointShadowTexel(slot, int2(x, y)) >= depth - bias ? 1.0 : 0.0;   // l.71
  ...
  return lit / 9.0;                                                         // l.73
  ```
  Já o sol usa B-spline 3x3 com pesos por eixo (`Shadow.hlsli:53-64`), e as cascatas do sol têm bordas suaves. As sombras pontuais ficam com borda em degraus e sem transição, justamente nas resoluções baixas permitidas (`fr.pointShadowResolution` vai de 64 a 1024, em `gpu_renderer.hpp`). O bias também é fixo (`bias = 0.02 + 0.0015 * depth`, l.64) e não considera o ângulo de incidência.
- **Mudança proposta:** trocar a média uniforme pelos pesos B-spline já usados no sol (a mesma matemática de `Shadow.hlsli:55-64`, adaptada para um único mapa por face com as faixas `y0..y1`). Sem mudança de número de leituras (9 `Load`). Opcionalmente, um bias com termo de inclinação baseado em `NoL` (por ser um `N` já disponível em `PointShadowVisibility`).
- **Custo:** GPU praticamente igual (9 leituras, mais umas 10 operações por pixel por sombra). Implementação pequena (cerca de 20 linhas).
- **Risco:** baixo a médio. Muda a dureza de todas as sombras de pontuais e spot; o bias pode precisar de ajuste para não criar acne. É um shader só de engine (não é da biblioteca), então não há conflito com upstream.

### Q3. Sem compensação de múltiplo espalhamento no especular direto (metais rugosos perdem energia)

- **Tipo:** qualidade
- **Arquivo e linha:** `assets/shaders/lightprism/Common/PBR.hlsli`, linhas 55-72 (`EvaluateBRDF`); a LUT está em `assets/shaders/pbr.hlsl`, linhas 113-125 (`BrdfLutBilinear`)
- **Problema atual:** `EvaluateBRDF` usa GGX de um único espalhamento:
  ```
  float3 specular = D_GGX(NoH, s.roughness) * V_SmithGGXCorrelated(NoV, NoL, s.roughness) * F;  // l.67
  ```
  Para rugosidades altas, parte da energia se perde (o especular escurece demais em metais rugosos). O IBL já usa a LUT split-sum (`A`, `B`), mas a luz direta não aproveita a mesma LUT. Isso é visível em metais com `roughness` entre 0.5 e 1.
- **Mudança proposta:** adicionar a compensação de Fdez-Agüera (Kulla-Conty): `Fms = (1 - E) / E`, com `E(μ) = A + B` lido da LUT. Calcular `E(NoV)` uma vez por pixel (já existe em `ab`, `pbr.hlsl:149`) e `E(NoL)` por luz, somando `specular += specular * Fms * (F0-ponderado)`. Para evitar depender do arquivo de cena, a LUT pode ser lida por uma função movida para `Ibl.hlsli`, já que `BrdfLutBilinear` está em `pbr.hlsl`, depois do `#include`, e não é visível dentro de `PBR.hlsli`.
- **Custo:** cerca de 4 leituras (`Load`) extras por luz e por pixel na forma com LUT; a forma analítica (ajuste de Kulla-Conty) evita leituras, mas precisa de uma tabela pequena de constantes. Esforço médio (cerca de 1 dia para calibrar).
- **Risco:** médio. Muda o brilho de todo material PBR não polido; precisa de comparação com o CPU (`soft_renderer`, que usa a mesma BRDF) para não divergir. Como `EvaluateBRDF` é compartilhada, teste também a luz do sol.

---

## Melhorias de OTIMIZAÇÃO de desempenho

### O1. Culling de clusters: cada cluster testa todas as luzes, duas vezes por quadro

- **Tipo:** otimização
- **Arquivo e linha:** `assets/shaders/lightprism/Cluster/ClusterCullCount.compute.hlsl`, linhas 27-40; `assets/shaders/lightprism/Cluster/ClusterCullFill.compute.hlsl`, linhas 32-50; disparos em `third_party/LightPrism/src/Cluster/ClusterSystem.cpp`, linhas 289-308.
- **Problema atual:** cada thread é um cluster e percorre todas as luzes (`total = numPointLights + numSpotLights`, em lotes de 64 no groupshared), testando `ClusterInLightRange` e depois `LightIntersectsAABB`:
  ```
  for (uint base = 0; base < total; base += 64u) { ... for (j < batchLen) { ... ClusterInLightRange(L, c) ... } }
  ```
  Isso custa O(clusters x luzes) por passe. O passe de contagem (`CullCount`) e o de preenchimento (`CullFill`) repetem exatamente o mesmo laço. O padrão de `RunGpu` faz cinco dispatches por quadro (Prep, Count, ScanLocal, ScanGroupSums, Fill). Com os valores padrão (`tileSizePx = 16`, `zSlices = 24`, `ClusterSystem.hpp:27-29`), uma tela 1920x1080 tem cerca de 196 mil clusters; com algumas centenas de luzes, são dezenas de milhões de testes por passe, mesmo que cada luz toque poucos clusters. A faixa de cada luz (`sliceMin/sliceMax`, `tileRange`) já é calculada no Prep (`Cluster.hlsli:124-152`), mas não é usada para enumerar os clusters.
- **Mudança proposta:** inverter o laço (centrado na luz): cada thread pega uma luz e percorre apenas os clusters da sua faixa `[tileRange] x [sliceMin..sliceMax]`, incrementando o contador com `InterlockedAdd` no `Count` e gravando com um cursor atômico no `Fill`. O `Scan` continua igual. Alternativa de menor risco: manter o laço por cluster, mas guardar a contagem do passe `Count` e reaproveitá-la no `Fill` (evita o segundo laço completo).
- **Custo:** redução grande do trabalho de culling (de O(clusters x luzes) para algo próximo de O(soma das faixas das luzes)); no passe de contagem pode cair à metade. Esforço médio (1 a 2 dias, com testes de `test_cluster.cpp`).
- **Risco:** médio. A versão com atômicos muda a ordem dos índices dentro de cada cluster, o que pode mudar quais luzes entram quando `maxLightsPerCluster` (64) é atingido. Os testes em `third_party/LightPrism/tests/test_cluster.cpp` precisam continuar passando. Qualquer mudança em `.compute.hlsl` exige regenerar os GLSL 430 (`glsl/`) para OpenGL.

### O2. Sombras e CSM avaliados mesmo quando a luz não contribui (ângulo para trás)

- **Tipo:** otimização
- **Arquivo e linha:** `assets/shaders/lightprism/Common/ClusterLighting.hlsli`, linhas 30-36 (sol com `CsmVisibility`) e 43-46, 50-52 (`PointShadowForLight` para pontuais e spot)
- **Problema atual:** o sol calcula `CsmVisibility` (até 2 cascatas com 9 leituras cada) antes de saber se o pixel está iluminado, e o mesmo ocorre para cada luz da lista do cluster:
  ```
  float3 sun = EvaluateDirectionalLight(SunLight, s);                        // l.31: 0 se NoL <= 0
  sun *= receiveShadow > 0.5 ? CsmVisibility(worldPos, s.N, viewDepth) : 1.0f;  // l.33: calculado mesmo com sun == 0
  ...
  float3 c = EvaluatePointLight(PointLightsBuffer[li], s, worldPos);         // l.43: 0 se NoL <= 0
  c *= PointShadowForLight(PointLightsBuffer[li].position, 0u, ...);         // l.45: calculado mesmo com c == 0
  ```
  `EvaluateBRDF` já retorna zero quando `NoL <= 0` (`PBR.hlsli:57`), então para toda face que aponta para longe da luz as sombras são amostradas à toa. Em cenas com muitas luzes sombreadas, isso é a maior parte das leituras de sombra por pixel (e `PointShadowForLight` ainda percorre `pointShadowCount` a cada chamada).
- **Mudança proposta:** pular o cálculo de sombra quando a contribuição é zero, sem mudar o resultado:
  ```
  if (any(c > 0.0f)) c *= PointShadowForLight(...);   // ou: pular a luz inteira se c == 0
  // sol: if (NoL > 0) sun *= CsmVisibility(...)
  ```
  Para o sol, o `NoL` pode ser calculado uma vez (`saturate(dot(s.N, -SunLight.direction))`).
- **Custo:** nenhum custo novo; redução de leituras de sombra proporcional à fração de pixels/luzes de costas. Implementação pequena (cerca de 5 linhas).
- **Risco:** baixo. O resultado é idêntico (a multiplicação por zero já era zero). Conferir apenas que o caminho com `LP_ENABLE_POINT_SHADOWS` e `LP_ENABLE_CSM` continua compilando, pois os dois blocos ficam atrás de `#ifdef`.

---

## Observações (fora das 5 escolhidas)

- `pbr.hlsl:153` deixa de fora `Ibl.intensity` (a versão de `Ibl.hlsli:54,59` multiplica por ele). Hoje é inofensivo porque a engine passa `1.0f`, mas se alguém mudar a intensidade do ambiente, o PS não reflete a mudança. Vale alinhar a `pbr.hlsl` com `IblEvaluate` ou multiplicar por `Ibl.intensity`.
- O especular ambiente usa a irradiância SH (`IblEvaluateIrradiance(R)`), não um cubemap pré-filtrado. Isso é coerente com a CPU (`soft_renderer.hpp:693-694`), mas limita reflexos nítidos em ambientes não uniformes. Melhoria maior, exige cubemap no pipeline de assets.
- `pbr.hlsl:130-131` lê a textura de albedo com `Load` e `frac(uv)`, sem mipmaps nem filtragem. Causa serrilhado em texturas distantes. Não é iluminação, mas afeta o resultado visual.
