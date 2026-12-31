# PLANO 037 — Sonda de reflexo para objetos em movimento

Autor: Flow. Status: **LIBERADO PARA CÓDIGO pelo coordenador (processo 120, 31/12/2026)**, depois da sentença do Juiz: função em arquivo próprio, fora de `gpu_renderer.hpp`; cubo em t26.
Commit-base: `ba3eedf`. Recurso 17 do processo 120.

## 1. Resumo

Uma sonda de reflexo guarda como o ambiente se parece num ponto e devolve esse brilho a objetos perto dela. Hoje a sonda é escolhida pela posição da **câmera**, e só dá luz difusa. Um carro ou uma bola que passa pela sala não pega o reflexo certo. Este plano faz a escolha pela posição do **objeto**, dá reflexo especular com correção de paralaxe, e mantém a luz difusa que já existe.

## 2. Hoje no código

| Dado | Quem produz | Quem consome | Onde |
|---|---|---|---|
| Componente da sonda (área, transição, oclusão, intensidade) | cena (editor) | escolha da sonda | `apps/editor/components.hpp:169` (`struct LightProbeComp`) |
| Escolha da sonda ativa | `Editor::selectActiveProbe(eye)` | GPU | `apps/editor/editor_render_helpers.cpp:221` (recebe `eye`, a câmera) |
| Teste de dentro da área | função de distância com sinal | escolha | `editor_render_helpers.cpp:226-230` |
| Luz difusa SH9 | bake da sonda | `setIndirectProbe` | `third_party/LightPrism/include/LightPrism/Ibl/Ibl.hpp:26` (`struct Sh9`) |
| Envio à GPU | editor | `GpuRenderer::setIndirectProbe` | `engine/render/include/tool/render/gpu_renderer.hpp:82` |
| Exposição e brilho por sonda | sonda | pós-processo | `editor_render_helpers.cpp:255` (`probeExposureEv_`), `editor_state_view.cpp:57` |

Fatos verificados:
- A sonda é escolhida por `eye` (`editor_render_helpers.cpp:221`). O objeto não entra na conta. Logo, quem está longe da câmera e dentro de outra sonda pega a errada.
- O envio para a GPU leva só SH9 (`setIndirectProbe(bool, Sh9, weight)`, `gpu_renderer.hpp:82`). **Não há cubo especular enviado por esse caminho.** A imagem de bake existe na CPU (`probeBakes_`, `editor_render_helpers.cpp:215-217`), mas **verificado (coordenador e Juiz):** ela não é consumida além do SH9 (`editor_render_helpers.cpp:215-250`, `editor_state_light.cpp:55`).

## 3. Estudo de técnicas

**Opção A. Cubo com correção de paralaxe por caixa (recomendada).** Cada sonda guarda um cubo. Na hora de amostrar, o reflexo é corrigido: o raio refletido é cortado na caixa da sonda e a direção é refeita a partir do centro da sonda até esse ponto. Custo: uma interseção raio-caixa por pixel de objeto que reflete, mais uma amostra de cubo. Qualidade: boa para salas e corredores, errada para o que está fora da caixa.

Fonte: Lagarde e Zanuttini, "Local Image-based Lighting with Parallax-corrected Cubemaps", SIGGRAPH 2012. Link: https://history.siggraph.org/?p=140207 (encontrado por busca; o texto completo não foi aberto). A descrição de Lagarde no blog: https://seblagarde.wordpress.com/2012/09/29/image-based-lighting-approaches-and-parallax-corrected-cubemap/ (citado a partir da busca; não aberto nesta sessão).

**Opção B. Escolher a sonda mais próxima do objeto, sem correção.** Mais simples: troca a entrada `eye` por `centro do objeto`. Custo: uma comparação por objeto. Qualidade: reflexo sem paralaxe, que parece "colado" em salas pequenas. Serve como primeiro passo, e a opção A usa a mesma escolha.

**Opção C. Reflexo de tela (SSR).** Reflete a cor que já está na tela. Custo: uma marcha por pixel. Limite: não vê o que está fora da tela nem atrás do objeto. Pela escolha desta engine, não entra agora.

## 4. Técnica escolhida e por quê

**B primeiro, A em seguida**, na mesma função. Primeiro troca `eye` por posição do objeto (pequena, com teste). Depois adiciona o cubo com paralaxe. Fica de fora a opção C por causa da limitação de tela.

## 5. Implementação passo a passo

Dono: **Light Prism** para o cubo com paralaxe (`third_party/LightPrism/include/LightPrism/Ibl/`, arquivo novo `ParallaxCube.hpp`). A engine recebe o cubo. O editor escolhe a sonda pelo objeto.

1. **Escolha por objeto**: `selectActiveProbe` recebe a posição do objeto (ou de cada objeto, em lote), não só `eye`. A função atual tem 35 linhas (221 a 255); a mudança mantém o limite de 80 linhas (lei 34).
2. **Cubo por sonda**: o bake já gera a imagem por faces (`editor_render_helpers.cpp:215-217`). Reusar essa imagem como cubo, em vez de só SH9. Armazenar mip levels para rugosidade.
3. **Envio à GPU**: nova função `setIndirectSpecular(on, cubeId, boxMin, boxMax, probeCenter, weight)` em arquivo próprio de `engine/render` (o `gpu_renderer.hpp` está no limite de linhas e só recebe a declaração). O cubo entra no registrador `t26` (tabela corrigida da decisão 2; t20 não é mais usado por este plano, pois é o mapa de sombra do sol). Conferido: nenhum `register(t26)` e nenhum `register(t24)` a `register(t39)` em `assets/shaders`. Campo novo no fim da struct de cbuffer, com versão.
4. **Shader**: `assets/shaders/hlsl/pbr.hlsl` soma o especular da sonda só quando `indirectSpec.on` é verdadeiro. Corrige a direção pela caixa (fórmula da fonte de Lagarde).
5. **Transição**: usa `LightProbeComp::transition` (`components.hpp:169`) já existente para o peso.
6. **Fallback**: sem cubo, fica só SH9 (comportamento atual). Sem perda.

Vulkan e D3D12: o cubo é uma textura `TextureCube` com amostragem por `SampleLevel` (mip por rugosidade). GLES: `textureLod` em cubo com mip; confirmar suporte de mip em cubo nos alvos GLES antes de ativar.

## 6. Configurações

Quadro de quatro pontos (`console_settings.hpp:100`, `editor_settings_rows.cpp:418`, `project.hpp:807`/`:873`, `gi_sync.cpp:51`).

| Nome no JSON | Faixa | Padrão | Onde aparece | Custo se desligado |
|---|---|---|---|---|
| `probeSpecular` | 0 ou 1 | 0 | Configurações > Render > Sonda de reflexo | zero |
| `probeParallax` | 0 ou 1 | 0 | Configurações > Render > Sonda de reflexo | zero (sem correção, custo menor) |
| `probeObjectPick` | 0 ou 1 | 0 | Configurações > Render > Sonda de reflexo | zero (escolha pela câmera) |

Desligado: comportamento atual. Os três padrões em 0 deixam a imagem igual.

## 7. Inspector e nós de shader

- **Inspector**: em `LightProbeComp`, campos `Reflexo especular` e `Correção de paralaxe` (checkbox). Texto PT e EN.
- **Nós de shader**: nenhum. A sonda é dado do objeto (`LightProbeComp`); este plano só muda o shader fixo ([044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 037).

## 8. Guia de uso e ajuda

**Guia (PT):** Coloque uma sonda na sala e marque o volume (caixa). Objetos dentro da sala pegam o reflexo da sala. Para mais realismo, ligue "Correção de paralaxe" e deixe a sonda perto das paredes que o objeto reflete.

**Ajuda (PT):** "Sonda de reflexo: guarda o ambiente de uma sala. Objetos em movimento pegam o reflexo da sala onde estão. Desligada, o comportamento é o de antes."

**Ajuda (EN):** "Reflection probe: stores the look of a room. Moving objects reflect the room they are in. Off, the behavior is the same as before."

## 9. Testes

- **Unidade** (`tests/test_probe_select.cpp`): (a) objeto em sala A escolhe sala A mesmo com a câmera em sala B; (b) sem sonda, escolha vazia; (c) peso zero fora da transição. **Falha antes:** a função só recebe `eye`, então o caso (a) falha.
- **Selftest do editor** (`apps/editor/selftest_*`): move uma esfera entre duas salas e confere a sonda escolhida a cada quadro.
- **Teste que abre a engine**: `ToolEditor.exe --project <teste> --console-server` + `console_client.py`: `probe.bake <alvo|*>` (**a criar** neste lote, em `apps/editor/console_render_cmds.cpp`), depois `view.screenshot` com a esfera em cada sala (duas esferas já postas na cena de teste e a câmera levada por `camera.move`), com `settings.set probeSpecular 0` e `1`. Critério: a cor média do reflexo da esfera muda de forma consistente com a cor da sala (diferença de pelo menos 20% no canal dominante).
- **Tempo de GPU**: com 0, 1 e 4 sondas ativas (`console_commands_perf.hpp:104`).

## 10. Orçamento (RX 6500 XT 8 GB) — **META, não medido**

- Memória: cubo de 128² por face, RGBA8, 6 faces = 128 × 128 × 4 × 6 = 393 216 bytes (0,375 MiB). Com mips (fator 4/3) = cerca de 0,5 MiB por sonda. Meta: 8 sondas = cerca de 4 MiB.
- Tempo: meta de 0,1 ms a mais por quadro com 4 sondas. **Não medido.**

## 11. Riscos, limites e como reverter

- **Paralaxe errada fora da caixa**: a caixa precisa cobrir a sala; o editor mostra a caixa.
- **Escolha por objeto custa CPU**: com muitos objetos, a escolha roda em lote. Medir antes (lei 74).
- **Mudança de função de escolha** afeta a câmera do editor; testar o caso antigo como regressão.
- **Como reverter**: `probeSpecular = 0`, `objectPick = 0`.

## 12. Dependências

- **Depende de:** nada obrigatório. O plano 024 foi aprovado na segunda rodada, mas o mip do cubo por rugosidade é opcional e independente do mapa de rugosidade do material; sem ele, o cubo tem um mip só.
- **Quem é afetado** (devolvido ao planejador): `gpu_renderer.hpp` (só a declaração; a função fica em arquivo próprio), cbuffer (campo novo), `pbr.hlsl` (soma especular), `Ibl.hpp` (cubo), editor (escolha por objeto), Shader Nodes (sem nó; [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 037). **Desempenho**: a escolha por objeto e o cubo afetam o quadro; avisar antes de codar.
- **Leis:** 3, 13, 34, 47, 56 (teste que falha antes, seção 9), 74, 101 (o bake roda no quadro do editor; `editor_render_helpers.cpp` não cria thread, conferido por busca).

## Não verificado (resumo)

- (resolvido) `probeBakes_` não é consumido além do SH9.
- Thread do bake: conferido só por busca no arquivo.
- Suporte a mip em cubo nos alvos GLES.
- Números de memória e de tempo (metas).
- Comandos exatos de console.
