# 46 - Proposta de otimizacao e reducao de codigo da SpriteUI (uso no editor)

Status: PROPOSTA. Nenhum codigo foi alterado. Nenhum build foi executado. Numeros de linha referem-se ao estado do repositorio na data desta analise e podem deslocar.

## 0. Escopo e metodo

- Biblioteca estudada: `third_party/SpriteUi/include/SpriteUi` (Elements/Button, Label, Window, Element; Widgets/Controls; Rendering/DrawList) e `src/Rendering/DrawList.cpp`.
- Uso estudado: `apps/editor/mesh_editor_panel.hpp`, `sprite_editor_panel.hpp`, `hierarchy_panel.hpp`, `assets_spriteui.hpp`, mais as camadas do editor que ficam entre a biblioteca e os paineis: `view_shapes.hpp` (ShapeList), `view_painter.hpp` (ShapePainter, drawPaintList), `sui_panel.hpp` (Canvas), `window_palette.hpp`, `ui_style.hpp`.
- Leitura por partes (Grep + trechos). Contagens abaixo sao de chamadas e argumentos visiveis no codigo, nao medidas de tempo. Todo item de desempenho e uma HIPOTESE ate ser medido (ver secao 6).

Observacao central: os paineis do editor quase nao usam `Button`/`Label`/`Window` da biblioteca. Eles usam duas camadas proprias do editor: (a) `ShapeList` + `ShapePainter` (mesh, sprite) e (b) `sui::Canvas` com `addSolid`/`addText` (hierarquia) e arvore de layout com `ElementVisual` (assets). A "verbosidade" que o usuario sente esta nessas camadas e nos paineis, nao so na biblioteca. A biblioteca ja fornece os blocos corretos (`ButtonStyle`, `WindowStyle`, `BuildButtonBackground`), mas nada de alto nivel que una "fundo + icone + texto + hit-box".

---

## 1. Problemas encontrados

### 1.1 Verbosidade / duplicacao (reducao de codigo)

**P1. Botao com icone + texto e escrito a mao em cada uso (7 linhas, ~22 argumentos por botao).**
- `mesh_editor_panel.hpp:344-353` (3 botoes de modo) e `:360-369` (4 "em breve").
- `sprite_editor_panel.hpp:337-348` (lambda `button`, 8 usos em `:349-356`) e `:362-368` (3 "em breve").
- Cada botao repete: traduzir (`editor::T`), medir (`iconButtonWidth` / `painter_.measure(...) + 14.f`), montar `sui::Box`, `rectFilled` (4 args + raio 4.f), `drawIcon` (box recalculada `{b.x + 2.f, b.y + 1.f, kBtnH - 2.f, kBtnH - 2.f}`), `text` (posicao recalculada `b.x + kBtnH + 2.f`, `b.y + (b.h - kFont) * 0.5f`), registrar a caixa para clique (`modes_.push_back` / `buttons_.push_back`) e avancar `x += w + 4.f`.
- Numeros magicos repetidos em todos: `4.f` (raio), `2.f`, `1.f`, `14.f`, `4.f` (gap), `0.5f`. O raio `4.f` ignora `ui_style::buttonRadius()` (que existe e e configuravel em Appearance), entao esses botoes nao obedecem a configuracao do usuario.
- `iconButtonWidth` esta definido so no mesh (`:373-375`); o sprite repete a mesma formula inline (`:339-340`, `:363-364`).

**P2. Prologo de `draw()` duplicado entre paineis (~45 linhas iguais).**
- `mesh_editor_panel.hpp:202-258` e `sprite_editor_panel.hpp:147-199`: `refreshPalette()`, `visible_`, reset de pendentes, vetor de clips, `PaintList`, `WindowFrameState` + `BuildWindowFrameItems`, fundo solido, `painter_.append`, `drawPaintList`.
- `BuildWindowFrameItems` e chamado do mesmo jeito em 4 arquivos: `mesh_editor_panel.hpp:242`, `sprite_editor_panel.hpp:181`, `hierarchy_panel.hpp:945`, `assets_spriteui.hpp` (`addFrame`). Cada um monta `WindowFrameState{active=true, dragging, docked}` e chama `window_palette::Standard()` (que recalcula a paleta inteira por chamada).

**P3. Cabecalho de janela (titulo em negrito + "?" + grip) duplicado.**
- `mesh_editor_panel.hpp:316-335` e `sprite_editor_panel.hpp:313-331`: o titulo e desenhado DUAS vezes (`tx` e `tx + 0.7f`) para simular negrito, cada uma com um `editor::T("...")` novo; o grip (2 colunas x 3 pontos) e um laco duplo copiado. `hierarchy_panel.hpp:951-975` tem a mesma ideia com outra API (Canvas).

**P4. Bloco de cores `inline static view::Color` + `refreshPalette()` duplicado.**
- `mesh_editor_panel.hpp:265-275` e `:384-395`; `sprite_editor_panel.hpp:213-223` e `:381-392`. 11 cores estaticas por painel, 6 delas identicas (painel, botao, botao ativo, texto, texto apagado, destaque). Tambem sao `inline static` mutaveis: dois paineis compartilham o mesmo nome mas cada classe tem a sua copia; trocar tema so atualiza a copia do painel que desenhou.

**P5. Estado de interacao dos botoes escrito a mao por painel.**
- Mesh: `modes_`, `pressedMode_`, `pendingMode_`, `modeAt()` (`:197-201`, `:149-156` de eventos). Sprite: `buttons_`, `Action`. Cada painel reinventa hit-test + press/release + "acao pendente para o proximo draw". `Button` da biblioteca (`Elements/Button.hpp`) e `PressGesture` ja resolvem isso, mas nao sao usados nestes paineis.

**P6. Janela da biblioteca (`Window`) vs moldura do editor (`window_frame::Frame` + `WindowFrameColors`).** Duas implementacoes de janela coexistem; `Elements/Window.hpp` (titulo, minimizar, fechar, resize) nao e a usada nos paineis do editor. Nao e erro, mas qualquer "preset de janela" precisa escolher UMA base (ver secao 3.4).

**P7. `assets_spriteui.hpp`: lambdas locais repetidas por quadro.**
- `button` e `line` (`~:999-1010`) fazem `shape(label, size)` (shaping completo) para cada rotulo; ha ~10 chamadas a `button(...)` por quadro (`~:1012-1017`) mais `paintButton` x13 (`:699-717`) com os 6 campos de `ElementVisual` preenchidos a cada chamada (`:669-678`).

### 1.2 Desempenho (hipoteses; medir antes de agir)

**D1. Copia do vetor de itens a cada trecho de desenho.**
- `view_painter.hpp:387-396` -> `drawItemRange` (`:~270-278`): `const std::vector<SR::UIRenderItem> part(items.begin()+from, items.begin()+to);` copia TODOS os itens do trecho. `UIRenderItem` tem ~150 bytes (`DrawList.hpp:15-38`). Uma janela com 300 itens copia ~45 KB por quadro por janela, so para chamar `Build(const std::vector&)`. Sem triangulos no quadro (caso comum dos paineis de UI), o trecho e o vetor inteiro: copia completa.
- Causa raiz: `RenderExtractor::Build/BuildInto` so aceitam `const std::vector<UIRenderItem>&` (`DrawList.hpp:~100-112`). Uma sobrecarga com `std::span<const UIRenderItem>` elimina a copia.

**D2. `Build()` aloca um `FramePacket` novo por chamada; `BuildInto` nunca e usado no editor.**
- `src/Rendering/DrawList.cpp:222-231`: `Build` cria `FramePacket packet` local e devolve por valor (instancias, lotes, clipRects: 3 alocacoes). `BuildInto` (`:~115`) existe justamente para reaproveitar capacidade, mas o grep nao acha chamada em `apps/` (so em `benchmarks/` e `tests/`).
- Os paineis tem o membro `packet_` (ex.: `hierarchy_panel.hpp:300` `packet_ = extractor_.Build(...)`, `view_painter.hpp:~275`) e o reatribuem por move: a capacidade antiga e descartada a cada quadro.

**D3. `BuildInto` aloca o vetor `ordered` por chamada quando `scratch == nullptr`.**
- `DrawList.cpp:~125-127`: `RenderExtractionScratch localScratch;` + `reserve(items.size())` a cada chamada. Nenhum painel passa `scratch`. Uma `RenderExtractionScratch` por painel (membro) zera essa alocacao.

**D4. Vetores locais criados e destruidos a cada quadro (sem `reserve` nem reuso).**
- `mesh_editor_panel.hpp:229` e `sprite_editor_panel.hpp:168` (`std::vector<ClipRectGPU> clips`), `:234`/`:173` (`PaintList list`: `items`, `runs`), `:251`/`:190` (`ShapeList chrome`: `std::vector<Shape>`). `hierarchy_panel.hpp:284` (`clips`), `:290` (`items`). Cada quadro: alocar, crescer por dobramento (varios realocs ate o tamanho final), liberar. Como o tamanho final quase nao muda entre quadros, membros com `clear()` + capacidade retida resolvem.
- `mesh_editor_panel.hpp:~210-220` ja faz `reserve` em outro ponto (`uniqueEdges`), mostrando que o padrao e conhecido; falta aplicar na camada de desenho.

**D5. `Shape` e pesado e carrega `std::string` por forma.**
- `view_shapes.hpp:45-63`: cada `Shape` tem 3 `Pixel`, varios floats, 2 `Color`, `bool`s e um `std::string text` (32 bytes, SSO ate ~15 chars). Ate linhas e circulos pagam esse custo (~120+ bytes por forma). `text(Pixel, std::string s, ...)` (`:88-91`) recebe por valor: o chamador que passa `editor::T(...)` (que devolve `const char*`, `i18n.hpp:116`) e converte para `std::string` ja na chamada; em `mesh_editor_panel.hpp:346` e `:362` e `sprite_editor_panel.hpp:339`, `:363` o `std::string label = editor::T(...)` e criado e depois COPIADO de novo para dentro do `Shape` (a lambda/funcao usa `label` em `measure(label)` e em `out.text(..., label, ...)` que copia).
- Efeito: ~(shapes por quadro x ~120 B) escritos e depois lidos de novo por `ShapePainter::append`, mais copias de string.

**D6. Texto medido varias vezes por forma/quadro.**
- Na barra: `painter_.measure(label, kFont)` (`:374`) mede o rotulo; depois `ShapePainter::append` mede de novo em `textX`/`textY` quando `centered`/`middle` (`view_painter.hpp:~222-224`, cada um chama `text_.layout(s.text, s.size)`); `addText` ainda chama `fitShared` (outra busca no cache). Sao 2 a 4 consultas ao `cachedLayout` por rotulo por quadro. O cache (`sui_panel.hpp:~357-372`, chave por hash de 64 bits + comparacao de string) ja torna cada consulta barata (sem reshaping), mas cada uma ainda calcula `hashOf` (hash do texto inteiro), `noteAtlas` e devolve `shared_ptr` (incremento atomico de contagem). Nos rotulos de barra, o texto e a fonte so mudam com idioma/escala/tema.
- Os rotulos da barra (mesh: 7, sprite: 11+) sao os mesmos todo quadro; a largura (`iconButtonWidth`) poderia ser calculada uma vez por mudanca de idioma/escala.
- `ShapePainter::addWrapped` (`view_painter.hpp:~232-243`): `canvas_text::wrapLines` recomputa as linhas de texto quebrado a cada quadro (std::vector<std::string> novo) e mede cada linha de novo no centro. Texto quebrado e estatico na maior parte do tempo.

**D7. `assets_spriteui.hpp` reconstroi o shaping por quadro, fora do cache.**
- `shape()` (`:639-651`) copia `utf8` para `Shaped`, chama `ShapeTruetype` + `LayoutText` COM alocacoes (`glyphs`, `layout`), sem nenhum cache. Em `:999-1017` cada botao/linha chama `shape(...)` todo quadro. `fitShape` (`:655-665`) e O(n^2): remove um caractere UTF-8, refaz `shape(cut + "...")` (copia + shaping completo) ate caber; o `sui::Canvas::fitShared` equivalente ja usa busca binaria e cache (`sui_panel.hpp:~374-436`). Ou seja, o painel Assets ainda usa o caminho antigo que o Canvas ja substituiu.

**D8. `window_palette::Standard()` e `refreshPalette()` por quadro.**
- `mesh_editor_panel.hpp:202` + `:242-245` (`frameColors_ = Standard()`), idem sprite, hierarquia (`:944`) e assets. Cada chamada le `palette::active()`, faz ~7 conversoes `sui::PaletteColor` (pow sRGB->linear em cada canal, se `Srgb()` converte) e 2 `Mix`. A paleta so muda quando o usuario troca o tema. Hoje o custo e pequeno por painel, mas e repetido por janela por quadro, e `refreshPalette()` do painel (`:265-275`) converte mais 6 cores.

**D9. Anel (`ShapeKind::Ring`) = 24 itens `MakeLine`, e circulo cheio = `MakeRoundedRect`.**
- `view_painter.hpp:~196-203`: cada `circle(...)` gera 24 itens de linha (24 chamadas a `std::cos`/`std::sin` + 24 `UIRenderItem` de ~150 B). Em overlays com muitos aneis isso domina. Cos/sin dos 24 angulos pode ser tabela constante (`constexpr`/`static const`) em vez de recalculado por anel.

**D10. Overlay do Mesh Editor: um item por vertice/aresta.**
- `mesh_editor_panel.hpp:278-288` (`buildOverlay`): um `circleFilled` (um `Shape` + um `UIRenderItem`) por vertice. O campo `Values::note` ("overlay desligado em malha grande") mostra que o limite ja e um problema conhecido. E o caso onde `DrawList` com sprites instanciados (um quad por ponto, `SpriteInstanceGPU` ja suporta) seria muito mais barato que um `Shape` pesado por ponto.

**D11. `hierarchy_panel.hpp`: `toolbar_.clear()`/`list_.clear()` e rebuild por quadro mesmo sem mudanca.**
- `:978-1000` (`buildToolbar`) e `:1002-1014` (`buildList`) rodam toda vez que `draw()` roda (`:279-281`). A barra raramente muda (so `hoverButton_`, selecao, idioma). A lista so muda com rolagem, hover, selecao, arrasto ou cena alterada (`src.unchanged` ja e conhecido, `:272`). O arquivo sabe quando a cena nao mudou (`src.unchanged`), mas o desenho nao usa isso para pular o rebuild.
- `:1092`, `:1114`: `std::string text = ... std::string(T(...)) + "  >"` constroi/concatena string por item de menu por quadro enquanto o menu esta aberto.
- `RefreshPolicy.hpp` / `DirtyFlags.hpp` existem na biblioteca (`Core/`) mas os paineis do editor nao os usam para decidir "reconstruir ou reaproveitar".

### 1.3 Conclusoes de complexidade

- O custo por quadro por janela e aproximadamente: O(formas) para montar `ShapeList` + O(formas) para pintar + O(itens) para copiar (D1) + O(itens log itens)=O(itens) (`is_sorted` ja evita ordenar) para extrair. Nenhuma etapa e quadratica, EXCETO `fitShape` do Assets (D7, O(n^2) em caracteres), que so e quente com nomes longos.
- O que mais pesa e a multiplicacao de pequenas alocacoes e copias por quadro (D1, D2, D4, D5), nao algoritmos.

---

## 2. Padroes de parametros repetidos (contagem)

Contagem em `mesh_editor_panel.hpp` + `sprite_editor_panel.hpp` (ShapeList), por tipo de elemento. "Args" = argumentos explicitos que o autor digita.

| Elemento | Onde | Ocorrencias | Linhas/uso | Args/uso | Constantes magicas repetidas |
|---|---|---|---|---|---|
| Botao icone+texto | mesh `:344,:360`; sprite `:337,:362` | 18 (7 mesh + 11 sprite) | 7 | ~22 | raio `4.f`, `2.f`, `1.f`, `14.f`, gap `4.f` |
| Cabecalho (titulo+?+grip) | mesh `:316`, sprite `:313` | 2 | ~19 | ~25 | `0.7f` (negrito), `3.f`/`4.f` (grip), `0.62f` |
| Moldura (frameItems) | 4 arquivos | 4 | 8-9 | ~9 | z `-2.f` |
| Separador de barra | mesh `:356-358`, sprite `:358-360` | 2 | 3 | 8 | `6.f`, `10.f`, `2.f` |
| Rotulo de texto simples | `.text(` em mesh x7, sprite x7, hierarchy x3 | 17 | 1 | 5-6 | `0.5f` (centro), `kFont` |
| Mensagem centrada no corpo | mesh `:253-254`, sprite `:195-196` | 2 | 2 | 7 | `0.5f`, `- 8.f`, `- 24.f` |
| Item de menu (hierarquia) | `hierarchy_panel.hpp:1090-1096, 1112-1118, ~1125-1135` | 3 blocos | ~8 | ~16 | `2.f`, `4.f`, `0.5f`, z hover |
| Barra de rolagem | `hierarchy_panel.hpp:1070`, menu `:1099-1104`, `ui_scrollbar.hpp` | 2 variantes | 5-8 | ~12 | `20.f`, `2.f`, `4.f` |
| Botao de barra (hierarquia) | `hierarchy_panel.hpp:985-994` (`addButton`) | 3 usos | 9 | 4 (ja encapsulado) | `2.f` |
| Botao Assets | `assets_spriteui.hpp:999-1017`, `:669-678` | ~13 | 2-9 | 3-6 | `0.9f` z, flags |

Leitura: o unico caso ja bem encapsulado e `addButton` da hierarquia (4 args). Esse e o modelo a generalizar.

---

## 3. Proposta de API reduzida

Principio: tres camadas, cada uma pequena, nenhuma muda o desenho na tela.

1. **Tokens/estilos** (dados): `UiButtonStyle`, `UiBarStyle`, `UiPalette` (um struct com as cores resolvidas uma vez por tema).
2. **Widgets de alto nivel** sobre `ShapeList`: `toolbarButton`, `separator`, `windowHeader`, `centeredMessage`. Cada um desenha E devolve a caixa (para clique).
3. **Infra de quadro** (desempenho): `PanelFrame` (membros reutilizados: clips, PaintList, ShapeList, scratch, packet) e span em `Build`.

### 3.1 Estilo padrao de botao (preset)

```cpp
// ui_widgets.hpp (novo, em apps/editor)
struct UiButtonStyle {
  float height = 22.f;     // kBtnH
  float radius = -1.f;     // -1 = usa ui_style::buttonRadius()
  float padX = 7.f;        // margem lateral (14 / 2)
  float iconGap = 2.f;     // espaco icone-texto
  float gap = 4.f;         // espaco entre botoes
  float font = 12.f;
};
struct UiColors { view::Color panel, button, buttonOn, text, textDim, accent; };  // refeito so ao trocar tema
```

### 3.2 Exemplo ANTES / DEPOIS: botao com icone (modo Vertice do Mesh Editor)

ANTES (`mesh_editor_panel.hpp:344-353`, 10 linhas, ~22 argumentos digitados, raio 4.f ignora Appearance):

```cpp
for (int m = 0; m < kModeCount; ++m) {
  const std::string label = editor::T(labels[m]);
  const float w = iconButtonWidth(label);
  const sui::Box b{x, y, w, kBtnH};
  out.rectFilled({b.x, b.y}, {b.x + b.w, b.y + b.h}, v.mode == m ? kButtonOn : kButtonFill, 4.f);
  tool_icons::drawIcon(out, modeIcons[m], {b.x + 2.f, b.y + 1.f, kBtnH - 2.f, kBtnH - 2.f}, kText);
  out.text({b.x + kBtnH + 2.f, b.y + (b.h - kFont) * 0.5f}, label, kFont, kText);
  modes_.push_back({b, m});
  x += w + 4.f;
}
```

DEPOIS (3 linhas; medida, hit-box, avanco de `x`, raio do tema e traducao ficam dentro do helper):

```cpp
ui::ToolbarRow row{out, painter_, colors_, bar};          // x, y e estilo padrao embutidos
for (int m = 0; m < kModeCount; ++m)
  if (auto hit = row.iconButton(labels[m], modeIcons[m], {.active = v.mode == m})) modes_.push_back({*hit, m});
row.separator();
for (int i = 0; i < 4; ++i) row.iconButton(soonLabels[i], soon[i], {.disabled = true});
```

Assinatura proposta:

```cpp
struct IconButtonOpts { bool active = false; bool disabled = false; };
// Desenha fundo + icone + texto, avanca x, devolve a caixa (para hit-test) ou nullopt se disabled.
std::optional<sui::Box> ToolbarRow::iconButton(const char* label, tool_icons::Icon icon, IconButtonOpts o = {});
```

Detalhes de implementacao (para quem for codar):
- `label` e `const char*` -> traduz uma vez, usa `std::string_view` ate chegar no `ShapeList` (ver 3.5), evitando `std::string` temporario.
- A largura (`icone + texto + padX*2`) e cacheada por `(label, font, idioma, escala)` no `ToolbarRow`/painel e so recalculada quando `ui_style::textScale()` ou o idioma mudam (chave simples: um `uint32_t` "geracao de UI" incrementado por `refreshScale()` e por troca de idioma).
- Raio vem de `ui_style::buttonRadius()` (corrige a divergencia de P1).
- Estado `disabled` pinta `kTextDim` e nao devolve hit-box (hoje o painel "esquece" de registrar; ver sprite `:349` `Action::None`).

Mesmo helper reduz o sprite de 11 chamadas inline + lambda de ~12 linhas para 11 linhas curtas (`row.iconButton("Pivot", Icon::Pivot, {.active = v.pivotMode})` etc.).

### 3.3 Outros presets

```cpp
// Cabecalho de janela: titulo (negrito), "?" e grip, com as cores da paleta.
void ui::windowHeader(view::ShapeList& out, const window_frame::Frame& f, const char* title, const UiColors& c);
// Antes: ~19 linhas por painel. Depois: 1 linha. Remove P3 em mesh, sprite (e, em outra API, hierarchy).

// Mensagem centrada e nota de rodape no corpo:
void ui::centeredMessage(view::ShapeList& out, const sui::Box& body, std::string_view msg, const UiColors& c);
void ui::footNote(view::ShapeList& out, const sui::Box& body, std::string_view msg, const UiColors& c);

// Moldura padrao: um unico ponto para WindowFrameState + window_palette::Standard() + paint++ (ver P2).
void ui::appendFrame(view::PaintList& list, const window_frame::Frame& f, const UiPalette& pal);
```

### 3.4 `PanelFrame`: base comum de `draw()` (remove P2, P4 e D4, D8)

```cpp
struct PanelFrame {                       // membro de cada painel, nao local
  std::vector<SR::ClipRectGPU> clips;     // clear() por quadro, capacidade retida
  view::PaintList list;                   // idem (items/runs com reserve)
  view::ShapeList chrome;                 // idem
  SR::RenderExtractionScratch scratch;    // D3
  SR::FramePacket packet;                 // D2: usado com BuildInto
  UiColors colors; std::uint32_t themeGen = 0;  // D8/P4: so refaz quando a geracao muda

  void begin(const sui::Box& rect, const sui::Box& body, const window_frame::Frame& f, SU::UIHandle owner);
  bool end(SDL_Renderer*, sui::SpriteUiSdlRenderer&, SR::RenderExtractor&, std::uint64_t& frameId);
};
```

O corpo de `draw()` de mesh e sprite cai de ~55 para ~20 linhas (so o conteudo especifico). Decisao a tomar na revisao: a janela `Elements/Window` da biblioteca (P6) NAO entra nesta proposta; manter `window_frame::Frame` como base unica do editor (e a ja usada por 4 paineis) e documentar `Elements::Window` como alternativa para UI de jogo.

### 3.5 Mudancas de biblioteca (pequenas, compativeis)

```cpp
// Rendering/DrawList.hpp
void BuildInto(FramePacket&, std::uint64_t frameId, std::span<const UIRenderItem> items,
               ExtractionStats* = nullptr, std::span<const ClipRectGPU> = {}, RenderExtractionScratch* = nullptr) const;
// Sobrecargas antigas (const std::vector&) ficam, encaminhando para a de span. Zero quebra.
```

`ShapeList::text` aceitando `std::string_view` e guardando-o em um arena (`std::string pool_`) em vez de um `std::string` por `Shape`:

```cpp
void text(Pixel at, std::string_view s, float size, Color col, bool centered = false, float maxWidth = 0.f);
// Shape guarda {uint32 textOffset, uint32 textLen} em vez de std::string. Shape cai de ~120 B para ~64 B.
```

---

## 4. Lista priorizada (esforco: P = ate meio dia, M = 1 dia, G = 2-3 dias)

### ALTA (maior retorno, menor risco)

| # | Item | Resolve | Esforco | Ganho esperado |
|---|---|---|---|---|
| A1 | `BuildInto` com `std::span<const UIRenderItem>`; `drawItemRange` sem copiar `part` | D1 | P | Remove uma copia de todos os itens por trecho por janela por quadro. Zero mudanca visual. |
| A2 | Usar `BuildInto` + `RenderExtractionScratch` membros nos paineis (e em `drawPaintList`) | D2, D3 | P-M | Elimina ~4 alocacoes por janela por quadro. |
| A3 | Helper `ui::ToolbarRow::iconButton` + `separator` (e `iconButtonWidth` unico) | P1, parte de D6 | M | -90 linhas em mesh+sprite; barra consistente com `buttonRadius()`. |
| A4 | `PanelFrame` com membros reaproveitados (clips, PaintList, ShapeList) e `reserve` | D4, P2 | M | -45 linhas duplicadas; menos realocacoes. |

### MEDIA

| # | Item | Resolve | Esforco | Ganho esperado |
|---|---|---|---|---|
| M1 | `UiColors`/`UiPalette` resolvida uma vez por troca de tema (geracao de tema) e usada por `window_palette::Standard()` e `refreshPalette()` | P4, D8 | M | -24 linhas de cores; menos conversao por quadro. |
| M2 | `ui::windowHeader` e `centeredMessage/footNote` | P3 | P-M | -35 linhas; unifica negrito e grip. |
| M3 | Assets: usar `Canvas::fitted`/cache em vez de `shape`/`fitShape` proprios | D7 | M | `fitShape` O(n^2) vira busca binaria com cache; menos shaping por quadro. |
| M4 | Hierarquia: pular `buildToolbar`/`buildList` quando nada mudou (hash de `hover/scroll/selecao/versao da cena` + `src.unchanged`) e reusar o pacote do quadro anterior | D11 | M-G | Painel mais usado do editor deixa de reconstruir 100% dos quadros parados. Precisa de medicao (ver 6). |
| M5 | Item de menu com helper (`ui::menuItem`) e strings sem concatenacao por quadro | Tabela 2, D11 | P-M | -20 linhas, menos temporarios. |

### BAIXA

| # | Item | Resolve | Esforco | Ganho esperado |
|---|---|---|---|---|
| B1 | `Shape` com `string_view` + arena de texto (tira `std::string` por forma) | D5 | G | `Shape` ~120 B -> ~64 B; menos copias. Mexe em `view_shapes.hpp` usado pela cena inteira. |
| B2 | Tabela constante de cos/sin para `Ring` e anel com menos lados em raio pequeno | D9 | P | Remove 48 chamadas trigonometricas por anel. |
| B3 | Overlay de vertices do Mesh em lote instanciado (`SpriteInstanceGPU`) | D10 | G | Escala melhor com malhas grandes; so se o limite atual incomodar. |
| B4 | Cache de `wrapLines` (texto quebrado estatico) por `(texto, largura, fonte)` | D6 | M | So vale com muitos paragrafos longos. |
| B5 | Migrar botoes/rotulos para `Elements::Button/Label` + `PressGesture` (P5) | P5 | G | Padronizacao total, mas o maior refator; adiar. |

---

## 5. Riscos de cada mudanca

| Item | Risco | Mitigacao |
|---|---|---|
| A1 (span) | Baixo. Mudar assinatura publica; chamadas antigas continuam via sobrecarga. Cuidado: `std::span` exige C++20 (projeto ja usa `std::span` em `Build`, entao ok). | Manter sobrecarga `const std::vector&`; teste existente `tests/test_render_list.cpp` cobre o resultado identico. |
| A2 (BuildInto reutilizado) | Medio-baixo. `packet_` reaproveitado nao pode ser lido depois do proximo `BuildInto`; se algum painel guarda referencia ao pacote antigo (ex.: backend GPU assincrono, `sdl_.draw`), pode ler dados reescritos. Aviso no cabecalho de `BuildInto`: "scratch nao pode ser compartilhado entre chamadas concorrentes". | Confirmar que `sdl_.draw` consome o pacote de forma sincrona antes de reaproveitar; um `FramePacket` por painel (nao global). |
| A3 (`iconButton`) | Baixo-medio. Mudanca visual: o raio passa de 4 para `buttonRadius()` (padrao 6). Pode alterar a aparencia dos botoes; e o comportamento CORRETO (respeita Appearance), mas precisa ser avisado. Hit-box de botao desligado muda se hoje alguem depende de clicar nele (nao: `Action::None`). | Parametro `radius` fixo opcional para manter 4 se a equipe preferir; comparar screenshots antes/depois (Mesh e Sprite). |
| A4 (`PanelFrame`) | Medio. Membros reaproveitados escondem estado velho se `begin()` esquecer de limpar algo; ordem de `paint++` e z (`-2.f` da moldura) precisa continuar identica ou a ordem de pintura muda. | `begin()` limpa tudo e redefine `paint = 1`; teste manual: titulo, grip e "?" sobre a moldura; janelas sobrepostas (dock/flutuante). |
| M1 (UiColors por geracao de tema) | Medio. Se alguem muda a paleta sem incrementar a geracao, a cor fica velha. Hoje o painel recalcula todo quadro, entao "esquecer" e invisivel. | Incrementar a geracao dentro de `palette::set`/`theme::apply` (um ponto), mais um fallback: comparar o `ptr`/valor de `palette::active()` por quadro (barato) em vez de depender so de geracao. |
| M2 (`windowHeader`) | Baixo. O negrito falso (`+0.7f`) deve ficar identico; testes visuais. | Manter a mesma formula; copiar o laco do grip sem alterar numeros. |
| M3 (Assets -> Canvas) | Medio. Assets usa arvore de layout + `ElementVisual`, nao `ShapeList`; trocar `shape()` por cache pode mudar a medida em casos de escala (`ui_style::uiFont`). O cache do Canvas ja trata `fontScale_`. | Migrar so `fitShape` (menor risco) primeiro; comparar largura de rotulos com uma suite de textos fixos (ingles + pt + nome longo). |
| M4 (pular rebuild na hierarquia) | ALTO. Chave de invalidacao incompleta = lista desatualizada (hover, selecao, arraste, rename, rolagem, idioma, escala, tema, tamanho da janela). Bug de "UI congelada" e dificil de reproduzir. | Implementar so depois de medir (secao 6). Comecar pela barra de ferramentas (poucas entradas: hover, estado dos botoes, idioma/escala) e so entao a lista. Ter `HierarchyDebugForceRebuild` para comparar. |
| M5 (`menuItem`) | Baixo. | Manter z de hover igual. |
| B1 (`Shape` com arena) | ALTO. `ShapeList` e usada por cena, gizmos, overlays, jogo exportado (`view_overlays.hpp`, `view_painter.hpp`, fx). `string_view` para texto temporario pode ficar pendurado se o chamador destruir a string antes do `append`. | Arena pertence a `ShapeList` (copia o texto na insercao); nunca guardar `string_view` do chamador. Fazer por ultimo e com teste de `ShapeList::append` (copia da arena). |
| B2 (tabela cos/sin) | Baixo. Mesmos valores. | Comparar saida do anel com a versao antiga. |
| B3 (lote de vertices) | Alto para o ganho. Novo caminho de desenho, interage com clip e `z`. | So se o limite de malha grande virar reclamacao. |
| B4 (cache wrapLines) | Baixo, ganho pequeno. | Cache com tamanho maximo. |
| B5 (migrar para `Elements::Button`) | Alto. Muda hit-test, foco por teclado e ordem de eventos de todos os paineis; conflita com `panel_router.hpp`. | Fora do escopo desta proposta; so apos A3/A4 estarem estaveis. |

Risco geral de "reduzir linhas": helpers que escondem coordenadas podem dificultar ajustes finos de um painel especifico. Cada helper deve aceitar um parametro de override (`IconButtonOpts`, `UiButtonStyle`) para nao forcar copiar o helper de volta ao painel.

---

## 6. Como medir antes e depois (sem mudar nada agora)

1. Contador de quadro no Profiler (ja existe `profiler_panel.hpp`): registrar por janela `items`, `shapes`, `packet.instances.size()`, e `Canvas::cacheStats()` (`sui_panel.hpp:~92-103`: hits/misses/evictions ja prontos, "para mostrar no Profiler no futuro").
2. Contar alocacoes por quadro por janela: sobrescrever `operator new` em build de teste, ou `_CrtSetAllocHook` no MSVC Debug (somente para medir; lembrar da nota de memoria: nao deixar Debug em `Projeto Final/ToolEditor.exe`).
3. Comparar o tempo do `draw()` de Mesh, Sprite e Hierarchy com a janela parada (pior caso para o rebuild inutil) e em movimento (hover, rolagem).
4. Benchmarks existentes em `third_party/SpriteUi/benchmarks/spriteui_frame_benchmark.cpp` e `spriteui_benchmarks.cpp` cobrem `BuildInto` - ligar A1/A2 a eles para validar o ganho.
5. Criterio de aceite sugerido: A1+A2+A4 devem reduzir alocacoes por quadro por janela de ~10+ para ~0 em regime parado; a saida visual deve ser identica (screenshot diff dos 4 paineis).

## 7. Ordem de execucao sugerida

1. A1 + A2 (biblioteca e `view_painter.hpp`): 1 dia, ganho imediato em todas as janelas, sem mudar visual.
2. A3 + A4 aplicados primeiro so em Mesh e Sprite (sao os paineis novos, com a maior duplicacao); revisar com screenshot; depois propagar.
3. M1, M2, M5.
4. Medir (secao 6). So entao decidir M3, M4 e a familia B.
