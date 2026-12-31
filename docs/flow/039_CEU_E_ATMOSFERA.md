# PLANO 039 — Céu e atmosfera (céu que muda com o sol)

Autor: Flow. Status: **APROVADO pelo Juiz na terceira rodada (processo 120, 31/12/2026)**: sol único pelo `GlobalLight`, sem hora própria, conforme as decisões 2 e 3 do coordenador. Juiz (31/12): liberado para código. O teste usa o arquivo de projeto para o céu (não há comando de céu) e `prop.set globalLight.azimuth` para o sol; o comando do sol existe.
Commit-base: `ba3eedf`. Recurso 19 do processo 120.
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisão 4: um dono só, `skySource`; plano 033 cria a escolha; decisões 2 e 3 da segunda rodada: sol único do `GlobalLight`; biblioteca Light Prism liberada).

## 1. Resumo

Céu com atmosfera é o azul que fica laranja ao pôr do sol. Hoje o céu é uma caixa com seis imagens ou uma cor
sólida. Este plano acrescenta **uma opção** ao céu, `atmosphere`, que se calcula pelo sol da cena. O céu
muda quando o sol muda.

Para o usuário: em "Céu", escolhe "Atmosfera". O céu segue o `Global Light` da cena: a elevação e o azimute
dele, ou o ciclo do dia quando o relógio dinâmico está ligado, mudam o céu junto com a sombra.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | Situação |
|---|---|---|
| Escolha do céu (dono único) | `SkyboxSettings.skySource` (criado no plano 033; `apps/editor/skybox.hpp:30`) | este plano acrescenta o valor `atmosphere` |
| JSON | `apps/editor/project.hpp:1037-1050` (`saveSkybox`/`loadSkybox`, chave raiz `"skybox"`) | chaves `atmosphereQuality` (0 a 2) |
| Sol (fonte única) | `GlobalLight` (`apps/editor/components.hpp:238`): `azimuth`, `elevation`, `dynamic`, `dayHours` | **existe**; é o único sol da cena |
| Direção do sol | `sunLight(g, clockHours)` (`apps/editor/components.hpp:609`) faz `l.direction = sunDirection(az, el)`; o uso está em `apps/editor/editor_state_light.cpp:16-22` | **existe**; o céu lê a direção que ela produz |
| Campo `Light::direction` | `engine/render/include/tool/render/lighting.hpp:46` | saída consumida pelo renderizador; não é fonte |
| Passe de céu (dono único) | `engine/render/include/tool/render/gpu_renderer.hpp:649` (passe de céu, plano 033) | **não** cria `FramePass`: o céu é um só passe |
| Shader | `assets/shaders/hlsl/atmosphere.hlsl` (arquivo novo); o `skybox.hlsl` atual lê `Face0` a `Face5` (`skybox.hlsl:23`, `register(t0)`) e `Solid` (`:18`) | **falta** o novo shader |
| Preenchimento CPU | `apps/editor/skybox.hpp` (preenche só alfa zero, como hoje) | respeitado |

## 3. Bits e registradores

Nenhum bit de material (o céu é global). `atmosphere.hlsl` usa as tabelas em `t0`, `t1` e `t2` (shader próprio,
sem conflito com `pbr.hlsl`; a tabela corrigida da decisão 2 manda shader próprio usar os seus). Cada shader tem os seus
bindings: `skybox.hlsl` usa `t0` (`Face0`) e não divide nada com `atmosphere.hlsl`. Conferir com `check_bindings.py` no lote.

## 4. Estudo de técnicas

**A. Tabelas de Hillaire (escolhida).** Pré-calcula em texturas pequenas: transmitância, visão do céu e
aproximação de múltiplo espalhamento. O quadro lê as tabelas. Custo: algumas leituras por pixel do céu, mais a
atualização quando o sol muda. Fonte: Hillaire, EGSR 2020, Computer Graphics Forum 39(4)
(https://diglib.eg.org/items/8a3e5350-18b3-46bd-9274-3add5af88c75/full; **resumo da busca, não lido por inteiro**).
Slides SIGGRAPH 2020 (https://blog.selfshadow.com/publications/s2020-shading-course/hillaire/s2020_pbs_hillaire_slides.pdf): **não abertos**.

**B. Analítico de Preetham (2003).** Fórmula sem tabela. Custo baixo (**não medido**). Fallback para
hardware fraco. A fórmula **não foi aberta**; a referência veio de capítulo da GPU Gems 3
(https://developer.nvidia.com/gpugems/gpugems3/part-ii-light-and-shadows/chapter-13-volumetric-light-scattering-post-process).

**C. Marcha completa por pixel.** Custo alto. Fora.

Escolha: **A**. Fallback: **B**. Em GLES sem compute, as tabelas são desenhadas por render target (custo maior,
**não medido**).

## 5. Implementação passo a passo

Dono: `engine/render` (passe de céu, a mesma do plano 033) e `third_party/LightPrism` (`Sky/Atmosphere.hpp`,
arquivo novo, com as tabelas). A biblioteca Light Prism está liberada para este plano (decisão 3 da segunda rodada).

1. **Sol único pelo `GlobalLight`.** A direção vem de `sunLight(g, clockHours)` (`components.hpp:609`), com
   `elevation` e `azimuth` do `GlobalLight`, ou com o relógio `dynamic` e `dayHours` quando ligado. **Não** cria
   campo de hora, nem conversão própria de hora para direção. Quem quiser ciclo de dia gira o `GlobalLight`.
   Sem `GlobalLight` na cena, o céu atmosférico usa `{0,-1,0}` e avisa `TOOL-xxx`. Efeito colateral: mudar o sol
   muda também a sombra. É o comportamento certo, e fica escrito no guia.
2. **Tabelas.** Transmitância, visão do céu e múltiplo espalhamento, recalculadas só quando o sol ou a
   atmosfera mudam (controle de sujo; a comparação é com a direção anterior, tolerância 1e-4).
3. **Passe.** Não há `FramePass` novo. O passe de céu do plano 033 escolhe o shader: `skySource == atmosphere`
   usa `atmosphere.hlsl`; `solid` e `hdri` seguem como estão. **Um passe por quadro.**
4. **Shader.** `atmosphere.hlsl` (PS; VS de `ssao.hlsl`, como `skybox.hlsl`): lê as tabelas e a direção do sol.
5. **CPU.** Fallback CPU continua preenchendo só alfa zero; com `atmosphere`, cor sólida e aviso `TOOL-xxx`.
6. **Exposição.** O céu passa pela exposição (plano 040), para não estourar.
7. **Espelho OpenGL.** `*.430.glsl` gerado por `tools/shaders/build_glsl.py`.
8. **Editor.** Opção "Atmosfera" no campo "Céu" (plano 033). Nenhum campo novo de hora: o painel do `Global Light`
   já tem elevação, azimute e relógio. Texto PT e EN só para "Atmosfera".

## 6. Configurações (chaves reais)

| Chave | Onde | Faixa | Padrão | Tela |
|---|---|---|---|---|
| `skybox.skySource` | `SkyboxSettings` (`skybox.hpp:30`) e `saveSkybox` (`project.hpp:1037`) | `solid`, `hdri`, `atmosphere` | `solid` | painel de cena |
| `skybox.atmosphereQuality` | idem | 0 (baixa), 1 (média), 2 (alta) | 1 | painel de cena |
| `GlobalLight.elevation` / `azimuth` / `dynamic` / `dayHours` | `components.hpp:238` (já existem) | elevação e azimute como hoje | como hoje | painel da Global Light (já existe) |

Console: não há comando de céu hoje. `settings.set` cobre só `RenderSettings` (`console_settings.hpp`). Se o João
quiser, entram lá: mudança a aprovar. Desligado: `skySource` em `solid`, custo zero.

## 7. Inspector e nós de shader

- **Inspector:** no painel de cena, "Céu" com a opção "Atmosfera". O sol já está no painel da Global Light.
- **Nó de shader:** não se aplica. O céu é passe, não material; não entra em Shader Nodes ([044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 039).

## 8. Guia de uso e ajuda

**Guia (PT):** no painel de cena, em "Céu", escolha "Atmosfera". O céu acompanha o sol da cena: gire a elevação
do Global Light, ou ligue o ciclo dinâmico, e veja manhã, meio-dia e pôr do sol. A sombra muda junto, porque é o
mesmo sol. Para voltar ao céu de imagens, escolha "Cores ou imagens".

**Ajuda (PT):** "Atmosfera: o céu segue o sol do Global Light da cena. A opção de imagens não gasta nada extra."

**Ajuda (EN):** "Atmosphere: the sky follows the scene's Global Light sun. The image option costs nothing extra."

Exemplo (**não compilado**): `cena.skybox.skySource = "atmosphere";` — a sintaxe depende do plano 019.

## 9. Testes (com valores esperados)

- **Unidade `tests/test_atmosphere.cpp`** (novo; lista de `tests/CMakeLists.txt`). **Deve falhar antes** (o arquivo não existe):
  (a) sol no zênite (`elevation = 90`, direção (0,-1,0)): céu com azul maior que o vermelho;
  (b) sol no horizonte (`elevation = 0`): vermelho maior que o azul no horizonte;
  (c) `skySource = solid` não entra em `atmosphere.hlsl` (contador do passe);
  (d) mudança de direção abaixo de 1e-4 não recalcula as tabelas (contador de tabelas).
- **Selftest:** `sunLight(g, 6)` e `sunLight(g, 18)` com `dynamic` ligado dão direções diferentes, e a cor do zênite muda.
- **Teste que abre a engine (não medido).** Roda com `ToolEditor.exe --project <teste> --console-server` e `tools/console_client.py` (mesmo caminho do plano 024). Cena de teste própria, com `skybox.skySource = atmosphere` gravado no arquivo de projeto (não há comando de céu; `console_settings.hpp` cobre só `RenderSettings`); `view.screenshot` com o Global Light
  em `elevation = 2` (pôr do sol), `55` (padrão) e `90` (zênite), e uma com "Cores ou imagens". Critério: com
  `elevation = 2` o canal vermelho passa do azul em 20% na média do céu; com 90 o azul domina; "Cores ou imagens"
  igual ao baseline (diferença zero). Comando do sol: `prop.set <alvo do Global Light> globalLight.elevation <graus>` (existe: `console_prop_cmds.cpp:35` e `:241`; campo gravado em `scene_io_render.hpp:152`). Não rodado; o `azimuth` segue o mesmo caminho.
- **Tempo de GPU (meta).** Modos "analítico", "atmosfera baixa" e "atmosfera alta" (`console_commands_perf.hpp:104`).
  **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Tabelas pequenas: da ordem de 1 MiB no total (conta de tamanhos: transmitância 256x64 RGBA16F
= 128 KiB, visão 200x100 RGBA16F = 160 KiB, múltiplo espalhamento 32x32 RGBA16F = 8 KiB; total com folga ~1 MiB).
Tempo: meta de até 0,3 ms no modo médio, com tabelas em cache.

## 11. Riscos, limites e como reverter

- **Céu tapa a geometria:** a regra de alfa zero do `skybox.hpp` vale.
- **Tabela desatualizada:** o controle de sujo precisa de teste (9-d).
- **Múltiplo espalhamento aproximado:** difere do físico; a fonte fala em aproximação.
- **Sol mexe na sombra:** é o efeito pretendido; o guia avisa.
- **Reverter:** `skybox.skySource = "solid"`.

## 12. Devoluções e dependências

- **Plano 033:** o passe de céu é um só; 039 só acrescenta o valor `atmosphere` e o shader.
- **Limite de linhas (lei 13):** `gpu_renderer.hpp` tem 1165 linhas; o coordenador fixou o teto de 1.200. O shader e a
  tabela ficam em arquivo próprio.
- **Plano 040 (exposição) e plano 041 (raios):** usam a mesma direção do sol, que é a de `sunLight`.
- **Desempenho:** custo por quadro; medir antes de codar (lei 74).

Leis: 3 (um dono: o passe de céu do 033), 13, 34, 47 (teste que falha antes), 74 (medir), 136 (aviso `TOOL-xxx`).

## 13. Não verificado

- Fórmula de Preetham: não aberta.
- Hillaire (EGSR 2020) e slides: só o resumo da busca.
- Custo em GLES sem compute.
- Corpo completo de `sunDirection` (chamado por `sunLight`, `components.hpp:620`): não aberto neste plano.
- Números de memória e tempo: contas e metas.
