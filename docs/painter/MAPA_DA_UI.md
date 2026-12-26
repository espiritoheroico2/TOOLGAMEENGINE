# Mapa da UI do editor

Atualizado em 24/12/2026 (plano 001). So entra o que foi lido; o resto esta como **a mapear**. Caminhos sem pasta sao de `apps/editor/`.

## 1. Cores: de onde vem

```mermaid
flowchart LR
  P["sui_palette.hpp<br/>4 presets (:34) + Custom (:90)<br/>active() (:154)"] --> TC["theme_colors.hpp<br/>From() (:56): botoes, ligado, hairline"]
  TF["assets/themes/*.json<br/>Settings (editor_settings_controller.cpp:408)"] --> P
  TH["theme.hpp<br/>6 temas (:30), escala 125% (:51)"] -- "--theme (main.cpp:312)" --> ET["ed.theme"]
  ET <--> ES["editor_theme.json<br/>editor_persistence.hpp:31"]
  P --> WP["window_palette.hpp:22<br/>moldura"]
  TC --> WP
  P --> ST["sui_panel.hpp:60<br/>struct Theme"]
  TC --> PF["panel_frame.hpp:22 UiColors<br/>Sprite e Mesh Editor"]
  PF --> SE["sprite_editor_panel.hpp"]
  OV["cores fixas no codigo<br/>sprite_sheet_overlay.hpp, painel"] --> SE
```

Atencao: os 6 temas de `theme.hpp` **nao** sao as paletas que a janela usa. Na tela valem os presets `Dark blue`, `Graphite`, `Light`, `Night` ou a `Custom`. O caminho `--theme` ate a paleta: **a mapear**.

`struct Theme` propria (**a mapear** por dentro): `assets_spriteui.hpp:54`, `console_panel.hpp:57`, `editor_info_spriteui.hpp:47`, `profiler_panel.hpp:67`, `scenes_spriteui.hpp:62`, `start_screen_spriteui.hpp:47`.

## 2. Medidas

```mermaid
flowchart LR
  UT["ui_tokens.hpp<br/>14 cores e forma<br/>(comentario: ainda nao ligado)"]
  UTY["ui_style.hpp<br/>ui_type: 11/12/14, linha 28, controle 24"]
  SP["sui_panel.hpp:47 kPanelPadding=14"] --> SE["Sprite Editor<br/>kFont 12, kBtnH 22 (:60-62)"]
  SH["tool_editor_shell.hpp<br/>ShellMetrics (:70), 4 zonas (:98), fitLeftBar (:170)"] --> SE
  SH --> ME["Mesh Editor"]
  TB["toolbar_row.hpp<br/>botao 22, fonte 12"] --> SE
  WF["window_frame.hpp:34 Metrics"] --> SE
```

`struct Metrics` propria (**a mapear**): `hierarchy_panel.hpp:103`, `inspector_panel.hpp:247`, `settings_panel.hpp:114`.

## 3. Fontes e escala

```mermaid
flowchart LR
  F["assets/fonts/Xmind-Regular.ttf"] --> AS["text_atlas_set.hpp:55<br/>um atlas por tamanho"]
  D["SDL_GetWindowDisplayScale<br/>main.cpp:554"] --> AS
  UI["ui_style.hpp<br/>textSetting x interfaceFactor = textScale (:34)"] --> CV["sui_panel.hpp:83<br/>Canvas::setFontScale"]
  AS --> CV
  CV --> PN["Inspector, Hierarchy, Settings"]
  AS --> VP["view_painter.hpp:206 ShapePainter<br/>sem setFontScale"]
  VP --> SE["Sprite Editor: ignora a escala"]
```

Mesh Editor e outros que usam `ShapePainter`: **a mapear** se escalam.

## 4. Componentes do SpriteUI (`third_party/SpriteUi/include/SpriteUi/`)

| Pasta | Tem (pela lista de arquivos) | Sprite Editor usa |
|---|---|---|
| `Elements/` | Button, Checkbox, Dropdown, Image, ListBox, Panel, Slider, TabBar, TextField, Toggle | `Image`, `Panel` |
| `Widgets/` | Toolbar, ScrollBar, VirtualList, Tooltip, WindowFrame, Docking, ColorPicker, Menu, Table | `WindowFramePaint` |
| `Rendering/` | DrawList, Primitives, RetainedGpuBuffer, RenderListCache | DrawList, Primitives |
| `Text/`, `Layout/`, `Input/` | atlas, layout, roteador | so atlas e layout |

Botoes, abas, listas, controles de cor e dicas do Sprite Editor sao desenhados a mao com `view::ShapeList` (`view_shapes.hpp`). Os demais componentes: **a mapear** por dentro.

## 5. Desenho de um painel com moldura

```mermaid
flowchart LR
  H["editor_view_sprite.cpp<br/>monta Values"] --> PN["SpriteEditorPanel::draw"]
  PN --> SL["view::ShapeList"] --> SP2["ShapePainter"] --> PL["PaintList"]
  PN --> IM["Elements::Image (folha, slot 4)"] --> PL
  PL --> R["spriteui_host.hpp:57<br/>SDL ou GPU"]
  PN -- Requests --> H
```

## 6. Janelas

`dock_host.hpp:53`: Hierarchy, Scene, Game, Scenes, Assets, Console, Profiler, Inspector, Settings, Coding, Narrative, InputMap, Export, Help, TestMap, Node, MeshEditor, SpriteEditor, ShaderGraph, Fluid, SssCurve, AnimGraph, McpServer. Sprite Editor e Mesh Editor abrem como abas da Scene (`dock_host.hpp:882-883`). So o Sprite Editor esta mapeado.

Desenhar fora do editor: moldes em `tools/*_capture.cpp`.

## 7. Janela Assets (plano 002)

```mermaid
flowchart LR
  M["main.cpp:1600<br/>miniaturas: imagem e material"] --> S["editor_workspace_assets.cpp<br/>syncAssetsPanel (:135) le a pasta<br/>applyAssetsActions (:307)"]
  SP["assets_sprite_panel.hpp<br/>Panel: eventos SDL"] --> V["assets_spriteui.{hpp,cpp}<br/>View::Frame, drawGrid"]
  MD["assets_model.hpp<br/>State, Visible, 14 linhas ou 6x4"] --> V
  S --> MD
  C["file_panel_colors.hpp<br/>cores (tambem Scenes)"] --> V
  T["assets_tips.hpp"] --> V
  V --> FP["FramePacket -> sui::SpriteUiSdlRenderer"]
  V -- Actions --> S
  V -- "dragref (asset-material, image, mesh, anim, rig, shadergraph)" --> I["Inspector tryDrop"]
```

No layout padrao e aba do Console e do Profiler (`dock_host.hpp:885`), folha de 28% da altura (`dock_layout.hpp:37`). Altura do conteudo fixa (`Theme::kPanelHeight`). Desenhar fora do editor: `tools/assets_capture.cpp`.

## 8. Roteamento, popups e tela cheia (planos 003 e 004)

- **Roteador (`panel_router.hpp`):** `gPanelRouter` (`editor_settings_controller.cpp:8`) recebe areas em `main.cpp:857-956`. Tem `addPopup(owner, screen, list)` (`panel_router.hpp:83`) e `consumesOutsidePopup`, mas `Hierarchy`, `Inspector` e `Settings` registram apenas `screen` em `UILayer::Popup` (`main.cpp:897,945,946`). `routeFramed` (`main.cpp:950-954`) registra sempre como `UILayer::Docked`. `EditorInfoPanel` (`main.cpp:1187`) e `ScriptPanel` (`main.cpp:1221`) nao passam pelo `gPanelRouter`.
- **Dropdowns e popups:**
  - `SpriteUi::Elements::Dropdown` (`Dropdown.cpp:304-322`) faz flip para cima/clamp em `DropdownPopupRect(dropdown, window)`.
  - `HierarchyPanel::createDropdown_` usa `menuWindowRect()` (viewport SDL, `hierarchy_panel.hpp:305`) e desenha em `drawMenus` no fim do quadro (`main.cpp:2013`); `contextMenuBox()` (`hierarchy_panel.hpp:322`) fica preso a `rect_`.
  - `InspectorPanel` usa `dropWindow()` com altura fixa `4096.f` (`inspector_panel.cpp:685-688`) e desenha em `drawPopups` (`main.cpp:2017`).
  - `SettingsPanel` usa `windowRect()` limitado a `rect_` (`settings_panel.hpp:326`), desenha `appendPopups` dentro de `SettingsPanel::draw` com `kWindowClip` (`settings_panel.cpp:136,151`) e fecha dropdowns em `!inside(x,y)` (`settings_panel_input.cpp:234`).
  - `Assets` (`assets_spriteui.cpp:936`) e `ScenePanel` (`scene_view_panel.cpp:894`) desenham menus de contexto dentro do proprio painel sem `UILayer::Popup`.
- **Tela cheia (`game_fullscreen.hpp`):** `GameFullscreen` e acionado em 3 botoes: barra superior (`editor_menu_controller.hpp:239`, `mainmenu_model.hpp:293`), `GamePanel` (`game_view_panel.hpp:274,356`) e `ScenePanel` (`scene_view_panel.cpp:389,779`). `theme_colors::From` (`theme_colors.hpp:82-87`) fornece `toggleOn` e `toggleOnText` (>= 4,5:1).
