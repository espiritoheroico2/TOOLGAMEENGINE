# Processo 064 — Análise e Plano de Exportação Direta de Projetos da ToolEngine para Android

- **Relator:** Professor Flow (`Gemini Hydrogen Medium`)
- **Juiz:** Juiz-2 (`0ed72589-4ed1-4b12-9d1e-384c1e622d68`)
- **Plano:** `docs/planos/30_PLANO_EXPORTACAO_ANDROID.md`
- **Modo:** Análise e Planejamento apenas (sem edição de C++/HLSL/CMake, sem instalação de pacotes, sem builds, sem git de escrita).

---

## Parecer Técnico

```
PLANO 030 — Exportação Direta de Projetos da ToolEngine para Android
RESUMO:
Imagine que hoje o jogo exportado pela ToolEngine é uma cópia do próprio editor (com botão --player),
usando o compilador do Visual Studio para gerar DLLs de script no Windows. Para rodar direto no
Android, precisamos de um executável de jogo separado (tool_player), compilar scripts para .so ARM64
com o NDK, passar a janela do Android ao Diligent e empacotar tudo em APK/AAB via Gradle e android CLI.

HOJE:
- Ambiente local: ANDROID_HOME, ANDROID_SDK_ROOT, ANDROID_NDK_HOME, JAVA_HOME, GRADLE_HOME vazios;
  `android`, `adb`, `java`, `javac`, `gradle`, `ninja` ausentes no PATH; pastas padrão de SDK inexistentes.
- `apps/editor/project_settings.hpp:36-47`: kExportPlatforms[3] = "Android (ARM64)", mas platformAvailable(3) = false.
- `apps/editor/export.hpp:66-120`: copia ToolEditor.exe (--player) + DLLs + Data/Scripts (Windows-only).
- `apps/editor/script_compiler.hpp:132-279`: chama vcvars64.bat + cl.exe -> .dll.
- `apps/editor/script_host.hpp:183-196`: carrega scripts com LoadLibraryW / GetProcAddress.
- `engine/rhi_diligent/src/diligent_device_init.cpp:7-16`: fillWindow() só trata _WIN32 e __linux__.

PROPOSTA:
Plano em 6 etapas incrementais (docs/planos/30_PLANO_EXPORTACAO_ANDROID.md), começando pela instalação
do ecossistema Android (`android` CLI + SDK 36 + NDK r28c+ + JDK 17+), criação do alvo enxuto `tool_player`,
compilação cruzada de scripts para `jniLibs/arm64-v8a/*.so`, ponte `ANativeWindow*`/assets/ciclo de vida,
template Gradle APK/AAB assinado e botão "Export & Run" no ExportPanel via `android` CLI.

ITENS:

1. Ambiente local + `android` CLI — criar/instalar (Etapa 1)
   - 1) Ajuda o usuário? Sim: sem SDK/NDK/JDK não existe build Android.
   - 2) Funciona hoje? Não: diagnóstico local em 27/12 mostrou 100% das ferramentas ausentes.
   - 3) Limita expansão? Não: `android` CLI automatiza SDK, NDK, emuladores e deploy.
   - 4) Exige revisão maior? Não: apenas setup de ambiente + toolchain CMake.
   - 5) Desempenho? Não se aplica em runtime (consome ~6–10 GB de disco no PC).
   - 6) Documentado? Sim, na Ficha da Etapa 1 do Plano 30.
   - 7) Alinhado? Sim, atende exigência Google Play (API 36 + páginas 16 KB do NDK r28c+).

2. Runtime separado `tool_player` (`apps/player/`) — mudar (Etapa 2)
   - 1) Ajuda? Sim: separa o jogo do editor (beneficia Android, Windows e Linux).
   - 2) Funciona hoje? Não: `export.hpp:86` copia `ToolEditor.exe` inteiro.
   - 3) Limita expansão? Pelo contrário, destrava WebAssembly e consoles no futuro.
   - 4) Mexe em outros sistemas? Sim, extrai loop `--player` de `apps/editor/editor_main_boot.hpp`.
        Devolvido na ficha como risco controlado e opt-in (`TOOL_BUILD_PLAYER`).
   - 5) Desempenho? Melhora startup e reduz tamanho do pacote (< 35 MB vs editor completo).
   - 6) Documentado? Sim, Ficha da Etapa 2.
   - 7) Alinhado? Sim, preserva `apps/editor/` funcionando igual.

3. Scripts C++ para Android ARM64 (`.so` em `jniLibs`) — mudar (Etapa 3)
   - 1) Ajuda? Sim: usuário escreve o mesmo C++ e o editor compila para ARM64.
   - 2) Funciona hoje? Não: `script_compiler.hpp:220` exige `cl.exe`; `script_host.hpp:183` usa `LoadLibraryW`.
   - 3) Limita expansão? Não: `native_script_api.hpp` já é ABI C pura.
   - 4) Mexe em outros sistemas? Sim: adiciona caminho `#if defined(__ANDROID__)` (`dlopen`/`dlsym`) em `script_host.hpp`.
   - 5) Desempenho? Mantém código nativo compilado (`-O2`), sem interpretador.
   - 6) Documentado? Sim, Ficha da Etapa 3 (incluindo restrição SELinux do Android 10+ que exige `.so` em `jniLibs/`).
   - 7) Alinhado? Sim, mesmo cache por hash do PC.

4. RHI Diligent (`ANativeWindow*`), Áudio (`miniaudio`), Assets e Ciclo de Vida — mudar (Etapa 4)
   - 1) Ajuda? Sim: sem isso o app abre tela preta ou fecha ao minimizar.
   - 2) Funciona hoje? Em parte: `engine/audio/src/miniaudio_endpoint.cpp` já suporta AAudio/OpenSL|ES;
        `touch.hpp` já suporta 10 dedos; SDL3 já tem `SDL_android.c`. Falta `fillWindow()` Android em
        `diligent_device_init.cpp:7`, `GLESv3`/`EGL` em `engine/CMakeLists.txt:135`, leitura de APK e eventos de pause.
   - 3) Limita expansão? Não: Vulkan/GLES3 e `SDL_IOFromFile` são padrão multiplataforma.
   - 4) Mexe em outros sistemas? Sim: `engine/CMakeLists.txt`, `rhi_diligent`, `platform/src/sdl_window.cpp`.
   - 5) Desempenho? Neutro/positivo (extração única para internal storage; Vulkan preferencial).
   - 6) Documentado? Sim, Ficha da Etapa 4.
   - 7) Alinhado? Sim, aponta para o Plano 23 para toque/UI responsiva sem duplicar dono.

5. Template Gradle + Empacotamento APK/AAB assinado — mudar (Etapa 5)
   - 1) Ajuda? Sim: gera `.apk`/`.aab` pronto para instalar ou publicar.
   - 2) Funciona hoje? Não existe template nem invocação Gradle em `apps/editor/export.hpp`.
   - 3) Limita expansão? Não: template isolado em `tools/android_template/`.
   - 4) Mexe em outros sistemas? Apenas `apps/editor/export.hpp` e `project_settings.hpp` (`ExportPreset`).
   - 5) Desempenho? Não afeta runtime; build Gradle incremental ~30s no PC.
   - 6) Documentado? Sim, Ficha da Etapa 5.
   - 7) Alinhado? Sim, usa `android` CLI / Gradle padrão.

6. Integração no `ExportPanel` com `android` CLI — mudar (Etapa 6)
   - 1) Ajuda? Sim: 1 clique para exportar, instalar e abrir no celular/emulador.
   - 2) Funciona hoje? Não: `platformAvailable(3)` retorna `false` (`project_settings.hpp:39-47`).
   - 3) Limita expansão? Não.
   - 4) Mexe em outros sistemas? Apenas `export_panel.hpp` e `project_settings.hpp`.
   - 5) Desempenho? Roda em `std::async` (`export_panel.hpp:88`), sem travar a UI do editor.
   - 6) Documentado? Sim, Ficha da Etapa 6.
   - 7) Alinhado? Sim.

DEVOLVIDO AO PLANEJADOR:
- A Etapa 2 (`tool_player`) toca a fronteira entre `Editor` (`editor_state.hpp`) e runtime puro;
  o Plano 29 já está tratando da redução de monolitos do editor, então a Etapa 2 deve coordenar com ele.
- Texturas comprimidas (BC1/BC4 vs ASTC/ETC2) no `texture_cache::package` precisam de decisão técnica na Etapa 4/5.

MUDANÇAS FEITAS:
Nenhuma mudança em código C++/HLSL/CMake nesta rodada (modo análise e plano apenas).
Criados:
- `docs/planos/30_PLANO_EXPORTACAO_ANDROID.md`
- `docs/processos/064_FLOW_EXPORTACAO_ANDROID.md`

ENSINO (para quem está começando a exportar para Android):
Pense no jogo exportado hoje como um "restaurante inteiro" (o editor) que você embrulha para viagem
com uma placa "só entre na sala de jantar" (`--player`). No Windows isso funciona, mas no celular
não cabe na mochila. O plano separa a "cozinha" (editor) do "prato pronto" (`tool_player`), traduz
as receitas C++ (scripts) para a língua do celular (`.so` ARM64) e usa a `android` CLI como entregador
automático que empacota o APK e abre direto no aparelho.

NÃO VERIFICADO:
- Nenhuma compilação, build ou execução Android realizada (ambiente sem SDK/NDK/JDK/Gradle/`android` CLI).
- Comportamento de shaders `LightPrism` em GPUs mobile e texturas BC vs ASTC/ETC2.

COMO REVERTER:
Remover `docs/planos/30_PLANO_EXPORTACAO_ANDROID.md` e `docs/processos/064_FLOW_EXPORTACAO_ANDROID.md`.
```

---

## Sentença do Juiz-2 (27/12/2026)

- **SENTENÇA:** `APROVADO` (plano apenas — execução condicionada às decisões D1–D4 do João e à coordenação com Lei 4 / Plano 29).
- **Leis:** Lei 3, Lei 4, Lei 5, Lei 13/14/15/34/47 cumpridas no plano.
- **Lacunas:** nenhuma no plano.
- **Não verificado:** compilação/execução Android (ambiente sem SDK/NDK/JDK/Gradle/`android` CLI), shaders `LightPrism` em mobile e texturas BC vs ASTC/ETC2.
