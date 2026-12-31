# PLANO 044 — Nós de Shader dos recursos da Light Prism

Autor: Flow. Status: **APROVADO pelo Juiz como plano (processo 120, 31/12/2026)**, com as decisões do coordenador sobre os blocos de shader aplicadas abaixo. Código liberado só na Fase 0 e na Etapa A (esta depois do 024 corrigido). Etapa B espera plano próprio. Nenhum código foi alterado. Escopo: os 9 planos de objeto ou material (024, 028, 029, 030, 034, 035, 036, 037, 038) e o 039 (céu). Fonte: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md`, seção "Auditoria do Seeker (31/12)", item 4.
Registradores: vale a "Tabela final de registradores" do [processo 120](../processos/120_RECURSOS_DA_LIGHT_PRISM.md).

## Resumo para quem nunca programou

1. O nó de shader é uma caixinha que você liga a outras caixinhas, como um mapa de cores de um material. Hoje o grafo tem 23 caixinhas.
2. O grafo vira imagem no bake (CPU) e não vira código de render. Por isso um nó novo nem sempre aparece na tela, e isso muda a conta.
3. Este plano diz: **nenhum dos 9 recursos ganha nó agora.** Cinco têm nó candidato, com a especificação pronta e bloqueio claro. Quatro são dado do objeto ou do material, e o Inspector basta.

## Mapa: quem produz e quem consome

| Dado | Produz | Consome | Arquivo:linha |
|---|---|---|---|
| Catálogo de nós (enum `Op`, 23 valores) | `apps/editor/shader_graph.hpp` | painel, avaliador, gerador, JSON | `shader_graph.hpp:42-66`; `kOpCount` em `:67` |
| Nomes EN dos nós | `opName` | janela (título do nó) | `shader_graph.hpp:252-279`; `shader_graph_panel_nodes.hpp:163` |
| Pinos (entradas) e defaults | `pins()` | `validate`, `evaluate`, `generate` | `shader_graph.hpp:94-131` |
| Saídas por nó | `outs()` | ligação entre nós | `shader_graph.hpp:136-151` |
| Categorias e menu de adicionar | `category`, `addableOps` | menu "adicionar nó" | `shader_graph.hpp:287-307` |
| Validação | `validate()` | painel (`revalidate`) | `shader_graph.hpp:336-384`; `shader_graph_panel.hpp:866` |
| Avaliador CPU | `evaluate()` | preview; partículas; **bake de material** | `shader_graph.hpp:574-712`; `shader_graph_panel_nodes.hpp:35`; `fx_particles.cpp:352`; `shader_bake.hpp:85` |
| Gerador HLSL/GLSL | `generate()`, `toGlsl` | **só exportação de arquivo** | `shader_graph.hpp:748-955`; `shader_graph_panel_io.hpp:71` |
| Bake do material | `shader_bake.hpp` (`makePlan` `:50`, `evaluate` `:85`) | `editor_render_helpers.cpp:321-335` | ver abaixo |
| JSON do grafo | `toJson` (versão 2 em `:1003`) | `fromJson` | `shader_graph.hpp:960-1069` |
| Asset e campo do material | `material_asset.hpp:36` (`shaderGraph`), `:37` (`bakeRes`), `:183-189` (sufixos) | Inspector, console | `inspector_panel_object.cpp:177-215` |
| Janela | `shader_graph_panel.hpp` (975 linhas), `_nodes` (336), `_events` (340), `_io` (75) | menu `mainmenu_model.hpp:182`, `editor_main_frame.hpp:369-383` | |
| Ajuda | `apps/editor/help/help_windows.hpp:55` (entrada "shadergraph") | Ajuda | |
| Testes | `apps/editor/tests/test_shader_graph.cpp` (442 linhas) → `Editor.ShaderGraph` (`CMakeLists.txt:912-915`); `selftest_light.cpp:301-302`; `selftest_play.cpp:517`; `test_shader_bake.cpp` (`CMakeLists.txt:917-919`) | | |

**Fato que muda a conta.** O material com grafo é renderizado pelo bake CPU. O bake usa só o avaliador e devolve **médias** para rugosidade, metálico, emissão e opacidade (`editor_render_helpers.cpp:331-335`: `m.roughness = baked->avgRoughness`, etc.). Só albedo e normal saem por pixel. Logo, um nó de rugosidade por pixel **não aparece** no render hoje. O `generate()` gera o HLSL que vai para um arquivo `.hlsl` e não é compilado por nenhum passe de desenho.

**Dono do código.** O grafo mora em `apps/editor`, não numa biblioteca `engine/`. A memória do João diz que recurso nasce na biblioteca dona. Isso é uma dívida: ver item "Devolvido" abaixo.

## Nós que existem hoje (não duplicar)

23 nós: Color, UV, Time, Multiply, Add, Mix, Sine, Clamp, Material Output, Particle Color, Particle Temp, Subsurface (SSP), Value, Texture Sample, Normal Map, Parameter, Noise, Voronoi, Checker, Gradient, Panner, Rotator, Flow / Motion Vector. Os nomes saem em **inglês** (`opName`). `pt-BR.json` e `es.json` não têm nenhum deles (grep de "Texture Sample" = 0 nas duas). Dívida de tradução, anotada.

Entradas de textura: `Texture Sample` e `Normal Map` e `Flow` usam `kMaxTex = 4` texturas por grafo (`shader_graph.hpp:34`). Parâmetro de textura pelo nome: `@nome`.

## Fluxo do usuário

**Hoje** (criar material com grafo): no Inspector, campo "Shader Nodes" do material; abrir o grafo; ligar `Texture Sample` ao `Material Output` (albedo); salvar `.shadernodes.json`. O material passa a ser pintado pelo bake de 512 px.

**O que o usuário gostaria de escrever** (para o caso 024):
```
Material "Pedra": Shader Nodes "pedra.shadernodes.json"
  Mapa de rugosidade (Roughness Map): textura "Pedra/rugosidade.png"  -> Material Output.Roughness
```
Hoje isso **não dá**: o nó não existe, e mesmo que existisse, o bake usaria a média.

## Itens: 9 recursos + 039

Legenda: **Nó agora** = entra nesta leva; **Nó candidato** = especificado abaixo, bloqueado; **Sem nó** = dado do objeto ou material; o Inspector basta.

| Plano | Recurso | Decisão | Onde o usuário liga |
|---|---|---|---|
| 024 | Mapa de rugosidade | Etapa A, com o 024 (Roughness Map) | Inspector do material: campo "Mapa de rugosidade" (t7) |
| 028 | Impostores octaédricos | Sem nó | Entity Manager (objeto) |
| 029 | Animação de vértices | Nó candidato (Vertex Offset) | Inspector do material e do objeto (quadro) |
| 030 | Mistura de terreno | Sem nó | Terreno (`VoxelChunk`, `components.hpp:380`) |
| 034 | Pintura em render target | Etapa A só com textura salva; pintura em jogo na etapa B (Paint Map) | Inspector do material: "Mapa de pintura" (t27) |
| 035 | Pintura de vértices | Nó candidato (Vertex Color) | Componente `MeshRenderer` (`components.hpp:91`) |
| 036 | Decalques em malha | Sem nó | Componente Decalque |
| 037 | Sonda de reflexo móvel | Sem nó | `LightProbeComp`: campos "Reflexo especular" e "Correção de paralaxe" |
| 038 | Mistura de materiais | Etapa A só com albedo (Layer Mix) | Componente "Camadas de material" |
| 039 | Céu e atmosfera | Sem nó (é passe, não material) | Painel de cena, "Céu" (`skySource`) |

### 024 — Mapa de rugosidade (candidato: Roughness Map)
- **Nome:** "Roughness Map" / PT "Mapa de rugosidade". Categoria: Texture.
- **Entradas:** UV (vec2, padrão: UV da malha); Textura (caminho ou `@param`).
- **Saída:** Roughness (float, canal R). Liga em `Material Output` entrada 2 (`kOutRoughness`).
- **Padrão sem textura:** a rugosidade escalar do material (0.5, `kDefRoughness`). Aviso `TOOL-S` se a textura não existir.
- **HLSL:** `float rN = gTexK.Sample(gSmpK, uv).r;` · **GLSL:** `texture(gTexK, uv).r`.
- **Registrador:** o grafo não fixa registrador: usa `gTex0..3` pela ordem de `textureSlots()`. O 024 usa `t7`, que está livre (tabela final do processo 120); `t1` e `t2` são das luzes.
- **Bloqueio:** o bake guarda só a média (`editor_render_helpers.cpp:331`). Entra na **Etapa A** (seção "Etapas A e B"): o bake grava a textura de rugosidade.
- **Exemplo:** `Roughness Map(textura: "Pedra/rugosidade.png") -> Material Output.Roughness`.

### 028 — Impostores (sem nó)
Objeto e distância no Entity Manager (`gpu_scene.hpp:35`, dono `entity_manager.hpp`). Um nó não sabe qual objeto está longe. A decisão é do objeto. Comando de Narrative "gerar impostor" é plano próprio.

### 029 — Animação de vértices (candidato: Vertex Offset)
- **Nome:** "Vertex Offset" / PT "Deslocamento de vértice". Entradas: Time (float), Amplitude (vec3). Saída: Offset (vec3, mundo).
- **Padrão:** vec3(0). **Limite:** o deslocamento é limitado pelo quadro do VAT (o plano 029 define).
- **HLSL:** `float3 off = amp * sin(gTime + ...)` no **estágio de vértice**. O gerador atual só escreve no pixel: sem estágio de vértice, não há como.
- **Bloqueio:** o bake não move vértice. Candidato só com estágio de vértice no runtime (plano 029, parte de VAT).
- Não tem nó, hoje: o campo de material e o quadro do objeto (Inspector).

### 030 — Mistura de terreno (sem nó)
Terreno é objeto (`VoxelChunk`), com VS próprio (`terrain_blend.hlsl`) e atlas próprio. Um nó de material não enxerga coordenada de mundo nem splat por chunk. Sem nó. "Terrain Blend" fica fora.

### 034 — Pintura em render target (candidato: Paint Map)
- **Nome:** "Paint Map" / PT "Mapa de pintura". Entradas: UV. Saída: Color (vec4). **Padrão:** branco (1,1,1,1).
- **HLSL:** `float4 p = gTexK.Sample(gSmpK, uv);`. A textura vem do render target, não de arquivo.
- **Bloqueio:** o render target vive na GPU e muda por quadro. O bake CPU não vê. Candidato só com um caminho de textura de runtime no bake (plano próprio). Hoje: campo "Mapa de pintura" no material (t27, pelo plano 034).

### 035 — Pintura de vértices (candidato: Vertex Color)
- **Nome:** "Vertex Color" / PT "Cor de vértice". Sem entrada. Saída: Color (vec4 RGBA). **Padrão:** (1,1,1,1) se a malha não tem cor.
- **HLSL:** `float4 vc = input.color;`, com entrada `COLOR0` no VS (hoje não existe no `pbr.hlsl`). GLSL: `vColor`.
- **Bloqueio:** o bake amostra por UV e não tem dado por vértice. Candidato só com o stream de cor (plano 035). Hoje: `MeshRenderer` "Pintura de vértices" (Inspector). Comando de pintura: ver item 035 abaixo.

### 036 — Decalques (sem nó)
Decalque é componente e passe (`frame_graph.hpp`, G-buffer). Um nó de cor e normal não tem a caixa do decalque (que objeto, que posição). Sem nó. O componente Decalque (Inspector) basta.

### 037 — Sonda de reflexo móvel (sem nó)
A sonda é dado do objeto (`LightProbeComp`): qual cubo, se usa reflexo, se corrige paralaxe. Um nó "Reflection Probe" leria um cubo por material, mas a escolha é por objeto. Sem nó. Os campos do Inspector bastam. Registrador do cubo: `t26` (decisão 2 do coordenador).

### 038 — Mistura de materiais (candidato: Layer Mix)
- **Nome:** "Layer Mix" / PT "Mistura de camadas". Entradas: Layer A, Layer B, Layer C (cada uma vec4 de textura), Mask (vec4, canal R e G). Saída: Color (vec4).
- **Padrão:** Layer A = cor do material; B e C = (0,0,0,0); Mask = (0,0,0,0).
- **HLSL:** `float4 c = lerp(lerp(A, B, m.r), C, m.g);`.
- **Limite:** 3 camadas + máscara = 4 texturas = `kMaxTex`. Cabe **só** albedo. Normal e máscara das camadas (o 038 pede `Texture2DArray` de cor, normal e máscara) estouram o limite: exige aumentar `kMaxTex` e mexer no bake. Decisão do plano 038.
- **Registradores:** t7, t24, t25 (decisão 2 corrigida). Só se o `pbr.hlsl` ler; o grafo usa `gTexK`.
- **Bloqueio:** candidato a nó depois de decidir o limite de texturas. Hoje: componente "Camadas de material" (Inspector).

### 039 — Céu e atmosfera (sem nó)
O céu é passe (`skybox.hlsl`, `atmosphere.hlsl`), não material. Não é nó. A escolha `skySource` fica no painel de cena (decisão 4). Ver item 039 abaixo.

## Etapas A e B (decisão do coordenador, 31/12/2026)

Conferido no código: o grafo roda na CPU uma vez por texel (`shader_bake.hpp:85`). Só cor e normal saem por pixel (`shader_bake.hpp:87-104`). Rugosidade, metálico, emissão e opacidade viram média (`shader_bake.hpp:120-127`; `editor_render_helpers.cpp:331-335`).

**Etapa A (junto do 024).** O bake grava uma textura de rugosidade (canal G) e de metálico (canal B). Os blocos que já existem (Texture Sample, Noise, Mix) passam a valer por pixel na saída Rugosidade. Não há nó novo. Entram nesta etapa:
- **024:** Mapa de rugosidade vira também textura do bake.
- **034:** "Mapa de pintura" só como textura salva do projeto. A pintura ao vivo no render target fica na Etapa B. Falta o 034 prever o salvamento da pintura em PNG.
- **038:** "Mistura de camadas" só com albedo: 3 camadas + máscara = 4 = `kMaxTex` (`shader_graph.hpp:34`). Normal e máscara por camada esperam decisão sobre `kMaxTex`.

**Etapa B (plano próprio, custo medido antes).** Cor de vértice (035), deslocamento de vértice (029) e pintura durante o jogo dependem do ponto da malha ou do quadro. Não cabem numa textura resolvida antes; pedem o grafo compilado em shader. Custo de compilar: não medido.

**Defeito do bloco desconhecido (Fase 0, lei 136).** `shader_graph.hpp:1022` troca op fora da faixa por `Op::Constant` sem aviso. Passa a emitir aviso `TOOL-S` com o número da op e o grafo continua carregando. Teste 6 antes do conserto.

**Nomes em PT e ES (Fase 0).** Os 23 nomes saem em inglês. `assets/lang/pt-BR.json` e `es.json` não têm nenhum (grep de "Texture Sample" e "Multiply" = 0 nas duas).

**Etapa A: uma textura, mas não só uma.** Por material entra uma textura nova (RM, RGBA8: G = rugosidade, B = metálico). Ela exige também:
- o campo novo `roughnessMap` do 024 em `tool::Material`;
- um campo novo em `BakedMaterial` (`shader_bake.hpp:30-38`), id no cache e liberação no descarte;
- ponteiro na chave do lote (`entity_manager.hpp:192-193`), senão materiais com e sem mapa se misturam;
- o espelho GLSL, gerado por `tools/shaders/build_glsl.py`.

**Etapa A: caminho CPU -> GPU da textura RM.**
1. **Bake.** `bakeGraph` (`shader_bake.hpp:48`) escreve a textura RM na mesma passagem do albedo. Hoje o campo não existe.
2. **Id.** `BakeCache::get` (`shader_bake.hpp:219-220`) dá id alto (`nextTexId_++`), como já faz com albedo e normal.
3. **Ligação.** `editor_render_helpers.cpp:328-331`: se o bake vale, `m.roughnessMap` aponta para a RM. Regra de precedência: o grafo ganha do campo do Inspector, igual ao albedo (com `bakedApplied`, `:340-343` pula o arquivo). Se o bake falhar, volta o campo do Inspector.
4. **Envio.** `gpu_renderer_resources.cpp:563-569` usa `textureFor`, no mesmo padrão do normal (`:566`).
5. **Cache.** `BakeCache::get` confere mtime e tamanho no máximo 1 vez por segundo (`shader_bake.hpp:171-184`) e guarda o resultado por caminho e resolução.
6. **Descarte.** `forgetEntry` (`shader_bake.hpp:260-267`) solta os ids antigos. Roda no rebake, em `invalidate` e em `clear`. A RM entra no mesmo `forgetEntry`: sem isso vaza textura na GPU a cada rebake. Na GPU, o callback `gpu.forgetTexture` (`editor_render_helpers.cpp:327`) só roda com `apiActive != 0`.
7. **Custo.** Uma RM de 512 px são 1 MiB por material com grafo (res² x 4 bytes). Não medido.

**Não descrito ainda:** o soft renderer (CPU), o caminho RT e o GI. Antes do código, o 024 diz quais deles leem `roughnessMap`.

## Compatibilidade

- **Grafo antigo abre igual.** A versão 2 é gravada (`shader_graph.hpp:1003`) e **não é lida**. `fromJson` ignora o campo (`:1011-1069`).
- **Nó novo só no fim do enum.** O valor é gravado como inteiro (`toJson`, `o.set("op", static_cast<int>(n.op))`). Os novos entram em 23 a 27, depois de `Flow = 22`. Mudar a ordem quebra todo arquivo salvo.
- **`kOpCount`** é `Op::Flow + 1` (`:67`). Ao adicionar nós, esta linha muda para o último nó novo.
- **Nó desconhecido:** hoje `fromJson` troca op fora da faixa por `Op::Constant` **sem aviso** (`:1022`). Isso viola a regra de erro (`TOOL-Sxxx`, lei 136). Corrigir antes de qualquer nó novo: nó desconhecido vira aviso com o nome do objeto e o número, e o grafo continua.
- **Versão futura:** se `version > 2`, avisar `TOOL-S` e abrir mesmo assim (campos desconhecidos são ignorados).
- **Arquivo com mais de 1.200 linhas:** `shader_graph.hpp` tem 1071. Folga de 129. Os nós novos vão em `shader_graph_ops_*.hpp` (arquivo próprio, lei 13).

## Testes

**Automáticos** (`apps/editor/tests/test_shader_graph.cpp`, "a criar" onde marcado):
1. Roughness Map com textura que vale 0.25: saída roughness = 0.25 (tol. 1e-3). *a criar.*
2. Layer Mix: Mask (0,0,0) → A; (1,0,0) → B; (0,1,0) → C. Valores esperados por canal. *a criar.*
3. Vertex Color sem cor na malha: (1,1,1,1). *a criar, quando o nó existir.*
4. `generate(g, true)` contém `.r` e `Texture2D gTex0`; `generate(g, false)` contém `texture(`. *a criar.*
5. Roundtrip: grafo antigo → `toJson` → `fromJson` → `toJson` é igual. *conferir se já existe; se não, a criar.*
6. Op 99 no JSON: aviso `TOOL-S` com o número; grafo carrega com o resto. *a criar (hoje: silencioso, `:1022`).*
7. Versão 3 no JSON: aviso `TOOL-S`, carrega. *a criar.*
8. Teste de CMake: `Editor.ShaderGraph` e `Editor.ShaderBake` continuam verdes.

**Teste que abre a engine** (não medido): `ToolEditor.exe --project <teste> --console-server` e `tools/console_client.py` (mesma rota dos planos 024 e 039). Cena de teste com um material com grafo e o caso de cada recurso. Comandos que **existem**: `mat.set <material> shaderGraph <arquivo>` (`console_asset_cmds.cpp:337`, campo validado em `:119`); `play` (`console_diag_cmds.cpp:72`); `view.screenshot` (`console_diag_cmds.cpp:74`); `prop.get` e `prop.set` (`console_prop_cmds.cpp:238-242`). Comandos **a criar**: nenhum para os nós; a criar só o `paint.vertex` (item 035). O sol **já tem comando**: `prop.set <alvo> globalLight.azimuth` (`console_prop_cmds.cpp:35` e `:241`; `GlobalLight` é componente de entidade, `components.hpp:238`). O céu (`skySource`) não tem comando: o teste usa o arquivo de projeto (item 039).

## Ajuda EN/PT

- Nó novo entra na ajuda "shadergraph" (`help_windows.hpp:55`), no mesmo lote, por categoria (regra "Ajuda acompanha a sintaxe").
- Nomes dos nós: `pt-BR.json` e `es.json` (hoje 0 de 23). Corrigir antes ou junto.
- Texto de aviso `TOOL-S` com tradução nos dois idiomas.

## Ordem de implementação (junto dos planos donos)

- **Fase 0 (sem nó, antes de tudo):** (a) avisos `TOOL-S` no `fromJson` e no `validate()`; (b) tradução dos 23 nomes em pt-BR e es; (c) testes 5 a 7. Dono: 044.
- **Fase 1 (sem nó):** 028, 030, 036, 037, 039 seguem seus planos. 024, 034, 029, 035, 038 ganham o campo ou o componente no Inspector, cada um pelo seu plano.
- **Etapa A (depois do 024 corrigido):** Roughness Map (textura RM), Layer Mix só com albedo, Mapa de pintura só como textura salva.
- **Fase 2 (candidato, plano próprio):** Layer Mix com normal e máscara, depois da decisão de `kMaxTex`.
- **Fase 3 (candidato, depende de runtime):** Vertex Offset (estágio de vértice), Paint Map (textura de runtime), Vertex Color (stream de cor).
- **Devolvido ao planejador:** (1) mover o núcleo puro (`shader_graph.hpp` e o avaliador) para `engine/`, pela regra da biblioteca dona; (2) emissão e opacidade por pixel continuam média; a rugosidade e o metálico por pixel saem na Etapa A. Custo do canal extra no CPU: **não medido**. O planejador mede antes da Etapa A.

## Leis e riscos

- Leis 3 (um dono), 13 (arquivo novo para nós), 34, 47 e 56 (teste que falha antes de cada correção), 74 (medir o bake), 136 (sem silêncio no `fromJson`).
- Risco: `kMaxTex = 4` trava 038. Risco: bake por média engana quem pinta rugosidade. Risco: nomes em inglês na janela.

## Como reverter

Este plano é só texto. Apagar `docs/flow/044_NOS_DE_SHADER_DOS_RECURSOS.md` e os links em 024, 028, 029, 030, 034, 035, 036, 037, 038 e 039 (trocados por este). `git diff -- docs/flow` mostra as linhas.

## Não verificado

- Nenhum código de nó foi escrito; nenhum teste rodou; nenhum build.
- Limite de texturas por estágio no OpenGL ES não conferido.
- `evaluate()` com amostra de textura (`sampleAt`) não foi lido por inteiro: a regra de sampling da Fase 2 precisa de confirmação.
- Tradução PT/ES dos 23 nomes: não conferida além do grep de "Texture Sample".
- Custo do bake por pixel: não medido.
- Comando `mat.set` com o campo `shaderGraph` não rodado na engine.
- Juiz (31/12): contagem de linhas de `shader_graph.hpp` (1071) não refeita nesta rodada. Registradores livres de `pbr.hlsl` conferidos só pelo fecho de includes; `check_bindings.py` não rodado.
- Soft renderer, RT e GI: não abertos quanto a `roughnessMap`. Espelho GLSL: não verificado se `glslangValidator` e `spirv-cross` estão instalados.
