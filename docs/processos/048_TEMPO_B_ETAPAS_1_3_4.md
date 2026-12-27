# Processo 048 (Adendo) — Tempo B das Etapas 1, 3 e 4 (`apps/editor/`)

- **Autor:** Professor Flow (`Flow-A`)
- **Juiz:** Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`)
- **Plano:** [docs/planos/26_PLANO_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md](../planos/26_PLANO_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md)
- **Processo Principal:** [docs/processos/048_FLOW_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md](048_FLOW_SPRITEUI_PROMOCAO_RECURSOS_NATIVOS.md)
- **Data:** 27/12/2026
- **Situação:** Aguardando `SENTENÇA: APROVADO` do Juiz-1 antes de editar qualquer arquivo C++.

---

## 1. Escopo da Rodada (Tempo B — Etapas 1, 3 e 4)
Conectar `apps/editor/` aos recursos nativos recém-validados no Tempo A (`53/53` em `spriteui_tests.py`):

1. **Etapa 1 Tempo B (`apps/editor/drag_ref.hpp`, 56L):**
   - Incluir `SpriteUi/Widgets/DragDrop.hpp`.
   - Delegar `dragref::accepts(const std::string& types)` para `ToolEngine::SpriteUi::Widgets::AcceptsTypeList(types, st().type)`, removendo a busca manual por substring.
   - Preservar `State`, `st()`, `clear()`, `press()`, `motion()`, `active()` e `materialNameOf()`.

2. **Etapa 3 Tempo B (`apps/editor/panel_router.hpp`, 150L -> ~85L):**
   - Incluir `SpriteUi/Input/PanelInputSession.hpp`.
   - `PanelRouter` passa a encapsular `SU::Input::PanelInputSession session_;` e delegar `beginFrame`, `add`, `mayReceive`, `addPopup`, `addModal`, `popupOpen`, `captureOwner`, `consumesOutsidePopup`, `beginPress`, `endPress`, `pressOwner`, `route` e `coveredBySui`.
   - Preservar 100% dos handles (`kMenuBarHandle..kMcpServerHandle`, `kHierarchyHandle`, `kInspectorHandle`, `kModalHandle`), `PointerId`, `Phase`, `Route`, `Area`, `kModalZ` e assinaturas usadas pelo editor (`routeFramed`, `layerOf`/`zOf` dos processos 033/037).

3. **Etapa 4 Tempo B (`apps/editor/sui_palette.hpp` 189L, `apps/editor/theme_colors.hpp` 113L, `apps/editor/ui_style.hpp` 56L):**
   - `sui_palette.hpp`: incluir `SpriteUi/Core/ThemePalette.hpp`; derivar `kPresets` de `SU::kPresetPalettes`, delegar `mixRgb` (`SU::MixSrgbStraight`), `textOn` (`SU::ContrastTextOn`) e `deriveTokens` (`SU::DeriveCustomTokens`), preservando `Rgb`, `Palette`, `mixHook()` (`ui_anim_color.hpp`), `active()`, `tickFade()` e `layerTabColor()` (Processo 044).
   - `theme_colors.hpp`: delegar `From()` para `SU::ThemeColors::From(...)` e `Signature()` para `SU::PaletteSignature(...)`, preservando todos os campos de `Colors` (incluindo `toggleOnText` do Processo 033 com contraste >= 4.5:1) e helpers `Luminance`/`Contrast`/`EnsureContrast`.
   - `ui_style.hpp`: incluir `SpriteUi/Text/UIScale.hpp`; `refreshScale()` delega para `SU::Text::ComposedUIScale(textSetting(), interfaceFactor())` e `editor::ui_type` referencia `SU::Text::UITypographyMetrics` como fonte única.

---

## 2. Verificação de Leis e Restrições
- **Lei 13:** todos os 5 arquivos estão entre 56L e 189L (muito abaixo de 1.200L) e `panel_router.hpp` + `theme_colors.hpp` encolhem.
- **Lei 34:** todas as funções novas/editadas `<= 80L`.
- **Arquivos intocados:** `CMakeLists.txt`, `mesh_editor_panel.hpp`, `editor_view_sprite.cpp`, `editor_scripts.cpp`, `selftest_light.cpp` e `third_party/PrincipiaSound/*` não serão tocados.
- **NÃO VERIFICADO:** compilação e execução de `ToolEditor.exe` / `ctest` (proibido executar builds nesta rodada).
