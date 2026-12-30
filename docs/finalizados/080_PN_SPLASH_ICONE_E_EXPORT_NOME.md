# Processo 080 — Plano Cirúrgico `PN-03` (Nome/Ícone do Executável) e `PN-07` (Splash Screen MALUS)

- **Data:** 28/12/2026
- **Autor:** Seeker-1 (somente leitura + plano `.md`; zero C++/HLSL/CMake alterado)
- **Escopo disjunto:** não sobrepõe `074`..`079` (foca apenas em nome/ícone do export e splash screen/recurso `.ico`).
- **Regras:** todas as funções novas/alteradas `<= 80L` (Lei 34), `check_laws.py` = `pioras: 0`, `check_translations.py` = `0 sem traducao`, `check_include_cycles.py` = `0 ciclos`.

---

## 1. `PN-03` (parte restante) — Nome personalizado do `.exe` e ícone do projeto no Export
- **Arquivos:**
  - `apps/editor/project_settings.hpp`: adicionar `std::string exeName;` (vazio = usar `projectName` sanitizado) e `std::string iconPath;` (caminho relativo dentro do projeto para `.ico`/`.png`).
  - `apps/editor/export.hpp`: em `xp::exportGame()`, calcular `const std::string base = baseName(s.exportPreset.exeName.empty() ? s.projectName : s.exportPreset.exeName);` mantendo 100% da validação de pasta obrigatória já entregue.
  - `apps/editor/export_panel.hpp`: adicionar campo `"Executable name"` e seletor `"Application icon"` (`.ico`/`.png`) com preview mínimo e i18n em `assets/lang/{en,pt-BR,es}.json`.
  - Serialização backward-compatible (Lei 134): campos ausentes carregam como `""`.
- **Fallback/Segurança:** rejeitar path traversal em `iconPath` (deve permanecer confinado ao projeto); se a aplicação do ícone falhar no Windows (`BeginUpdateResource` / `UpdateResource`), avisar via `r.err` ou warning claro `TOOL-Wxxx` sem corromper o executável exportado.

---

## 2. `PN-07` — Splash Screen oficial da **MALUS GAME ENGINE** + ícone `.ico` oficial
- **Assets oficiais já presentes no repositório:**
  - `docs/imagens/malus logotipo inverted fundo preto.png`
  - `docs/imagens/malus logotipo inverted fundo branco.png`
- **Ícone oficial Windows (`.ico`):**
  - Converter `malus logotipo inverted fundo preto.png` para `apps/editor/assets/malus_icon.ico` (tamanhos 16/32/48/256 px) via script Python em `tools/docs/` ou `tools/build/` (reproduzível, sem dependência de edição manual).
  - Registrar `IDI_ICON1 ICON "assets/malus_icon.ico"` em `apps/editor/tool_editor.rc` (hoje o `.rc` de 31L contém apenas `VERSIONINFO`).
  - Copiar o logo otimizado para `assets/branding/malus_logo_dark.png` (evitando acoplar o runtime em `docs/`).
- **Módulo standalone de curva de fade (sem janela):**
  - Criar `apps/editor/splash_state.hpp` (`<= 80L`):
    - Estados: `FadeIn → Hold → FadeOut → Done`.
    - Curva determinística (`alpha(t)` em `[0, 1]`), com `fadeInSec = 0.45f`, `holdSec = 0.90f`, `fadeOutSec = 0.45f`, `skip()` imediato e teto de segurança `maxTotalSec = 3.0f` (nunca trava boot).
    - Desabilitada automaticamente em `--selftest`, `--smoke` e modo headless (`SDL_VIDEODRIVER=dummy`).
  - Renderizar overlay centralizado do logo em `editor_main_boot.hpp` / `editor_main_frame.hpp` enquanto `!splash.done()`.

---

## 3. Testes automatizados sem janela
- **Novo teste CPU-only:** `apps/editor/tests/test_splash_and_export_name.cpp` (registrado em `apps/editor/CMakeLists.txt` como `Editor.SplashAndExportName`):
  1. Curva `SplashState`: `alpha(0) == 0`, monotonicidade no `FadeIn`, `alpha == 1` no `Hold`, monotonicidade decrescente no `FadeOut`, `done() == true` após `totalSec`.
  2. `skip()` encerra imediatamente (`done() == true`, `alpha == 0`).
  3. Timeout de segurança: `dt` degenerado (`NaN`/`Inf`/`-1`) não corrompe estado nem trava o boot.
  4. Sanitização de `exeName` via `xp::baseName`: default para `projectName`, transliteração de acentos (`"Ação"` → `"Acao"`), remoção de caracteres inválidos (`/`, `:`, `*`, `?`), nunca vazio.

---

## 4. Critérios de aceite e verificadores finais
1. `python tools/leis/check_laws.py` → `pioras: 0`.
2. `python tools/leis/function_lines.py apps/editor/splash_state.hpp apps/editor/export.hpp` → todas as funções `<= 80L`.
3. `python tools/editor/check_translations.py` → `0 sem traducao`.
4. `python tools/editor/check_include_cycles.py` → `0 ciclos`.
5. `Editor.SplashAndExportName` verde no `ctest`.
