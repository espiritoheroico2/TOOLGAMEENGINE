# Plano 032 — Correção de cor (color grading)

Autor: Flow. Status: **APROVADO pelo Juiz (processo 120, 31/12), com as correções da sentença.**
Fontes de leitura: processo 120 (item 12, "parcial: sem LUT, balanço de branco e curvas"), `docs/planos/MODELO_DE_PLANO.md`.

## 1. Resumo

A engine já tem exposição, contraste, saturação, tinta, vinheta e nitidez, e três curvas de tom (ACES,
AgX, Khronos PBR Neutral). Falta o que um artista usa para dar a cara de um jogo: balanço de branco
(quente/frio), curvas de sombra, meio e luz, e uma tabela de cor (LUT) desenhada num programa de
imagem.

Para o usuário: ele ajusta "Temperatura" e "Sombras/Luzes" em Post Processing, ou carrega uma LUT. Tudo
desligado = a imagem sai igual à de hoje.

## 2. Hoje no código

| Dado | Produz | Consome | Situação |
|---|---|---|---|
| exposição, contraste, saturação, tinta, vinheta, nitidez, granulado | `engine/render/include/tool/render/postfx.hpp:35-50` (`struct PostFx`), `applyPostFx` em `postfx.hpp:149` (CPU) | `assets/shaders/hlsl/postfx.hlsl` (cabeçalho: mesma matemática, em float) | **existe** |
| curvas de tom | `Settings > Post Processing > Tone mapping` (`apps/editor/editor_settings_rows.cpp:500-501`); enum em `apps/editor/settings_model.hpp:174` (0 ACES, 1 AgX, 2 Khronos) | `third_party/LightPrism/shaders/Common/Tonemap.hlsli` e cópia em `assets/shaders/lightprism/Common/Tonemap.hlsli` | **existe** |
| balanço de branco | não há | — | **falta** |
| curvas por faixa (sombra, meio, luz) | não há | — | **falta** |
| LUT 3D | não há (busca por `LUT` em `engine/render` e `assets/shaders/hlsl`: sem resultado de LUT) | — | **falta** |

Conferido: o `postfx.hpp` tem os campos listados em 35-50 e a chamada em 149. Não conferido: se o caminho
da GPU (`postfx_pass.cpp`) aplica exatamente a mesma ordem da CPU. Isso é um risco real (seção 11).

## 3. Estudo de técnicas

**A. Ajustes paramétricos (balanço de branco, lift/gamma/gain).** Cada cor recebe um ganho, uma
inclinação e um deslocamento por faixa (sombra, meio, luz). Custo: 1 multiplicação e 1 potência por canal
por pixel, no passe de `postfx` que já existe. Memória: 0. Qualidade: boa para ajuste fino; não captura
curvas complexas. Fonte de referência do modelo: ASC CDL (slope, offset, power) — **não pesquisada nesta
sessão**; conferir antes de publicar.

**B. LUT 3D (tabela de cor 16³ ou 33³).** O artista exporta uma tabela de cor; o shader faz uma leitura
3D trilinear. Custo: 1 leitura de textura 3D por pixel. Memória: 33³ × RGBA8 = 0,14 MB; 16³ = 16 KB.
Qualidade: total, desenhada pelo artista. Fonte: **não pesquisada nesta sessão** (técnica padrão;
conferir antes de publicar).

**C. Curvas de tom (Khronos PBR Neutral, ACES, AgX).** Já existe. Custo: já pago. O Khronos PBR Neutral é
uma curva para cor fiel de produto, com notícia de lançamento (https://gamedev.net/news/khronos-pbr-neutral-tone-mapper-released-for-true-to-life-color-rendering-of-3d-objects-r2733,
aberto pela busca). A especificação no GitHub (KhronosGroup/ToneMapping) **não foi aberta**.

Escolha: **A** (paramétrico, padrão, barato e didático) e **B** (LUT, para quem já tem pipeline de arte).
**C** não muda.

## 4. Técnica escolhida e por quê

A + B, no mesmo passe de `postfx`, com ordem fixa: **exposição → balanço → curvas (A) → LUT (B) →
resto do postfx**. Motivo: A é o que o usuário entende sem tutorial; B é o que o artista usa. A ordem
fixa evita o efeito de duas correções se anulando.

## 5. Implementação passo a passo

Recurso nasce em `engine/render` (novo `engine/render/include/tool/render/color_grade.hpp` e
`color_grade.cpp`), para não crescer `postfx.hpp` (290 linhas, abaixo do limite).

1. **Parâmetro.** `struct ColorGrade { float temperature = 0.f; float tint = 0.f; float lift[3] = {0,0,0}; float gamma[3] = {1,1,1}; float gain[3] = {1,1,1}; std::string lutPath; };`
   Campos **no fim** de `PostFx` (`postfx.hpp`, depois de `chromaticOffset`) com a versão; padrão = identidade.
2. **CPU.** `applyColorGrade` em `color_grade.cpp`, chamada por `applyPostFx` (`postfx.hpp:149`) no mesmo
   ponto da ordem. Identidade = nenhum toque na imagem (lei: custo zero).
3. **GPU.** `assets/shaders/hlsl/color_grade.hlsli` com as mesmas funções; `postfx.hlsl` inclui o arquivo.
   Cbuffer: `PostFxCB` **recebe** os campos novos no fim (conferir tamanho; o `static_assert` do C++ pega erro).
4. **LUT.** Textura 3D `RGBA8`, 16³ padrão, carregada de `.cube` (formato Adobe/Resolve, **proposto**).
   Leitura trilinear no shader com `SamplerState` linear. OpenGL: textura 3D com `GL_TEXTURE_3D` (**não
   verificado** no `RHI` atual).
5. **Ordem.** Mesmo passe `postfx_pass.cpp:14-19`. Sem passe novo.
6. **Vulkan, D3D12, OpenGL.** Mesmo HLSL; espelho 430. LUT 3D: testar nos três backends.
7. **Fallback.** Identidade e sem LUT = nenhuma leitura extra.
8. **Erro de LUT.** Arquivo ruim vira aviso `TOOL-Wxxx` com o caminho, e a LUT é ignorada (lei 136).

## 6. Configurações

| Nome no JSON (proposto) | Faixa | Padrão | Onde |
|---|---|---|---|
| `postprocess.grade.temperature` | -1 a 1 | 0 | Settings > Post Processing |
| `postprocess.grade.tint` | -1 a 1 | 0 | Settings > Post Processing |
| `postprocess.grade.lift` (R, G, B) | -0,5 a 0,5 | 0, 0, 0 | Settings > Post Processing |
| `postprocess.grade.gamma` (R, G, B) | 0,2 a 3 | 1, 1, 1 | Settings > Post Processing |
| `postprocess.grade.gain` (R, G, B) | 0 a 3 | 1, 1, 1 | Settings > Post Processing |
| `postprocess.grade.lutPath` | caminho | vazio | Settings > Post Processing |
| `postprocess.grade.lutStrength` | 0 a 1 | 1 | Settings > Post Processing |

Identidade = custo zero.

## 7. Inspector e nós de shader

Efeito de **câmera** (e global): vai no `PostFx` da câmera e em Settings. Não vai no Inspector de objeto.
Nó de Shader Graph: não. Narrative: não.

## 8. Guia de uso

**Português simples.** A correção de cor muda o clima da imagem. "Temperatura" esquenta ou esfria. "Sombras"
(lift), "meio" (gamma) e "luzes" (gain) mexem em faixas de brilho. Para o resultado de um estúdio, carregue
uma LUT (uma tabela de cor que o artista exportou).

Ajuda PT:
> **Correção de cor.** Esquenta ou esfria a imagem e ajusta sombras, meios-tons e luzes. Tudo no zero deixa
> a cor como ela é. Uma LUT (arquivo .cube) aplica o visual de um artista; a força diz quanto dela entra.

Ajuda EN:
> **Color grading.** Warms or cools the image and adjusts shadows, midtones and highlights. All zero keeps
> the colours as they are. A LUT (.cube file) applies an artist's look; strength sets how much applies.

Exemplo (**não compilado**): `camera.postfx.grade.temperature = 0.2;`

## 9. Testes

- **Unidade.** `tests/test_color_grade.cpp`: (a) identidade não altera um pixel (diferença zero, 0-255);
  (b) temperatura positiva aumenta R e reduz B; (c) LUT identidade 16³ reproduz a imagem (erro < 1/255);
  (d) `.cube` inválido gera aviso e não quebra. **Deve falhar antes** (arquivo novo).
- **Paridade CPU e GPU.** Mesmo pixel de teste nas duas versões, tolerância 1/255.
- **Selftest.** `apps/editor/selftest_render.cpp`: a LUT identidade não muda a cena.
- **Teste que abre a engine (não medido).** `ToolEditor.exe --project "Meu Jogo2" --console-server`,
  `tools/console_client.py`: `play`, `view.screenshot` com identidade, com temperatura 0,3 e com LUT de
  teste. Critério: identidade igual à imagem de antes; temperatura 0,3 com R médio acima de B médio na área
  de céu; LUT aplicada com diferença média acima de 5/255.
- **Tempo de GPU.** Meta: custo extra abaixo de 0,05 ms com LUT 16³ em 1280x720 na RX 6500 XT. **META, não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** LUT 16³: 16 KB. LUT 33³: 0,14 MB. Custo de GPU: 1 leitura 3D por pixel.

## 11. Riscos, limites e como reverter

- **Risco principal:** a CPU e a GPU aplicarem a ordem de forma diferente, e a imagem mudar entre as
  duas. Mitigação: testes de paridade (seção 9) e a ordem fixa da seção 4.
- **Risco:** LUT com espaço de cor errado (sRGB versus linear). Mitigação: documentar o espaço; o `postfx`
  já trabalha em sRGB na entrada (`postfx.hlsl` cabeçalho).
- **Limite:** sem curvas por canal livres (só lift/gamma/gain); é intencional, para ficar simples.
- **Reverter:** identidade (zerar os campos); remover a LUT.

## 12. Dependências de outros planos

- **Plano 03 de docs/planos (render, dono do `postfx`):** ordem dos passes. **Devolvido**: confirmar a ordem com o plano 03 de docs/planos antes de codar.
- **Plano 033 (céu HDRI):** o céu passa pela correção; ordem a confirmar.
- **Plano 040 (exposição automática):** a exposição automática entra antes destes ajustes.
- **Plano 024/025/026/027:** todos tocam o mesmo `postfx`; a ordem é do 003.
- **Narrative e Shader Nodes:** sem bloco novo.

Leis: lei 13 (`postfx.hpp` com 290 linhas; código novo em `color_grade.*`), lei 47 e 56 (teste antes),
lei 74 (medir), lei 136 (aviso TOOL-W para LUT ruim). **Não verificado:** a fonte de LUT .cube, ASC CDL e a
especificação Khronos (só a notícia foi aberta).
