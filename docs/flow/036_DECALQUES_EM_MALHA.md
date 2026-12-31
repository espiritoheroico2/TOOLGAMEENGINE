# PLANO 036 — Decalques em malha e em malha animada (marcas em paredes e personagens)

Autor: Flow. Status: **LIBERADO PARA CÓDIGO pelo coordenador (processo 120, 31/12/2026)**, depois da sentença do Juiz: comando `decal.stamp` nasce com o recurso.
Commit-base: `ba3eedf`. Recurso 16 do processo 120.

## 1. Resumo

Decalque é uma marca colada numa superfície: um impacto de bala na parede, uma poça de sangue no chão, um escudo pintado num personagem. Hoje a engine só tem um resíduo plano de partícula. Este plano cria decalques como **projeção** sobre a geometria já desenhada, e uma variante que segue ossos, para a malha animada. O usuário chama `parede.marcas.colar(textura, ponto, normal, tamanho)`.

## 2. Hoje no código

| Dado | Quem produz | Quem consome | Onde |
|---|---|---|---|
| Resíduo plano de partícula (modo 3) | partícula | shader de partícula | `assets/shaders/hlsl/particles.hlsl:75` (`if (mode == 3u)`, base em normal codificada) |
| Normal codificada em oitava | partícula | shader | `particles.hlsl:76` (`DecodeOctaNormal`) |
| G-buffer diferido | passe de geometria | iluminação | `assets/shaders/hlsl/deferred_gbuf.hlsl` |
| Skin de personagem (vértice com ossos) | rig | malha animada | `engine/anim/include/tool/anim/rig.hpp:101` (`VertexSkin`) |

Fatos verificados:
- O resíduo de partícula é um quad orientado por uma normal (`particles.hlsl:75-80`). Não projeta sobre outra geometria: é um quad solto, por isso não "gruda" em curvas.
- O G-buffer existe (`deferred_gbuf.hlsl`), o que permite projeção diferida.
- O processo 120 diz que a pele do rig é deformada na CPU. **Não verificado** por mim: precisa de leitura de `engine/anim` antes da etapa 3.

## 3. Estudo de técnicas

**Opção A. Projeção diferida (decal como caixa, lê profundidade e normal).** Para cada decalque, desenha uma caixa e, em cada pixel dentro dela, reconstrói a posição a partir da profundidade e amostra a textura do decalque. Custo: proporcional aos pixels cobertos pela caixa. Funciona em superfície estática e não exige geometria extra. Limite: não funciona em superfície transparente.

Fonte: Unity, decalque de projetor com técnica GBuffer. A página diz que, no caminho diferido, o decalque altera cor base, emissão e normal; que mesclar normal com "Accurate G-buffer normals" dá resultado errado; e que a opção "Use Rendering Layers" cria um prepasso de profundidade e normal que pesa em GPUs de tiles. Link: https://docs.unity3d.com/Manual/urp/renderer-feature-decal-reference.html (versão 6.6; a página tem várias versões, as propriedades mudam entre elas).

**Opção B. Decalque geométrico (recortar a malha).** Na CPU, recorta os triângulos que estão dentro da caixa e copia os vértices com um deslocamento. Custo: CPU e geração de malha a cada colagem; em malha animada, precisa refazer a cada quadro. Bom para marcas que não se mexem, ruim para o resto.

**Opção C. Decalque ligado a ossos.** Para a malha animada: guarda a posição do decalque no espaço de cada osso mais próximo e a reconstrói a cada quadro a partir da matriz do osso. Custo: uma multiplicação de matriz por decalque por quadro. Limite: decalque que atravessa um osso deforma.

**Não verificado:** a busca não trouxe artigo sobre decalque em pele deformada na CPU; a opção C é derivada da própria ideia de skin, não de fonte lida.

## 4. Técnica escolhida e por quê

- **Estático: opção A**, projeção diferida. Não recorta malha e reusa o G-buffer que já existe.
- **Animado: opção C**, decalque ligado a ossos, porque a opção A não segue a pele.
- **Opção B** fica fora desta versão (custo de CPU e de memória alto).

## 5. Implementação passo a passo

Dono do recurso: **Light Prism** para o decalque diferido (`third_party/LightPrism/include/LightPrism/Decal/`, pasta nova). A engine guarda a lista e o editor só coloca.

1. **Estrutura** `DecalBatch` (arquivo novo): caixa, matriz inversa, textura, índice de ossos (vazio se estático), prioridade e tempo de vida.
2. **Passe** `DecalPass`: depois do G-buffer e antes da iluminação. Desenha caixas, lê profundidade e normal do G-buffer, grava cor base, emissão e normal. Entra no `FrameGraph` com um valor novo em `FramePass` (`engine/render/include/tool/render/frame_graph.hpp:12`).
3. **Ossos** (decalque animado): o passe não roda para malha animada; uma etapa de CPU reescreve a matriz do decalque a cada quadro usando a matriz do osso. Sem nova deformação de malha.
4. **Limite**: lista com teto (ex.: 64 decalques na tela); o mais velho sai primeiro, com aviso `TOOL-S`.
5. **Shader**: `assets/shaders/hlsl/decal.hlsl` (novo). Usa a profundidade do G-buffer; sem amostragem de normal se o decalque não altera normal (economia).
6. **Editor**: ferramenta de colocar decalque com clique; lista no Inspector.

Vulkan e D3D12: a caixa é um draw indexado com cull invertido; a profundidade vem como textura somente leitura. GLES: sem `Rendering Layers`; a profundidade vem de um attachment separado. Fallback: sem G-buffer, o decalque vira o resíduo plano antigo (`particles.hlsl` modo 3) e aparece aviso.

## 6. Configurações

Quadro de quatro pontos (`console_settings.hpp:100`, quadro novo "Decalques" em `editor_settings_rows.cpp`, `project.hpp:807`/`:873`, `gi_sync.cpp:51`).

| Nome no JSON | Faixa | Padrão | Onde aparece | Custo se desligado |
|---|---|---|---|---|
| `decalsEnabled` | 0 ou 1 | 0 | Configurações > Render > Decalques | zero |
| `decalsMaxOnScreen` | 0 a 256 | 64 | Configurações > Render > Decalques | zero |
| `decalsSkinned` | 0 ou 1 | 0 | Configurações > Render > Decalques | zero |

Desligado por padrão.

## 7. Inspector e nós de shader

- **Inspector**: componente `Decalque` com textura, tamanho, prioridade e tempo de vida. Texto PT e EN.
- **Nós de shader**: nenhum. O decalque é componente e passe; a caixa e a posição são do objeto ([044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 036).

## 8. Guia de uso e ajuda

**Guia (PT):** Escolha a superfície, clique para colar a marca e ajuste o tamanho. Para personagem, marque "Decalque em malha animada" (liga a versão com ossos, mais cara). Mantenha poucas marcas grandes em vez de muitas pequenas.

**Ajuda (PT):** "Decalque: uma marca colada numa superfície. Desligado, não custa nada. Em personagem animado, custa mais."

**Ajuda (EN):** "Decal: a mark stuck to a surface. Off, it costs nothing. On an animated character, it costs more."

## 9. Testes

- **Unidade** (`tests/test_decal_batch.cpp`): (a) decalque fora da caixa não escreve pixel; (b) decalque com ossos reescreve a matriz quando o osso se move; (c) lista cheia descarta o mais antigo. **Falha antes:** tipo inexistente.
- **Selftest do editor**: cola um decalque em um cubo, gira o cubo e confere se a marca acompanha.
- **Teste que abre a engine**: `ToolEditor.exe --project <teste> --console-server` + `console_client.py`, com `play`, `decal.stamp <alvo> <x,y,z> <tamanho>` (**a criar** neste lote, em `apps/editor/console_render_cmds.cpp`) e `view.screenshot`, com `settings.set decalsEnabled 1` e `0`. Critério: pelo menos 300 pixels de diferença na área da marca; desligado igual ao baseline.
- **Tempo de GPU**: com 0, 16 e 64 decalques na tela (`console_commands_perf.hpp:104`).

## 10. Orçamento (RX 6500 XT 8 GB) — **META, não medido**

- Memória: textura de decalque de 512² RGBA8 = 1 MiB cada; 64 = 64 MiB. Meta: usar atlas para dividir. **Não medido.**
- Tempo: meta de 0,3 ms com 16 decalques na tela. **Não medido.**

## 11. Riscos, limites e como reverter

- **Caixa grande demais** cobre a tela inteira; a conta é pixels × decalques. Limite de tamanho no editor.
- **Normal mesclada** em G-buffer "precisa" dá resultado errado (Unity avisa). Mitigar: o decalque só mescla normal quando o usuário liga.
- **Decalque em malha animada** sem ossos atravessa a pele; é o caso que a opção C resolve, com custo de CPU.
- **Como reverter**: `settings.set decalsEnabled 0`.

## 12. Dependências

- **Depende de:** nada obrigatório. Opcional: plano 034 (marca de textura pintada) e 035 (cor de vértice), ambos reprovados nesta sentença; sem eles, o decalque usa textura comum.
- **Quem é afetado** (devolvido ao planejador): `frame_graph.hpp` (novo passe), G-buffer (ordem de passes), `rig.hpp` (decalque com ossos), Shader Nodes (sem nó; [044](044_NOS_DE_SHADER_DOS_RECURSOS.md), item 036). Mexe no caminho de desenho: **avisar o planejador de desempenho antes**.
- **Leis:** 3, 13, 34, 47, 56 (teste que falha antes, seção 9), 74, 136.

## Não verificado (resumo)

- Que a pele do rig é deformada na CPU (o processo 120 diz; eu não li `engine/anim`).
- Formato do G-buffer: verificado em `deferred_gbuf.hlsl:63` (RGBA16F, normal em octaedro). Não verificado: o formato em OpenGL (modo compatível).
- Números de VRAM e de tempo (metas).
- O comando `decal.stamp`, que ainda não existe.
