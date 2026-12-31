# Plano 025 — Sombra suave com penumbra variável

Autor: Flow. Status: **APROVADO pelo Juiz na segunda rodada (processo 120, 31/12/2026)**: etapa 1 (sol) e etapa 2 (spot e ponto) com o caminho do dado provado.
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisão 5 do coordenador: etapa 1 = sol, etapa 2 = spot e ponto).

## 1. Resumo

Numa cena, a borda da sombra tem sempre a mesma largura: nítida ou borrada igual, perto ou longe do
objeto. Na vida real, a borda fica nítida perto do objeto e macia longe dele. O recurso faz isso com
PCSS (sombra com penumbra calculada pela distância).

Para o usuário: ele põe uma luz e um objeto. Na luz, "Penumbra" diz quanto a borda se espalha
(0 = nítida, o padrão de hoje).

## 2. Mapa do dado (de ponta a ponta)

**Etapa 1 — sol (cascatas):**

| Etapa | Arquivo e linha | Situação |
|---|---|---|
| Inspector | `apps/editor/components.hpp:166` (`LightComp` contém `tool::Light light`) | campo novo "Penumbra (ângulo do disco)" no Inspector da luz |
| Light | `engine/render/include/tool/render/lighting.hpp:45-48` (`struct Light`) | campo novo `penumbra` no fim do bloco (padrão 0) |
| Configuração da cena | `apps/editor/project.hpp:794` (grava `pcfTaps`) e `:852-853` (lê) | chave nova `penumbra` no mesmo objeto de sombra, padrão 0 |
| Empacotamento CSM | `third_party/LightPrism/include/LightPrism/Shadow/Csm.hpp:64-65` (`_pad0`, `_pad1` no fim de `CsmGPU`) | **usa os dois floats de folga**: `_pad0` = tamanho angular do disco do sol, `_pad1` = taps de busca |
| Cbuffer | `assets/shaders/hlsl/engine_sun_shadow.hlsli:24` (`float2 _pad;` depois de `pcfTaps`, linha 23) | lê `Csm._pad` como `penumbraAngle` e `penumbraTaps` |
| Tamanho | `Csm.hpp:68` (`static_assert(sizeof(CsmGPU) == 352)`) | **continua 352 B**: nada cresce |
| Filtro | `engine_sun_shadow.hlsli:51-65` (filtro atual de `pcfTaps`) | caminho novo PCSS; sem penumbra (0), caminho antigo |

**Etapa 2 — spot e ponto:**

| Etapa | Arquivo e linha | Situação |
|---|---|---|
| Tamanho da fonte | **não existe hoje**: `Light` tem `range` (alcance, `lighting.hpp:48`), que vai para `PointLightDesc::radius` (`lighting.hpp:398` e `:415`). Não é tamanho de fonte | campo novo `sourceRadius` (metros) em `Light`, no fim, padrão 0. Vai por `LightComp` (`components.hpp:166`) |
| Lista de sombra | `engine/render/include/tool/render/lighting.hpp:282` (`struct ShadowLight`), montada em `lighting.hpp:574-590` | **conferido:** não copia o `Light`; copia campo a campo (`sl.range = l.range`, linha 576). Acrescenta `float sourceRadius = 0` em `ShadowLight` e a linha `sl.sourceRadius = l.sourceRadius;` logo após a linha 576 |
| Buffer | `engine/render/include/tool/render/gpu_renderer_types.hpp:182` (`PointShadowLightGPU { posType[4]; params[4]; Mat4 vp[6]; }`) | `params[3]` (w) recebe `sourceRadius`. O comentário de `engine_point_shadow.hlsli:18` diz "w = 0": o slot está livre |
| Preenchimento | `engine/render/src/gpu_renderer_passes_aux.cpp:393-395` (`L.posType[...]`) | acrescenta `L.params[3] = sl.sourceRadius` |
| Shader | `assets/shaders/hlsl/engine_point_shadow.hlsli:18` (`params`), `:48-65` (leitura) | usa `L.params.w` como raio da fonte |

Regra da origem: o editor só grava o número; `engine/render` (dona da luz) calcula. O valor vem de um
único lugar: `Light`.

## 3. Bits e registradores

Nenhum bit novo. Nenhum registrador novo: a luz pontual usa o mesmo `t` da sombra de hoje (conferir com
`tools/shaders/check_bindings.py`). Campos usados: `Csm._pad0` e `_pad1` (sol), `PointShadowLightGPU.params[3]` (ponto e spot).

## 4. Estudo de técnicas

**A. PCSS em duas etapas.** Busca bloqueadores (16 pontos), calcula a largura da penumbra e filtra com
16 taps. Custo: 32 leituras por pixel iluminado com penumbra. Memória: só o mapa de profundidade que existe.
Fonte: Fernando, "Percentage-Closer Soft Shadows", SIGGRAPH 2005
(https://http.download.nvidia.com/developer/presentations/2005/SIGGRAPH/Percentage_Closer_Soft_Shadows.pdf).
**Não lido na íntegra.**

**B. PCF com raio variável (GPU Gems 2, cap. 17).** Escolhe 1, 4 ou 9 taps conforme a borda. Custo menor, sem
bloqueadores. Degraus em penumbra grande. Fonte: https://developer.nvidia.com/gpugems/GPUGems2/gpugems2_chapter17.html
(autor do capítulo: Uralsky, **não** Fernando).

**C. Sombra por raio com cone.** Já existe em `assets/shaders/hlsl/sunvis.hlsl` (`params.z = coneHalfAngle`,
linha 14). Preciso e caro; só com RT.

Escolha: **A** para as cascatas e as luzes locais; **C** continua para o sol quando o RT está ligado; **B** é o
fallback se o custo de A não couber.

## 5. Técnica escolhida: fórmula

Largura da penumbra, em metros (função pura, testável na CPU):

    penumbra = tamanhoDaFonte * (distanciaReceptor - distanciaBloqueador) / distanciaBloqueador

- **Sol:** `tamanhoDaFonte` = `penumbra` em radianos (disco do sol: cerca de 0,0093 rad). Por isso a chave
  do sol é um ângulo, e a da luz local é metros.
- **Ponto e spot:** `tamanhoDaFonte` = `sourceRadius`.
- Com `penumbra = 0` ou `sourceRadius = 0`: largura 0, e o shader usa o caminho antigo.

Taps: 16 de busca e 16 de filtro, teto fixo. Medir antes de subir o teto (lei 74).

## 6. Implementação passo a passo

Recurso nasce em `engine/render` e na biblioteca `third_party/LightPrism` (dona do CSM). O editor só
liga e desliga.

**Etapa 1 (sol):**
1. `shadow_penumbra.hpp` (arquivo novo em `engine/render/include/tool/render/`): função
   `penumbraWidth(size, dReceiver, dBlocker)` e a struct `ShadowPenumbra { float angle = 0; int taps = 16; }`.
2. `Light.penumbra` (`lighting.hpp`, no fim da struct) e a chave `penumbra` em `project.hpp:794/852`.
3. `Csm.hpp:64-65`: renomear `_pad0`/`_pad1` para `penumbraAngle`/`penumbraTaps` (mesmo tipo e mesma posição).
   `static_assert` de 352 B continua valendo. **Mexe em `third_party/LightPrism`**: ver seção 10.
4. `engine_sun_shadow.hlsli:24`: `float2 _pad;` vira `float penumbraAngle; float penumbraTaps;`. Se
   `penumbraAngle == 0`, chama o caminho antigo com `pcfTaps`.
5. Filtro novo `PcssCascade(uv, depth, cascade)` no mesmo arquivo: busca de bloqueadores em 16 pontos,
   largura pela fórmula, filtro com o kernel calculado.

**Etapa 2 (spot e ponto):**
6. `Light.sourceRadius` (`lighting.hpp`), exposto no Inspector por `LightComp`; `ShadowLight.sourceRadius` copiado em `lighting.hpp:576-577` (passo 6b).
7. `gpu_renderer_passes_aux.cpp:393-395`: `L.params[3] = sl.sourceRadius`. O `PointShadowLightGPU` já tem `params[4]` (`gpu_renderer_types.hpp:182`) e o `static_assert` de 416 B não muda.
8. `engine_point_shadow.hlsli`: mesma `PcssPoint` usando `L.params.w` e a distância da luz.

Passe: sem passe novo. O filtro roda no passe de iluminação que já lê a sombra.
Espelho OpenGL: `assets/shaders/glsl/*.430.glsl` são **gerados** por `tools/shaders/build_glsl.py`; não editar à mão.
OpenGL não tem `SamplerComparisonState`: usar `textureLod`, como `engine_sun_shadow.hlsli` já faz.

Editor: campo "Penumbra" no Inspector da luz e campo "Tamanho da fonte" para spot e ponto.
Texto em `assets/lang/pt-BR.json` e `es.json`.

**Nó de shader e Narrative: nenhum neste plano.** A luz ganhar campo muda o código gerado pelo Narrative,
então precisa de plano próprio (decisão do usuário; recomendação: não agora).

## 7. Configurações

| Chave (JSON) | Onde | Faixa | Padrão | Tela e console |
|---|---|---|---|---|
| `penumbra` (sol, radianos) | objeto de sombra em `project.hpp:794/852` | 0 a 0,05 | 0 | Configurações > sombras; `settings.set penumbra 0.0093` (se a chave entrar na tabela de `console_settings.hpp`, como `shadowMapResolution` na linha 82) |
| `penumbra` (taps) | idem | 4, 8 ou 16 | 16 | idem |
| `penumbra` e `sourceRadius` (luz) | `Light` (`lighting.hpp`) via `LightComp` | 0 a 1 (`penumbra`) e 0 a 5 m (`sourceRadius`) | 0 | Inspector da luz |

Desligado = custo zero: 0 cai no caminho antigo.

## 8. Guia de uso

Português simples: em uma luz, "Penumbra" diz quão macia é a borda da sombra. Zero = borda nítida. Em
spot e ponto, "Tamanho da fonte" diz o tamanho da lâmpada em metros: lâmpada grande, sombra mais macia.

Ajuda PT:
> **Penumbra.** Controla a borda da sombra. Zero = borda nítida. Quanto maior, mais a borda se espalha,
> e mais ela se espalha longe do objeto. Em luzes de spot e de ponto, o "Tamanho da fonte" diz o tamanho da lâmpada.

Ajuda EN:
> **Penumbra.** Controls the shadow edge. Zero = sharp edge. Higher values spread the edge farther from the
> casting object. For spot and point lights, "Source size" is the size of the lamp.

Exemplo (**não compilado**): `luz.penumbra = 0.6;` — a sintaxe depende do plano 019.

## 9. Testes (com valores esperados)

- **Unidade `tests/test_shadow_penumbra.cpp`** (novo; entra na lista de `tests/CMakeLists.txt`). Deve
  **falhar antes** (o arquivo não existe):
  (a) `penumbraWidth(0.5, 2.0, 1.0)` = 0,5 m (fonte 0,5 m, bloqueador a 1 m, receptor a 2 m);
  (b) `penumbraWidth(0, 2.0, 1.0)` = 0 e `penumbraWidth(0.5, 1.0, 1.0)` = 0 (receptor sobre o bloqueador);
  (c) sol: `penumbraWidth(0.0093, 11.0, 1.0)` = 0,093 m (tolerância 1e-4);
  (d) `static_assert(sizeof(CsmGPU) == 352)` já existe em `Csm.hpp:68`: o teste confere que continua.
- **Selftest do editor** (`apps/editor/selftest_render.cpp`): cubo a 2 m do chão com `penumbra = 0` e `0.6`;
  a largura da borda medida cresce com a distância.
- **Teste que abre a engine (não medido).** Cena de teste própria (não "Meu Jogo2": só medir, nunca salvar).
  `ToolEditor.exe --console-server` com `tools/console_client.py`: `play`, `view.screenshot`
  (argumentos em `console_diag_cmds.cpp:74`), `settings.set` com a chave da penumbra, `stop`.
  Critério: com penumbra 0, a imagem é igual à de antes (diferença zero); com 0,0093, a borda longe do
  objeto tem gradiente de pelo menos 4 pixels.
- **Tempo de GPU (meta, não medido).** 60 quadros, 15 de aquecimento; abaixo de 0,40 ms por luz local em
  1280x720 na RX 6500 XT.

## 10. Devoluções ao planejador (mexe em outros sistemas)

- **`third_party/LightPrism` (`Csm.hpp:64-65`):** renomear `_pad` é mudança na biblioteca de terceiros.
  Pela regra "recurso nasce na biblioteca dona", a mudança vai para LightPrism. Precisa de aval do planejador.
- **`engine_sun_shadow.hlsli:24` e `engine_point_shadow.hlsli`:** são a sombra de toda a cena; mudança
  afeta todas as sombras. Medir antes (lei 74).
- **`lighting.hpp` (`Light`, `ShadowLight`):** o campo `sourceRadius` muda uma struct usada em
  todo o render. Precisa de revisão do dono do `engine/render`.
- **Narrative e Shader Nodes:** não mudam neste plano; mudar exige plano próprio.

## 11. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Sem textura nova. Custo: até 32 leituras por pixel iluminado por luz com penumbra.
Memória extra: 0 MB.

## 12. Riscos, limites e como reverter

- Ruído (pontos) com penumbra grande e poucos taps: o teto fica em 16.
- "Peter panning" (sombra descolada) com bias alto: o bias atual não muda.
- Cbuffer mudar de tamanho: não muda; `static_assert` de 352 B já existe.
- Sem RT, o sol não tem a penumbra de `sunvis.hlsl`: fica com PCSS.
- Reverter: `penumbra = 0` e `sourceRadius = 0` (caminho antigo).

Leis: 13 (`engine_sun_shadow.hlsli` cresce pouco), 47 e 56 (teste que falha antes), 74 (medir antes e depois),
136 (aviso `TOOL-xxx` se o valor sair da faixa). Número livre do `TOOL-xxx`: a escolher no registro de erros.

## 13. Não verificado

- Gate da biblioteca: a mudança em `Csm.hpp` segue a regra "recurso nasce na biblioteca dona"; o lote de código
  pede o aval do coordenador antes de editar `third_party/LightPrism`. Isso é gate de código, não lacuna do plano.
- Se `check_bindings.py` aceita a sombra pontual sem registrador novo (não rodado).
- Tela de configurações da penumbra (categoria exata).
- Fonte de Fernando 2005: lida só pelo resumo.
- Todos os números de custo são metas.
