# Processo 068 — Painter: Janela de Exportação Android + Sessões Condicionais em Settings

> Aberto em 27/12/2026 pelo **Painter (Leon)** para julgamento do **Juiz-1**.  
> **Estado:** `SENTENÇA: APROVADO` pelo **Juiz-1** em 27/12/2026 (auditoria pós-entrega).

---

## 1. Fatos provados no código vivo

| Fato provado | Arquivo e linha |
|---|---|
| `ExportPreset` só possui `platform`, `appName`, `compressAssets`, `stripEditorData`; não possui campos Android | `apps/editor/project_settings.hpp:49-53` |
| `kExportPlatforms[3]` é `"Android (ARM64)"`; `platformAvailable(3)` retorna `false` no Windows/Linux | `apps/editor/project_settings.hpp:36-47` |
| `exportui::Panel` (`export_panel.hpp`) lista plataformas, pasta `Export/`, campos faltantes e botão `Export game`; não possui sessão dedicada Android nem detecção de `C:\ANDROID` / `ANDROID_HOME` / `ANDROID_NDK_HOME` | `apps/editor/export_panel.hpp:185-295` |
| `editor_main_events.hpp:253` já salva `ed.projSettings.save(ed.project)` quando `ExportPanel::handleEvent` retorna `Action::Platform` | `apps/editor/editor_main_events.hpp:249-254` |
| `settings_model.hpp` define `kTabCount = 15` (`0..14`), sem `Android` nem `Graphics Android` | `apps/editor/settings_model.hpp:14-24` |
| `SettingsPanel::layoutSections` itera `0..kTabCount-1` e desenha todas as abas incondicionalmente | `apps/editor/settings_panel.cpp:265-308` |
| `editor_settings_controller.cpp:253-271` monta `v.form[tab]` para cada seção de `settings_model` | `apps/editor/editor_settings_controller.cpp:253-271` |
| `test_settings_model.cpp:26` valida `kTabCount == 15`; `test_settings_panel.cpp` testa `SettingsPanel` headless sem janela | `apps/editor/tests/test_settings_model.cpp:25-39`, `apps/editor/tests/test_settings_panel.cpp:1-57` |

---

## 2. Plano Técnico (Pontos 2 e 3)

### Ponto 2 — Janela de Exportação com sessão dedicada Android
1. **`apps/editor/project_settings.hpp`**:
   - Estender `ExportPreset` com:
     - `androidApplicationId[96]` (`"com.example.mygame"`)
     - `androidVersionCode` (`1`, clamp `1..999999999`)
     - `androidVersionName[32]` (`"1.0.0"`)
     - `androidMinSdk` (`24`, clamp `21..36`)
     - `androidTargetSdk` (`36`, clamp `24..36`)
     - `androidOutputFormat` (`0=APK`, `1=AAB Play Store`, `2=Pacote .toolpack`)
     - `androidKeystorePath[160]` (`""`)
     - `androidKeyAlias[64]` (`""`)
     - `androidSignRelease` (`false`)
   - **Segurança:** **NUNCA** armazenar nem serializar senhas de keystore em `ExportPreset` ou `project.json`.
   - Extrair helpers `androidPresetToJson` / `androidPresetFromJson` para manter `toJson()` / `fromJson()` `<= 80L` (Lei 34).
2. **`apps/editor/export_panel.hpp`** (+ 1 linha `p.exportUi->setPreset(&ed.projSettings.exportPreset);` em `apps/editor/editor_main_frame.hpp`, sem tocar em `editor_main_events.hpp`):
   - Quando `platform == 3` (`Android (ARM64)`), exibir a sessão dedicada **"Android"** com:
     - Todos os 9 campos acima (edição inline por clique/texto/ciclo/toggle, retornando `Action::Platform` para acionar o `save()` automático).
     - Detecção visual do ambiente (`C:\ANDROID`, `ANDROID_HOME`, `ANDROID_NDK_HOME`) via `std::filesystem::exists` / `std::getenv` com badge de status (`Found` / `Missing`).
     - Aviso explícito de segurança: senhas de keystore nunca são salvas no projeto (informadas via variável de ambiente ou no momento da assinatura).

### Ponto 3 — Preset gráfico Android + 2 sessões condicionais em Settings
1. **`apps/editor/project_settings.hpp`**:
   - Adicionar `AndroidSettings` (`orientation` 0=Auto/1=Landscape/2=Portrait, `respectSafeArea`, `dpiScale` 0.5..2.0, `textureFormat` 0=ASTC/1=ETC2, `aaudioLowLatency`) e `AndroidGraphicsSettings` (`preset` 0=Mobile Low/1=Mobile Balanced/2=Mobile High, `renderScale` 0.5..1.0, `simpleShadows`, `maxLocalLights` 0..16, `aaMode` 0=Off/1=FXAA/2=MSAA 2x, `disableHeavyGiRt`, `targetFps` 0=30/1=60).
   - Serializar/desserializar em `project.json` (`"androidSettings"` e `"androidGraphics"`), com helper de defaults de runtime isolado por `#if defined(__ANDROID__) || defined(TOOL_TARGET_ANDROID)` onde aplicável para que lógica exclusiva de runtime Android não seja compilada no target PC.
2. **`apps/editor/settings_model.hpp`**:
   - Adicionar `kTabAndroid = 15` (`"Android"`), `kTabGraphicsAndroid = 16` (`"Graphics Android"`), `kTabCount = 17`, `kAndroidPlatformIndex = 3`.
   - Adicionar `IsTabVisible(int tab, int exportPlatform) noexcept`: retorna `exportPlatform == 3` para `kTabAndroid` e `kTabGraphicsAndroid`.
3. **`apps/editor/settings_panel.hpp` e `apps/editor/settings_panel.cpp`**:
   - Adicionar `int exportPlatform = 0;` em `Values`.
   - Em `SettingsPanel::layoutSections`: pular abas onde `!sm::IsTabVisible(i, v.exportPlatform)` (zera `headers_[i]` e não desenha nem avança `y`).
   - Em `SettingsPanel::draw`: só revelar `v.tab` se `sm::IsTabVisible(v.tab, v.exportPlatform)`.
4. **`apps/editor/editor_settings_internal.hpp`, `editor_settings_rows.cpp`, `editor_settings_requests.cpp`, `editor_settings_controller.cpp`**:
   - Novos `FormId`s (`kAndOrientation..kAndAaudio`, `kAndGfxPreset..kAndGfxTargetFps`).
   - `addAndroidRows` e `addAndroidGraphicsRows` chamados apenas quando `ed.projSettings.exportPreset.platform == 3`.
   - `applyFormRequest` aplica alterações e preset `Mobile Low / Balanced / High` em `ed.projSettings` + `ed.settingsDirty = true`.
5. **Traduções:**
   - Sincronizar todas as novas chaves em `assets/lang/en.json`, `assets/lang/pt-BR.json` e `assets/lang/es.json`, validando com `python tools/editor/check_translations.py`.
6. **Testes (Lei 47):**
   - `apps/editor/tests/test_settings_model.cpp`: atualizar `kTabCount == 17` e testar `IsTabVisible(kTabAndroid, 0/3)` e `IsTabVisible(kTabGraphicsAndroid, 0/3)`.
   - `apps/editor/tests/test_settings_panel.cpp`: testar headless que com `v.exportPlatform = 0` as sessões `Android` e `Graphics Android` ficam ocultas (`headerBox(kTabAndroid).w == 0`), e com `v.exportPlatform = 3` ficam visíveis; testar que `ProjectSettings::toJson()` não contém chaves de senha de keystore.

---

## 3. Arquivos alvo e conformidade (Leis 13, 34, 47)

| Arquivo | Linhas hoje | Estimativa depois | Lei 13 (`<= 1200`) |
|---|---:|---:|---|
| `apps/editor/project_settings.hpp` | 329 | ~430 | OK |
| `apps/editor/export_panel.hpp` | 329 | ~530 | OK |
| `apps/editor/editor_main_frame.hpp` | ~520 | ~521 | OK (+1 linha `setPreset`) |
| `apps/editor/settings_model.hpp` | 173 | ~195 | OK |
| `apps/editor/settings_panel.hpp` | 710 | ~715 | OK |
| `apps/editor/settings_panel.cpp` | 759 | ~770 | OK |
| `apps/editor/editor_settings_internal.hpp` | 204 | ~220 | OK |
| `apps/editor/editor_settings_rows.cpp` | 602 | ~670 | OK |
| `apps/editor/editor_settings_requests.cpp` | 571 | ~640 | OK |
| `apps/editor/editor_settings_controller.cpp` | 463 | ~475 | OK |
| `apps/editor/tests/test_settings_model.cpp` | 144 | ~165 | OK |
| `apps/editor/tests/test_settings_panel.cpp` | 68 | ~110 | OK |

- **Arquivos proibidos preservados:** `editor_view_sprite.cpp`, `selftest_light.cpp`, `editor_main_events.hpp`, `game_view_panel.hpp`, `CMakeLists.txt` **não** serão tocados.
- **Lei 34:** Todas as funções novas e modificadas terão `<= 80` linhas (verificado via `function_lines.py` após implementação).

---

## 4. Verificações executadas e `NÃO VERIFICADO`

- `python tools/leis/check_laws.py`: `Divida conhecida (lei: casos): 13: 5, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`.
- `python tools/leis/function_lines.py`: todas as funções novas e editadas `<= 77L` (`project_settings.hpp` max 54L, `export_panel.hpp` max 77L, `settings_model.hpp` max 18L, `settings_panel.hpp` max 9L, `settings_panel.cpp` max 68L, `editor_settings_controller.cpp::settingsValues` <= 80L, `test_settings_model.cpp` max 17L, `test_settings_panel.cpp` max 63L). As 3 funções pré-existentes `> 80L` (`addAdvancedLightRows` 89L, `applyLightingFormRequest` 246L, `selfTestSettingsLayout` 90L) permaneceram intocadas.
- `python tools/editor/check_translations.py`: `es: 1558 frases no codigo, 0 sem traducao` e `pt-BR: 1558 frases no codigo, 0 sem traducao`.
- **NÃO VERIFICADO:** compilação C++ e execução de `ctest` / `ToolEditor.exe` (proibidas neste ciclo sem builds automáticas).
