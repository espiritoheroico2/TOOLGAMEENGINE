# Plano 026 — Dispersão de luz (halo, brilho espalhado e dispersão espectral)

Autor: Flow. Status: **APROVADO pelo Juiz (processo 120, 31/12), com as correções da sentença.**
Fontes de leitura: processo 120 (item 5, "falta"), `docs/planos/MODELO_DE_PLANO.md`.

## 0. Escopo decidido (resposta do coordenador)

O item do pedido se chama "dispersão de luz". Ele pode significar três coisas diferentes:

1. **Halo e brilho espalhado** em volta de fontes muito claras (o "glow" de lente e de sol). Este plano
   assume essa leitura.
2. **Dispersão espectral** (um prisma separa a luz em cores). Parte deste plano cobre isso, mas como
   opção, porque é cara e rara em jogo.
3. **Raios de luz no ar** (espalhamento volumétrico). Isso já é o item 22 (plano 041). **Não** é este.

Decisão: halo primeiro (1). A separação espectral (2) entra como opção no mesmo plano. Raios no ar (3) são o plano 041. Não há dúvida aberta.

## 1. Resumo

Quando uma luz é muito forte, a imagem deveria mostrar um halo colorido em volta dela. Hoje a engine
tem um bloom simples e uma aberração cromática de câmera. Este plano acrescenta um halo multi-escala
(e, como opção, separação espectral) sem mexer no resto. Para o usuário: ele aumenta "Halo" em
Post Processing e a luz do sol ganha um brilho espalhado.

## 2. Hoje no código

| Dado | Produz | Consome | Situação |
|---|---|---|---|
| aberração cromática (RGB separado na borda) | `engine/render/include/tool/render/postfx.hpp:47-48` (`chromatic`, `chromaticOffset`) | `assets/shaders/hlsl/postfx.hlsl` (cabeçalho cita a mesma matemática) | **existe**: não é dispersão espectral de luz, é defeito de lente simulado |
| bloom | `engine/render/include/tool/render/bloom.hpp:16` (`applyBloomRgba8`, CPU, threshold e strength) e `assets/shaders/hlsl/bloom.hlsl` | Settings > Post Processing ("Bloom") | **existe**: gaussiana 9 taps (`bloom.hpp:43`), um nível só |
| halo de tom | não há | — | **falta** |

Observação: a aberração de `postfx.hpp:47` desloca os canais na borda da imagem. Ela não cria o halo em
volta de uma fonte brilhante, então não resolve o item.

## 3. Estudo de técnicas

**A. Bloom multi-escala (pirâmide de borrões somados).** Reduz a imagem em 5 a 6 níveis, borra cada um e
soma com peso. Custo: cerca de 2 passes por nível, em resolução cada vez menor (soma total perto de 1,33
vezes o custo do nível 0). Memória: a pirâmide, uns poucos MB em 1080p. Qualidade: halo largo e suave.
Fonte: técnica clássica de Kawase (GDC 2003, "Frame Buffer Postprocessing Effects") — **não aberta nesta
sessão** (a fonte está como citação de memória; conferir antes de publicar).

**B. Halo com estrela (glare) por raios direcionais.** Quatro ou seis direções de borrão a partir das
fontes brilhantes. Custo: alto por causa das direções. Qualidade: efeito de lente bonito, mas marcado.
Fonte: **não pesquisada** nesta sessão.

**C. Dispersão espectral por três amostras (RGB com deslocamento radial).** Lê o halo em três raios
diferentes, um por canal. Custo: 3 leituras por pixel do halo. Qualidade: a cor de prisma. Memória: 0.
É o que o `postfx.hlsl` já faz para a borda; estender para o halo é barato, mas é efeito de gosto.
Fonte: a mesma matemática de `postfx.hpp:47-48`, conferida no código.

Escolha: **A** como halo principal; **C** como opção "Separação espectral" (desligada por padrão).
Descartada **B**: custo alto para um efeito de estilo, sem caminho claro na RX 6500 XT.

## 4. Técnica escolhida e por quê

**A + C opcional.** A pirâmide é o padrão de mercado para halo, e reaproveita a estrutura de bloom que já
existe. C é barato e cabe no mesmo passe final. B fica de fora.

## 5. Implementação passo a passo

Nasce em `engine/render` (nova `engine/render/include/tool/render/glare.hpp`, para não crescer `bloom.hpp`).

1. **Parâmetro.** `struct Glare { bool enabled = false; float strength = 0.f; float threshold = 1.f; float spectral = 0.f; };`
   em `glare.hpp`. Padrões = sem efeito (lei: igual ao de hoje).
2. **CPU.** `applyGlareRgba8` seguindo a forma de `applyBloomRgba8` (`bloom.hpp:16`), usada no caminho de
   software. Mesma matemática do GPU, para a imagem sair igual nos dois caminhos.
3. **Shader.** Novo `assets/shaders/hlsl/glare.hlsl` com três passes de tela cheia: reduz, borra (horizontal
   e vertical) e soma no `postfx`. O VS é o de tela cheia de `ssao.hlsl` (cabeçalho do arquivo).
4. **Ordem (global, sentença do processo 120).** O halo é calculado depois do `Bloom` e somado no `PostFx`, que segue como último passe de cor: Bloom -> Upscale -> Fxaa -> PostFx(+Glare). O `postfx.hlsl`
   recebe o halo como `Src` extra; **não** mudar a ordem de `postfx_pass.cpp:14-19`.
5. **Cbuffer.** `GlareCB` pequeno (16 a 32 B). Sem mexer em `PostFxCB`.
6. **Pirâmide.** Alvos em `RGBA16F` (HDR) quando a engine já usa HDR; senão `RGBA8_SRGB` com aviso
   `TOOL-Wxxx`. **Não verificado** qual formato o pós-processo usa hoje.
7. **Vulkan, D3D12, OpenGL.** Mesmo HLSL; OpenGL pelo espelho 430 (`tools/shaders/build_glsl.py`).
8. **Editor.** Campos no Settings > Post Processing, perto de "Bloom". Textos em `pt-BR.json` e `es.json`.

Fallback: sem `enabled`, nenhum passe novo é criado (custo zero, não só `strength = 0`).

## 6. Configurações

| Nome no JSON (proposto) | Faixa | Padrão | Onde |
|---|---|---|---|
| `postprocess.glare.enabled` | liga/desliga | desligado | Settings > Post Processing |
| `postprocess.glare.strength` | 0 a 2 | 0.5 | Settings > Post Processing |
| `postprocess.glare.threshold` | 0 a 4 (acima de 1 é HDR) | 1.0 | Settings > Post Processing |
| `postprocess.glare.spectral` | 0 a 1 | 0 | Settings > Post Processing ("Separação espectral") |

Desligado = custo zero: o passe nem é criado.

## 7. Inspector e nós de shader

Efeito global de câmera: **não** vai no Inspector de objeto. Vai em Settings e no `PostFx` local da câmera
(campo `glare` em `PostFx`, mesmo padrão de `chromatic`). Nó de Shader Graph: não.

## 8. Guia de uso

**Português simples.** O halo é o brilho que aparece em volta de uma luz muito forte. Ligue "Halo", e
ajuste a força. "Separação espectral" dá cor de prisma nesse brilho: use com moderação.

Ajuda PT:
> **Halo.** Faz as luzes fortes espalharem brilho em volta, como uma lente real. Ligado e com força 0,5
> é um bom ponto de partida. O limiar diz a partir de qual brilho a luz começa a espalhar.

Ajuda EN:
> **Glare.** Makes very bright lights spread light around them, like a real lens. Start at strength 0.5.
> Threshold sets the brightness where spreading starts.

Exemplo (**não compilado**): `camera.postfx.glare.strength = 0.5;`

## 9. Testes

- **Unidade.** `tests/test_glare.cpp`: (a) `enabled = false` não cria passe; (b) a pirâmide tem 5 níveis
  com tamanho que cai pela metade; (c) a versão CPU e a GPU batem em um pixel de teste (tolerância 1/255).
  **Deve falhar antes** (arquivo não existe).
- **Selftest.** `apps/editor/selftest_render.cpp`: cena com uma luz muito forte; a média de luminância em
  um anel a 40 px do centro sobe com `strength > 0`.
- **Teste que abre a engine (não medido).** `ToolEditor.exe --project "Meu Jogo2" --console-server`,
  `tools/console_client.py`: `play`, `view.screenshot` com `glare.enabled` em desligado e ligado,
  `settings postprocess.glare.*`. Critério: com desligado, imagem igual à de antes; com ligado, halo com
  luminância acima de 5% do fundo a 40 px do centro.
- **Tempo de GPU.** Medir 60 quadros com e sem halo. Meta: abaixo de 0,35 ms em 1280x720 na RX 6500 XT.
  **META, não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** Pirâmide de 5 níveis: memória por volta de 4 MB em 1080p RGBA16F. Custo: a confirmar.

## 11. Riscos, limites e como reverter

- **Risco:** halo "sujo" com luzes pouco acima do limiar. Mitigação: limiar com padrão 1.0.
- **Risco:** a cor espectral parecer defeito. Mitigação: opção desligada por padrão.
- **Risco:** o formato da pirâmide não ser HDR. Mitigação: aviso `TOOL-Wxxx`, não silêncio (lei 136).
- **Limite:** não é raio de luz no ar (isso é o plano 041).
- **Reverter:** `postprocess.glare.enabled = false`; apagar `glare.hpp` e o passe.

## 12. Dependências de outros planos

- **Plano 032 (correção de cor):** o `postfx` é o mesmo passe final; a ordem tem de ser combinada.
- **Plano 041 (raios de luz):** cuidado para não duplicar a luz no ar.
- **Plano 03 de docs/planos (renderizador):** dono da ordem de passes.
- **Narrative e Shader Nodes:** não mudam.

Leis: lei 13 (`bloom.hpp` não cresce; código novo em `glare.hpp`), lei 47 e 56 (teste que falha antes),
lei 74 (medir), lei 136 (aviso `TOOL-W` em vez de silêncio). **Não verificado:** formato HDR do pós-processo
e a fonte de Kawase (2003).
