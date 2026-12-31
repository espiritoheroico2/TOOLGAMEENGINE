# Plano 028 — Impostores octaédricos (octahedral billboards)

Autor: Flow. Status: **APROVADO pelo Juiz na segunda rodada (processo 120, 31/12/2026)**: dono e referência corrigidos; `params[3]` e o tamanho de `EmCullCB` conferidos (seção 2 e passo 5).
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (sentença e decisão 6: o dono do Entity Manager é `entity_manager.hpp`).

## 1. Resumo

Objeto longe da câmera ocupa poucos pixels, mas custa o mesmo para desenhar. Um impostor é uma imagem
pré-desenhada do objeto, vista de 64 ângulos numa grade octaédrica. Longe, a GPU desenha um quad com a
imagem no lugar da malha. Perto, volta a malha.

Para o usuário: ele marca "Impostor a distância" no objeto e gera a imagem uma vez. Zero desliga.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | Situação |
|---|---|---|
| Marca no objeto | `apps/editor/components.hpp:344-345` (comentário que cita o script do Entity Manager) | só comentário; **falta** o campo |
| Ajustes do Entity Manager | `apps/editor/components.hpp:346-352` (`gpuDriven`, `minPixels = 0.5`, `lodPixels1 = 24`, `lodPixels2 = 8`) | campos existem; o comentário de `:346` cita `docs/planos/40`, que **não existe** (decisão 6) |
| Sincronia | `apps/editor/em_sync.cpp:412` | define o estado da troca |
| Modelo da engine (dono) | `engine/render/include/tool/render/gpu_scene.hpp:35-37` (`minPixels`, `lodPixels1`, `lodPixels2`) | **dono da troca** |
| Buffer de cull | `gpu_scene.hpp:28` (`EmCullCB { ... f32 params[4]; ... }`, `static_assert` de 1184 B na linha 31) e `:166` | **conferido:** `params[0..3]` estão todos em uso (`cb.params[3] = s.lodPixels2`). O LOD 3 pede campo novo no fim de `EmCullCB` e o novo tamanho no `static_assert` |
| Shader de cull | `assets/shaders/hlsl/entity_cull.hlsl` (compute, `numthreads`) | escolhe o LOD em GPU (Vulkan e D3D12) |

Conferido: **não existe** `SV_Depth` em nenhum shader de `assets/shaders/hlsl` (`git grep`). É um caminho novo.
Conferido: a palavra `impostor` não aparece em `engine/` nem em `apps/editor/` fora do comentário de
`components.hpp:345`.

Limite: o LOD 2 é malha mais simples. Impostor não troca de geometria; entra **depois** do LOD 2 (LOD 3).

## 3. Bits e registradores

- **Bit novo em `packShadowAndSss`: nenhum.** A marca é decisão de LOD na CPU (`em_sync.cpp:412`); o shader
  do impostor não precisa dela. Fica no componente do Entity Manager.
- **Impostor com seu próprio shader** (`impostor.hlsl`, arquivo novo, pipeline separado): não divide
  registradores com `pbr.hlsl`. Dentro dele: t0 atlas de cor, t1 atlas de normal e profundidade (ver regra
  do `check_bindings.py`).

## 4. Estudo de técnicas

**A. Impostor octaédrico pré-renderizado (escolhida).** 8 x 8 = 64 ângulos numa grade octaédrica; cada
célula guarda cor (`atlas 0`) e normal + profundidade (`atlas 1`). Em jogo: um quad que olha para a câmera
e lê a célula pelo ângulo. Custo: 1 quad e 1 a 4 leituras por pixel. Memória: dois atlas de 1024 x 1024
RGBA8 = 4 MiB cada, 8 MiB por tipo de objeto (conta exata: 1024 x 1024 x 4 bytes). Bake: 64 renderizações por
tipo, uma vez.
Fonte: apresentação de terceiro (https://smailikhappy.github.io/posts/Octahedral_imposters/). **Não é a fonte
original, e o próprio texto diz que os detalhes ainda estavam em preparação.** A referência formal do
mapeamento octaédrico (Cigolle et al., "A Survey of Efficient Representations for Independent Unit Vectors",
JCGT 2014; citação de memória, **não conferida**) **não foi aberta**.

**B. Billboard simples.** Um quad com uma vista. Barato, mas gira errado quando a câmera circula. Só para
árvore simétrica (é o mesmo pipeline com grade 1).

**C. Billboard volumétrico (fatias).** Decaudin e Neyret, CGF 2009
(https://diglib.eg.org/handle/10.2312/CGF.v28i8pp2079-2089, sem texto completo lido). Overdraw alto com muitos
objetos. Descartada para objetos sólidos.

Escolha: **A**. Fallback: **B** com grade 1.

## 5. Implementação passo a passo

Dono: `engine/render` (`gpu_scene.hpp` e `entity_manager.hpp`). Biblioteca de impostor: arquivos novos
`engine/render/include/tool/render/impostor.hpp` e `engine/render/src/impostor_bake.cpp`.

1. **Dados.** `struct ImpostorAtlas { u32 grid = 8; u32 cell = 128; }` em `impostor.hpp`. O asset `.impostor`
   fica ao lado da malha (**proposto**; o formato de asset ainda não existe).
2. **Função pura de mapeamento.** `impostor.hpp`: `dirToCell(dir, grid)` e `cellToDir(cell, grid)`. É a
   parte testável em CPU.
3. **Bake.** `impostor_bake.cpp`: para cada uma das 64 células, câmera ortográfica olhando o centro do objeto
   e um render para a célula do atlas (cor e normal+profundidade). **Não verificado** se o RHI tem render
   target de uso único já pronto para isso; o caminho de sombra (`ensurePointTargets`,
   `gpu_renderer_passes_aux.cpp:388`) é o molde. Falha: aviso `TOOL-xxx` (número livre a escolher) e
   objeto fica no LOD 2.
4. **Shader.** `assets/shaders/hlsl/impostor.hlsl`: VS gera o quad na direção da câmera; PS lê a célula
   (octaédrica), e usa a profundidade para recortar contra a geometria da frente. **Usa `SV_Depth`**, que
   não existe em nenhum shader do projeto hoje: precisa de teste de RHI antes (ver seção 9).
   Espelho GLSL: `assets/shaders/glsl/*.430.glsl` é **gerado** (`tools/shaders/build_glsl.py`); se o GLSL 430
   não aceitar `SV_Depth` pelo `spirv-cross`, o plano volta para o passo 4 com o recorte feito no PS por
   `discard` (**não verificado**).
5. **Troca de LOD (dono: `gpu_scene.hpp`).** `lodPixels3` novo **no fim** de `EmCullCB` (`f32 lodPixels3[4]`, com `cb.params` ou campo próprio), o `static_assert` de 1184 B da linha 31 vai para o novo tamanho e o cbuffer de `entity_cull.hlsl` muda no mesmo lote; e em
   `gpu_scene.hpp:35-37` no fim de `struct` com comentário. Raio projetado menor que `lodPixels3`: LOD 3
   (impostor). Histerese de 10%.
6. **Ordem.** Desenha junto do opaco, no passe de objetos do Entity Manager. Sem passe novo.
7. **Fallback.** Sem atlas, ou sem `SV_Depth`, o objeto fica no LOD 2 (comportamento de hoje).
8. **Editor.** Campo "Impostor a distância" no componente de malha (`components.hpp`, campo no fim) e
   "Gerar impostor" no Inspector. Texto em `assets/lang/pt-BR.json` e `es.json`.

## 6. Configurações (chaves reais onde existem)

| Chave | Onde | Faixa | Padrão | Tela |
|---|---|---|---|---|
| `lodPixels3` (Entity Manager) | `components.hpp:349-352` (`struct EntityManagerTag`, campo novo no fim) e `gpu_scene.hpp:35-37` | 0 a 200 (0 = sem LOD 3) | 0 | Inspector do Entity Manager |
| `impostor.enabled` (objeto) | componente de malha, fim | 0 ou 1 | 0 | Inspector do objeto |
| `impostor.grid` (objeto) | idem | 4, 8 ou 16 | 8 | Inspector do objeto |
| `impostorHysteresis` (render) | `RenderSettings` (`project.hpp`) e `console_settings.hpp` | 0 a 0,3 | 0,1 | Configurações de render |

Console: `settings.get impostorHysteresis` e `settings.set impostorHysteresis 0.1` (o `settings.set` e o `settings.get` são reais; a chave é nova). Não há
comando para gerar o atlas: **a criar** (ex.: `obj.impostor.bake`, em `apps/editor/console_render_cmds.cpp`, arquivo novo dos comandos de render). Enquanto não
existir, o teste de bake usa o selftest.

Desligado = custo zero: `lodPixels3 = 0`, sem atlas, sem LOD 3.

## 7. Inspector e nós de shader

Marca no objeto e distância no Entity Manager. Sem nó: é dado do objeto (ver [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 028). Comando de Narrative
"gerar impostor": plano próprio.

## 8. Guia de uso

Português simples: impostor é uma "foto" do objeto que a engine usa quando ele está longe. Marque o
objeto, escolha "Gerar impostor" uma vez, e a foto fica salva.

Ajuda PT:
> **Impostor.** Troca o objeto por uma imagem quando ele está longe, para a cena rodar mais rápido.
> Escolha "Gerar impostor" uma vez; a imagem fica salva. Perto da câmera, volta a malha.

Ajuda EN:
> **Impostor.** Replaces the object with an image when it is far away, to keep the scene fast. Choose
> "Generate impostor" once; the image is saved. Up close, the real mesh is used again.

Exemplo (**não compilado**): `entityManager.impostorPixels = 60;` — a chave real é `lodPixels3` (seção 6);
o exemplo muda quando o plano de sintaxe (019) fechar o nome.

## 9. Testes (com valores esperados)

- **Unidade `tests/test_impostor.cpp`** (novo; entra na lista de `tests/CMakeLists.txt`). **Deve falhar antes**:
  (a) para `grid = 8`, `cellToDir(dirToCell(d))` volta a célula para as 64 células (ida e volta exata);
  (b) `dirToCell((0,1,0), 8)` e `dirToCell((0,-1,0), 8)` caem em células diferentes;
  (c) histerese: com 10%, uma troca não se repete no mesmo quadro (valor de entrada 24,0 px e 24,5 px, limiar 24).
- **Teste de RHI de `SV_Depth`** antes de qualquer shader: quad com profundidade escrita por PS; a imagem
  tem o recorte esperado. Se falhar em OpenGL, o caminho B do passo 4 entra.
- **Bake.** Atlas de um cubo com grade 8: 64 células preenchidas, nenhuma com cor preta (alfa 0 conta como vazia).
- **Teste que abre a engine (não medido).** `ToolEditor.exe --console-server`, `tools/console_client.py`:
  `play`, câmera a 5 m e 80 m (`camera.move`), `view.screenshot`, impostor ligado e desligado com `prop.set <alvo> impostor.enabled 1` e `0`
  (o `prop.set` existe, `console_prop_cmds.cpp:241`; o campo nasce com este plano).
  Critério: a 80 m, diferença média de cor entre malha e impostor abaixo de 8% (0 a 255) na área do objeto;
  a 5 m, nenhuma troca para LOD 3.
- **Tempo de GPU (meta).** Cena com 500 objetos, 60 quadros, 15 de aquecimento: queda de 30% ou mais no desenho.
  **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** 8 MiB por tipo de objeto (dois atlas de 1024 x 1024 RGBA8). 20 tipos: 160 MiB. Cabe nos
8 GB; é o maior custo de memória do recurso.

## 11. Riscos, limites e como reverter

- Transição visível: histerese de 10% e distância suave.
- Atlas velho depois de editar a malha: aviso e rebake manual (não automático).
- VRAM: grade 4 para objetos pequenos.
- Objeto animado (esqueleto ou vértice): fica no LOD 2.
- Reverter: `lodPixels3 = 0`. O LOD 3 não é criado.

## 12. Devoluções e dependências

- **Dono: `engine/render` (`gpu_scene.hpp`, `entity_manager.hpp`).** Substitui a referência ao "plano 40".
  O planejador deve aprovar: campo no fim de `EmCullCB` (ABI com `entity_cull.hlsl`); `lodPixels3` no
  `struct`; `em_sync.cpp:412` (estado).
- **Medir antes de codar (lei 74):** o tempo de `em_sync` com 500 objetos. **Não medido.** Mudança no caminho
  quente do Entity Manager: avisar o planejador.
- **Plano 029 (animação de vértices):** objeto animado fica fora.
- **Plano 036 (decalques):** decalque em impostor não é suportado nesta versão.
- **Narrative e Shader Nodes:** sem mudança; comando de Narrative é plano próprio.

Leis: 13 (`components.hpp` com 1 campo; verificar tamanho), 47 e 56 (teste que falha antes), 74 (medir),
136 (aviso `TOOL-xxx` no bake que falha), uma só dona para a troca de LOD (`engine/render`).

## 13. Não verificado

- Render target de uso único no RHI (molde: `ensurePointTargets`, não aberto em detalhe).
- `SV_Depth` no espelho GLSL 430 (`spirv-cross`): não testado.
- Referência formal do mapeamento octaédrico: não aberta.
- Layout exato do cbuffer de `entity_cull.hlsl` com o campo novo (não aberto; muda no lote de código).
- Histerese e tempo de `em_sync` (metas, não medidos).
- Todos os números de ms e MiB são metas, exceto a conta de 4 MiB por atlas.
