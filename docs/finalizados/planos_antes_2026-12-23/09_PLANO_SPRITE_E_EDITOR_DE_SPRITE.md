> **Versão antiga**, guardada em 23/12/2026. O plano atual está em [docs/planos](../../planos/09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md).

# Plano: Correção do Sprite Branco (Tarefa A) e Redesenho do Sprite Editor na Raiz do SpriteUI (Tarefa B)

> **23/12/2026: havia uma segunda causa, só na GPU, agora corrigida.** A causa A1 (Inspector) já estava resolvida, mas o Sprite seguia branco em Vulkan, D3D12 e OpenGL: o shader somava 0,5 às opções do material, e com o alfa da textura ligado (bit 23) isso apagava o bit da textura. O teste é o `spriteKeepsTexture`, no `gpu_test`, nas três APIs. O critério "selftest verde nas quatro APIs" nunca tinha sido cumprido: o trecho de GPU era pulado.

> **Estado conferido em 22/12/2026.** A ordem de trabalho atual está no [plano 14](../../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md). O texto abaixo mantém as decisões originais; números de linhas e "pendente" mais antigos valem menos que este quadro.
>
> - Lotes 1A, 1B e 1C: feitos.
> - Falta: 2A (sem `CanvasViewport`, `LayerList` e `ResizeDialog` no SpriteUi); 2B (`sprite_paint.hpp` sem dureza, opacidade do pincel, elipse, redimensionamento bilinear e de canvas); 3A.
> - 2C parcial: `apps/editor/color_popup.hpp:400` usa o `ColorPickerControl`, mas ainda mantém a própria paleta (`color_popup.hpp:264-266`).

> Plano gerado pelo Gemini 4 Neon em 20/12/2026 e revisado pelo Claude. Faz parte da rota [07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md](../07_ROTA_GEMINI_GI_SPRITE_ANIMACAO.md).
> Conferido no codigo pelo Claude: em `InspectorPanel::spriteSection()` o vetor local `char image[256]` vai para `assetRow`, e o callback do combo guarda o ponteiro `buf` (`inspector_panel.hpp:960`). Ele e chamado depois que a funcao terminou, entao a escolha de imagem nunca chega ao `SpriteRenderer`. Essa e a causa principal do Sprite branco.
> Correcao de referencia: `06_SPRITEUI` e `85_SPRITEUI` foram arquivados (resumo no Engine Book, cap. 25); `SPRITEUI_NA.md` continua em `docs/finalizados/` e deve ser lido antes do Lote 1C.


> Documento pronto para `docs/planos/`. Foco em estabilidade, correção pela causa raiz e execução paralela por até 3 agentes **Gemini Hydrogen** com arquivos disjuntos (1 build Release por onda, ~9 min cada).
>
> **Nota sobre referências solicitadas:** os documentos antigos 06 e 85 estão arquivados (ver a correção acima); a arquitetura abaixo baseia-se no código vivo de `third_party/SpriteUi`, em [IMPLEMENTATION_STATUS.md] e em [TOOLENGINE_INTEGRATION_GUIDE.md].

---

## 1. Diagnóstico (arquivo:linha)

### Tarefa A — Sprite renderiza sempre branco

Rastreamento completo do pipeline:
1. **Componente e sincronização:** [components.hpp] — `SpriteRenderer` guarda `texture[256]`, `color[4]`, `flipX/Y`, `sortOrder`, `uvRect`; `syncSpriteMesh()` copia tudo para o `MeshRenderer` derivado (`shape = kSpriteShape = 10`, `shaderMode = 1` Unlit, `doubleSided = true`, `uvTiling`/`uvOffset`, `texture`).
2. **Inspector (QUEBRADO — causa raiz principal):** [inspector_panel.hpp] — em `InspectorPanel::spriteSection()`:
   - **Linhas 2712–2716:** declara `char image[256]` na **pilha** e chama `assetRow(T("Image"), editor::AssetKind::Image, image, sizeof image)`. `assetRow()` ([inspector_panel.hpp]) captura o ponteiro `buf` (`&image[0]`) dentro da lambda `setIndex` do dropdown. Quando `prepare()` termina, `image` é destruído. A comparação `if (imageBefore != image)` é **sempre falsa**, e quando o usuário escolhe uma imagem em `handleEvent()` -> `applyDrop()`, a lambda escreve em **memória de pilha inválida (UB)** e nunca chama `s.setTexturePath(...)`.
   - **Linhas 2725–2735:** o mesmo UB ocorre nos sliders locais `float order`, `cols`, `rows`, `frame`: `slider()` captura `&order`, `&cols`, `&rows`, `&frame` em `c.setF`; arrastar esses sliders escreve em pilha já destruída em vez de alterar `SpriteRenderer`.
   - **Linhas 2742–2747:** a checagem `const bool changed = ...; if (changed && hooks_.syncSprite) hooks_.syncSprite();` compara `before` com `s` **durante `prepare()`**, antes de `handleEvent()` rodar. Como todas as mutações acontecem via callbacks em `handleEvent()`, no `prepare()` seguinte `before` é copiado do `s` já alterado — logo `changed` é **sempre `false`** e `hooks_.syncSprite()` ([editor_workspace_panels.hpp]) **nunca é disparado** pelo Inspector. O `MeshRenderer` derivado permanece eternamente com `texture = ""` (branco).
3. **Carga de textura e Entity Manager (OK):** [project.hpp] e [editor_state.hpp] — `materialFor()` seta `m.alphaBlend = true` para `kSpriteShape` e resolve `albedoMap` via `lib.textureAsync(tex)`. Em [em_sync.hpp], materiais com `alphaBlend` vão para `emCpuList_` (`state = 2`, fila transparente `tdraws_` no `GpuRenderer`), e `texArrived` ([em_sync.hpp]) força re-sync quando a textura assíncrona chega.
4. **Shaders GPU (OK em HLSL e GLSL):** [pbr.hlsl] e [pbr.ps.430.glsl] já aplicam `uvXform` (incluindo tiling negativo para flip), `shaderMode == 1` (Unlit) e `texAlphaBlend` (bit 23 = `8388608u`).
5. **Renderer Software / CPU (QUEBRADO — causa raiz secundária):** [soft_renderer.hpp]:
   - **Linha 437:** separa fila transparente apenas por `mat.opacity < 1.f`, ignorando `mat.alphaBlend` (sprites com `opacity == 1.f` entram na fila opaca sem alfa).
   - **Linha 429:** backface culling ignora `mat.doubleSided` (sprites espelhados/rotacionados somem).
   - **Linhas 705–709:** `rasterize()` amostra `mat.albedoMap->texel(uu, vv, tx)` **sem** aplicar `mat.uvTiling` / `mat.uvOffset` (quebrando flip e spritesheet) e ignora `tx[3] / 255.f` quando `mat.alphaBlend` está ativo.
   - **Linhas 717–890:** `shade()` ignora `mat.shaderMode == 1` (Unlit), iluminando sprites como PBR com sol/IBL.
6. **Visão Game:** [editor_view_panels.hpp] apenas exibe o buffer de `ed.renderView(cam, ...)` — sem bug próprio; herda o `MeshRenderer` sem textura do bug #2 e as faltas do `SoftRenderer` do bug #5.

### Tarefa B — Sprite Editor atual e lacunas no SpriteUI

1. **Editor desenha controles na mão:** [sprite_editor_panel.hpp] usa `view::ShapeList` (retângulos/linhas/texto crus) para ferramentas, 4 barras RGBA minúsculas + 8 swatches fixos, sliders improvisados e layout rígido de `tool_editor_shell.hpp` (`bottomOpenH = 96px`).
2. **ColorPicker fragmentado:** `third_party/SpriteUi` já possui [ColorPicker.hpp] (`ColorPickerControl` HSV + alfa + HEX, sem paleta/swatches nem roteamento de ponteiro integrado), enquanto [color_popup.hpp] duplica 48 swatches HSV, HEX `TextField` e arrasto de alfa dentro do editor.
3. **Motor de pintura incompleto:** [sprite_paint.hpp] só tem carimbo duro quadrado/redondo (`size 1..32`), sem dureza (*hardness*), sem opacidade de pincel, sem traço *pixel-perfect*, sem ferramenta Elipse, sem Seleção/Mover, sem `resizeBilinear` e sem `resizeCanvas` com âncora 3×3 (só `resizeNearest` 0.5x/2x e `cropImage`).

---

## 2. Causas Raiz

- **Causa Raiz A1 (`inspector_panel.hpp:2700-2750`):** `spriteSection()` passa endereços de variáveis locais da pilha (`image`, `order`, `cols`, `rows`, `frame`) para callbacks executados fora do escopo (`handleEvent()`), e verifica `changed` durante `prepare()` em vez de disparar `hooks_.syncSprite()` nos callbacks de escrita. Resultado: a textura escolhida no Inspector nunca chega ao `SpriteRenderer` nem ao `MeshRenderer`, deixando o quad branco em Scene e Game.
- **Causa Raiz A2 (`soft_renderer.hpp:429,437,705-709,717`):** o backend Software não implementa o contrato de material de sprite (`alphaBlend`, `doubleSided`, `uvTiling`/`uvOffset`, alfa de texel e `shaderMode == 1` Unlit).
- **Causa Raiz B (`third_party/SpriteUi` vs `apps/editor/sprite_editor_panel.hpp`):** faltam widgets reutilizáveis de autoria 2D na raiz do `SpriteUi` (ColorPicker completo com paleta/swatches, Toolbar, LayerList, CanvasViewport com zoom/pan/grade, ResizeDialog modal com âncora 3×3), forçando o editor a desenhar UI ad-hoc sem composição nem testes unitários de UI.

---

## 3. Arquitetura Proposta

### Tarefa A — Fluxo corrigido de Sprite

- **Inspector (`inspector_panel.hpp`):**
  - Substituir `assetRow` de pilha por `assetRowStr` ([inspector_panel.hpp]), chamando `s.setTexturePath(v)` + `sync()` diretamente no callback.
  - Substituir ponteiros de pilha `order`/`cols`/`rows`/`frame` por setters explícitos que escrevem direto em `SpriteRenderer` (com `clamp` e `std::lround`) e chamam `sync()`.
  - Criar helper local `auto sync = [this] { if (hooks_.syncSprite) hooks_.syncSprite(); };` e encadeá-lo em **todo** controle da `spriteSection()` (Image, Color, Alpha, Flip X/Y, Pivot, Order, Columns, Rows, Frame, Anim), eliminando o bloco morto `if (changed ...)`.
  - Após `hooks_.syncSprite()`, garantir `ed.requestViews()` e invalidação de cache de material/textura se o caminho mudou (já coberto por `h.syncSprite` em [editor_workspace_panels.hpp], conferindo que `ed.requestViews()` é chamado).
- **SoftRenderer (`soft_renderer.hpp`):**
  - Fila transparente: `(mat.opacity < 1.f || mat.alphaBlend) ? pendingT_ : pending_`.
  - Culling: `if (!mat.doubleSided && r.area * detSign >= 0.f) continue;`.
  - Amostragem UV: aplicar `u = uu * tilingX + offX`, `v = vv * tilingY + offY` (com wrap/clamp consistente com `pbr.hlsl:236`) e multiplicar alfa por `tx[3] / 255.f` quando `mat.alphaBlend` for verdadeiro (com `discard` se `alpha < 0.004f`).
  - `shade()`: quando `mat.shaderMode == 1` (Unlit), retornar `albedo + emissive` direto (mesma equação de `pbr.hlsl` e `pbr.ps.430.glsl`).

### Tarefa B — Controles na raiz do `third_party/SpriteUi` + Composição no Editor

Todos os novos controles seguem o padrão puro do SpriteUI (`namespace ToolEngine::SpriteUi::Widgets`, zero dependência de SDL/RHI, estado + layout + `Build*Items` gerando `UIRenderItem`, comentários em Português ASCII, testes headless em `third_party/SpriteUi/tests/`):

1. **`Widgets::ColorPicker` evoluído (+ absorção de `color_popup.hpp`):**
   - Estender `ColorPickerControl` em `third_party/SpriteUi/include/SpriteUi/Widgets/ColorPicker.hpp` com:
     - `ColorPalette` embutida (swatches padrão + slots customizáveis do usuário, adicionar/remover cor atual, seleção por clique).
     - Roteamento de ponteiro completo no próprio widget (`OnPointer(PointerEvent)` cobrindo quadrado SV, barra Hue, barra Alpha e grade de swatches) + edição HEX (`#RRGGBB` / `#RRGGBBAA`).
     - Modo **inline** (barra inferior do Sprite Editor) e modo **popup** (usado por [color_popup.hpp], que passa a ser um invólucro fino de 1 arquivo sem lógica duplicada).
2. **`Widgets::Toolbar` (novo):**
   - Barra vertical ou horizontal com grupos, ícones/rótulos curtos, badge de atalho (`B`, `E`, `G`, `I`, `L`, `R`, `O`, `M`, `V`), estado ativo/hover/desabilitado e callback de seleção.
3. **`Widgets::CanvasViewport` (novo):**
   - Estado e matemática de viewport 2D: `zoom` (`0.25x..64x`, com zoom ancorado no cursor), `pan`, `screenToPixel`/`pixelToScreen`, geração de `UIRenderItem` para fundo checkerboard de transparência, grade de pixels automática (`zoom >= 4.f`), moldura do canvas, cursor de tamanho do pincel e retângulo tracejado de seleção.
4. **`Widgets::LayerList` (novo):**
   - Lista de camadas reutilizável: linha com toggle de visibilidade (olho), nome, seleção ativa, slider de opacidade (`Elements::Slider`), botões `+`, `-`, `↑`, `↓`, `Merge` e `Flatten`.
5. **`Widgets::ResizeDialog` (novo, sobre `ModalControl`):**
   - Diálogo modal com duas abas (`Image Size` / `Canvas Size`):
     - *Image Size*: largura/altura em pixels (`1..4096`), travar proporção, filtro (`Nearest` / `Bilinear`), presets rápidos (`50%`, `200%`).
     - *Canvas Size*: largura/altura em pixels (`1..4096`), grade de **âncora 3×3** clicável (9 posições), cor de preenchimento (`Transparent` ou cor ativa).
6. **Layout novo do Sprite Editor (estilo Aseprite/Procreate) composto no editor:**
   ```text
   +-----------------------------------------------------------------------+
   | Top Bar: Arquivo | Novo | Salvar | Undo/Redo | Resize... | Zoom | Modo|
   +--------+-------------------------------------------+------------------+
   |Tools   |                                           | Propriedades     |
   |(Toolbar|           CanvasViewport                  | - Pincel:        |
   | vert.):|    (checkerboard, sprite, pixel grid,     |   Tamanho (1..64)|
   | Pencil |     preview de forma/selecao, zoom/pan)   |   Dureza (0..100)|
   | Brush  |                                           |   Opacidade      |
   | Eraser |                                           |   Pixel-Perfect  |
   | Fill   |                                           |   Forma (Sq/Rnd) |
   | Picker |                                           | - Camadas        |
   | Line   |                                           |   (LayerList)    |
   | Rect   |                                           | - Slicing/Pivot  |
   | Ellipse|                                           |   (aba opcional) |
   | Select |                                           |                  |
   | Move   |                                           |                  |
   +--------+-------------------------------------------+------------------+
   | Bottom: ColorPicker (SV + Hue + Alpha + HEX + Paleta) | Frames / Anim |
   +-----------------------------------------------------------------------+
   ```

---

## 4. Etapas Numeradas em Lotes (Paralelização em 3 Ondas)

> **Regra de paralelismo:** dentro de cada onda, os lotes possuem **listas de arquivos estritamente disjuntas** para rodar até 3 agentes **Gemini Hydrogen** simultaneamente. Ao final de cada onda, executa-se **1 build Release** (~9 min) + bateria de testes da onda.

### Onda 1 — Correção do Sprite Branco + Base de Widgets no SpriteUI (3 agentes em paralelo)

#### Lote 1A — Correção do Inspector de Sprite + Selftest de Renderização Não Branca
- **Objetivo:** eliminar o UB de ponteiros de pilha e o `changed` morto em `InspectorPanel::spriteSection()`, garantindo que trocar imagem, cor, alfa, flip, pivô ou recorte no Inspector sincronize imediatamente `MeshRenderer` e renderize a textura real em Scene e Game.
- **Arquivos exatos:**
  - [apps/editor/inspector_panel.hpp]
  - [apps/editor/selftest.hpp]
- **Testes/selftest que provam:**
  - Novo caso em `selftest.hpp`: cria entidade Sprite, aplica textura de exemplo não branca (`textura_xadrez.png` ou PNG sintético RGB `(220, 40, 30, 255)` com borda transparente) simulando seleção pelo `InspectorPanel` (via `assetRowStr` + `hooks_.syncSprite()`), renderiza a câmera principal (visão Game) nos caminhos **GPU** e **Software**, e amostra os pixels centrais verificando `R > 180 && G < 80 && B < 80` (não branco) e pixel fora do recorte transparente preservando o fundo.
  - Teste de regressão de `order`/`cols`/`rows`/`frame` e `flipX` via callbacks do Inspector sem crash/UB.
- **Critério de aceite medido:** `--selftest` 100% verde em D3D12, Vulkan, OpenGL e Software; 0 pixels brancos `(255,255,255)` no centro do sprite texturizado na visão Game.
- **Risco:** baixo. Cuidado para não quebrar captura de `entity` nos lambdas caso a seleção mude entre `prepare()` e `handleEvent()` (sempre validar `w.alive(e)` e `w.get<SpriteRenderer>(e)`).

#### Lote 1B — Paridade do `SoftRenderer` para Sprites
- **Objetivo:** implementar `alphaBlend`, `doubleSided`, `uvTiling`/`uvOffset`, alfa de textura e `shaderMode == 1` (Unlit) no rasterizador CPU.
- **Arquivos exatos:**
  - [engine/render/include/tool/render/soft_renderer.hpp]
- **Testes/selftest que provam:**
  - Validado diretamente pelo selftest do Lote 1A em modo Software (`--api software`), mais verificação de flip horizontal (`uvTiling.x = -1`), recorte de spritesheet (`uvTiling`/`uvOffset`) e canal alfa (`tx[3] == 0` não sobrescreve fundo).
- **Critério de aceite medido:** diferença média por canal ≤ 3/255 entre GPU e Software para sprite Unlit com textura e transparência; sem regressão de tempo de quadro em cena 3D.
- **Risco:** baixo. Atenção a `uvTiling == 0` (fallback `1.f`, idêntico ao `pbr.hlsl:236`) e à ordem de `pendingT_` por `sortOrder` (sprites com `sortOrder` maior desenham por cima).

#### Lote 1C — SpriteUI Raiz: `ColorPicker` (com Paleta/Swatches/HEX/Alfa) e `Toolbar`
- **Objetivo:** evoluir `ColorPickerControl` na raiz do SpriteUI (incluindo paleta de swatches, entrada HEX e interação completa de ponteiro) e criar o widget `Toolbar`.
- **Arquivos exatos:**
  - [third_party/SpriteUi/include/SpriteUi/Widgets/ColorPicker.hpp]
  - [third_party/SpriteUi/src/Widgets/ColorPicker.cpp]
  - `third_party/SpriteUi/include/SpriteUi/Widgets/Toolbar.hpp` (novo)
  - `third_party/SpriteUi/src/Widgets/Toolbar.cpp` (novo)
  - `third_party/SpriteUi/tests/test_color_picker.cpp`
  - `third_party/SpriteUi/tests/ToolbarTest.cpp` (novo)
  - [third_party/SpriteUi/CMakeLists.txt]
- **Testes/selftest que provam:**
  - `ColorPickerTest`: clique/arrasto em SV, Hue, Alpha, clique em swatch, adição/remoção na paleta, parse/formatação `#RRGGBB` e `#RRGGBBAA`, rejeição de HEX inválido, geração de `UIRenderItem` válida.
  - `ToolbarTest`: orientação vertical/horizontal, seleção exclusiva, item desabilitado ignora clique, hit-test e geração de `UIRenderItem`.
- **Critério de aceite medido:** `ctest` em `third_party/SpriteUi` 100% aprovado, 0 avisos em `/W4 /permissive-`, 0 dependências de SDL/RHI no core.
- **Risco:** baixo. Manter compatibilidade binária/API das structs existentes de `ColorPicker.hpp` (campos novos com valores padrão no fim).

---

### Onda 2 — Widgets Avançados no SpriteUI + Motor de Pintura + Limpeza do `ColorPopup` (3 agentes em paralelo)

#### Lote 2A — SpriteUI Raiz: `CanvasViewport`, `LayerList` e `ResizeDialog`
- **Objetivo:** entregar os três controles reutilizáveis que sustentam editores 2D na biblioteca `SpriteUi`.
- **Arquivos exatos:**
  - `third_party/SpriteUi/include/SpriteUi/Widgets/CanvasViewport.hpp` e `third_party/SpriteUi/src/Widgets/CanvasViewport.cpp` (novos)
  - `third_party/SpriteUi/include/SpriteUi/Widgets/LayerList.hpp` e `third_party/SpriteUi/src/Widgets/LayerList.cpp` (novos)
  - `third_party/SpriteUi/include/SpriteUi/Widgets/ResizeDialog.hpp` e `third_party/SpriteUi/src/Widgets/ResizeDialog.cpp` (novos)
  - `third_party/SpriteUi/tests/SpriteEditorWidgetsTest.cpp` (novo)
  - [third_party/SpriteUi/CMakeLists.txt]
- **Testes/selftest que provam:**
  - `CanvasViewport`: ida e volta `screenToPixel`/`pixelToScreen` sob zoom `0.5x..32x` e pan arbitrário (erro < 1e-4), zoom ancorado mantém o mesmo pixel sob o cursor, grade de pixels só emitida quando `zoom >= 4.f`.
  - `LayerList`: toggle de visibilidade, seleção, alteração de opacidade, reordenação com clamp nos limites, eventos de adicionar/remover/mesclar.
  - `ResizeDialog`: bloqueio de fundo via `ModalControl`, trava de proporção (ex.: `64x32` -> `W=128` ajusta `H=64`), seleção das 9 âncoras `(0..2, 0..2)`, confirmação por Enter e cancelamento por Esc.
- **Critério de aceite medido:** `ctest` do `SpriteUi` 100% aprovado, 0 avisos `/W4`, geração de `UIRenderItem` validada pelo `FramePacketValidator`.
- **Risco:** médio (matemática de zoom ancorado e foco de teclado no modal). Mitigado por testes determinísticos em `SpriteEditorWidgetsTest`.

#### Lote 2B — Motor de Pintura Moderno e Resize/Canvas Size (`sprite_paint.hpp`)
- **Objetivo:** implementar pincéis modernos (tamanho `1..64`, dureza `0..1`, opacidade `0..1`, *pixel-perfect*, borracha, balde, conta-gotas, linha, retângulo, elipse, seleção retangular + mover conteúdo) e operações `resizeBilinear` + `resizeCanvas` com âncora 3×3 e Undo/Redo unificado.
- **Arquivos exatos:**
  - [apps/editor/sprite_paint.hpp]
  - [apps/editor/tests/test_sprite_editor_10.cpp]
- **Testes/selftest que provam:**
  - `test_sprite_editor_10`:
    - Pincel com dureza `< 1.f`: centro mais opaco que a borda do raio.
    - Opacidade `0.5f` sobre fundo opaco: mistura alfa correta sem saturação indevida em um único traço (stroke buffer por traço, não acumula sobre o mesmo pixel durante o mesmo arrasto).
    - *Pixel-perfect*: diagonal sem degraus em L redundantes.
    - Elipse contorno/preenchida: simetria nos 4 quadrantes e commit apenas ao soltar.
    - Seleção + Mover: recorta região da camada ativa, desloca `(dx, dy)` com preview e aplica no `commitMove()` reversível por `undo()`.
    - `resizeBilinear`: `2x2` -> `4x4` interpola cores intermediárias; `undo()` restaura `2x2`.
    - `resizeCanvas`: `8x8` -> `16x16` testado nas âncoras Top-Left `(0,0)`, Center `(1,1)` e Bottom-Right `(2,2)`, preservando pixels nas coordenadas exatas e preenchendo a área nova com a cor escolhida; redução (crop) e `undo()`/`redo()`.
- **Critério de aceite medido:** `test_sprite_editor_10` 100% verde; limite de memória de undo/redo respeitado (cap por bytes, ex.: ≤ 64 MB em 32 GB RAM, nunca OOM em sprites 2048×2048).
- **Risco:** médio (evitar acúmulo duplo de opacidade no mesmo traço). Solução pela causa raiz: máscara temporária do traço atual (`strokeAlpha_` por camada) composta sobre o snapshot pré-traço.

#### Lote 2C — Migração de `color_popup.hpp` para Consumidor Fino do SpriteUI
- **Objetivo:** eliminar a lógica duplicada de swatches/HEX/alfa em `apps/editor/color_popup.hpp`, delegando integralmente para o `Widgets::ColorPickerControl` evoluído no Lote 1C.
- **Arquivos exatos:**
  - [apps/editor/color_popup.hpp]
- **Testes/selftest que provam:**
  - Compilação limpa de `InspectorPanel` (único consumidor atual de `ColorPopup`) e execução do `--selftest` sem regressão na edição de cores do Inspector.
- **Critério de aceite medido:** redução líquida de código em `color_popup.hpp` (sem cálculo manual de 48 swatches HSV nem arrasto de alfa duplicado) mantendo 100% da UX no Inspector.
- **Risco:** baixo.

---

### Onda 3 — Composição do Novo Sprite Editor (1 agente, 1 build Release final)

#### Lote 3A — Composição do Novo Layout no Sprite Editor + Roteamento de Modal/Popup
- **Objetivo:** substituir a UI ad-hoc de `sprite_editor_panel.hpp` pela composição dos widgets SpriteUI (barra de ferramentas à esquerda, `CanvasViewport` no centro, propriedades de pincel + `LayerList` + slicing à direita, `ColorPicker` com paleta + animação embaixo, e `ResizeDialog` modal para Image Size / Canvas Size).
- **Arquivos exatos:**
  - [apps/editor/sprite_editor_panel.hpp]
  - [apps/editor/editor_view_panels.hpp]
  - [apps/editor/main.cpp] (registrar `ResizeDialog` / popup do `SpriteEditorPanel` no `gPanelRouter` como camada `Modal`/`Popup`)
- **Testes/selftest que provam:**
  - `--selftest` completo + teste headless de abertura do Sprite Editor, troca de ferramenta via `Toolbar`, alteração de cor no `ColorPicker`, abertura e confirmação do `ResizeDialog` (Canvas Size e Image Size), pintura e salvamento atualizando a textura na cena em tempo real (sem sprite branco).
  - Verificação manual/screenshot em 1920×1080 e 1280×720 garantindo zero sobreposição entre Toolbar esquerda, Canvas central, Propriedades/Camadas direita e Paleta inferior.
- **Critério de aceite medido:**
  - 100% dos controles interativos do Sprite Editor vêm de `third_party/SpriteUi` (nenhuma barra RGBA manual nem botão ad-hoc em `ShapeList`).
  - Frame time do Sprite Editor ≤ 4 ms em RX 6500 XT 8 GB / CPU ociosa quando sem interação (`frame_pacing`).
  - Redimensionar imagem (Nearest/Bilinear) e canvas (9 âncoras) funciona ao vivo, reflete imediatamente na visão Game e suporta Undo/Redo.
- **Risco:** médio (sincronização do tamanho da textura GPU após `resizeCanvas`/`resizeNearest`/`resizeBilinear`). Solução pela causa raiz: ao aplicar resize ou salvar, chamar `ed.lib.invalidate(path)` + `ed.gpu.forgetTexture(oldId)` + re-upload da textura de preview do Sprite Editor e `ed.requestViews()`.

---

## 5. O que Fica para Depois

- **Pincéis texturizados / pressão de mesa digitalizadora** (exige API de pen pressure do SDL3 além de `PointerEvent`).
- **Seleção por laço livre / varinha mágica** (foco inicial é seleção retangular + mover).
- **Modos de mesclagem de camadas** (*Multiply*, *Screen*, *Overlay* — hoje é *Normal* com opacidade por camada).
- **Importação/exportação de paletas `.pal` / `.gpl` / `.ase`** (paleta começa com presets + edição/salvamento em memória/config do editor).
- **Onion skinning avançado com múltiplos quadros coloridos** na tira de animação (mantém-se o preview de animação atual integrado à barra inferior).

---

*O que não foi verificado / riscos:* não rodei build nem testes (modo somente leitura) e os documentos antigos 06 e 85 não foram lidos (arquivados). Risco principal na execução: qualquer outro ponto do editor que leia `SpriteRenderer` sem chamar `syncSpriteMesh()` (ex.: scripts/deserialização já chamam `syncSpriteMesh` em `components.hpp:1323`, mas vale confirmar no Lote 1A se há algum atalho de drag-and-drop de asset direto na viewport que pule `assignSpriteImage`).
