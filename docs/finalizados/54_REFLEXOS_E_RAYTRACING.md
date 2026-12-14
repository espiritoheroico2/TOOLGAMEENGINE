# 54 - Reflexos (SSR) e Ray Tracing por GPU

Data: 2026-12-03. Estado do que foi feito nesta rodada, diagnostico dos reflexos e primeiro passo do Ray Tracing.

## 1. O que foi corrigido

**Particulas refletidas no chao.** O SSR rodava depois das particulas, e lia a cor ja com as particulas desenhadas.
Quando o raio acertava um pixel com particula, a cor da particula entrava no reflexo, como se fosse pintada no chao.

Correcao (`engine/render/include/tool/render/gpu_renderer.hpp`, passe de particulas e SSR):
- O SSR roda antes das particulas e le so a cena opaca, a transparente e o ceu.
- Com SSR ligado, as particulas sao desenhadas por cima da saida do SSR (`partTarget_`).
- Sem SSR, o caminho antigo continua igual (particulas direto na cor).

Estado: compila em Release; selftest 463/463 em Vulkan, OpenGL e D3D12. **Nao foi conferido visualmente** neste turno.

## 2. Reflexos em paredes

O reflexo de uma parede vista de lado mostrava uma faixa clara no meio da parede. Pela forma, a faixa parece ser a
particula refletida (mesmo problema da secao 1). Ainda nao foi confirmado. Se a faixa continuar depois de
recompilar, o proximo passo e reduzir o peso do SSR em angulos rasantes (`NdotV` baixo) em `assets/shaders/hlsl/ssr.hlsl`.

## 3. Faces faltando no reflexo (culling)

Hipotese levantada: o culling de faces traseiras apaga a face de tras de um cubo refletido.

Diagnostico: a hipotese nao bate com o funcionamento do SSR.
- O SSR so reflete o que esta na imagem da camera. A face de tras de um cubo, vista de frente pela camera, nao
  aparece em nenhum pixel, com ou sem culling. O culling de faces traseiras so mexe no que a camera ja ve.
- Desligar o culling num raio em volta da camera nao mudaria esse caso, porque as faces de tras de um objeto fechado
  nunca estao na imagem da camera.
- Simplificar a malha tambem nao resolve: o que falta e informacao, nao detalhe.

Caminhos reais, em ordem de custo:
1. **Reflexo planar** para superficies marcadas como espelho (parede, chao liso): renderiza a cena espelhada uma vez
   por quadro para essa superficie. Mostra as faces que a camera nao ve. Custo: um passe extra por superficie.
   Culling de objetos refletidos pode ser desligado so nessa passada, dentro de um raio configuravel.
2. **Sondas de reflexo** (ja existem: atlas de 3 x 2 faces, plano 43). Servem para reflexos aproximados e
   estaticos, nao para objetos em movimento.
3. **Ray tracing por GPU** (secao 4): resolve o caso naturalmente, porque o raio enxerga a geometria inteira.

Decisao tomada pelo usuario: **reflexo planar** para espelhos (caminho 1). O Ray Tracing segue como etapa propria (secao 4).

## 3A. Espelho planar (implementado)

Componente `PlanarMirrorComp` (Inspector > Mesh > "Planar mirror"): forca, resolucao do reflexo, raio de corte e distancia maxima.
Passe: `GpuRenderer::drawMirror` guarda o objeto; `renderMirrorPass` renderiza a cena vista pela camera espelhada, so com os
objetos na frente do plano e dentro do raio; `renderMirrorComposite` pinta o plano com a imagem refletida (`mirror.hlsl`).

Estado nesta rodada:
- Selftest 472/0 em Vulkan, OpenGL e D3D12. Visual conferido so em Vulkan (cena de teste com cubo e chao).
- Correcao da rodada: o chao nao aparecia porque o caminho da cena persistente (`--gpu-motion`) e o Entity Manager
  desenhavam o chao na GPU, e o passe de espelho so le a lista de desenho da CPU. Agora, com um espelho na cena, esses dois
  caminhos saem do quadro (`mirrorsInScene` em `editor_state.hpp`). Efeito: cenas com espelho perdem o desempenho dos caminhos
  de GPU enquanto o espelho existir.
- `--preset N` (0..5) aplica um preset grafico a cena aberta, so para teste visual; nada e salvo. O editor abre sempre em
  Standard (preset 2), por isso a captura em Standard nao mostra bem os efeitos.

Limites conhecidos (proxima etapa):
1. Particulas (fogo, fumaca) nao entram no reflexo.
2. Com forca 1.0 o chao escurece onde o reflexo nao tem geometria, porque o fundo escuro da camera espelhada e somado ao
   plano. Correcao prevista: limpar o alvo do reflexo com alfa 0 e usar o alfa como mascara. Ajuste rapido: reduzir a forca.
3. Objetos instanciados fora da lista de desenho da CPU ficam fora do reflexo.
4. So superficies planas; o corte e por objeto inteiro, nao por triangulo.
5. OpenGL e D3D12 ainda nao foram conferidos visualmente.

## 4. Ray Tracing por GPU

Estado atual:
- O RHI ja expoe `supportsRayTracing()` (`engine/rhi/include/tool/rhi/rhi.hpp`), implementado no Diligent
  (`engine/rhi_diligent/src/diligent_device.cpp`), que consulta `Features.RayTracing`. Vulkan usa ray query; D3D12 usa
  DXR Tier 1.1. O pedido de recurso e `OPTIONAL` nos dois backends.
- Existe Ray Tracing por CPU (oclusao ambiente, `lighting.hpp`, `rayTracing = true`). Nao usa a GPU.
- O texto de status em `apps/editor/settings_model.hpp` (`RayTracingGpuStatusKey`) ainda diz "RHI has no RT yet",
  o que esta desatualizado. O selftest exige a palavra "unavailable" no caso falso; manter ao atualizar.
- Nao existe ainda: estrutura de aceleracao (BLAS/TLAS), shader de raio e passe de reflexo por raio. (feito; verificado no codigo em 2026-12-06: engine/render/include/tool/render/gpu_renderer.hpp:2400 `ensureBlas`, :2484 `buildTlas`, :656-659 `rt_refl.hlsl`)

Plano de implementacao (ordem):
1. **Diagnostico de capacidade**: mostrar na aba de status se a GPU tem RT, e o motivo quando nao tem (backend,
   driver, nivel DXR). Teste no selftest para o caminho sem GPU.
2. **BLAS por malha** (geometria estatica, com cache por revisao da malha; reaproveita a ideia do cache de BVH da CPU). (feito; verificado no codigo em 2026-12-06: engine/render/include/tool/render/gpu_renderer.hpp:2400 `ensureBlas`)
3. **TLAS por cena**, atualizada quando a transformacao de um objeto muda. (feito; verificado no codigo em 2026-12-06: engine/render/include/tool/render/gpu_renderer.hpp:2484 `buildTlas`)
4. **Passe de reflexo por raio** em superficies marcadas (mesmo bit de `GBuf.z` que o SSR usa), com fallback para o
   SSR quando RT nao existe. (feito; verificado no codigo em 2026-12-06: assets/shaders/hlsl/rt_refl.hlsl, gpu_renderer.hpp:656-659)
5. **Sombras e AO por raio** (substituem o SSAO e as sombras de mapa onde RT estiver ativo). (feito; verificado no codigo em 2026-12-06: engine/render/include/tool/render/gpu_renderer.hpp:127 "Reflexos + GI + AO + Sombras Locais")

Riscos: compatibilidade entre os tres backends (Vulkan, D3D12, OpenGL, que nao tem RT); custo de atualizar TLAS com
muitos objetos animados; a geometria precisa de vertices com posicao fixa para o BLAS (malhas com skin precisam de refit).

Testes: cada etapa com teste no selftest (GPU sem RT deve cair no caminho antigo sem erro).
