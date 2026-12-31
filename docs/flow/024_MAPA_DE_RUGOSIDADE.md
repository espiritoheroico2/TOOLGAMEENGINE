# Plano 024 — Mapa de rugosidade (roughness map)

Autor: Flow. Status: **REPROVADO pelo Juiz (processo 120, 31/12/2026)**: o registrador t1 não está livre (`assets/shaders/lightprism/Common/LightBindings.hlsli:7`, `PointLightsBuffer`, incluído por `pbr.hlsl` via `engine_cluster_lighting.hlsli:10`). Escolher registrador livre conferido por `check_bindings.py`. A Etapa A (textura de rugosidade do grafo) está em [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), seção "Etapas A e B", e vem depois deste plano corrigido.
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (sentença e decisões 1 e 2), `docs/140_LEIS_DE_ENGENHARIA.md`.

## 1. Resumo

Hoje o material tem um número só para rugosidade. Um modelo glTF com mapa de rugosidade perde o
detalhe: a superfície fica toda lisa ou toda áspera. O recurso faz o shader ler um mapa por pixel e
multiplicar o número pelo canal escolhido. Sem mapa, nada muda.

Para o usuário: ele põe uma textura no campo "Mapa de rugosidade" do componente de malha, e o brilho
segue os riscos e o desgaste que o artista desenhou.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | O que acontece |
|---|---|---|
| Inspector | `apps/editor/inspector_panel_object.cpp:106` (slider "Normal strength" do mapa de normais; o campo novo entra ao lado) | o usuário escolhe o caminho e o canal |
| Componente | `apps/editor/components.hpp:98` (`normalMapId`, padrão de caminho interno) | campo novo `roughnessMapId` e `roughnessChannel` (1 = G) no mesmo padrão |
| Cena JSON | `apps/editor/material_asset.hpp:132` (`normalStrength` lido do JSON) | chaves `roughnessMap` e `roughnessChannel`; ausentes = padrão antigo |
| Sincronia com a engine | `apps/editor/editor_render_helpers.cpp:305`, `editor_render_scene.cpp:70`, `em_sync.cpp:436` | copiam o campo para `Material`/`ProxyParams` |
| Modelo da engine | `engine/render/include/tool/render/soft_renderer_material.hpp:20-28` (`struct Material`) | campos `roughnessMap` (ponteiro) e `roughnessChannel`, no fim do bloco avançado |
| Carga glTF | `engine/assets/include/tool/assets/gltf.hpp:269` e `model.hpp:78` (`metallicRoughnessTex`) | o caminho já é lido; só falta ligar ao material na importação |
| Empacotamento | `engine/render/include/tool/render/entity_manager.hpp:123` (`packShadowAndSss`) | **portador do flag** (decisão 1 do coordenador) |
| Buffer | `engine/render/src/gpu_renderer_resources.cpp:579` (`inst.receiveShadow = packShadowAndSss(...)`) | grava o flag no `InstanceGPU` (160 B, sem mudar o tamanho) |
| Shader forward | `assets/shaders/hlsl/pbr.hlsl:342-343` (`s.roughness`) | amostra o mapa aqui |
| Shader diferido (VS) | `assets/shaders/hlsl/deferred_gbuf.hlsl:112` (`o.material`) | **só repassa** o número; não amostra (não há UV de pixel no VS) |
| Shader diferido (PS) | `assets/shaders/hlsl/deferred_gbuf.hlsl:181-186` (`packedSR`, `rough`, `o.rt1`) | **aqui** amostra o mapa, com `i.uv` |
| Luz diferida | `assets/shaders/hlsl/deferred_light.hlsl:114` | lê `rt1.z` já convertido; não muda |

Leitores do bit `receiveShadow` (conferidos): `deferred_gbuf.hlsl:181` usa `& 1u` (seguro);
`assets/shaders/hlsl/engine_cluster_lighting.hlsli:36` usa `receiveShadow > 0.5` (**não é seguro**:
qualquer bit acima do 0 faz o teste passar). Esse leitor já erra quando `sssIdx > 0`. Correção
obrigatória junto com este plano: trocar por `(uint(receiveShadow + 0.5) & 1u) != 0u`. Isso mexe na
iluminação de cluster, então **devolvido ao planejador** (ver seção 12).

## 3. Bits e registradores reservados

- **Bit 8 de `receiveShadow`** (`packShadowAndSss`): "tem mapa de rugosidade". Bits 0 (sombra), 1 a 6
  (perfil SSS) e 7 (recorte) já são usados. Bits 9 a 23 ficam para 029, 034, 035, 038 (decisão 1: bit 9
  animação, 10 pintura, 11 cor de vértice, 12 camadas).
  Constante nova: `kShadowRoughMapBit = 1u << 8` em `entity_manager.hpp`.
  **Assinatura única** para 024, 029, 034, 035 e 038 (evita cinco assinaturas): `packShadowAndSss(bool receiveShadow,
  u8 sssProfileIdx = 0u, bool clampToRect = false, u32 matFlags = 0u, u32 vatFrame = 0u)`. `matFlags` usa só os bits
  8 (024), 9 (029), 10 (034), 11 (035) e 12 (038); `vatFrame` usa os bits 13 a 22 (029). Chamadas antigas continuam compilando.
- **Registrador t1** (`Texture2D RoughnessMap`) em `pbr.hlsl` e em `deferred_gbuf.hlsl`. t1 está livre
  nos dois arquivos. Conferido pelo fecho de `#include` de `pbr.hlsl` (inclui `engine_cluster_lighting.hlsli`,
  `engine_sun_shadow.hlsli`, `engine_point_shadow.hlsli`, `lightprism/Common/Ibl.hlsli`, `engine_ao.hlsli`):
  `pbr.hlsl` usa t0, t3 a t6 (CSM), t8 e t9 (cluster), t10 a t13 (sombra de ponto), t14, t15, t16 (IBL),
  t17, t18, t19, t20 (`engine_sun_shadow.hlsli:100`), t21, t22. Livre: t1, t2, t7, t23 e acima.
  `deferred_gbuf.hlsl` usa t0, t17, t18, t19. Ou seja, **t1 está livre nos dois**. A amostragem usa `TexBilinear` (`deferred_gbuf.hlsl:33`) ou o sampler de
  `TOOL_COMBINED_SAMPLERS` (`pbr.hlsl:56`), como o `NormalMap`.
- Quem confere: `python tools/shaders/check_bindings.py` (existe; conferido).

## 4. Técnica escolhida e por quê

Amostrar o canal G (ou o canal escolhido) do mapa metallic-roughness no pixel shader, e multiplicar pelo
número `roughness`. É o que o glTF pede (rugosidade no G, metálico no B), e custa uma leitura por pixel
**só** nos materiais que têm mapa. Sem mapa: zero custo, caminho antigo.

Descartadas: converter o mapa em número na importação (perde o detalhe, que é o motivo do recurso); filtro
de variância (Toksvig) como técnica principal (fica como complemento, passo 8, já existe em
`pbr.hlsl:342` como `geomRoughVar`).

Fonte: convenção glTF; Blender docs (https://docs.blender.org/manual/en/4.4/addons/import_export/scene_gltf2.html)
confirma G e B. **Não verificado:** a especificação Khronos não foi aberta.

## 5. Implementação passo a passo

Recurso nasce em `engine/render` (dono). O editor só liga e desliga.

1. **Modelo.** `soft_renderer_material.hpp`: `const Texture* roughnessMap = nullptr; int roughnessChannel = 1;`.
2. **Função pura (testável em CPU).** Arquivo novo `engine/render/include/tool/render/roughness_map.hpp`:
   `inline float roughnessFromTexel(const float texel[4], int channel)`, com canal fora de 0..3 virando 1 (G)
   e aviso `TOOL-xxx` (número livre a escolher no registro de erros; lei 136). O shader tem a mesma regra.
3. **Ligação.** `em_sync.cpp:436` e `editor_render_scene.cpp:70` copiam `roughnessMapId` e canal, no mesmo
   padrão do mapa de normais. Sem caminho válido: não liga o bit e escreve `TOOL-xxx` com o caminho.
4. **Empacotamento.** `entity_manager.hpp:123`: `packShadowAndSss(..., roughMap)`. `gpu_renderer_resources.cpp:579`
   passa `d.mat.roughnessMap != nullptr`.
5. **Forward.** `pbr.hlsl`, depois de `s.roughness` (linha 342): se o bit 8 estiver ligado,
   `rough *= RoughnessMap.Sample(...).g` (canal lido em constante do cbuffer, não por branch por pixel).
6. **Diferido.** `deferred_gbuf.hlsl` PS (linhas 181-186): mesma conta antes de `o.rt1`. O canal `z` do
   `rt1` continua sendo rugosidade (RGBA16F, `deferred_gbuf.hlsl:56-60`); 036 (decalque) usa a normal em `rt1.xy`.
7. **Espelho OpenGL.** `assets/shaders/glsl/pbr.ps.430.glsl` e `deferred_gbuf` são **gerados**
   (`tools/shaders/build_glsl.py`, cabeçalho do script). Não editar à mão. Requer `glslangValidator` e
   `spirv-cross` no PATH; **não verificado** se estão instalados nesta máquina.
8. **Filtro de variância (opcional).** Já existe a conta; só ajustar se o teste de cintilação pedir.
9. **Editor.** Campo "Mapa de rugosidade" e dropdown "Canal" no Inspector (`inspector_panel_object.cpp`,
   perto da linha 106 e da 155). Texto novo em `assets/lang/pt-BR.json` e `es.json`.
5b. **Leitor de cluster.** `engine_cluster_lighting.hlsli:36`: máscara do bit 0 (seção 12). Entra no mesmo lote que o passo 5.
10. **Configuração global.** `roughnessMapEnabled` (booleano) em `RenderSettings` (`project.hpp`),
    registrado na tabela `console_settings.hpp` com `TS_BOOL("roughnessMapEnabled", ...)` (macro em
    `console_settings.hpp:50`). Padrão: ligado. Desligado = o shader ignora o bit.

Nó de shader: **nenhum** neste plano (seção 7).

## 6. Configurações (chaves reais do JSON)

| Chave | Onde fica | Faixa | Padrão | Tela |
|---|---|---|---|---|
| `roughnessMap` (caminho) | JSON do componente de malha / `material_asset.hpp` | texto | vazio | Inspector, campo "Mapa de rugosidade" |
| `roughnessChannel` | idem | 0 a 3 (R, G, B, A) | 1 (G) | Inspector, dropdown "Canal" |
| `roughnessMapEnabled` | `RenderSettings` (`project.hpp`) | 0 ou 1 | 1 | Configurações > Renderização (categoria exata a conferir em `console_features.hpp`) |

Console: `settings.get roughnessMapEnabled` e `settings.set roughnessMapEnabled 0|1` (o `settings.set`/`settings.get` são reais; a chave é nova; ver
`apps/editor/console_host_cmds.cpp:104` e `:293`).

## 7. Inspector e nós de shader

Recurso de material: vai no Inspector. **Não** cria nó de shader. Se o usuário quiser "Roughness Map"
como nó, é o nó **Roughness Map** (Mapa de rugosidade) em [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), bloqueado até o bake aceitar rugosidade por pixel (044, item 024).

## 8. Guia de uso

Português simples: para o brilho variar, escolha uma textura de rugosidade. Claro = áspero, escuro =
liso. No glTF ela vem junto com o metálico, no canal verde.

Ajuda, PT:
> **Mapa de rugosidade.** Uma imagem que diz, pixel a pixel, o quanto a superfície é lisa ou áspera.
> Branco é áspero, preto é liso. Use o canal verde do arquivo glTF. Sem imagem, vale o número "Roughness".

Ajuda, EN:
> **Roughness map.** An image that says, pixel by pixel, how smooth or rough the surface is. White is
> rough, black is smooth. Use the green channel of a glTF file. Without an image, the "Roughness" number is used.

Exemplo: **não compilado**. A sintaxe de script para material ainda não existe no `tool::`; o exemplo fica
fora até o plano de sintaxe dos materiais.

## 9. Testes (com valores esperados)

- **Unidade `tests/test_roughness_map.cpp`** (novo; entra na lista de `tests/CMakeLists.txt`, linha do
  `add_executable`). Deve **falhar antes** (o arquivo não existe):
  (a) texel `{0.9, 0.25, 1.0, 1.0}`, canal 1 -> `roughnessFromTexel` = 0.25;
  (b) mesmo texel, canal 0 -> 0.9; canal 7 -> 0.25 (fallback G) e um aviso `TOOL-xxx`;
  (c) `packShadowAndSss(true, 0, false, 1u << 8)` = 257 (bit 8 ligado); `packShadowAndSss(true)` = 1 (bit 8 desligado).
- **Shader parity.** `python tools/bot/mge_bot.py shader-parity` (existe em `tools/bot/bot_audit.py:187`);
  `python tools/shaders/build_glsl.py --check` com o espelho regenerado.
- **Selftest do editor.** Caso em `apps/editor/selftest_render.cpp`: componente com mapa -> `Material.roughnessMap != nullptr`;
  sem mapa -> bit 8 zero.
- **(d) Leitor de cluster (teste que abre a engine, não medido).** Dois objetos iguais em sombra do sol, um com
  `receiveShadow` desligado e mapa de rugosidade, outro sem mapa: depois da correção do passo 5b, o primeiro não lê
  sombra (diferença de luminância zero entre o caso com mapa e o mesmo objeto sem o bit 8 ligado). Antes da correção, falha.
- **Teste que abre a engine (não medido).** Cena de teste própria (fora de "Meu Jogo2", que é só medido e nunca salvo):
  `ToolEditor.exe --console-server`, depois `tools/console_client.py` com `play`, `view.screenshot`
  (argumentos em `console_diag_cmds.cpp:74`), `settings.set roughnessMapEnabled 0`, `stop`.
  Critério: com o mapa ligado, a região do material muda mais de 2% de luminância média (0 a 255);
  com `roughnessMapEnabled 0`, a imagem é igual à de antes (diferença zero).
- **Tempo de GPU (meta).** 60 quadros após 15 de aquecimento; custo incremental abaixo de 0,10 ms na RX 6500 XT.
  **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Uma textura 1024x1024 RGBA8 com mip: cerca de 5 MiB por mapa. Custo de leitura:
baixo, a confirmar.

## 11. Riscos, limites e como reverter

- Canal errado (rugosidade no azul): dropdown de canal.
- Espelho GLSL divergir: `build_glsl.py --check`.
- Leitor de `receiveShadow` sem máscara (`engine_cluster_lighting.hlsli:36`): corrigir antes de ligar o bit.
- Sem mip de rugosidade: cintilação longe da câmera.
- Reverter: `roughnessMapEnabled 0`, ou apagar o campo `roughnessMap` (o JSON antigo é ignorado).

## 12. Dependências e devoluções

- **Obrigatório neste plano (decisão 1 do coordenador: todo leitor de `receiveShadow` mascara os bits que conhece):**
  `engine_cluster_lighting.hlsli:36` troca `receiveShadow > 0.5` por `(uint(receiveShadow + 0.5) & 1u) != 0u`.
  Sem isso, o bit 8 faria a sombra do sol ser lida mesmo com o bit 0 desligado. A mudança afeta só objetos com
  bit 8 ou `sssIdx > 0` (quem tinha `sssIdx > 0` e bit 0 desligado passa a não ler sombra, que é o correto).
  Passo 5b, com teste da seção 9 (item d).
- **Plano 038 (camadas):** cada camada usa o mapa deste plano; 024 vem antes.
- **Plano 033 (céu HDRI):** só o padrão de caminho de textura.
- **Plano 14 de `docs/planos`:** entra depois da fila de estabilidade.

Leis: 13 (tamanho; `pbr.hlsl` tem 495 linhas, `gpu_renderer.hpp` 1165, perto do limite: o código novo
do passe não entra nele), 47 e 56 (teste que falha antes), 74 (medir antes e depois), 136 (aviso, nunca engolir falha).

## 13. Não verificado

- Se `check_bindings.py` aceita t1 nos dois shaders sem mais nada (não rodado).
- Se `glslangValidator` e `spirv-cross` estão instalados.
- Ponto exato de inserção no Inspector (`inspector_panel_object.cpp`, não aberto em detalhe).
- Categoria exata de `roughnessMapEnabled` na tela de configurações.
- Todos os números de ms e MiB são metas.
