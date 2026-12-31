# PLANO 043 — SSGI como alternativa ao DDGI (iluminação indireta em espaço de tela)

Autor: Flow. Status: **APROVADO pelo Juiz na segunda rodada (processo 120, 31/12/2026)**, com a migração de `giMode` a partir de `probeGi` (seção 5, passo 1), igual ao plano 042.
Commit-base: `ba3eedf`. Recurso 24 do processo 120. **Alternativa**: o DDGI fica como padrão.
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisão 3: `giMode` com `off`, `ddgi`, `vxgi` e `ssgi`; uma escolha só).

## 1. Resumo

SSGI é iluminação indireta feita só com o que está na tela: cor, profundidade e normal do quadro. O raio sai
do pixel, anda na tela, e se bate numa superfície visível leva a cor dela como luz que quica. É mais barato
que o DDGI, mas só enxerga o que aparece na imagem. O usuário escolhe "SSGI (tela)"; o DDGI continua padrão.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | Situação |
|---|---|---|
| Escolha da GI (dona) | `engine/render/include/tool/render/lighting.hpp:68` (`LightingSettings`), `:105` (`probeGi`) | `giMode` **não existe**: entra no lugar (decisão 3) |
| JSON | `apps/editor/project.hpp:807` | `giMode` e `ssgi*` gravados aqui |
| Tabela do Console | `apps/editor/console_settings.hpp` (`enum class Kind { Bool, Int, Float, Enum }` em `:21`; `TS_INT` em `:98` como modelo) | `giMode` como enum; `ssgiRays` etc. como `TS_INT`/`TS_FLOAT` |
| Normal e profundidade | `assets/shaders/hlsl/prepass.hlsl` (prepasso; `:77` cita os bits do `texInfo.z`) e `ssao.hlsl` | **o SSGI usa o prepasso**, que existe em Forward+ |
| G-buffer diferido | `assets/shaders/hlsl/deferred_gbuf.hlsl:56-60` (`PSOut`: `rt0` cor, `rt1` normal e rugosidade) | só existe no caminho diferido; **não** é a fonte padrão |
| Caminho de render | `lighting.hpp:69` (`renderPath = RenderPath::ForwardPlus`) | o padrão é Forward+: por isso a fonte é o prepasso |
| Vetores de movimento | `assets/shaders/hlsl/motion.hlsl` | existe, para reprojeção |
| Cor do quadro anterior | **não existe** cópia do quadro anterior | **falta**: precisa de um alvo de histórico |
| Saída | `assets/shaders/hlsl/pbr.hlsl:70` (`GiMap : register(t21)`, 2D, rgb irradiância, a = substitui o ambiente) | o SSGI grava no `GiMap`, como o VXGI (plano 042) |
| DDGI | `engine/render/include/tool/render/ddgi_pass.hpp:15` | padrão |

Conferido: não há SSGI no código (busca anterior). `aoPass_` (`gpu_renderer.hpp:1099`) mostra o modelo de passe.

## 3. Bits e registradores

Nenhum bit de material (a GI é global). Registradores do SSGI em shader próprio (`ssgi.hlsl`): histórico e
prepasso em registradores livres do próprio shader. A saída vai para `GiMap` (`t21` de `pbr.hlsl`), o mesmo
slot do DDGI e do VXGI. Sem registrador novo em `pbr.hlsl`.

## 4. Estudo de técnicas

**A. Marcha de raio em espaço de tela com cor do quadro anterior (escolhida).** Por pixel, sorteia algumas
direções no hemisfério da normal, marcha na profundidade do prepasso, e pega a cor do ponto atingido **do quadro
anterior**, reprojetada pelo movimento. Custo: 4 a 8 raios por pixel em meia resolução, mais a reprojeção.
Limite: não vê fora da tela nem atrás do objeto.
Fonte: Jimenez et al., "Practical Real-Time Strategies for Accurate Indirect Occlusion", Activision, ATVI-TR-16-01
(2016) (https://research.activision.com/publications/archives/atvi-tr-16-01practical-realtime-strategies-for-accurate-indirect-occlusion).
**Só o resumo da busca.** Corroboração: Remedy, SIGGRAPH 2015 (https://www.advances.realtimerendering.com/s2015/SIGGRAPH_2015_Remedy_Notes.pdf), também só busca.

**B. Marcha sem histórico.** Sem reprojeção; ruído sem acumulação; filtro forte que borra. Fallback.

**C. Sondas de tela.** Mais memória e complexidade. Fora.

Escolha: **A**, em meia resolução, com acumulação temporal. **B** é o fallback quando o histórico não serve.

## 5. Implementação passo a passo

Dono: `engine/render` (passe e escolha). Passe de filtro e acumulação: `third_party/LightPrism/include/LightPrism/Post/Ssgi.hpp`
(arquivo novo, ao lado de `Ssao.hpp` e `Gtao.hpp`). **Mudança em `third_party/` devolvida ao planejador.**

1. **Escolha única (decisão 3).** `LightingSettings::giMode` = `ssgi`. Um passe de GI por quadro. `ssgi` desliga o
   `DdgiPass` (`ddgi_pass.hpp:15`). Nunca os dois. **Migração (corrigida pelo Juiz, igual ao 042):** JSON sem `giMode`
   segue `probeGi` (`true` vira `ddgi`, `false` vira `off`); nenhuma cena antiga liga GI sozinha.
2. **Fonte.** Normal e profundidade do **prepasso** (`prepass.hlsl`, o mesmo do SSAO), em Forward+. Só no caminho
   diferido o G-buffer (`deferred_gbuf.hlsl:56-60`) serve; o plano não depende dele.
3. **Raios.** `assets/shaders/hlsl/ssgi.hlsl` (arquivo novo): por pixel em meia resolução, `ssgiRays` direções
   (4 a 8) no hemisfério da normal; marcha de `ssgiSteps` (8 a 16) passos na profundidade do prepasso.
   Ruído: **Interleaved Gradient Noise** (não verificado: `bloom.hlsl:28` foi citado, mas a linha não foi aberta).
4. **Cor de acerto.** Lê o histórico no ponto atingido, reprojetado pelo vetor de `motion.hlsl`.
   **Falta**: um alvo de histórico (cópia da cor do quadro anterior, RGBA16F em meia resolução). Custo: 3,95 MiB (conta na seção 10).
5. **Acumulação.** `mix(histórico, atual, α)` com α de 0,1 quando a reprojeção é válida; α = 1 sem histórico
   (opção B). Rejeição pela diferença de profundidade (evita fantasma).
6. **Filtro.** Bilateral com profundidade e normal.
7. **Saída.** Grava no `GiMap` (`t21`) na meia resolução; reamostragem para a tela cheia.
8. **Fallback.** Sem histórico: opção B. Sem prepasso: desliga e avisa `TOOL-xxx` (lei 136).
9. **Espelho OpenGL.** `*.430.glsl` gerado (`tools/shaders/build_glsl.py`).

## 6. Configurações (chaves reais)

| Chave | Onde | Faixa | Padrão | Tela e console |
|---|---|---|---|---|
| `giMode` | `LightingSettings` (`lighting.hpp:68`), JSON em `project.hpp:807`, `console_settings.hpp` (`Kind::Enum`) | `off`, `ddgi`, `vxgi`, `ssgi` | derivado de `probeGi` (passo 1) | Iluminação indireta; `settings.set giMode ssgi` |
| `ssgiRays` | idem (`Kind::Int`) | 4 a 8 | 4 | Configurações de GI |
| `ssgiSteps` | idem | 8 a 16 | 12 | idem |
| `ssgiIntensity` | idem (`Kind::Float`) | 0 a 2 | 1 | idem |
| `ssgiTemporal` | idem (`Kind::Bool`) | 0 ou 1 | 1 | idem |

Desligado (`ddgi`): nada muda. A chave `probeGi` continua como ajuste do DDGI.

## 7. Inspector e nós de shader

- **Inspector**: campo "Iluminação indireta" com as opções. Texto PT e EN.
- **Nós de shader**: nenhum. A luz indireta entra pela iluminação existente (`GiMap`).

## 8. Guia de uso e ajuda

**Guia (PT):** em "Iluminação indireta", escolha "SSGI (tela)". O padrão continua DDGI. Use SSGI em cena grande,
onde o DDGI pesa. O SSGI só vê o que aparece na tela: luz de fora do quadro não entra. Com câmera rápida, pode
aparecer um atraso leve.

**Ajuda (PT):** "SSGI: iluminação indireta só com o que está na tela. Mais barata que o DDGI, mas não vê fora da imagem. O DDGI continua sendo o padrão."

**Ajuda (EN):** "SSGI: indirect lighting from what is on screen only. Cheaper than DDGI, but it does not see outside the image. DDGI remains the default."

Exemplo (**não compilado**): `cena.luz.giMode = "ssgi";` — a sintaxe depende do plano 019.

## 9. Testes (com valores esperados)

- **Unidade `tests/test_ssgi.cpp`** (novo; lista de `tests/CMakeLists.txt`). **Deve falhar antes**:
  (a) parede branca (1,0) ao lado de parede vermelha (1,0; 0; 0): a parede branca ganha vermelho acima de 0,05 no canal R−G;
  (b) sem histórico, α = 1 (só o quadro atual);
  (c) reprojeção fora da tela usa o quadro atual (α = 1);
  (d) `giMode` `ssgi` desliga o `DdgiPass` (contador).
- **Selftest:** `settings.set giMode ssgi` alterna sem travar.
- **Teste que abre a engine (não medido).** Roda com `ToolEditor.exe --project <teste> --console-server` e `tools/console_client.py` (mesmo caminho do plano 024). Cena de teste com sala de parede colorida; `view.screenshot` com `ddgi` e `ssgi`.
  Critério: a parede branca ao lado da vermelha ganha pelo menos 10% de tom avermelhado com SSGI; `ddgi` igual ao baseline.
- **Tempo de GPU (`console_commands_perf.hpp:104`).** 4 e 8 raios, temporal ligado e desligado. **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

Conta: meia resolução 1080p = 960 x 540 = 518.400 pixels. RGBA16F = 8 bytes: 518.400 x 8 = 4.147.200 bytes =
**3,95 MiB por alvo** (a versão anterior dizia 4,1 MiB, que é a conta em MB decimal). Dois alvos (atual e
histórico): **7,9 MiB**. **Não medido** o tempo. Meta: até 1 ms por quadro com 4 raios em meia resolução.

## 11. Riscos, limites e como reverter

- **Fantasma** de luz antiga quando um objeto se move: rejeição pela profundidade (passo 5).
- **Ruído** com poucos raios: filtro bilateral; se borrar, subir os raios.
- **Luz de fora da tela** não entra: limite do método, dito ao usuário.
- **Reverter:** `giMode = "ddgi"`. O DDGI nunca sai.

## 12. Devoluções e dependências

- **Plano 08 (`docs/planos/08_PLANO_GI_LIGHTPRISM_V2.md`, dono do GI):** aval dado pelo coordenador (decisão 4 da segunda
  rodada, 31/12). A chave `giMode` está aprovada. Pendência de documento, não de código: o plano 08 registra a chave no seu texto.
- **Devolvido ao planejador de renderização:** `gpu_renderer.hpp` (passe e escolha, com `aoPass_` como modelo,
  linha 1099), `ddgi_pass.hpp` (desligar quando `ssgi`), `prepass.hlsl` (fonte de normal e profundidade) e o alvo
  de histórico (novo recurso de memória).
- **Devolvido ao planejador de movimento:** `motion.hlsl` (reuso dos vetores).
- **Desempenho:** passe em tela cheia com meia resolução; avisar antes de codar, com medição (lei 74).
- **Plano 040 (exposição):** o resultado indireto não estoura.

Leis: 3 (um dono do GI, plano 08), 13 (`lighting.hpp` com 4 campos; `ssgi.hlsl` novo), 34, 47 (teste que falha antes),
62 (modo de depuração que mostra só a luz indireta), 74 (medir), 136 (aviso `TOOL-xxx`).

## 13. Não verificado

- Método de luz indireta do relatório Activision (só o resumo da busca).
- Interleaved Gradient Noise: `bloom.hlsl:28` cita o método em comentário (conferido); a implementação do ruído do SSGI não existe ainda.
- Ausência de SSGI no código: conferida por busca de nome.
- Custo e memória: contas e metas, sem medição.
- Padrão de `renderPath` em cena nova (`lighting.hpp:69` mostra ForwardPlus como valor do struct).
