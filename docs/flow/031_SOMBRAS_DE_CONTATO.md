# Plano 031 — Sombras de contato e sombras em espaço de tela (contact shadows)

Autor: Flow. Status: **APROVADO pelo Juiz (processo 120, 31/12), com as correções da sentença.**
Fontes de leitura: processo 120 (item 11, "falta: nenhum passe"), `docs/planos/MODELO_DE_PLANO.md`.

## 1. Resumo

Quando um objeto encosta no chão, a sombra de uma luz de cima costuma não pegar a fresta de contato: fica
um vão claro entre a base e a sombra. As sombras de contato marcam essa fresta com uma sombra curta e
escura, medida pela própria imagem (espaço de tela). Dá peso aos objetos sem custo de mapa de sombra.

Para o usuário: ele liga "Sombra de contato" na luz, e a base de cadeiras, vasos e personagens ganha
sombra de fresta. Desligado, nada muda.

## 2. Hoje no código

| Dado | Produz | Consome | Situação |
|---|---|---|---|
| profundidade e normal de tela | prepasso: `GBuf` (xyz = normal de view, w = distância linear), citado em `ssr.hlsl` e `sunvis.hlsl:3` | SSAO (`assets/shaders/hlsl/ssao.hlsl`), SSR (`ssr.hlsl`) | **existe**: é o dado de que a sombra de contato precisa |
| sombra de contato por raio curto (RT) | `assets/shaders/hlsl/sunvis.hlsl:14` (`params.x` = distância máxima do raio, em metros) | RayQuery | **existe** só com RT ligado; a distância curta já é suportada |
| sombra de contato em tela | não há | — | **falta** |
| oclusão ambiente (não é sombra de luz) | `ssao.hlsl` (cabeçalho: portado da Light Prism) | `ssaoblur` | existe; escurece, não projeta sombra de luz |

Conferido: o `GBuf` com profundidade e normal existe e é usado por SSAO e SSR. Não conferido: a
posição exata da luz em espaço de tela para cada luz local (**não verificado**).

## 3. Estudo de técnicas

**A. Marcha de raio em tela até a luz (escolhida).** Para cada pixel, anda alguns passos da superfície em
direção à luz, em espaço de tela, e compara a profundidade do raio com a do depth buffer; se o raio entra
atrás de um objeto dentro de uma espessura (`thickness`), o pixel escurece. Custo: 8 a 16 passos por pixel,
por luz (com meia resolução e 8 passos, cerca de 0,1 a 0,3 ms **estimado, não medido**). Memória: 0.
Qualidade: boa perto do objeto; ruído cresce com a distância (limitado pelo comprimento do raio). Fontes:
- Epic, "Contact Shadows in Unreal Engine" (método por luz, comprimento como fração da tela, ruído com o
  comprimento): https://dev.epicgames.com/documentation/en-us/unreal-engine/contact-shadows-in-unreal-engine
  (aberto pela busca);
- Unity HDRP, "Override Contact Shadows" (thickness e bias, pico de bias causa "peter panning"):
  https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@16.0/manual/Override-Contact-Shadows.html
  (aberto pela busca);
- Stachowiak, gist de marcha no depth buffer (amostragem bilinear perto da origem; secante não ajuda
  para sombra): https://gist.github.com/h3r2tic/9c8356bdaefbe80b1a22ae0aaee192db (aberto pela busca).

**B. Sombra de contato por raio (RT, distância curta).** Usa o `sunvis` com distância pequena, sem tela.
Custo: alto (RayQuery). Qualidade: a mais correta: sem limite de tela. Já existe para o sol. Descartada
para o caso geral, porque exige RT; fica como caminho melhor quando RT está ligado.

**C. Sombra de contato pela oclusão do SSAO (escurecer).** Custo: zero (já existe). Qualidade: escurece
o chão em volta, mas não tem direção da luz. Não é sombra de luz. Descartada como substituta; útil como
complemento visual de baixo custo.

Escolha: **A** como caminho principal (funciona em todo backend raster); **B** quando o RT está ligado
(mesmo `sunvis`, distância curta); **C** não entra.

## 4. Técnica escolhida e por quê

Marcha em tela (A) por luz, em meia resolução, 8 passos com refinamento bilinear no início (ideia do
gist de Stachowiak). Motivo: funciona sem RT, usa o `GBuf` que já existe, e o custo é previsível.

## 5. Implementação passo a passo

Recurso nasce em `engine/render` (novo `engine/render/include/tool/render/contact_shadow.hpp` e
`contact_shadow_pass.cpp`), a luz é dado de `engine/render` (`lighting.hpp`, `struct Light`, linhas 44-47). Dono da luz: engine/render. Nenhum dono em aberto.

1. **Parâmetro.** `struct ContactShadow { bool enabled = false; float length = 0.05f; float thickness = 0.1f; float bias = 0.02f; int steps = 8; };`
   em `contact_shadow.hpp`. `length` como fração da altura da tela. Padrões = sem efeito.
2. **Shader.** `assets/shaders/hlsl/contact_shadow.hlsl`: pixel shader de tela cheia (VS de `ssao.hlsl`).
   Para cada pixel: reconstrói posição de view com `GBuf.w`, anda `steps` passos até a luz em espaço de tela,
   compara profundidade, aplica `thickness` e `bias`, e devolve fator 0 a 1.
3. **Passe.** Meia resolução, resultado `R8`, depois `contact_shadow_blur` (bilateral 4x4, igual ao
   `ssaoblur`). Multiplicado na iluminação direta da luz, só para a luz com a marca ligada.
4. **Ordem.** Depois do prepasso e antes do passe de iluminação. Entra em `FramePass` (`frame_graph.hpp:12`), antes da iluminação e depois do prepasso (ordem global da sentença do processo 120). Não entra em `screen_plan.hpp`, que lista passes SSR/RT. Mexe no plano de passes, precisa de aviso ao plano 03 de docs/planos.
5. **Cbuffer.** `ContactShadowCB` (96 B; conta: matriz de view 64 + luz em view 12 + length, thickness, bias 12 + steps 4, arredondado para 96): matriz de view, luz em view, length, thickness, bias, steps.
6. **Vulkan, D3D12, OpenGL.** Mesmo HLSL; OpenGL pelo espelho 430. Pixel shader, sem compute (ver nota
   do `ssao.hlsl`). **Resolvido pelo coordenador:** o RHI tem compute onde `supportsCompute` for verdadeiro (`rhi.hpp:247`). O passe usa pixel shader, como está, e compute fica opcional.
7. **Caminho RT.** Com RT ligado, `sunvis.hlsl` com `params.x` curto substitui o passe (opção B). Sem
   mudar a `sunvis` em si.
8. **Fallback.** Sem a marca, nenhum passe é criado.

## 6. Configurações

| Nome no JSON (proposto) | Faixa | Padrão | Onde |
|---|---|---|---|
| `light.contactShadow` | liga/desliga | desligado | Inspector da luz |
| `render.contactShadowLength` | 0,01 a 0,2 (fração da tela) | 0,05 | Settings > Shadows |
| `render.contactShadowThickness` | 0,01 a 0,5 | 0,1 | Settings > Shadows |
| `render.contactShadowSteps` | 4, 8 ou 16 | 8 | Settings > Shadows |

Desligado = custo zero: sem passe.

## 7. Inspector e nós de shader

Propriedade da **luz**. Vai no Inspector da luz. Nó de Shader Graph: não. Narrative: não.

## 8. Guia de uso

**Português simples.** A sombra de contato escurece a fresta onde um objeto encosta no chão. Ligue na luz
e ajuste o comprimento. Comprimento alto deixa a sombra longa, mas com mais ruído.

Ajuda PT:
> **Sombra de contato.** Escurece a fresta onde um objeto encosta no chão, para ele não parecer flutuar.
> Comprimento pequeno é mais limpo; grande pega mais sombra e fica mais granulado. Sem a marca, nada muda.

Ajuda EN:
> **Contact shadow.** Darkens the gap where an object touches the ground, so it does not look like it
> floats. Short length is cleaner; long length covers more and is grainier. Off means no change.

Exemplo (**não compilado**): `luz.contactShadow = true;`

## 9. Testes

- **Unidade.** `tests/test_contact_shadow.cpp`: (a) `enabled = false` não cria passe; (b) o fator fica em
  1 quando não há objeto no caminho; (c) a espessura 0 não escurece o próprio objeto (bias). **Deve falhar
  antes** (arquivo novo).
- **Selftest.** `apps/editor/selftest_render.cpp`: cubo a 1 cm do chão com a luz vertical; a região sob a
  borda do cubo fica mais escura com a marca ligada.
- **Teste que abre a engine (não medido).** `ToolEditor.exe --project "Meu Jogo2" --console-server`,
  `tools/console_client.py`: `play`, `view.screenshot` com a marca em desligado e ligado, `settings
  render.contactShadowLength`. Critério: diferença de luminância na base do objeto de pelo menos 10% com
  a marca ligada; zero com desligada.
- **Tempo de GPU.** 60 quadros, 1280x720, meia resolução. Meta: abaixo de 0,3 ms por luz na RX 6500 XT.
  **META, não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Memória: um alvo R8 em meia resolução (~0,5 MB em 1080p). Custo: 8 passos por pixel
por luz marcada.

## 11. Riscos, limites e como reverter

- **Risco:** só funciona para objeto que está na tela (limite de toda sombra em tela).
- **Risco:** "peter panning" com bias alto (HDRP alerta, pelo resumo). Mitigação: bias padrão baixo.
- **Risco:** artefato em borda de tela. Mitigação: fade perto das bordas.
- **Limite:** sem direção de luz fora da tela; luz pontual com posição fora da tela não funciona.
- **Reverter:** `light.contactShadow = false`; remover o passe.

## 12. Dependências de outros planos

- **Plano 025 (penumbra):** combina com este. Sem dependência: o plano 025 foi reprovado e este plano não depende dele.
- **Plano 03 de docs/planos (renderizador, dono do render graph):** aval dado pelo coordenador (decisão 4 da segunda rodada, 31/12)
  para passe novo em `FramePass` (`frame_graph.hpp:12`, nova entrada, ordem global), com o limite de 1.200 linhas de `gpu_renderer.hpp`.
- **Plano 021 e 022 (sintaxe; Narrative):** não mudam.
- **Shader Nodes:** sem nó novo.

**Desempenho:** a marcha roda por luz marcada. Aviso ao planejador do 03 (docs/planos): medir antes de ligar por padrão
(não medido).

Leis: lei 13 (`screen_plan.hpp` pequeno; passe novo em arquivo novo), lei 3 (um dono), lei 74 (medir),
lei 136 (aviso `TOOL-W` se o `GBuf` faltar). **Não verificado:** compute no RHI (dúvida da seção 5, passo 6)
e a posição da luz em tela para luz local.
