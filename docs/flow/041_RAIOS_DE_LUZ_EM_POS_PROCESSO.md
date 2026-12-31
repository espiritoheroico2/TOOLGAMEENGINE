# PLANO 041 — Raios de luz como pós-processo (luz do sol entrando pela janela)

Autor: Flow. Status: **APROVADO pelo Juiz (processo 120, 31/12), com as correções da sentença.**
Commit-base: `ba3eedf`. Recurso 22 do processo 120.

## 1. Resumo

Raios de luz são os feixes que aparecem quando o sol entra por uma janela ou passa entre as árvores. Hoje a engine já tem um volumétrico que marcha dentro do volume, o que é caro. Este plano cria um efeito mais barato: os raios saem da posição do sol na tela e são desenhados como borrão radial a partir de uma máscara de oclusão. O usuário escreve `cena.sol.raios(intensidade: 0.6)` e a luz aparece.

## 2. Hoje no código

| Dado | Quem produz | Quem consome | Onde |
|---|---|---|---|
| Passe volumétrico | `VolumetricPass::declare` | pós-processo | `engine/render/src/frame_graph.cpp:42` (`if (in.volumetric)`) |
| Cabeçalho do passe | engine | `GpuRenderer` | `engine/render/include/tool/render/volumetric_pass.hpp` |
| Shader volumétrico | shader do jogo | passe | `assets/shaders/hlsl/volumetric.hlsl` |
| Dispersão em volume (LightPrism) | `FogScatter` | passe | `third_party/LightPrism/shaders/Volumetric/FogScatter.compute.hlsl`; `include/LightPrism/Volumetric/Fog.hpp` |
| Sombra do sol | sombra | volumétrico | `assets/shaders/hlsl/sunvis.hlsl` |
| Estado do volumétrico no quadro | `GpuRenderer` | teste | `gpu_renderer.hpp:126-127` (`volumetricActive()`) |

Fatos verificados:
- A ordem é `Volumetric -> Bloom -> Upscale -> Fxaa -> PostFx` (`frame_graph.cpp:42-46`). O volumétrico roda depois da cena e antes do brilho.
- O volumétrico atual marcha **dentro do volume**, pela biblioteca de névoa (`Volumetric/Fog.hpp`). Isso é o caro.
- O G-buffer é entrada do volumétrico (`frame_graph.cpp:42`, `kGBuf`).

Não verificado: se o volumétrico atual é meia resolução e quanto custa em tempo. Não há medição no código para isso.

## 3. Estudo de técnicas

**Opção A. Borrão radial a partir do sol na tela (Mitchell, GPU Gems 3, capítulo 13) (recomendada).** Para cada pixel, soma amostras ao longo da reta até a posição do sol na tela. Cada amostra vale só se não estiver ocluída (máscara do sol). Custo: N amostras por pixel, com N de 32 a 64, em meia resolução. Não precisa de volume. Limite: só funciona para uma fonte de luz que esteja na tela; a fonte vem da direção do sol.

Fonte: Kenny Mitchell (EA), "Volumetric Light Scattering as a Post-Process", GPU Gems 3, capítulo 13: https://developer.nvidia.com/gpugems/gpugems3/part-ii-light-and-shadows/chapter-13-volumetric-light-scattering-post-process (encontrado por busca). Segundo a busca, o método usa um passo de borrão com fator de decaimento, roda em imagem reduzida, e um fator 2 de redução dá bons resultados (referência de Fabien Sanglard: https://fabiensanglard.net/lightScattering, encontrada por busca, não aberta).

**Opção B. Volumétrico existente (marcha no volume).** Já existe. Custo: marcha por pixel dentro de um volume; mais caro e mais fiel. Fica como caminho para cena com névoa de verdade.

**Opção C. Volume em froxels (grade de luz por profundidade).** Uma grade de luz no espaço da câmera, integrada em profundidade. Custo: memória de grade e uma passagem de integração. Não entra agora por complexidade.

## 4. Técnica escolhida e por quê

**Opção A** como efeito novo, separado do volumétrico atual, para o caso "sol pela janela". O volumétrico atual (**B**) continua para névoa. A opção C fica para depois.

## 5. Implementação passo a passo

Dono: **Light Prism** para o passe radial (`third_party/LightPrism/include/LightPrism/Volumetric/RadialShafts.hpp`, arquivo novo). A engine só agenda o passe e a máscara.

1. **Máscara do sol**: passe que desenha a oclusão do sol em meia resolução (objetos opacos em preto, céu em branco). Pode reusar o prepasso de profundidade; confirmar em `sunvis.hlsl` antes.
2. **Passe radial**: arquivo novo `assets/shaders/hlsl/radial_shafts.hlsl`. Para cada pixel: `N` passos até a posição do sol na tela, soma com decaimento, multiplica pela cor do sol e pela intensidade.
3. **Agendamento**: valor novo em `FramePass` (`frame_graph.hpp:12`) e entrada em `FramePlan`/`FrameInput` (`frame_graph.hpp:14` e `:20`), ligado só se `render.shafts.enabled`. Ordem global (sentença do processo 120): logo depois de `Volumetric` (`frame_graph.cpp:42`) e antes de `MotionBlur` (027) e `Bloom`.
4. **Soma**: o resultado é somado à cena antes do brilho, em meia resolução com reamostragem bilinear.
5. **Sol fora da tela**: se a posição do sol cai fora da tela, o passe é zero (sem custo extra além da checagem).
6. **Editor**: campo de intensidade no Inspector da luz direcional.

Vulkan e D3D12: passe de pixel com render target de meia resolução, mesma barreira do volumétrico. GLES: mesmo passe, sem compute. Fallback: sem máscara, o passe não roda e aparece aviso `TOOL-S`.

## 6. Configurações

Quadro de quatro pontos (`console_settings.hpp:100`, `editor_settings_rows.cpp:418`, `project.hpp:807`/`:873`, `gi_sync.cpp:51`).

| Nome no JSON | Faixa | Padrão | Onde aparece | Custo se desligado |
|---|---|---|---|---|
| `render.shafts.enabled` | 0 ou 1 | 0 | Configurações > Render > Raios de luz | zero (passe não entra) |
| `render.shafts.intensity` | 0 a 2 | 0,6 | Configurações > Render > Raios de luz | zero |
| `render.shafts.samples` | 16 a 96 | 48 | Configurações > Render > Raios de luz | zero |
| `render.shafts.decay` | 0,8 a 1 | 0,95 | Configurações > Render > Raios de luz | zero |

Desligado: nada muda.

## 7. Inspector e nós de shader

- **Inspector**: na luz direcional, campo `Raios de luz` (liga e intensidade). Texto PT e EN.
- **Nós de shader**: não se aplica; é pós-processo. **Não entra em Shader Nodes.**

## 8. Guia de uso e ajuda

**Guia (PT):** Ligue "Raios de luz" em Configurações > Render. Na luz do sol, aumente a intensidade até o feixe aparecer sem apagar a imagem. Para um feixe fraco, use mais amostras. Se a janela não bloqueia a luz, o efeito não aparece: ele depende da máscara.

**Ajuda (PT):** "Raios de luz: feixes de luz do sol que entram por janelas e frestas. Desligado, não custa nada."

**Ajuda (EN):** "Light shafts: sunbeams through windows and gaps. Off, costs nothing."

## 9. Testes

- **Unidade** (`tests/test_radial_shafts.cpp`): (a) sol fora da tela devolve zero; (b) decaimento 1 mantém a soma; (c) com oclusão total, a soma é zero. **Falha antes:** o passe não existe.
- **Selftest do editor**: `volumetricActive()` (`gpu_renderer.hpp:127`) e o novo `shaftsActive()` devem ser verdadeiros juntos quando há sol na tela.
- **Teste que abre a engine**: `ToolEditor.exe --project <teste> --console-server` + `console_client.py`, uma cena com janela. Capturas com `render.shafts.enabled` 0 e 1. Critério: a região dos raios fica pelo menos 10% mais clara que o fundo com efeito ligado; desligado igual ao baseline.
- **Tempo de GPU**: com 16, 48 e 96 amostras (`console_commands_perf.hpp:104`).

## 10. Orçamento (RX 6500 XT 8 GB) — **META, não medido**

- Memória: máscara e passe em meia resolução de 1080p, RGBA16F = 960×540×8 = 4,1 MiB por alvo. Meta: dois alvos = 8,3 MiB.
- Tempo: meta de até 0,3 ms com 48 amostras em 1080p. **Não medido.**

## 11. Riscos, limites e como reverter

- **Efeito sem oclusão de verdade**: se a máscara estiver errada, a luz aparece atravessando paredes. Teste visual obrigatório.
- **Sol fora da tela**: sem feixe. Documentar para o usuário.
- **Sobreposição com o volumétrico atual**: ligar os dois dobra o efeito. Regra fixa (sentença): com o volumétrico da câmera ligado, `render.shafts.enabled` é ignorado; um dos dois por quadro.
- **Como reverter**: `render.shafts.enabled = 0`.

## 12. Dependências

- **Depende de:** plano 040 (exposição, para o feixe não estourar). Usa `Light.direction` (`lighting.hpp:47`), que já existe; não depende do plano 039.
- **Quem é afetado** (devolvido ao planejador): `frame_graph.hpp`/`.cpp` (valor novo em `FramePass` e no `FramePlan`), `gpu_renderer.hpp` (método `shaftsActive`), passe volumétrico (regra de exclusão). **Desempenho**: passe novo; avisar antes.
- **Leis:** 3, 13, 34, 47, 74, 136.

## Não verificado (resumo)

- Se a máscara do sol pode reusar o prepasso (não li `sunvis.hlsl` até o fim).
- Resolução e custo do volumétrico atual (não medido).
- Fabien Sanglard (não aberto).
- Números de memória e tempo (metas).
