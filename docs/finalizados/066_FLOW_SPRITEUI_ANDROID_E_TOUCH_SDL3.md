# Processo 066 — Auditoria de Compatibilidade Android do `SpriteUI` + Suficiência do `SDL3` para Controles Touch (`InputButton` / `Joystick`)

**Responsável:** Professor Flow (`Gemini Hydrogen Medium`)  
**Porteiro (Juiz):** Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`)  
**Status:** `CONCLUÍDO` (parecer aprovado pelo Juiz-1 e ajustes executados e arquivados no Processo `067` em `docs/finalizados/067_FLOW_SPRITEUI_ANDROID_E_AUDITORIA_AUDIO_LP.md`)

---

```
PLANO / PARECER 066 — Compatibilidade Android do SpriteUI e Suficiência do SDL3 para Touch (047)

RESUMO:
1. O SpriteUI já é compatível com Android na base: C++20 puro sem Win32, stb_truetype portátil, suporte a múltiplos
   dedos em SDL3InputAdapter/UIMultiPointerEventRouter/PanelInputSession, teclado virtual (SDL_StartTextInput) e UIScale.
2. O SDL3 já é suficiente para multi-toque simultâneo do Plano 25/047 (dedo 1 no Joystick + dedo 2 no InputButton + dedo 3
   na câmera), e a MGE já tem TouchState (10 dedos), game_pointers::Pointers e filtro de SDL_TOUCH_MOUSEID.
3. Há apenas 2 ajustes pontuais na ponte da MGE (editor_main_events.hpp:352-359 e safe area SDL_GetWindowSafeArea)
   necessários antes/junto da execução do 047 no Android.
```

---

## 1. Tabela de Prontidão Android do `SpriteUI` (`third_party/SpriteUi/`)

| Componente | Situação | Prova (arquivo e linha) | Observação / Ponte |
|---|---|---|---|
| Build / CMake / OS | **Pronto** | `third_party/SpriteUi/CMakeLists.txt:1-160` | C++20 puro; busca por `_WIN32` / `windows.h` retornou zero ocorrências em `include/` e `src/`. |
| Fontes (`stb_truetype`) | **Pronto** | `third_party/SpriteUi/CMakeLists.txt:135-145` | `SpriteUI_TextStb` (`TruetypeAtlas.cpp`, `TextShaper.cpp`) sem GDI/DirectWrite. |
| Eventos Touch SDL3 | **Pronto** | `third_party/SpriteUi/src/Platform/SDL3InputAdapter.cpp:113-170` | Mapeia `SDL_EVENT_FINGER_DOWN/MOTION/UP/CANCELED`, converte `0..1` para janela e cancela no `FOCUS_LOST` (`:102-109`). |
| Anti-duplicação Touch->Mouse | **Pronto** | `third_party/SpriteUi/src/Platform/SDL3InputAdapter.cpp:55, 65, 76` | Ignora `which == SDL_TOUCH_MOUSEID` em motion, button e wheel. |
| Multi-ponteiro | **Pronto** | `Input/MultiPointerRouter.hpp:16-42`, `Input/PanelInputSession.hpp:20-69` | `UIMultiPointerEventRouter` e `PanelInputSession` (`PointerId = uint64_t`) suportam múltiplos ponteiros simultâneos. |
| Teclado virtual / IME | **Pronto** | `third_party/SpriteUi/src/Platform/SDL3InputAdapter.cpp:290-309` | `SetTextInputActive` chama `SDL_StartTextInput`/`SDL_StopTextInput`; `SetTextInputArea` chama `SDL_SetTextInputArea`. |
| DPI / Escala Mobile | **Pronto** | `Text/UIScale.hpp:25-72`, `apps/editor/editor_main_boot.hpp:204` | `UIScale` suporta `0.5x..4.0x`; MGE já usa `SDL_GetWindowDisplayScale(rt.window)`. |
| Safe Area (notch/gestos) | **Lacuna no host** | `SDL3InputAdapter.cpp:121` | `SpriteUI` usa `SDL_GetWindowSize`; margem de `SDL_GetWindowSafeArea` precisa ser aplicada no host/viewport mobile. |

---

## 2. Suficiência do `SDL3` para Controles Touch (`047` — `InputButton` e `Joystick`)

- **Estado real de `047` (Plano 25):** planejado e aprovado no plano (`docs/planos/25_PLANO_UI_INPUT_BOTAO_E_JOYSTICK.md`), **ainda não implementado em C++** (`UiKind::InputButton` e `UiKind::Joystick` não existem em `apps/editor/canvas_model.hpp`).
- **O `SDL3` é suficiente para multi-toque simultâneo?** **Sim.**
  - `SDL_TouchFingerEvent` fornece `fingerID` distinto por dedo e coordenadas normalizadas `0..1` + `SDL_EVENT_FINGER_CANCELED`.
  - `engine/input/include/tool/input/touch.hpp:25-80` (`TouchState`) suporta até 10 dedos simultâneos (`kMaxTouches = 10`).
  - `apps/editor/game_pointers.hpp:58-150` (`Pointers`) já separa `presses_` (botões) e `touches_` (toques livres na câmera) por `uint64_t id` (`kMouse = 0`, `fingerID + 1`).
  - `apps/editor/editor_view_panels.cpp:165-186` (`forwardTouch`) converte `tfinger.x * w`, `tfinger.y * h`, filtra `SDL_MOUSE_TOUCHID` / `SDL_PEN_TOUCHID` (`:169`), propaga `Kind::Cancel` (`:174-175`) e cancela tudo em `SDL_EVENT_WINDOW_FOCUS_LOST` (`:167`).
  - `apps/editor/game_view_panel.hpp:135-145` filtra `SDL_TOUCH_MOUSEID` para o 1º dedo não virar clique duplo de mouse no jogo.

### Lacunas concretas encontradas na ponte MGE (`SDL3` -> Editor / Runtime)

1. **`apps/editor/editor_main_events.hpp:352-359` (`ptrPhase` e `pressEnd`):**
   - `ptrPhase` só checa `SDL_EVENT_MOUSE_BUTTON_DOWN/UP/WHEEL` e cai em `Phase::Move` para `SDL_EVENT_FINGER_*`; `pressEnd` só checa `SDL_EVENT_MOUSE_BUTTON_UP` (ignora `SDL_EVENT_FINGER_UP` e `SDL_EVENT_FINGER_CANCELED`). Se um toque passar para `dispatchEditorEvent`, `gPanelRouter` pode ficar com captura presa.
2. **Safe Area no Android (`SDL_GetWindowSafeArea`):**
   - `apps/editor/game_view_panel.hpp:165-179` (`prepare`/`setBody`) usa a janela inteira sem consultar `SDL_GetWindowSafeArea`, o que pode colocar `Joystick`/`InputButton` (cantos inferiores do `047`) sob barras de navegação/notch no Android.
3. **`SDL_HINT_TOUCH_MOUSE_EVENTS`:**
   - A MGE não define `SDL_HINT_TOUCH_MOUSE_EVENTS` explicitamente; hoje `forwardTouch` devolve `true` para `SDL_EVENT_FINGER_*` e o restante do editor depende do SDL3 sintetizar mouse para o 1º dedo. No modo jogo (`--player` / Android), isso funciona porque `game_view_panel.hpp` já filtra `SDL_TOUCH_MOUSEID`.

---

## 3. Critérios Obrigatórios (1 a 7) e Plano Cirúrgico de Ponte (opcional/futuro)

- **ITENS:**
  1. `SpriteUI` Android readiness — **manter e documentar** — 1. Ajuda? Sim, núcleo já é portátil e multi-touch. 2. Funciona hoje? Sim (`CMakeLists.txt`, `SDL3InputAdapter.cpp`, `MultiPointerRouter.hpp`, `UIScale.hpp`). 3. Limita expansão? Não. 4. Exige revisão maior? Não. 5. Desempenho? Neutro. 6. Documentada? Sim. 7. Alinhada? Sim.
  2. Ponte MGE (`editor_main_events.hpp:352-359` + `SDL_GetWindowSafeArea` no modo player/Android) — **sugerir / mudar em etapa própria quando liberar C++** — 1. Ajuda? Sim, evita captura presa no `gPanelRouter` em `FINGER_UP/CANCELED` e respeita notch/barras no Android. 2. Funciona hoje? Parcialmente (`forwardTouch` cobre o `GamePanel`, mas `editor_main_events.hpp:352-359` ignora `FINGER_DOWN/UP/CANCELED`). 3. Limita expansão? Não. 4. Exige revisão maior? Não (correção cirúrgica de ~6 linhas em `editor_main_events.hpp` + leitura opcional de `SDL_GetWindowSafeArea` em `game_view_panel.hpp` / `047`). 5. Desempenho? Zero impacto. 6. Documentada? Sim. 7. Alinhada? Sim com `047` (Plano 25).

**DEVOLVIDO AO PLANEJADOR:** Nenhum bloqueio arquitetural no `SpriteUI` nem no `SDL3` para iniciar `047` ou portar para Android.  
**MUDANÇAS FEITAS:** Nenhuma edição C++/CMake nesta rodada (somente este documento de auditoria).  
**NÃO VERIFICADO:** Compilação cruzada com Android NDK e execução em dispositivo Android físico/emulador.  
**COMO REVERTER:** Apagar `docs/processos/066_FLOW_SPRITEUI_ANDROID_E_TOUCH_SDL3.md`.
