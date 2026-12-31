# PLANO 035 — Pintura de vértices (cor guardada em cada ponto da malha)

Autor: Flow. Status: **REPROVADO pelo Juiz (processo 120, 31/12/2026)**: o teste que abre a engine não tem comando de pintura de vértice (`paint.vertex` não existe em `apps/editor/console_*.cpp`). O comando entra no mesmo lote e no teste, como item de código. Nó "Vertex Color": espera a Etapa B ([044](044_NOS_DE_SHADER_DOS_RECURSOS.md)).
Commit-base: `ba3eedf`. Recurso 15 do processo 120.
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisão 1: bit 11; decisão 7: objeto pintado ganha cópia própria).

## 1. Resumo

Pintura de vértices guarda uma cor em cada ponto de uma malha. O artista pinta sujeira nas bordas de uma
pedra, sem textura nova. Hoje a malha não tem cor por vértice. Este plano põe um canal de cor opcional,
que o material multiplica pela cor base. Sem pintura, nada muda.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | Situação |
|---|---|---|
| Pincel na tela | `apps/editor/mesh_editor_panel.hpp` (ferramenta nova) | **falta** |
| Escolha de pintar (por objeto) | `apps/editor/components.hpp:91` (`MeshRenderer`) e `:95` (`modelId`, caminho da malha) | campo novo `vertexColor` (bool) no fim do componente |
| Malha compartilhada | `modelId` é só um caminho internado (`components.hpp:95`, `:121`): **várias instâncias apontam para a mesma malha** | confirmado. Por isso a decisão 7 vale |
| Malha CPU | `engine/render/include/tool/render/soft_renderer.hpp:39-42` (`struct Mesh`: `pos`, `normal`, `idx`, `uv`; campo `revision` em `:45`) | não tem cor |
| Cache de GPU | `engine/render/include/tool/render/gpu_geometry_cache.hpp:18` (`struct GpuMesh`) | recebe o buffer de cor opcional |
| Atributos de entrada | `engine/rhi/include/tool/rhi/rhi.hpp:97` (`struct VertexAttrib { components, offset }`) | serve; o atributo novo entra aqui |
| Entrada do shader | `assets/shaders/hlsl/pbr.hlsl:75-79` e `deferred_gbuf.hlsl:40-45` (`VSIn`: `ATTRIB0` pos, `ATTRIB1` normal, `ATTRIB2` uv, `ATTRIB3` iid) | a cor entra como **`ATTRIB4`** nos dois |
| Uso no pixel | `pbr.hlsl` (forward, cor base em `:294` `albedo`) e `deferred_gbuf.hlsl:144-148` (`albedo`, gravado em `rt0` na linha 187) | multiplica pela cor de vértice se o bit 11 estiver ligado, nos dois caminhos |

Conferido: `struct Mesh` **não tem cor**. A regra de `revision` (`soft_renderer.hpp:44-46`) já existe.

## 3. Bits e registradores reservados

- `receiveShadow` (`packShadowAndSss`): **bit 11** = "usa cor de vértice" (decisão 1). Esse é o
  `useVertexColor` do plano anterior: não há outro lugar para ele. Bits 8 (024), 9 (029), 10 (034), 12 (038) são de outros planos.
- Atributo `ATTRIB4` (cor RGBA8 normalizada): não usa registrador de textura.
- Leitor de bits: `engine_cluster_lighting.hlsli:36` precisa de máscara antes deste bit (ver plano 024, seção 2).
- Quando 038 (mistura de materiais) usar esta cor como peso, lerá o mesmo `ATTRIB4`.

## 4. Técnica escolhida e por quê

Três opções:

**A. Cor intercalada no vértice.** Um campo RGBA8 a mais em cada vértice. Custo: 4 bytes por vértice, em
toda malha, e mudar o layout quebra os caches. **Descartada.**

**B. Fluxo separado (stream) só para malha pintada (escolhida).** Buffer de cor próprio, ligado ao pipeline
só quando a malha tem pintura. Custo: zero para malha sem pintura; um atributo a mais nas pintadas.

**C. Textura gerada a partir dos vértices.** Exige UV sem sobreposição e uma textura por malha; mais memória
e um passo de bake. Fica para depois, se o artista precisar de detalhe maior que o vértice.

Fonte do modelo mental: Unreal Engine, pintura de pesos por vértice (https://dev.epicgames.com/documentation/unreal-engine/landscape-paint-mode-in-unreal-engine,
busca, só a página). Sem código. **Não achei guia com custo medido.**

## 5. Implementação passo a passo

Dono: **engine** para a malha e o buffer (`engine/render`); editor só pinta.

1. **Cópia por objeto (decisão 7).** Ao pintar o primeiro vértice, o objeto recebe uma cópia da malha
   (`Mesh` novo, identificador próprio). A malha original, usada pelos outros objetos, não muda. Sem cópia,
   pintar um objeto pintaria todos (`modelId` é compartilhado).
2. **Campo novo** `std::vector<u8> color` em `soft::Mesh` (`soft_renderer.hpp`, no fim da struct), vazio por
   padrão. Edição sobe `revision` (regra de `soft_renderer.hpp:44-46`).
3. **Buffer separado.** `GpuMesh` (`gpu_geometry_cache.hpp:18`) ganha buffer opcional de cor, criado só se
   `color` não está vazio. Arquivo novo `engine/render/src/vertex_color_stream.cpp` (lei 13).
4. **Atributo.** `VSIn` ganha `float4 color : ATTRIB4;` **só** quando o pipeline declara o atributo (macro
   `PBR_VERTEX_COLOR`, como `PBR_LEGACY_OBJECT` em `pbr.hlsl:76`). Sem a macro, o pipeline é o de hoje.
5. **Pixel.** Nos dois shaders (`pbr.hlsl` e `deferred_gbuf.hlsl`, este com o `color` repassado do VS ao PS), se o bit 11
   estiver ligado, `albedo *= lerp(1, color.rgb, strength)`. `strength` vem da configuração global (seção 6). Sem isso,
   o caminho diferido ignoraria a pintura.
6. **Cache.** Editar a cor sobe `revision` e reenvia só o buffer de cor.
7. **Editor.** Ferramenta de pincel de vértice em `mesh_editor_panel.hpp`: raio, força e cor. Texto PT e EN em
   `pt-BR.json` e `es.json`. Campo "Pintura de vértices" (liga e desliga) no Inspector de `MeshRenderer`.
8. **Espelho OpenGL.** `*.430.glsl` gerado por `tools/shaders/build_glsl.py`. OpenGL usa `glVertexAttribPointer` com normalização.

Fallback: backend sem atributo extra (não existe hoje) ignora a cor e avisa `TOOL-xxx` (lei 136).

## 6. Configurações (chaves reais)

| Chave | Onde | Faixa | Padrão | Tela e console |
|---|---|---|---|---|
| `vertexColorEnabled` (global) | `RenderSettings` (`project.hpp`) e `console_settings.hpp` (`TS_BOOL`) | 0 ou 1 | 1 | `settings.set vertexColorEnabled 0` (chave nova, a criar na tabela; o `settings.set` em si é real) |
| `vertexColorStrength` (global) | idem (`TS_FLOAT`) | 0 a 1 | 1 | `settings.set vertexColorStrength 0.5` |
| `vertexColor` (por objeto) | `MeshRenderer` (fim do componente) e JSON da cena | 0 ou 1 | 0 | Inspector do objeto |

Modelo do quadro: `TS_INT("shadowMapResolution", ...)` (`console_settings.hpp:82`) e a linha de slider em
`editor_settings_rows.cpp:418`. Desligado: o buffer não é criado.

## 7. Inspector e nós de shader

- **Inspector**: "Pintura de vértices" em `MeshRenderer` (`components.hpp:91`), texto PT e EN.
- **Nó** "Vertex Color" (Cor de vértice), ver [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 035: **não entra agora**; o bake não tem dado por vértice.

## 8. Guia de uso e ajuda

**Guia (PT):** escolha o objeto, ligue "Pintura de vértices" no Inspector e use o pincel. Cores claras deixam a
cor original; escuras escurecem. Pinte com força baixa e repita.

**Ajuda (PT):** "Pintura de vértices: pinte a cor de cada ponto da malha. Sem pintura, o objeto não gasta nada."

**Ajuda (EN):** "Vertex painting: paint the color of each mesh point. Unpainted objects cost nothing."

Exemplo (**não compilado**): `pedra.vertexColor = true;` — a sintaxe depende do plano 019.

## 9. Testes (com valores esperados)

- **Unidade `tests/test_vertex_color_stream.cpp`** (novo; lista de `tests/CMakeLists.txt`). **Deve falhar antes**
  (o campo não existe, não compila):
  (a) malha sem cor: não cria buffer;
  (b) malha com 9 vértices pintados: buffer de `9 * 4 = 36` bytes;
  (c) editar uma cor sobe `revision` de 0 para 1;
  (d) `packShadowAndSss(true, 0, false, 1u << 11)` = 2049 (bit 11 ligado);
  (e) cópia por objeto: pintar o objeto A não muda `color` do objeto B, que usa a mesma malha.
- **Selftest** (`apps/editor/selftest_render.cpp`): cubo pintado com metade cinza 0,5; lê de volta a cor de cada vértice.
- **Teste que abre a engine (não medido).** Roda com `ToolEditor.exe --project <teste> --console-server` e `tools/console_client.py` (mesmo caminho do plano 024). Cena de teste própria; `play`, `view.screenshot` com
  `settings.set vertexColorEnabled 1` e `0`, `stop`. Critério: a metade pintada com 0,5 fica pelo menos 15%
  mais escura; com `vertexColorEnabled 0`, imagem igual à de antes (diferença zero).
  Nota: não há comando de console para pintar vértice; o teste usa cena pintada de arquivo, até existir `paint.vertex` (**a criar**): assinatura `paint.vertex <alvo> <x,y,z> <raio> <cor>`, em `apps/editor/console_paint_cmds.cpp` (arquivo novo, registrado junto de `registerPropCommands`, `console_scene_cmds.cpp:992`). Não existe hoje; não foi rodado.
- **Tempo de GPU (meta).** Medir com 0 e 100 mil vértices pintados (`console_commands_perf.hpp:104`). **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** 4 bytes por vértice pintado: 100 mil vértices = 400 KB por objeto pintado.
Cópia por objeto: a malha inteira é duplicada; para malha grande, a conta é o tamanho da malha.

## 11. Riscos, limites e como reverter

- Edição sem subir `revision`: a GPU fica com cor velha. O teste (c) cobre.
- Cópia por objeto: uma malha pintada em 50 objetos vira 50 malhas. Limite: aviso `TOOL-xxx` acima de um número
  (a definir); medir antes.
- Lei 13: arquivos novos em arquivos próprios.
- Reverter: `vertexColorEnabled 0`; o buffer não é criado e a multiplicação some.

## 12. Devoluções e dependências

- **Dono: engine/render.** Não há plano 002 em `docs/planos` (conferido); a referência anterior foi retirada. Toca
  `soft_renderer.hpp` (campo novo; renderizador por software), `gpu_geometry_cache.hpp` (buffer extra), `rhi.hpp` (atributo),
  `pbr.hlsl` e `deferred_gbuf.hlsl` (`ATTRIB4`). O aviso de desempenho vai ao coordenador, que decide o dono da lei 3.
- **Desempenho:** afeta só malhas pintadas. Avisar o planejador antes do código.
- **Plano 038 (mistura de materiais):** usa esta cor como peso (fonte que a sentença tirou e este plano devolve).
- **Narrative e Shader Nodes:** sem mudança. Nó Vertex Color: ver [044](044_NOS_DE_SHADER_DOS_RECURSOS.md).

Leis: 3 (um dono: engine para a malha), 13 (`vertex_color_stream.cpp` novo), 34, 47 (teste que falha antes), 74 (medir), 136.

## 13. Não verificado

- Se `gpu_geometry_cache.cpp` aceita o buffer extra sem mudar o layout existente (passo 3, a conferir no lote).
- Comando de console para pintar vértice: não existe.
- Números de tempo e de memória são metas.
