# Plano 029 — Animação de vértices (vertex animation)

Autor: Flow. Status: **APROVADO pelo Juiz na segunda rodada (processo 120, 31/12/2026)**: VS de todos os caminhos listados (seção 5, passo 5); o caminho EM é o padrão. Juiz (31/12): código liberado sem o nó; o nó "Vertex Offset" espera a Etapa B do [044](044_NOS_DE_SHADER_DOS_RECURSOS.md).
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisões 1, 2 e 6); `docs/planos/10_PLANO_ANIMACAO.md` (dono da animação, existe).

## 0. Dúvida respondida

"Animação de vértices" pode ser:
1. **VAT (Vertex Animation Texture):** a animação vira uma textura gravada antes; a GPU move os vértices
   lendo ela. Bom para muitos objetos iguais (bandeira, água, folhagem). **Este plano faz essa.**
2. **Skinning na GPU:** o esqueleto deforma a malha na placa. Bom para personagem. **Fora deste plano**:
   hoje a CPU faz isso, e o caso está em `docs/arch/DESCOBERTAS.md:91` (L-01). Plano próprio (029b), com o plano 10.

Coordenador: VAT mais vento por seno no vertex shader, como campo do material.

## 1. Resumo

Hoje a engine não move vértices na GPU. Personagem com Rig é deformado na CPU; o resto é rígido. O VAT
grava a animação numa textura, e o shader move os vértices. Para o usuário: aponta uma malha animada, e
a engine gera a textura. Objetos iguais compartilham a textura.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | Situação |
|---|---|---|
| Origem da animação | `engine/anim/include/tool/anim/rig.hpp` e `rig_serialize.hpp` (plano 10) | existe |
| Pose na CPU | `apps/editor/editor_render_helpers.cpp:92` (`skinnedMeshOf` troca a malha) | existe, só CPU |
| Bake (novo) | `engine/render/src/vat_bake.cpp` (arquivo novo) | **falta**; lê o clipe por quadro |
| Asset `.vat` | ao lado da malha (**proposto**), carregado por `engine/assets` | **falta** |
| Material | `apps/editor/material_asset.hpp:132` (ponto de leitura JSON de `normalStrength`) | chaves `vatMap`, `vatRate`, `vatLoop`, no mesmo padrão |
| Componente | `apps/editor/components.hpp:98` (`normalMapId`) | caminho interno do `.vat` |
| Bit e offset | `engine/render/include/tool/render/entity_manager.hpp:123` (`packShadowAndSss`) | **bit 9** = "tem VAT" (decisão 1); **bits 13 a 22** = deslocamento de quadro (0 a 1023), reservados a 029. Bit 23 livre |
| Buffer | `gpu_renderer_resources.cpp:579` (`inst.receiveShadow`) | `InstanceGPU` continua com 160 B |
| Shader | `assets/shaders/hlsl/pbr.hlsl:121` (`VSMain`, caminho de objeto) e `pbr.hlsl:178` (`VSMainEm`, caminho EM, o padrão: `gpuDriven = true`, `components.hpp:348`) | lê `t23` (não `t6`: ver seção 3) e soma ao `pos` antes do `world`. **Os dois** VS recebem a conta, além dos outros da seção 5, passo 5 |
| Quadro | `frameCb` (`engine/render/include/tool/render/gpu_pipeline_store.hpp:15`) | tempo do quadro para `quadro = tempo * taxa mod quadros` |

Leitor de bits de `receiveShadow`: `engine_cluster_lighting.hlsli:36` usa `> 0.5`. Com bits 9 e 13 a 22
ligados, esse teste passa sempre. **Pré-requisito**: corrigir o leitor com máscara `& 1` antes de
qualquer bit novo (mesma correção do plano 024, seção 2).

## 3. Bits e registradores reservados

- `receiveShadow` (`packShadowAndSss`): bit 9 = tem VAT; bits 13 a 22 = deslocamento de quadro.
  Os bits 8 (024), 10 (034), 11 (035), 12 (038) são de outros planos.
- **Decisão 2 não cabe para o VAT:** a decisão reserva `t6`, mas `t6` é `CsmMap3` (`engine_sun_shadow.hlsli:31`),
  usado pelo `pbr.hlsl` pelo include. O VAT usa **`t23`**, livre em `pbr.hlsl` (ver 024, seção 3, com a lista completa).
  Mesma regra no `VSMain` (o VS também vê `t23`). Devolvido ao coordenador.
- Conferir com `tools/shaders/check_bindings.py`.

## 4. Estudo de técnicas

**A. VAT (escolhida).** Uma coluna por vértice, uma linha por quadro, RGB = posição (ou deslocamento) em
16 bits normalizados com os limites guardados no `.vat`. O VS lê com `SV_VertexID` e o quadro, com
filtro linear entre quadros. Custo: 1 leitura de textura por vértice; CPU quase zero. Memória: 2.000
vértices x 60 quadros x 8 bytes (RGBA16 sem o alfa usado) = 0,9 MB. **Conta de exemplo, não medida.**
Fontes (abertas pela busca, só trechos): https://www.gamedeveloper.com/art/using-vertex-animation-texture-for-complex-visual-effects
e https://www.sidefx.com/docs/houdini/nodes/out/labs--vertex_animation_textures-4.0.html (limites: sem colisão, transição difícil).

**B. Skinning na GPU.** Outro assunto (dono: Rig). Fica para 029b.

**C. Vento por seno no VS.** Custo quase zero, sem textura. Vira campo do material (seção 6). Não é animação real.

Escolha: **A** para objetos repetidos, **C** como campo de vento no mesmo material.

## 5. Implementação passo a passo

Dono: `engine/render` (bake e VAT) e `engine/anim` (fonte do clipe, dono: plano 10).

1. **Bake.** `vat_bake.cpp`: lê o clipe por quadro (`rig.hpp`, plano 10 aprova), grava textura RGBA16 de
   largura = vértices e altura = quadros, e um `.vat` com quadros, taxa e limites de posição.
   Falha: aviso `TOOL-xxx` (número a escolher) e o objeto fica como hoje.
2. **Asset.** `.vat` ao lado da malha, carregado por `engine/assets`.
3. **Material.** `apps/editor/material_asset.hpp` ganha `vatMap`, `vatRate`, `vatLoop` no fim, com
   leitura do JSON no mesmo padrão de `normalStrength` (linha 132).
4. **Empacotamento.** `entity_manager.hpp:123`: `packShadowAndSss(..., matFlags = 1u << 9, vatFrame = quadro)`
   (assinatura do plano 024, seção 3) com bit 9 e bits 13 a 22. `gpu_renderer_resources.cpp:579` passa os valores.
5. **Shader.** `Texture2D VatTex : register(t23);` em `pbr.hlsl`. Em cada VS abaixo, se o bit 9 estiver ligado,
   `pos += VatTex.Load(int3(vid, frame, 0)).xyz`, com `uint vid : SV_VertexID` como entrada nova (o `VSIn` de
   `pbr.hlsl:75` **não** tem o índice: só `ATTRIB0..3`, conferido). VSs que desenham malha de material e objeto:
   a) `pbr.hlsl:121` `VSMain` e `pbr.hlsl:178` `VSMainEm`;
   b) `deferred_gbuf.hlsl:121` `VSMain` e `:125` `VSMainEm`;
   c) `prepass.hlsl:45` e `:68` (prepasso de profundidade e normal: se não mudar, o prepasso não bate com a malha);
   d) `shadow.hlsl:7` e `:20`, `shadow_point.hlsl:9` e `:22` (sombra: sem isso, a sombra fica com a malha parada);
   e) `occluder.hlsl:22` e `:46` (oclusão de GPU).
   `t23` está livre em todos esses arquivos (`git grep 'register(t23)'`: nenhum).
6. **Quadro anterior.** Para o desfoque de movimento (plano 027), o VS calcula `frame - 1` com a mesma
   conta: **não** precisa de textura extra, só do `frameCb`.
7. **Ordem.** Sem passe novo. O VAT entra em todos os VS do passo 5, do prepasso à sombra; um VS sem a conta deixa a malha
   fora do lugar naquele passe.
8. **Espelho GLSL.** `assets/shaders/glsl/*.430.glsl` é **gerado** (`tools/shaders/build_glsl.py`); não editar à mão.
9. **Editor.** Campos "Animação de vértices", "Taxa" e "Repetir" no Inspector do material
   (`inspector_panel_object.cpp`, ao lado do campo de normal). Texto em `pt-BR.json` e `es.json`.

## 6. Configurações

| Chave | Onde | Faixa | Padrão | Tela |
|---|---|---|---|---|
| `vatMap` (caminho) | `material_asset.hpp` | texto | vazio | Inspector do material |
| `vatRate` | idem | 1 a 120 quadros/s | 30 | Inspector do material |
| `vatLoop` | idem | 0 ou 1 | 1 | Inspector do material |
| `vatWind` (vento por seno) | idem | 0 a 1 | 0 | Inspector do material |
| `vatEnabled` | `RenderSettings` (`project.hpp`) e `console_settings.hpp` (`TS_BOOL`) | 0 ou 1 | 1 | Configurações de render |

Console: `settings.get vatEnabled` e `settings.set vatEnabled 0` (o `settings.set` e o `settings.get` são reais; a chave é nova). Sem `.vat`, custo zero.

## 7. Inspector e nós de shader

Propriedade de **material** e de **objeto** (quadro). Vai no Inspector. Nó "Vertex Offset" (Deslocamento de vértice, [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 029)
(vento) **só com estágio de vértice no runtime**: o bake não move vértice. Narrative: sem bloco de animação de vértice; comando "tocar VAT" é plano próprio.

## 8. Guia de uso

Português simples: a animação fica gravada numa imagem, e a placa de vídeo move os vértices a partir dela.
Serve para muitos objetos iguais, como bandeiras, água ou multidão. Não serve para personagem com ossos
(para isso é o Rig).

Ajuda PT:
> **Animação de vértices (VAT).** Grava uma animação numa textura, para a placa mover a malha sem a CPU.
> Use em objetos repetidos que se movem sempre do mesmo jeito. Não use em personagem com esqueleto.
> Sem o arquivo .vat, a malha fica parada.

Ajuda EN:
> **Vertex animation (VAT).** Bakes an animation into a texture so the GPU moves the mesh. Use for many
> identical objects with a fixed motion. Not for skeletal characters (use the Rig). Without a .vat file
> the mesh stays still.

Exemplo (**não compilado**): `bandeira.material.vatRate = 24;` — a sintaxe depende do plano 019.

## 9. Testes (com valores esperados)

- **Unidade `tests/test_vat.cpp`** (novo; lista de `tests/CMakeLists.txt`). **Deve falhar antes**:
  (a) bake de um cubo girando em 2 quadros reproduz as posições com erro menor que 1e-3;
  (b) quadro `7` com 4 quadros de clipe vira `3` (mod), e `-1` vira `3`;
  (c) `packShadowAndSss(true, 0, false, 1u << 9, 5u)` = 41473 (1 + 512 + 5 x 8192): bit 9 ligado e bits 13 a 22 valendo 5;
  (d) sem VAT, o valor é igual ao de hoje (`packShadowAndSss(true)` = 1).
- **Selftest** (`apps/editor/selftest_render.cpp`): 100 objetos com VAT; contador de `skinnedMeshOf` = 0.
- **Teste que abre a engine (não medido).** Roda com `ToolEditor.exe --project <teste> --console-server` e `tools/console_client.py` (mesmo caminho do plano 024). Cena de teste própria (não "Meu Jogo2", só medir): `play`,
  `view.screenshot` em dois quadros, `settings.set vatEnabled 0`, `stop`. Critério: a malha muda de forma
  entre os quadros; com `vatEnabled 0`, malha original.
- **Tempo de CPU e GPU (meta).** 500 objetos com VAT versus 500 Rigs. CPU de animação abaixo de 1 ms.
  **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** 2.000 vértices x 60 quadros: menos de 1 MB. Custo de GPU: 1 leitura por vértice.

## 11. Riscos, limites e como reverter

- "Pop" entre clipes: sem mistura entre clipes nesta versão.
- Física não vê o VAT: VAT só visual.
- Formato RGBA16 não amostrado em algum backend: fallback e aviso.
- Sem personagem com ossos: isso é o 029b.
- Reverter: `vatEnabled 0`; remover `vatMap` (o campo antigo fica no JSON).

## 12. Devoluções e dependências

- **Bits 9 e 13 a 22 de `packShadowAndSss`:** dono `engine/render` (`entity_manager.hpp`), decisão 1 do coordenador. O leitor de
  `engine_cluster_lighting.hlsli:36` é corrigido pelo plano 024 (passo 5b) antes de qualquer bit novo.
- **Devolvido ao plano 10 (`docs/planos/10_PLANO_ANIMACAO.md`):** o bake lê `rig.hpp`; o plano 10 aprova.
- **Desempenho (lei 74):** `InstanceGPU` fica com 160 B. Os bits não mudam o tamanho, mas o culling lê
  o buffer; medir antes de mexer no `entity_cull.hlsl`. **Não medido.**
- **Plano 027 (desfoque de movimento):** usa o `frame - 1`, sem textura extra.
- **Plano 028 (impostores):** objeto com VAT fica de fora do impostor.
- **Narrative e Shader Nodes:** sem mudança neste plano.

Leis: 3 (um dono: `engine/render` para o VAT, `engine/anim` para o clipe), 13 (`pbr.hlsl` com 495 linhas;
`vat_bake.cpp` novo), 47 e 56 (teste que falha antes), 74 (medir), 136 (aviso `TOOL-xxx` no bake e no fallback).

## 13. Não verificado

- `SV_VertexID` ainda não está em nenhum `VSIn` de material: é entrada nova (passo 5). Conferir no `check_bindings.py` e no espelho 430.
- Se a importação de malha (`test_import_weld.cpp`) preserva a ordem de vértices que o bake usa.
- Suporte de RGBA16 em OpenGL pelo espelho 430.
- Nome exato do quadro no `frameCb` (campo de tempo).
- Fonte de skinning na GPU (029b): não aberta.
