# Processo 067 — Ponto 1 (`SpriteUI` / Touch Android na MGE) + Auditoria Android de `PrincipiaSound` e `LightPrism`

**Responsável:** Professor Flow (`Gemini Hydrogen Medium`)  
**Porteiro (Juiz):** Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`)  
**Status:** SENTENÇA: APROVADO (auditoria pós-entrega do Juiz-1)

---

```
PLANO 067 — Ponto 1 (Touch/SafeArea Android na MGE) + Auditoria Android PrincipiaSound & LightPrism

RESUMO:
1. Fechar as 2 lacunas do Processo 066 na ponte MGE: corrigir ptrPhase/pressEnd para SDL_EVENT_FINGER_DOWN/UP/CANCELED
   em editor_main_events.hpp e adicionar applySafeAreaInsets (com SDL_GetWindowSafeArea protegido para Android) em game_view_panel.hpp.
2. Auditar PrincipiaSound e LightPrism para Android (ARM64, AAudio/OpenSL|ES, Vulkan/GLES3): PrincipiaSound ja tem
   guards #if PSS_X64 e miniaudio_endpoint; LightPrism e C++17 limpo mas precisa desabilitar DXR (DdgiTraceDxr) no mobile.
```

---

## Parte 1 — Plano Cirúrgico do Ponto 1 (Apenas 3 arquivos)

### Arquivos alvo (nenhum arquivo proibido tocado)
- `apps/editor/editor_main_events.hpp` (linhas `352-359`)
- `apps/editor/game_view_panel.hpp` (`SafeAreaInsets`, `applySafeAreaInsets`, `applyWindowSafeArea` com `#if defined(__ANDROID__) || defined(TOOL_TARGET_ANDROID)`)
- `apps/editor/tests/test_game_pointers.cpp` (regressão de ciclo `Down`/`Move`/`Up`/`Cancel` multi-dedo e `safeAreaInsetsClamp`)

### Mudanças planejadas
1. **`apps/editor/editor_main_events.hpp:352-359`:**
   - Atualizar `ptrPhase` para mapear `SDL_EVENT_FINGER_DOWN` -> `Phase::Down`, `SDL_EVENT_FINGER_UP` e `SDL_EVENT_FINGER_CANCELED` -> `Phase::Up`, `SDL_EVENT_FINGER_MOTION` -> `Phase::Move`.
   - Atualizar `pressEnd` para encerrar a captura em `e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_FINGER_UP || e.type == SDL_EVENT_FINGER_CANCELED`.
2. **`apps/editor/game_view_panel.hpp`:**
   - Definir `struct SafeAreaInsets { float left = 0.f, top = 0.f, right = 0.f, bottom = 0.f; };` e `inline sui::Box applySafeAreaInsets(sui::Box b, SafeAreaInsets in)` (reduzindo `b` e clampando `w >= 0.f`, `h >= 0.f`).
   - Definir `inline sui::Box applyWindowSafeArea(SDL_Window* win, sui::Box b)`: sob `#if defined(__ANDROID__) || defined(TOOL_TARGET_ANDROID)`, consulta `SDL_GetWindowSafeArea(win, &safe)` e aplica as margens; no desktop, devolve `b` intacto.
3. **`apps/editor/tests/test_game_pointers.cpp`:**
   - Adicionar `fingerCancelAndReleaseDoesNotStick()` e `safeAreaClamp()` (<= 30 linhas cada, Lei 34).

### Critérios 1–7 (Ponto 1)
1. **Ajuda o usuário?** Sim, evita captura presa no `gPanelRouter` em toques/cancelamentos e impede controles sob notch/barras no Android.
2. **Funciona hoje?** Não (`editor_main_events.hpp:352-359` trata `FINGER_*` como `Move` e não encerra `pressEnd`; `game_view_panel.hpp` não lê `SDL_GetWindowSafeArea`).
3. **Limita expansão?** Não; `SafeAreaInsets` desacopla a matemática de `SDL_Rect`.
4. **Exige revisão maior?** Não; 3 arquivos apenas.
5. **Afeta desempenho?** Zero (apenas 1 chamada por evento/quadro).
6. **Bem documentada?** Sim, comentários curtos em português explicando o porquê.
7. **Blocos e código alinhados?** Sim, prepara terreno para `047` (`InputButton` / `Joystick`).

---

## Parte 2 — Auditoria de Prontidão Android: `PrincipiaSound` e `LightPrism`

### 1. `PrincipiaSound` (`third_party/PrincipiaSound/` + `engine/audio/`)

| Aspecto | Situação Android (ARM64) | Prova (arquivo e linha) | Adaptação necessária |
|---|---|---|---|
| SIMD / x86 vs ARM64 | **Pronto** | `src/core/kernels_avx2.cpp:3`, `kernels_sse2.cpp:3`, `simd.cpp:30` | Todos usam `#if PSS_X64`; em ARM64 `bestSimdLevel()` retorna `Scalar` e `CMakeLists.txt:73` só passa `-mavx2` em `x86_64|AMD64|amd64`. |
| Saída de áudio (AAudio/OpenSL\|ES) | **Pronto via MGE** | `third_party/PrincipiaSound/CMakeLists.txt:112-117`, `engine/CMakeLists.txt:36-40`, `engine/audio/src/miniaudio_endpoint.cpp:33-50` | Fora do Windows, `pss::device` usa `miniaudio_endpoint.cpp` (miniaudio suporta AAudio e OpenSL\|ES no Android). Basta manter `TOOL_WITH_MINIAUDIO=ON` no preset Android. |
| Decoders / IO | **Pronto** | `src/formats/*.cpp`, `CMakeLists.txt:41-89` | C++20 padrão sem Win32; atenção apenas a caminhos de assets do APK (ler via `SDL_IOFromFile` / `AAsset` ou extração prévia para storage interno). |

### 2. `LightPrism` (`third_party/LightPrism/`)

| Aspecto | Situação Android (ARM64 / Vulkan / GLES3) | Prova (arquivo e linha) | Adaptação necessária |
|---|---|---|---|
| C++ / SIMD / OS | **Pronto** | `third_party/LightPrism/CMakeLists.txt:1-73` | C++17 puro; busca por `_WIN32`, `windows.h`, `immintrin.h`, `emmintrin.h` em `include/` e `src/` retornou zero ocorrências. |
| Backend gráfico | **Pronto via Diligent** | `src/Backends/Diligent/DiligentDevice.cpp` | Depende da compilação do `DiligentCore` para Android (Vulkan 1.1+ recomendado). |
| Shaders Compute & DXR | **Atenção no Mobile** | `shaders/Cluster/*.compute.hlsl`, `shaders/Rt/Ddgi2/DdgiTraceDxr.compute.hlsl` | `DdgiTraceDxr.compute.hlsl` usa DXR/RayQuery (indisponível na maioria das GPUs Android); Compute Shaders exigem Vulkan 1.1+ ou GLES 3.1+. **Ação futura (Ponto 4):** garantir fallback para `DdgiTrace.compute.hlsl` e desligar DXR no build Android. |

---

**MUDANÇAS FEITAS:**
1. `apps/editor/editor_main_events.hpp:352-363`: `ptrPhase` agora mapeia `SDL_EVENT_FINGER_DOWN` -> `Phase::Down`, `SDL_EVENT_FINGER_UP`/`SDL_EVENT_FINGER_CANCELED` -> `Phase::Up`, e `pressEnd` encerra captura tanto em `SDL_EVENT_MOUSE_BUTTON_UP` quanto em `SDL_EVENT_FINGER_UP`/`SDL_EVENT_FINGER_CANCELED`.
2. `apps/editor/game_view_panel.hpp:181-209`: adicionados `SafeAreaInsets`, `applySafeAreaInsets`, `applyWindowSafeArea` (`#if defined(__ANDROID__) || defined(TOOL_TARGET_ANDROID)` usando `SDL_GetWindowSafeArea`, fallback desktop intacto) e overload `setBody(sui::Box, SDL_Window*)`.
3. `apps/editor/tests/test_game_pointers.cpp:118-145`: adicionados `fingerCancelAndReleaseDoesNotStick()` e `safeAreaClamp()`.
4. Verificações estáticas:
   - `python tools/leis/check_laws.py` -> `Divida conhecida (lei: casos): 13: 5, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`.
   - `python tools/leis/function_lines.py` -> `editor_main_events.hpp` (maior 65L), `game_view_panel.hpp` (maior 61L), `test_game_pointers.cpp` (maior 14L).  
**NÃO VERIFICADO:** Compilação e execução em Android NDK / dispositivo físico.  
**COMO REVERTER:** Remover `docs/processos/067_FLOW_SPRITEUI_ANDROID_E_AUDITORIA_AUDIO_LP.md`.
