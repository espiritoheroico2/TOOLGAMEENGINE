# Plano 030 — Mistura de cores do terreno (terrain color blending)

Autor: Flow. Status: **APROVADO pelo Juiz na terceira rodada (processo 120, 31/12/2026)**: dono em `engine/render` (material, shader e regras), triplanar sem UV, `voxel.hpp` só entrega malha, caixa do mundo e textura de mistura (decisões 1 e 2 da segunda rodada do coordenador).
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisões 1 e 2 da primeira rodada; decisão 1 da segunda rodada; tabela corrigida da decisão 2).

## 1. Resumo

Um chão com uma só textura repetida parece carpete. O recurso deixa pintar até 4 texturas (grama, terra,
pedra, neve) no mesmo chão, com transição suave, e faz a pedra aparecer nas encostas sem esticar.

Para o usuário: escolhe até 4 texturas no terreno e pinta onde cada uma aparece. Nas encostas fortes, a
pedra entra sozinha.

## 2. O que a malha do terreno tem (conferido no código)

Duas malhas de terreno existem, e elas diferem:

| Malha | Arquivo e linha | UV | Normal | Uso |
|---|---|---|---|---|
| Terreno de cena (blocos, "Fill terrain") | `apps/editor/voxel.hpp:33-35` (`buildChunkMeshes`, limpa `uv` e `normal` e não preenche `uv`); normal por face em `voxel.hpp:53-54` | **não tem** (o `uv` é limpo e nunca escrito) | **sim, uma por face** (plana) | é o terreno que o usuário vê |
| Terreno de teste de desempenho | `apps/editor/ecs_test.cpp:106-130` (`buildTerrainTileMesh`): `uv = vx*4, vz*4` | sim | sim, suave | só o benchmark (`test terrain`, `ecs_test.cpp:847`) |

`TerrainJob` (`apps/editor/editor_jobs.hpp:57`) é **só o estado do teste de desempenho** (`terrainJob_`, em
`ecs_test.cpp:519-647`). Não gera o terreno de cena.

Rota do terreno de cena (conferida): `buildChunkMeshes` é chamado em `apps/editor/editor_state.hpp:346`; o
chunk entra no EntityManager (`BOOK.md:569`, `emChunks_`). Por isso o shader de mistura precisa de VS
próprio que passe a posição do mundo e a normal ao PS.

Conclusão: o terreno de cena **não tem UV**. A mistura usa **triplanar pela posição do mundo e pela normal
do pixel**, e o splat é amostrado pelo XZ do mundo, sem UV. Isso é a decisão 1 da segunda rodada.

Limite honesto: com normal plana por face, a regra de encosta fica em degraus. Encosta suave pede normal suave
no mesher; é outra mudança, fora deste plano e não exigida por ele.

Produtor do dado de tipo: `voxel.hpp` agrupa por `byType` (uma malha por tipo de bloco). Opção futura, sem
pintura: camada = tipo de bloco.

## 3. Dono e papel de cada arquivo

**Dono da mistura: `engine/render`.** Material, shader, regras de peso e cbuffer ficam lá. `apps/editor/voxel.hpp`
**só entrega** a malha, a caixa do mundo e a textura de mistura (splat). Nenhum código de mistura entra em `voxel.hpp`.
Mover o terreno inteiro para `engine/` é outro trabalho e não bloqueia este plano.

## 4. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha | Situação |
|---|---|---|
| Pintura da camada (splat) | editor; planos 034 e 035 (aprovados na segunda rodada) | **falta** (a ferramenta de pintura é do 034/035) |
| Splat (RGBA8, 512x512, proposto) | asset ao lado do terreno, entregue por `voxel.hpp` | **falta** |
| Camadas no componente | `apps/editor/components.hpp:380` (`struct VoxelChunk`, o componente do chunk de terreno; não há outro componente de terreno) | **falta**; por chunk, então os caminhos se repetem em cada chunk (ver seção 14) |
| Atlas de cor e de altura (4 camadas em 2x2) | gerado na carga do asset, em `engine/render` | **falta** |
| Cbuffer | `TerrainBlendCB` (novo, 32 B), registrado como os outros em `engine/render/include/tool/render/gpu_pipeline_store.hpp` (`frameCb` na linha 15, mesmo padrão) | **falta** |
| Shader | `assets/shaders/hlsl/terrain_blend.hlsl` (novo, com VS próprio) | **falta** |
| Malha | `apps/editor/voxel.hpp:33` (sem UV; normal plana) | existe |

## 5. Bits e registradores

Registradores: o `terrain_blend.hlsl` é shader próprio. Pela tabela corrigida da decisão 2, shader próprio usa os seus
registradores: `t0` (cor do atlas), `t1` (altura) e `t2` (splat). Se o shader **incluir** a luz de cluster
ou a sombra (`engine_cluster_lighting.hlsli:24-25` usa `t8` e `t9`), `t1` e `t2` colidem com as luzes
(`LightBindings.hlsli:7-8`); nesse caso as três texturas passam para `t29` (cor), `t30` (altura) e `t31` (splat), da tabela final do processo 120.
Conferido: `t0` a `t2` não aparecem em nenhum outro shader do terreno (`git grep 'register(t[012])'` mostra só os
shaders de outros passes, com bindings próprios). `check_bindings.py` confere no lote.

O RHI não tem `Texture2DArray` (`assets/shaders/hlsl/engine_sun_shadow.hlsli:4`, comentário no próprio arquivo).
Por isso as 4 camadas vão em **atlas**:

- Atlas de **cor**: 4 camadas de 1024 x 1024 em grade 2x2 = 2048 x 2048 RGBA8.
- Atlas de **altura**: 2048 x 2048, canal R8.
- **Splat** 512 x 512 RGBA8 (um canal por camada).

Efeito colateral do atlas: a leitura perto da borda de uma camada pega a camada vizinha se o mip for grande.
Mitigação: margem de 4 texels em volta de cada camada e leitura com `textureGrad` (**não verificado** no RHI).

Bits: o terreno não usa bit de `packShadowAndSss`. A mistura é por pixel, não por instância.

## 6. Estudo de técnicas

**A. Splat de 4 camadas.** Um peso por camada no RGBA do splat; o shader soma as 4. Custo: 1 leitura do splat
+ 4 de cor (+ 4 de altura se usar B). Memória: splat 1 MiB; atlas da seção 11. Fonte: Wikipedia
"Texture splatting" (https://en.wikipedia.org/wiki/Texture_splatting, aberto pela busca) e o design de
pesos do Terrain3D (https://github.com/TokisanGames/Terrain3D/blob/main/doc/docs/shader_design.md, aberto pela busca).

**B. Mistura por altura.** Usa o mapa de altura de cada camada para a camada alta cobrir as frestas. Custo:
1 leitura a mais por camada. Fonte: https://github.com/unitycoder/TerrainHeightBlend-Shader (só o resumo lido).

**C. Triplanar pela posição e normal (escolhida para a encosta).** Projeta em 3 eixos e mistura pela normal.
Não usa UV, o que serve ao terreno de cena. Custo: 3 leituras por camada usada na encosta. Fonte: tutorial
https://code.tutsplus.com/use-tri-planar-texture-mapping-for-better-terrain--gamedev-13821a (aberto pela busca)
e Weiss, Bayer e Westermann, EG 2020 (https://diglib7.eg.org/bitstream/handle/10.2312/egs20201016/053-056.pdf, só o resumo).

Escolha: **A + C** (splat pelo XZ do mundo; triplanar na encosta). **B** é opção por camada, desligada por padrão.

## 7. Implementação passo a passo

Dono: `engine/render` (seção 3).

1. **Dados.** `engine/render/include/tool/render/terrain_blend.hpp` (arquivo novo): `struct TerrainLayers
   { std::array<std::string, 4> albedo, height; std::string splat; f32 slopeStart = 0.6f, slopeEnd = 0.9f; f32 uvScale = 1.f; }`.
   Os caminhos vão ao `VoxelChunk` (`components.hpp:380`), **no fim**, com versão.
2. **Atlas.** `terrain_atlas.cpp` (arquivo novo, em `engine/render`): monta os atlas 2x2 da seção 5. Camada sem textura usa cor
   sólida (1 texel), e o aviso `TOOL-xxx` (número a escolher) diz qual camada faltou.
3. **Splat.** RGBA8 512 x 512, pintado pelo editor (planos 034 e 035). Carregado como asset e entregue por `voxel.hpp`.
4. **VS.** `terrain_blend.hlsl` tem VS próprio: passa a posição do mundo e a normal ao PS. Sem UV.
5. **Shader.** `terrain_blend.hlsl`, PS: peso do splat por XZ do mundo (`worldPos.xz * uvScale`), cor do
   atlas pelo mesmo XZ (com margem da seção 5), altura se `B` ligado, e triplanar pela posição e pela normal do pixel
   na encosta (normal Y menor que `slopeEnd`, com transição até `slopeStart`). Fórmula: `tri = 1 - smoothstep(slopeStart, slopeEnd, N.y)`:
   com `N.y <= 0,6` usa só triplanar; com `N.y >= 0,9` usa só a projeção por XZ (encosta = normal Y baixa).
6. **Cbuffer.** `TerrainBlendCB`: `slopeStart`, `slopeEnd`, `uvScale` e quatro escalas de camada. 32 B
   (registrado em `gpu_pipeline_store.hpp`, como os outros cbuffers). Não mexe no `InstanceGPU`.
7. **Ordem.** Mesmo passe opaco do terreno. Sem passe novo.
8. **Espelho OpenGL.** `*.430.glsl` é gerado por `tools/shaders/build_glsl.py`; não editar à mão.
9. **CPU.** O renderizador por software desenha a textura única; aviso `TOOL-xxx` se houver splat.
10. **Fallback.** Sem splat, a textura única de hoje.

## 8. Configurações

| Chave (JSON) | Onde | Faixa | Padrão | Tela e console |
|---|---|---|---|---|
| `terrain.layers[0..3].albedo` | `VoxelChunk` | caminho | vazio | Inspector do terreno |
| `terrain.layers[0..3].height` | idem | caminho | vazio | Inspector do terreno |
| `terrain.splatSize` | idem | 128, 256, 512 ou 1024 | 512 | Inspector |
| `terrain.slopeStart` / `slopeEnd` | idem | 0 a 1 (`start < end`) | 0,6 / 0,9 | Inspector |
| `terrainBlend` | `RenderSettings` (`project.hpp`) e `console_settings.hpp` (`TS_BOOL`) | 0 ou 1 | 1 | `settings.set terrainBlend 0` (chave nova, a criar na tabela; o `settings.set` em si é real) |

Sem splat = custo zero: 1 camada é o shader de hoje.

## 9. Inspector e nós de shader

Propriedade do terreno. Vai no Inspector do terreno. Nó "Terrain Blend" do Shader Graph: **não** neste
plano (muda o gerador). Narrative: sem bloco.

## 10. Guia de uso

Português simples: para o chão ter mais de um material, escolha até 4 texturas (camadas) e pinte onde
cada uma aparece. Nas encostas, a pedra aparece sozinha, para a imagem não esticar.

Ajuda PT:
> **Camadas do terreno.** Até quatro texturas no mesmo chão, misturadas pelo mapa de pintura. Encostas
> fortes usam a textura sem esticar. Sem camadas, o chão usa a textura única.

Ajuda EN:
> **Terrain layers.** Up to four textures on one ground, blended by the paint map. Steep slopes use the
> texture without stretching. Without layers, the ground uses its single texture.

Exemplo (**não compilado**): `chao.terrain.layers[1].albedo = "Texturas/terra.png";` — sintaxe depende do plano 019.

## 11. Testes (com valores esperados)

- **Unidade `tests/test_terrain_blend.cpp`** (novo; lista de `tests/CMakeLists.txt`). **Deve falhar antes**:
  (a) os pesos do splat somam 1 em cada pixel (tolerância 1/255);
  (b) com uma camada, o resultado é igual à textura única (diferença 0);
  (c) `N.y = 0,5` (abaixo de `slopeStart` 0,6): peso de triplanar = 1; `N.y = 0,95` (acima de `slopeEnd` 0,9): peso = 0;
  (d) atlas 2x2 de 1024: a camada 3 começa em (1024, 1024) e a margem de 4 texels fica dentro dela;
  (e) `slopeStart >= slopeEnd` é recusado com aviso `TOOL-xxx`.
- **Selftest** (`apps/editor/selftest_render.cpp`): splat 100% na camada 2 devolve a cor da camada 2.
- **Teste que abre a engine (não medido).** Roda com `ToolEditor.exe --project <teste> --console-server` e `tools/console_client.py` (mesmo caminho do plano 024). Cena de teste própria (não "Meu Jogo2", só medir): `play`,
  `view.screenshot` com 1 e 4 camadas (dois terrenos gravados no projeto de teste, um com cada quantidade; a cena não muda durante o teste), câmera em encosta e em plano. Critério: com 1 camada, imagem igual à
  de hoje (diferença zero); com 4, cada camada pintada aparece com cor média próxima da camada (tolerância 15/255).
- **Tempo de GPU (meta, não medido).** Terreno 512 m, 60 quadros, 1280x720: custo extra abaixo de 0,6 ms com 4 camadas.

## 12. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Atlas de cor 2048 x 2048 RGBA8 = 16 MiB (21 MiB com mip). Atlas de altura 2048 x 2048 R8 =
4 MiB (5 MiB com mip). Splat 512 x 512 RGBA8 = 1 MiB. Total: cerca de 26 a 30 MiB por terreno. Cabe.

## 13. Riscos, limites e como reverter

- Costura entre camadas com cor muito diferente: altura (B) e margem do atlas.
- Encosta em degraus: a normal da malha de cena é plana por face (seção 2).
- Mip cruzando a borda do atlas: margem de 4 texels e `textureGrad` (não verificado).
- Limite: 4 camadas por pixel.
- Reverter: remover as camadas (volta à textura única); `terrainBlend 0`.

## 14. Devoluções e dependências

- **Plano 034 e 035 (pintura):** aprovados na segunda rodada. A pintura do splat usa a ferramenta deles.
- **Plano 038 (mistura de materiais):** outro assunto; não compartilha registradores nem bits com este plano.
- **Plano 024 (rugosidade):** cada camada pode ter rugosidade própria no futuro; não neste plano.
- **Narrative e Shader Nodes:** sem mudança. Terreno é objeto, sem nó ([044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 030).
- **Campo `VoxelChunk`:** os 4 caminhos ficam em cada chunk. Se o terreno tiver muitos chunks, a repetição
  pesa no JSON e na memória; a medir antes de qualquer mudança para dado por região.

Leis: 3 (um dono: `engine/render`; `voxel.hpp` só entrega dado), 13 (`voxel.hpp` com 262 linhas, não cresce; código novo em
`terrain_blend.hpp` e `terrain_atlas.cpp`), 47 e 56 (teste que falha antes), 74 (medir), 136 (aviso `TOOL-xxx`).

## 15. Não verificado

- `textureGrad` no RHI e no espelho GLSL.
- Suporte de R8 para o atlas de altura em OpenGL.
- Limite de texturas por fragmento em GLES com o shader de mistura.
- Custo de memória e de JSON com `VoxelChunk` repetido em centenas de chunks.
- Todos os números de custo são metas.
