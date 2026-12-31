# PLANO 034 — Pintura em render target (pintar textura do jogo em tempo real)

Autor: Flow. Status: **REPROVADO pelo Juiz (processo 120, 31/12/2026)**: `PaintMap` em `t2` colide com `SpotLightsBuffer` (`assets/shaders/lightprism/Common/LightBindings.hlsli:8`). Escolher registrador livre conferido por `check_bindings.py`. Nó "Paint Map": Etapa A só como textura salva do projeto, que este plano ainda não prevê (salvar a pintura em PNG); pintura ao vivo na Etapa B ([044](044_NOS_DE_SHADER_DOS_RECURSOS.md)).
Commit-base: `ba3eedf`. Recurso 14 do processo 120.
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisões 1, 2 e 7: objeto pintado ganha dado próprio; malha compartilhada não muda).

## 1. Resumo

Um jogo pode deixar marcas que ficam: parede suja de tinta, chão com trilha de lama. Este plano cria, na
Light Prism, uma **superfície pintável**: uma textura que recebe carimbos (dabs) de pincel e pode ser
amostrada pelo material. Exemplo de script (não existe ainda): `parede.tinta.carimbar(x, y, raio, cor)`.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | Situação |
|---|---|---|
| Carimbo (API de jogo) | **não existe**; o comando de script é plano de sintaxe (019/020) | **falta** |
| Superfície (dono) | `third_party/LightPrism/include/LightPrism/Paint/PaintSurface.hpp` (pasta nova) | **falta** |
| Cópia ao pintar | o objeto recebe a sua superfície na primeira pintura (decisão 7); a malha compartilhada não muda | **falta** |
| Ordem de passes | `engine/render/include/tool/render/frame_graph.hpp:12` (`enum class FramePass`: Emission, Sss, Screen, Particles, ParticleGlow, Volumetric, Bloom, Upscale, Fxaa, PostFx) | o enum **não tem** o prepasso nem o opaco: o `PaintPass` entra antes do prepasso, fora do enum (ver seção 5) |
| Ordem real | `engine/render/src/frame_graph.cpp:29-46` | confirmada na sentença |
| Flag no buffer | `engine/render/include/tool/render/entity_manager.hpp:123` (`packShadowAndSss`) | **bit 10** = "tem superfície pintada" (decisão 1) |
| Slot de textura | `assets/shaders/hlsl/pbr.hlsl` e `deferred_gbuf.hlsl` | **t2** (decisão 2), livre nos dois |
| Pincel de cor | `apps/editor/canvas_paint.hpp:6` | só pincel de sprite; não serve à superfície |
| Probe de CPU (fora do caminho) | `apps/editor/editor_render_helpers.cpp:215-218` | não é usado por pintura |

## 3. Bits e registradores reservados

- `receiveShadow` (`packShadowAndSss`): **bit 10**. Os bits 8 (024), 9 (029), 11 (035), 12 (038) são de outros planos.
- `t2` = `PaintMap`, em `pbr.hlsl` e em `deferred_gbuf.hlsl` (os dois shaders que leem o material).
- Leitor de bits: o mesmo problema do plano 024 (`engine_cluster_lighting.hlsli:36` compara `> 0.5`). Correção obrigatória antes do bit 10 (ver 024, seção 2).

## 4. Técnica escolhida e por quê

Três opções:

**A. Carimbo por render target com blend alfa (escolhida).** Cada carimbo é um quad com a textura do pincel,
desenhado na textura alvo. Custo: um draw por carimbo; 200 carimbos = 200 draws pequenos. Memória: RGBA8 1024²
= 4 MiB. Limite: não lê e escreve a mesma textura no mesmo draw: usa **dois alvos alternados** (ping-pong).
Funciona em todos os backends que têm render target (Vulkan, D3D12, D3D11, OpenGL modo compatível).

**B. Compute em textura UAV.** Mais rápido com muitos carimbos, mas o OpenGL compatível (GLES 3.0) não tem
compute. O próprio RHI diz que compute existe "onde o aparelho suporta" (decisão do coordenador, processo 120,
dúvida 1); fica como caminho futuro atrás de chave, depois de medir.

**C. Upload pela CPU.** 4 MiB x 60 quadros = 240 MiB/s. Inviável para pintura contínua. Só para bake.

Fontes lidas só pela busca (não abertas na íntegra): Vulkan async compute
(https://docs.vulkan.org/samples/latest/samples/performance/async_compute/README.html); SDL GPU
(https://wiki.libsdl.org/SDL3/CategoryGPU); compute em GLES 3.1+
(https://raw.githubusercontent.com/gogpu/wgpu/main/docs/COMPUTE-BACKENDS.md). **Não há artigo lido sobre
pincel por carimbo** (instancing de dabs, ping-pong): a opção A é engenharia comum, não fonte lida.

## 5. Implementação passo a passo

Dono do recurso: **Light Prism** (`third_party/LightPrism`, pasta `Paint/`). A engine expõe a superfície;
o editor só usa. **Mudança em `third_party/` é devolvida ao planejador** (seção 12).

1. **Superfície.** `PaintSurface.hpp`: largura, altura, RGBA8, dois ids de textura, índice do alvo atual.
   Sem herança.
2. **Carimbo.** `PaintSurface::stamp(x, y, raio, cor, dureza)`: lista de tamanho fixo (`paintMaxStamps`,
   padrão 256). Acima do limite, descarta o mais antigo e registra aviso `TOOL-xxx` com o nome e a contagem.
3. **Cópia ao pintar (decisão 7).** Na primeira pintura, o objeto recebe uma superfície própria (cópia da
   textura de origem). A malha e o material compartilhados não mudam para os outros objetos. Limite:
   `paintMaxSurfaces` (padrão 4); acima disso, aviso `TOOL-xxx` e a pintura não cria superfície nova.
4. **Passe.** `PaintPass`: roda **antes do prepasso de profundidade** (o prepasso não depende da tinta; a
   tinta precisa estar pronta antes do passe que a lê). Desenha a lista no alvo de escrita com blend alfa e
   troca os alvos. Não entra no `enum FramePass` (que lista só os passes de pós-processo): entra como etapa
   fixa do `gpu_renderer.hpp`, **antes da chamada do prepasso** (ponto exato: localizar no lote; a regra de ordem é esta).
5. **Ordem com o terreno (030) e o decalque (036).** O terreno e o decalque rodam no passe opaco, depois da
   tinta. Sem conflito, porque a tinta não lê nada do quadro.
6. **Ligação com o material.** `PaintMap` em `t2` (`pbr.hlsl` e `deferred_gbuf.hlsl`); amostra só com o bit 10
   ligado; desligado, custo zero.
7. **Engine.** `GpuRenderer::paintSurface(id)` devolve a superfície. Sem lógica de jogo.
8. **Editor.** Nada de botão de pintura nesta etapa. Campo "Mapa de pintura" no Inspector do material
   (seletor igual ao de `NormalMap`, `inspector_panel_object.cpp:106`). Texto em `pt-BR.json` e `es.json`.
9. **Script e console.** O comando `.tinta.carimbar` é plano de sintaxe (019/020). Para o teste de tela, o
   console precisa de um comando de carimbo: **a criar** (ex.: `paint.stamp`, em `console_host_cmds.cpp`). Não existe hoje.

Vulkan: barreira entre escrita e leitura. D3D12: `RENDER_TARGET -> PIXEL_SHADER_RESOURCE`. OpenGL: `glFramebufferTexture2D`
com o alvo alternado.

Fallback: backend sem render target RGBA8 desliga o passe e avisa `TOOL-xxx` (lei 136).

## 6. Configurações (chaves reais, no mesmo padrão de `probeGi*`)

Chaves planas em `RenderSettings` (`project.hpp`), registradas com `TS_*` em `console_settings.hpp`
(modelo: `TS_INT("probeGiBudget", ...)` na linha 100). Nada de objeto `paint.*`.

| Chave | Faixa | Padrão | Tela | Custo desligado |
|---|---|---|---|---|
| `paintEnabled` | 0 ou 1 | 0 | Configurações de render (categoria a conferir; o modelo de slider é `editor_settings_rows.cpp:418`) | zero: o passe não entra |
| `paintResolution` | 256, 512, 1024, 2048 | 1024 | idem | zero |
| `paintMaxStamps` | 16 a 1024 | 256 | idem | zero |
| `paintMaxSurfaces` | 1 a 16 | 4 | idem | zero |

Console: `settings.set paintEnabled 1` e `settings.get paintEnabled` (o `settings.set` e o `settings.get` são reais; a chave é nova; `console_host_cmds.cpp:104` e `:293`).

## 7. Inspector e nós de shader

Mexe em material: campo "Mapa de pintura" no Inspector (seletor igual ao `NormalMap`).
**Nó "Paint Map" (Mapa de pintura): não entra agora.** Candidato e bloqueio em [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 034.

## 8. Guia de uso e ajuda

**Guia (PT):** para pintar uma parede, ligue `Mapa de pintura` no material e chame o carimbo a cada toque.
A marca fica até o fim da cena. Pinte pouco por quadro: cada carimbo custa um desenho.

**Ajuda (PT):** "Superfície pintável: uma textura que o jogo pinta em tempo real. Ligue em Configurações > Render > Pintura. Desligada, não custa nada."

**Ajuda (EN):** "Paintable surface: a texture the game paints in real time. Enable it in Settings > Render > Paint. When off, it costs nothing."

## 9. Testes (com valores esperados)

- **Unidade `tests/test_paint_surface.cpp`** (novo; lista de `tests/CMakeLists.txt`; estilo de `test_ddgi_pass.cpp`).
  **Deve falhar antes** (o arquivo não existe):
  (a) um carimbo de raio 4 px no centro (512, 512) muda o pixel central e não muda (0, 0);
  (b) dois alvos trocam a cada quadro: índice 0, 1, 0;
  (c) com `paintMaxStamps = 2` e 3 carimbos, o primeiro sai e o aviso é emitido;
  (d) `packShadowAndSss(true, 0, false, 1u << 10)` = 1025 (bit 10 ligado).
- **Selftest** (`apps/editor/selftest_gi_measure.hpp` como molde): parede, 50 carimbos, lê o alvo e compara.
- **Teste que abre a engine (não medido).** Cena de teste própria; `ToolEditor.exe --console-server`,
  `tools/console_client.py`: `settings.set paintEnabled 0` e `1`, `play`, `paint.stamp` (**a criar**), `view.screenshot`, `stop`.
  Critério: com pintura, pelo menos 200 pixels mudam na área do carimbo; com `paintEnabled 0`, imagem igual à de antes.
- **Tempo de GPU (meta).** `console_commands_perf.hpp:104` mostra a linha de tempo de GPU do painel (exige timestamps).
  Medir com 0, 50 e 200 carimbos por quadro. **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Cada superfície: 2 x 4 MiB = 8 MiB (1024², RGBA8). Com `paintMaxSurfaces = 4`: 32 MiB no pior caso.
Tempo: até 0,2 ms com 50 carimbos por quadro (meta). Desligado: 0 ms, 0 MiB.

## 11. Riscos, limites e como reverter

- Limite de carimbos por quadro: acima dele a marca some; aviso `TOOL-xxx`.
- Limite de superfícies: objetos acima de `paintMaxSurfaces` não pintam; aviso.
- RGBA8 perde precisão em tinta de alfa baixo: aceitável para jogo; não serve para máscara técnica.
- Reverter: `settings.set paintEnabled 0`. O passe sai num commit só (é uma etapa fixa).

## 12. Devoluções e dependências

- **Devolvido ao planejador (mexe em `third_party/LightPrism`):** a superfície nasce na biblioteca dona.
  Aval do plano 03 dado pelo coordenador (decisão 4 da segunda rodada) para passe em `FramePass`; o ponto exato do `PaintPass` ainda se confirma no código antes de codar.
- **Devolvido ao planejador de passes (plano 03):** `gpu_renderer.hpp` (novo método e a etapa fixa),
  `frame_graph.hpp` (enum não muda: a etapa é fixa), testes de ordem de passes.
- **Bits e slot:** `packShadowAndSss` (bit 10) e `pbr.hlsl`/`deferred_gbuf.hlsl` (`t2`), com a correção do
  leitor `> 0.5` (plano 024).
- **Plano 024 (rugosidade)** e **plano 036 (decalques)**: usam a textura pintada ou o mesmo slot de material.
- **Plano 030 (terreno):** a ordem não conflita (ver seção 5, passo 5).
- **Shader Nodes:** nó Paint Map, ver [044](044_NOS_DE_SHADER_DOS_RECURSOS.md); **script:** plano próprio.
- **Lei 13:** `gpu_renderer.hpp` tem 1165 linhas: código novo em `PaintSurface.hpp` e arquivo próprio.

Leis: 3 (um dono: Light Prism), 13 (arquivo novo), 34 (funções até 80 linhas), 47 (teste que falha antes),
74 (medir), 136 (sem engolir erro).

## 13. Não verificado

- RHI com render target e leitura da mesma textura em todos os backends (ping-pong evita o caso; não lido).
- Ponto exato do `PaintPass` no `gpu_renderer.hpp` e o prepasso (não aberto em detalhe).
- Categoria de tela para as chaves `paint*`.
- Números de GPU e VRAM são metas.
- Nenhum artigo lido sobre pincel por carimbo.
