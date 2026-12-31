# Plano 033 — Céu HDRI (imagem de céu em alta faixa dinâmica)

Autor: Flow. Status: **APROVADO pelo Juiz na segunda rodada (processo 120, 31/12/2026)**: `STBI_NO_HDR` confirmado; `stbi_loadf` conferido no `third_party/stb/stb_image.h` do projeto; `skySource` é o dono único (decisão 4).
Fontes: `docs/processos/120_RECURSOS_DA_LIGHT_PRISM.md` (decisão 4: dono único do céu com `skySource`; resposta "não" para EXR).

## 1. Resumo

Hoje o céu é um cubo de seis imagens de 8 bits. Uma imagem HDRI (`.hdr`) guarda o brilho real do sol e
das nuvens. Este plano cria a escolha "imagem HDRI" para o céu, e mantém o cubo de hoje como padrão.

Para o usuário: escolhe um arquivo `.hdr` em "Céu > Imagem HDRI" e o céu troca. Sem arquivo, o céu de hoje.

## 2. Mapa do dado (de ponta a ponta)

| Etapa | Arquivo e linha (conferidos) | Situação |
|---|---|---|
| Ajustes do céu | `apps/editor/skybox.hpp:30-34` (`struct SkyboxSettings`: `enabled`, `face[6]`, `solid[4]`) | existe |
| JSON da cena | `apps/editor/project.hpp:1037-1050` (`saveSkybox`/`loadSkybox`, chave raiz `"skybox"`, `image0..5`, `solid0..3`) | existe; **não existe** `sky.hdri.*` nem `render.sky.*` |
| Escolha do céu (dono único) | `SkyboxSettings` ganha `skySource` (`solid`, `hdri`, `atmosphere`), no fim da struct | **falta**; `atmosphere` é do plano 039 |
| Leitura do HDR | `apps/editor/image_io.cpp:14-17`: `STB_IMAGE_IMPLEMENTATION`, `#define STBI_NO_HDR` (linha 17) | **a linha 17 desliga o `.hdr`**; ver seção 5, passo 1 |
| Leitor | `third_party/stb/stb_image.h` (usado por `image_io.cpp`) | **conferido:** `stbi_loadf` existe no arquivo do projeto (10 ocorrências no arquivo, `git grep -c`) |
| Passe de céu na GPU | `engine/render/include/tool/render/gpu_renderer.hpp:217`, `:241-248` (`skyWanted_`, `skyboxAvailable`), `:649` (comentário do passe) | existe; linha 1165 do arquivo (perto do limite, lei 13) |
| Shader atual | `assets/shaders/hlsl/skybox.hlsl` (cabeçalho, linhas 8-12): cubo em RGBA8 sRGB, alvo `RGBA8_SRGB`; o VS vem de `ssao.hlsl` (`VSMain`, linha 19; `skybox.hlsl:13` só cita) | existe |
| Shader novo | `assets/shaders/hlsl/sky_hdri.hlsl` (arquivo novo) | **falta** |
| Chamada | `apps/editor/editor_render_scene.cpp:556` (`ed.skyActive()`, `ed.gpu.skyboxAvailable()`) | existe |
| EXR | **não entra** (resposta do coordenador). Sem biblioteca de EXR no projeto | — |

Conferido e corrigido: a sentença dizia que `STBI_NO_HDR` não estava definido. **Está definido** em
`apps/editor/image_io.cpp:17` (o editor compila o stb ali). A busca anterior só olhou a cópia do SDL3.

## 3. Bits e registradores

- Nenhum bit de material: o céu é global.
- `sky_hdri.hlsl`: textura do HDRI em `t0` (é um shader próprio, sem conflito com `pbr.hlsl`); amostra
  `SampleLevel` com `linear`. Conferir com `tools/shaders/check_bindings.py`.

## 4. Estudo de técnicas

**A. Panorama equiretangular `.hdr` lido no shader (escolhida).** Textura 2:1 em RGBA16F; a direção do raio
vira longitude e latitude. Custo: 1 leitura por pixel de céu. Memória: 2048x1024 RGBA16F = 16 MiB (conta exata:
2048 x 1024 x 8 bytes); 4096x2048 = 64 MiB (o teto `maxSize` 4096 custa isso; por isso o padrão é 2048).

**B. Cubo em float (6 faces RGBA16F).** 6 x 1024² x 8 B = 48 MiB. Exige conversão offline. Descartada.

**C. Céu analítico (Hosek e Wilkie, SIGGRAPH 2012, https://cgg.mff.cuni.cz/projects/SkylightModelling/;
Bruneton e Neyret, EGSR 2008, https://hal.archives-ouvertes.fr/inria-00288758).** É o plano 039, não este.
Preprints não lidos; só o resumo da busca.

Escolha: **A**. Formato: só `.hdr` (RGBE), lido pelo `stb_image`. EXR: não.

## 5. Implementação passo a passo

Dono: `engine/render` (passe de céu) e `apps/editor/skybox.hpp` (ajustes). Leitura do `.hdr` em
`engine/render/src/sky_hdri.cpp` (arquivo novo), com o caminho vindo do editor.

1. **Liberar o `.hdr`.** Apagar `image_io.cpp:17` (`#define STBI_NO_HDR`). Efeito: o stb do editor passa a
   incluir o leitor de `.hdr` (código maior no executável). **Medir o tamanho do `ToolEditor.exe` antes e depois**
   (lei 74). **Não medido.**
2. **Leitura.** `sky_hdri.cpp`: `stbi_loadf` devolve `float` RGB. Falha: aviso `TOOL-xxx` com o caminho, e o céu
   volta ao modo `solid` (lei 136).
3. **Upload.** RGBA16F (convertido de float). Acima de 4096x2048, reduz com aviso.
4. **Shader.** `sky_hdri.hlsl` (PS; VS de `ssao.hlsl`). Direção do raio (base da câmera, como `skybox.hlsl`) →
   `longitude = atan2(d.x, d.z)`, `latitude = asin(d.y)` → UV → `SampleLevel(linear, uv, 0)`. Saída linear;
   alvo `RGBA8_SRGB`, como `skybox.hlsl` (linhas 8-12).
5. **Escolha do passe (dono único).** `SkyboxSettings.skySource`: `solid` usa o cubo de hoje; `hdri` usa
   `sky_hdri.hlsl`; `atmosphere` é do plano 039. Um passe por quadro, nunca dois. Sem mudança na API
   `skyboxAvailable`.
6. **Exposição.** O céu HDR passa pela exposição e pela curva de tom, como a cena (`apps/editor/settings_model.hpp:174`, tone mapping).
   Ordem combinada com 040 (exposição) e 032 (correção de cor): ver seção 12.
7. **CPU.** `applySkybox` (`apps/editor/skybox.hpp`) com `hdri`: cor sólida e aviso `TOOL-xxx`.
8. **Espelho OpenGL.** Gerado por `tools/shaders/build_glsl.py`. RGBA16F em OpenGL **não verificado**.
9. **Editor.** Campo "Céu" com opções "Cores ou imagens", "Imagem HDRI" e (plano 039) "Atmosfera", no painel de cena.
   Texto em `pt-BR.json` e `es.json`.

## 6. Configurações (chaves reais)

Todas no objeto `skybox` do JSON da cena (`project.hpp:1037`), que já existe:

| Chave | Faixa | Padrão | Onde |
|---|---|---|---|
| `skybox.skySource` | `solid`, `hdri`, `atmosphere` | `solid` | painel de cena |
| `skybox.hdri` (caminho `.hdr`) | texto | vazio | painel de cena |
| `skybox.hdriIntensity` | 0 a 8 | 1 | painel de cena |
| `skybox.hdriRotation` | 0 a 360 graus | 0 | painel de cena |
| `skybox.hdriMaxSize` | 512, 1024, 2048 ou 4096 | 2048 | painel de cena |

Console: **não há** comando de céu hoje (`settings.*` não tem essas chaves). Se o João quiser, entram na
tabela de `console_settings.hpp`, que hoje cobre só `RenderSettings`: mudança a aprovar. Vazio = custo zero.

## 7. Inspector e nós de shader

Propriedade da **cena** (céu global), no painel de cena. Não é de objeto. Nó de Shader Graph: não.
Narrative: não.

## 8. Guia de uso

Português simples: um HDRI é uma foto de céu que guarda a luz de verdade, com sol forte e nuvem com
detalhe. Escolha o arquivo `.hdr` e o céu troca. "Intensidade" muda o brilho; "Girar" muda o lugar do sol.

Ajuda PT:
> **Céu HDRI.** Uma foto de céu com a luz real (formato .hdr). Escolha o arquivo e o céu troca. Intensidade
> muda o brilho. Girar muda onde fica o sol. Sem arquivo, usa o céu de imagens comuns.

Ajuda EN:
> **HDRI sky.** A sky photo with real light (.hdr format). Pick the file and the sky changes. Intensity
> changes brightness. Rotation moves where the sun is. Without a file, the standard sky is used.

Exemplo (**não compilado**): `cena.skybox.skySource = "hdri";` — a sintaxe depende do plano 019.

## 9. Testes (com valores esperados)

- **Unidade `tests/test_sky_hdri.cpp`** (novo; lista de `tests/CMakeLists.txt`). **Deve falhar antes**:
  (a) direção (0,1,0) lê a linha de topo (latitude 90°);
  (b) costura em longitude ±180°: diferença de no máximo 1/255 entre pixels vizinhos;
  (c) `.hdr` inválido gera aviso `TOOL-xxx` e `skySource` volta para `solid`;
  (d) `skySource` desconhecido (ex.: `"nuvem"`) cai em `solid` com aviso.
- **Teste de leitura do `.hdr`** (com `image_io.cpp:17` apagado): um `.hdr` de 4x2 com valor 4,0 é lido como
  4,0 (não 1,0 de 8 bits).
- **Selftest** (`apps/editor/selftest_render.cpp`): o céu mostra o valor do pixel na direção dele.
- **Teste que abre a engine (não medido).** Roda com `ToolEditor.exe --project <teste> --console-server` e `tools/console_client.py` (mesmo caminho do plano 024). Cena de teste própria (não "Meu Jogo2"): `play`,
  `view.screenshot` com `solid`, com `hdri` e com intensidade 2. Critério: com `hdri`, o pico de luminância
  linear do céu passa de 1,0 (o cubo não passa); com `solid`, imagem igual à de antes (diferença zero).
- **Tamanho do executável (lei 74).** Antes e depois de apagar `image_io.cpp:17`. **Não medido.**
- **Tempo de GPU (meta).** 60 quadros, 1280x720, HDRI 2048x1024 contra cubo: custo igual ou menor. **Não medido.**

## 10. Orçamento para RX 6500 XT 8 GB

**META, não medido.** HDRI 2048x1024 RGBA16F: 16 MiB. 4096x2048: 64 MiB (teto). Cubo de 8 bits atual: pequeno.

## 11. Riscos, limites e como reverter

- EXR não é lido: aceitar só `.hdr`.
- HDRI muito claro estoura sem exposição: passa pela exposição (passo 6).
- Costura no meridiano: teste (b).
- O céu HDR não ilumina a cena sozinho (IBL é plano próprio).
- CPU sem HDRI: cor sólida e aviso.
- Reverter: `skybox.skySource = "solid"`; o cubo volta.

## 12. Dependências e devoluções

- **Plano 039 (céu e atmosfera), decisão 4:** um dono só, `skySource`. 033 cria a escolha e o caminho da
  imagem; 039 acrescenta `atmosphere`. Nenhum passe duplicado.
- **Devolvido ao planejador do renderizador (plano 03):** `gpu_renderer.hpp` tem 1165 linhas, perto do
  limite de 1.200 (lei 13). O passe novo vai em arquivo próprio; o planejador do 03 confirma o lugar.
- **Devolvido ao planejador de editor:** `image_io.cpp:17` muda o leitor do editor (passo 1).
- **Planos 040 (exposição) e 032 (correção de cor):** ordem da luz do céu.
- **Plano 024 e IBL:** o reflexo depende do IBL; plano próprio.
- **Narrative e Shader Nodes:** não mudam.

Leis: 3 (um dono: `skySource`), 13 (`gpu_renderer.hpp` perto do limite; código novo em arquivo próprio), 47 e 56
(teste que falha antes), 74 (medir o executável e o tempo), 136 (aviso `TOOL-xxx`).

## 13. Não verificado

- Tamanho do executável com o leitor de `.hdr` (passo 1).
- RGBA16F em OpenGL pelo espelho 430.
- Categoria de tela para as chaves do céu.
- Todos os números de MiB são contas; o desempenho é meta.
