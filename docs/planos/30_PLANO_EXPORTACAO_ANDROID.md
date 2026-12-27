# 30 — Exportação Direta de Projetos da ToolEngine para Android

> Pedido do João em 27/12/2026: avaliar como exportar projetos da ToolEngine **diretamente para Android** aproveitando o ecossistema Google / `android` CLI, **sem alterar a engine para uma única plataforma** (criando canais plugáveis de exportação multiplataforma: pacote `.toolpack`, `.apk` de teste/sideload e `.aab` assinado para publicação na Google Play Store), com ambiente instalado em `C:\ANDROID`.
>
> **Status:** Plano v2 revisado pelo Gemini Neon (Processo 064) — **produção Android pausada até fechar os bugs restantes**; apenas a instalação do ambiente em `C:\ANDROID` ocorre agora.

---

## Capa

### 1. Objetivo

1. **Arquitetura multiplataforma por canais (`ExportChannel` / `IExportTarget`):** manter o núcleo da ToolEngine 100% agnóstico a plataforma e organizar a exportação em **canais plugáveis** (`Windows`, `Linux`, `AndroidApk`, `AndroidAab`, `PackageOnly` `.toolpack`), para que novas plataformas (Web, macOS, iOS, consoles) entrem sem reescrever o núcleo.
2. **Canal Android completo com assinatura Play Store:** permitir escolher **"Android (ARM64)"** na janela *Export game*, gerar pacote **`.toolpack`**, **`.apk` assinado** (v2/v3/v4 para teste/sideload) ou **`.aab` assinado** (*Android App Bundle*, formato obrigatório na Google Play Store), gerenciar Keystore (`.jks`/`.keystore`) com segurança (sem gravar senhas em texto puro no `project.json`), e opcionalmente instalar/rodar direto em celular ou emulador usando `android` CLI em `C:\ANDROID`.

### 2. É necessário?

**Sim.** Hoje o editor já lista `"Android (ARM64)"` na UI de exportação (`apps/editor/project_settings.hpp`), mas a opção fica apagada e bloqueada (`platformAvailable(3)` retorna `false`), e a janela exibe: *"Not available in this build yet. Android, Web and UWP need their own toolchains"* (`apps/editor/export_panel.hpp`). Sem este plano, jogos feitos na engine só rodam no Windows x64 ou Linux x64 onde o editor foi compilado.

### 3. Estado real (lido no código em 27/12/2026)

| Assunto | Situação | Prova (arquivo e símbolo) |
|---|---|---|
| Núcleo da engine (`core`, `ecs`, `scene`, `physics`, `anim`, `ai`, `narrative`) | **Pronto** (C++20 padrão, sem dependência de Win32/editor) | `engine/CMakeLists.txt` (`tool_module`) |
| Entrada multi-toque (até 10 dedos) | **Pronto** | `engine/input/include/tool/input/touch.hpp` (`TouchState`, `Touch`) |
| Janela e entrada SDL3 | **Pronto na base** (SDL3 vendorizado tem backend Android completo) | `engine/platform/src/sdl_window.cpp`; `third_party/SDL3/src/core/android/SDL_android.c` |
| Áudio fora do Windows (AAudio / OpenSL\|ES via miniaudio) | **Pronto** (liga automático quando `NOT WIN32` e `TOOL_WITH_MINIAUDIO=ON`) | `engine/audio/src/audio.cpp`; `engine/audio/src/miniaudio_endpoint.cpp`; `cmake/Dependencies.cmake` |
| UI do jogo (`SpriteUI` núcleo) | **Pronto** (agnóstico a plataforma; sem SDL3 no núcleo) | `third_party/SpriteUi/CMakeLists.txt` |
| RHI Diligent (Vulkan / GLES3) | **Em parte** (DiligentCore tem `Platforms/Android` e `engine/CMakeLists.txt` linka `Diligent-AndroidPlatform`, mas `fillWindow` ignora Android e `spv_dxcompiler.dll` é hardcoded) | `engine/rhi_diligent/src/diligent_device_init.cpp` (`fillWindow`, `initVulkanDevice`) |
| Exportação atual (`xp::exportGame`) | **Não existe para Android** (copia `ToolEditor.exe` + `--player` + `.dll`s) | `apps/editor/export.hpp` (`exportGame`); `apps/editor/project_settings.hpp` (`platformAvailable`) |
| Scripts C++ nativos | **Não existe para Android** (compila `.dll` com `cl.exe`/`vcvars64.bat` e carrega com `LoadLibraryW`) | `apps/editor/script_compiler.hpp` (`compileCppToDll`); `apps/editor/script_host.hpp` |
| Ambiente Android neste PC | **Ausente** (`android`, `adb`, `java`, `javac`, `gradle`, `ninja`, `ANDROID_HOME`, `ANDROID_NDK_HOME` não encontrados) | Verificação local em 27/12/2026 |

### 4. Tabela de impeditivos reais hoje (100% honesto)

| # | Impeditivo | Por que trava hoje | Como destravar |
|---|---|---|---|
| I1 | **Ambiente Android ausente no PC** | Sem `android` CLI, JDK, Android SDK, NDK, Gradle e `adb` instalados ou no `PATH` | Instalar via `android` CLI (`android sdk install`) + JDK 17+ |
| I2 | **Sem Player Runtime separado** | `exportGame()` copia o `ToolEditor.exe` inteiro com `--player`. O editor tem compilador MSVC e painéis pesados que não cabem/compilam no Android | Criar alvo CMake `tool_player` (`libtool_player.so`) só com runtime da engine |
| I3 | **Scripts C++ acoplados ao MSVC (`.dll`)** | `script_compiler.hpp` chama `cl.exe`; `script_host.hpp` usa `LoadLibraryW`. Android usa ARM64 `.so` e proíbe `dlopen` de pasta gravável no Android 10+ (SELinux) | Compilar scripts com Clang do NDK para `jniLibs/arm64-v8a/` dentro do APK (ou link estático no `tool_player`) |
| I4 | **Diligent sem `ANativeWindow*` e com `OpenGL::GL` desktop** | `fillWindow()` só trata `_WIN32` e `__linux__`; `engine/CMakeLists.txt` exige `OpenGL::GL` e `diligent_device_init.cpp` aponta para `spv_dxcompiler.dll` | Passar `SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER` para `w.pAWindow` e ajustar CMake Android para `GLESv3`/`EGL` + Vulkan |
| I5 | **Leitura de `assets/` e `Data/` dentro do APK** | No PC a engine lê arquivos soltos no disco via `std::filesystem`; no Android os assets ficam compactados dentro do APK | Ler via `SDL_IOFromFile` (`AAssetManager`) ou extrair `Data/Project` na 1ª execução para `SDL_GetAndroidInternalStoragePath()` |
| I6 | **Sem empacotamento APK/AAB, assinatura e ciclo de vida** | Não há `AndroidManifest.xml`, projeto Gradle, `keystore`, nem tratamento de `SDL_EVENT_WILL_ENTER_BACKGROUND` (pausar áudio/GPU) | Gerar template Gradle + integrar `android run` / `android install` |

### 5. Fora do escopo (e em qual plano está)

- **Toque multi-dedo, botões/analógico na tela e Canvas responsivo (16:9 / 9:16):** já pertencem ao [Plano 23 — Celular: toque, controle e exportação](23_PLANO_MOBILE_E_TOUCH.md) (etapas 0–4).
- **iOS / macOS:** fora deste plano (exige Mac e conta Apple Developer).
- **Perfis gráficos pesados de 3D (Ray Tracing / DDGI móvel):** fica para etapa futura após o primeiro quadro 2D/3D básico rodar no aparelho.

### 6. Depende de

- Decisões D1 a D4 do João (seção 8).
- Instalação das ferramentas externas da Etapa 1 (SDK, NDK r28c+, JDK 17+, `android` CLI).

### 7. Etapas

| Ordem | Etapa | Situação | Tamanho | O que libera |
|---:|---|---|---|---|
| 1 | Ambiente local em `C:\ANDROID` (JDK 21, `android` CLI, SDK 36, NDK r28c+) | Em instalação | P | PC pronto para compilar C++ ARM64, assinar APK/AAB e falar com emulador/celular |
| 2 | Arquitetura de Canais de Exportação (`ExportChannel` / `.toolpack`) + alvo `tool_player` enxuto | Aguardando bugs | G | Motor de exportação multiplataforma plugável sem alterar o núcleo + binário `tool_player` separado do editor |
| 3 | Scripts C++ para Android ARM64 (`.so` / estático) | Aguardando bugs | M | Scripts `.tool.cpp` rodando no celular sem MSVC |
| 4 | Janela, GPU (`ANativeWindow*`), Assets e Ciclo de Vida | Aguardando bugs | M | Primeiro quadro desenhado, som tocando e pausa ao minimizar |
| 5 | Template Gradle + Empacotamento `.apk` / `.aab` + Assinatura Play Store | Aguardando bugs | M | `exportGame()` gera `.toolpack`, `.apk` assinado (v2/v3/v4) e `.aab` pronto para Google Play Store |
| 6 | Integração no `ExportPanel` com `android` CLI + Gestor de Keystore | Aguardando bugs | P | UI de assinatura segura + botão *"Export & Run"* envia e abre direto no aparelho/emulador |

### 8. Decisões do usuário

| Nº | Pergunta | Recomendação | Consequência |
|---|---|---|---|
| D1 | Qual nível mínimo de Android (`minSdk`) e alvo (`targetSdk`)? | `minSdk 24` (Android 7.0, Vulkan 1.0 + GLES 3.2) e `targetSdk 36` (exigência atual da Google Play desde 31/08/2026) | Cobre >95% dos aparelhos ativos e atende à loja Google Play |
| D2 | Usar `android` CLI para gerenciar SDK/emulador/deploy direto do editor? | **Sim.** Instalar `android` CLI + NDK r28c+ (páginas de 16 KB exigidas pela Google Play) | Permite `Export & Run` com um clique e testes automatizados via `android screen` |
| D3 | Scripts C++ no Android: `.so` por script em `jniLibs/arm64-v8a/` ou linkados estaticamente no `libtool_player.so`? | `.so` em `jniLibs/arm64-v8a/` (compilados pelo Clang do NDK durante o export) | Mantém o mesmo modelo de cache por hash do PC e evita recompilar a engine inteira a cada script |
| D4 | Primeiro teste em emulador (x86_64/arm64) ou aparelho físico USB (`adb`)? | Começar no emulador via `android emulator` para validar boot/APK e validar toque/GPU em aparelho físico via USB | Acelera o ciclo inicial sem depender do cabo, mas desempenho real só no aparelho |

---

## Ficha da Etapa 1 — Ambiente local (`android` CLI, SDK, NDK r28c+, JDK)

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Ter `android` CLI, JDK 17+, Android SDK (`platforms;android-36`), NDK r28c+ (suporte a páginas de 16 KB), `adb` e um AVD funcionando no PC de desenvolvimento. |
| **Por que agora** | Diagnóstico de 27/12 mostrou que nenhuma ferramenta Android está instalada (`ANDROID_HOME` vazio; `android`, `adb`, `java`, `gradle` ausentes). |
| **Arquivos** | Nenhum arquivo C++ alterado. Opcional: `docs/referencia/COMPILAR_ANDROID.md` e `cmake/android-arm64.toolchain.cmake` (wrapper de preset CMake). |
| **Passos** | 1. Instalar `android` CLI oficial no Windows.<br>2. Instalar JDK 17+ e configurar `JAVA_HOME`.<br>3. Rodar `android sdk install platform-tools build-tools platforms/android-36 ndk` (r28c+).<br>4. Criar/validar 1 AVD com `android emulator` e testar `android info`. |
| **Testes** | Comando `android info` e `adb version` retornam SDK/NDK válidos (hoje falham por ausência). |
| **Medição** | Não se aplica (etapa de preparação de toolchain; sem código de runtime). |
| **Aceite** | [ ] `android info` mostra SDK e NDK.<br>[ ] `javac -version` >= 17.<br>[ ] `cmake` configura um projeto C++ mínimo usando `android.toolchain.cmake` do NDK. |
| **Riscos** | Espaço em disco (~6–10 GB para SDK + NDK + imagem de emulador). |
| **Como reverter** | Remover variáveis de ambiente e desinstalar a pasta do SDK. |
| **Leis** | Nenhuma alteração no código da engine nesta etapa. |

---

## Ficha da Etapa 2 — Runtime enxuto `tool_player` (separado do editor)

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Criar o alvo CMake `tool_player` (executável no desktop, `SHARED` `libtool_player.so` no Android com `SDL_main`) contendo apenas o loop de jogo, sem painéis de edição nem compilador MSVC. |
| **Por que agora** | Hoje `apps/editor/export.hpp:86` copia `ToolEditor.exe` inteiro. Não é viável compilar `apps/editor/` (890 linhas de CMake com `mesh_editor`, `shader_graph`, `script_compiler`, etc.) para Android. |
| **Arquivos** | Novo: `apps/player/CMakeLists.txt` e `apps/player/main.cpp`. Reutiliza: `tool::scene`, `tool::render`, `tool::rhi_diligent`, `tool::audio`, `tool::physics`, `tool::input`, `SpriteUi::SpriteUI`. |
| **Passos** | 1. Extrair inicialização comum de jogo (`--player`) de `apps/editor/editor_main_boot.hpp` para um cabeçalho/módulo compartilhado ou `apps/player/main.cpp`.<br>2. Criar alvo `tool_player` em `apps/player/CMakeLists.txt` (sem `TOOL_WITH_EDITOR`).<br>3. Compilar `tool_player` primeiro no Windows/Linux para provar paridade com `--player`.<br>4. Compilar `libtool_player.so` com o NDK `arm64-v8a`. |
| **Testes** | `tool_player --frames 3` abre uma cena de exemplo e sai com código 0 (antes não existia alvo separado). |
| **Medição** | Tamanho do binário: meta `libtool_player.so` ARM64 <= 35 MB (stripped), muito menor que o editor completo. |
| **Aceite** | [ ] `tool_player` roda cena 2D/3D no PC sem depender de `tool_editor_state`.<br>[ ] `libtool_player.so` compila sem erros no toolchain Android ARM64. |
| **Riscos** | Código de runtime hoje misturado dentro de `Editor` (`editor_state.hpp`). Mitigação: mover apenas o mínimo necessário por vez (sem quebrar o editor). |
| **Como reverter** | Manter `TOOL_BUILD_PLAYER=OFF` por padrão no `CMakeLists.txt`. |
| **Leis** | Lei 13 (arquivos <= 1.200L), Lei 34 (funções <= 80L). |

---

## Ficha da Etapa 3 — Scripts C++ nativos para Android ARM64

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Permitir que scripts `.tool.cpp` da cena sejam compilados para `libscript_<hash>.so` (ARM64) no Windows e carregados no Android via `dlopen`/`dlsym`. |
| **Por que agora** | `apps/editor/script_compiler.hpp:220` só chama `cl.exe` (MSVC Windows) e `apps/editor/script_host.hpp:183` só usa `LoadLibraryW`. |
| **Arquivos** | Muda: `apps/editor/script_compiler.hpp` (ou novo `script_compiler_android.hpp`), `apps/editor/script_host.hpp`, `apps/editor/export.hpp`. |
| **Passos** | 1. Adicionar em `script_compiler` um caminho `compileCppToAndroidSo()` usando `aarch64-linux-android24-clang++ -shared -fPIC -O2 -std=c++20` do NDK.<br>2. Em `script_host.hpp`, adicionar `#if defined(__ANDROID__)` usando `dlopen("libscript_<hash>.so", RTLD_NOW)` e `dlsym` para `ToolScript_*`.<br>3. No export Android, colocar os `.so` em `app/src/main/jniLibs/arm64-v8a/` (exigência do SELinux no Android 10+ para permitir `dlopen`). |
| **Testes** | Compilar um script de movimento simples para `arm64-v8a` e verificar com `llvm-readelf` / `file` que é ELF AArch64 com símbolos `ToolScript_Start`/`Update` exportados. |
| **Medição** | Tempo de compilação de 1 script no NDK Clang: meta < 2s com cache por hash. |
| **Aceite** | [ ] Script compila no Windows gerando `.so` ARM64.<br>[ ] `script_host` carrega e executa `ToolScript_Update` no Android sem erro `dlopen`. |
| **Riscos** | Uso de headers de STL incompatíveis entre `libtool_player.so` e `libscript_*.so`. Mitigação: a ABI `native_script_api.hpp` já é C pura! Usar `-static-libstdc++` ou `libc++_shared.so` consistente. |
| **Como reverter** | Caminho Windows (`compileCppToDll` / `LoadLibraryW`) permanece intacto atrás de `#if defined(_WIN32)`. |
| **Leis** | Lei 13, Lei 34. |

---

## Ficha da Etapa 4 — Janela (`ANativeWindow*`), GPU, Assets no APK e Ciclo de Vida

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Fazer o `tool_player` abrir a janela SDL3 no Android, inicializar Diligent (Vulkan ou GLES3), ler `assets/` e `Data/Project/` de dentro do APK, tocar áudio via `miniaudio` (AAudio) e pausar/retomar sem crash ao minimizar. |
| **Por que agora** | `diligent_device_init.cpp:7` deixa `dl::NativeWindow` vazio fora de Windows/Linux; `engine/CMakeLists.txt:135` exige `OpenGL::GL` desktop; `std::filesystem` não enxerga arquivos compactados dentro do `.apk`. |
| **Arquivos** | Muda: `engine/rhi_diligent/src/diligent_device_init.cpp`, `engine/CMakeLists.txt`, `engine/platform/src/sdl_window.cpp`, `apps/player/main.cpp`. |
| **Passos** | 1. Em `fillWindow()`, adicionar `#elif defined(__ANDROID__)` atribuindo `w.pAWindow = info.nativeWindow;` (obtido via `SDL_GetPointerProperty(..., SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr)`).<br>2. Em `diligent_device_init.cpp`, não setar `spv_dxcompiler.dll` no Android; em `engine/CMakeLists.txt`, linkar `GLESv3` e `EGL` no `ANDROID` em vez de `OpenGL::GL`.<br>3. No boot do `tool_player` Android, extrair/sincronizar `Data/Project` e `assets` via `SDL_IOFromFile` (ou `AAssetManager`) para `SDL_GetAndroidInternalStoragePath()` na 1ª execução.<br>4. Tratar `SDL_EVENT_WILL_ENTER_BACKGROUND` / `SDL_EVENT_DID_ENTER_FOREGROUND` (pausar/retomar áudio e recriar swapchain se `ANativeWindow*` mudar). |
| **Testes** | Rodar no emulador/aparelho: tela limpa com cor/sprite do jogo, áudio tocando e retorno do background sem fechar. |
| **Medição** | Tempo de boot até o 1º quadro no emulador/aparelho: meta < 3s após extração inicial. |
| **Aceite** | [ ] 1º quadro renderizado via Vulkan ou GLES3 no Android.<br>[ ] Cena carrega do pacote APK.<br>[ ] Minimizar e voltar ao app não crasha. |
| **Riscos** | Shaders HLSL complexos do LightPrism podem falhar no conversor HLSL->GLSL do GLES3. Mitigação: priorizar **Vulkan** (SPIR-V) em Android 7+ ou perfil 2D/SpriteUI primeiro. |
| **Como reverter** | Alterações protegidas por `#if defined(__ANDROID__)` / `if(ANDROID)`. |
| **Leis** | Lei 13, Lei 34. |

---

## Ficha da Etapa 5 — Template Gradle + Empacotamento `.apk` / `.aab` + Assinatura Play Store

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Implementar o canal `ExportChannel::Android` sobre a interface multiplataforma `IExportTarget`, gerando **`.toolpack`** (pacote de dados portátil), **`.apk` assinado** (debug/release v2/v3/v4 via `apksigner` para teste/distribuição direta) e **`.aab` assinado** (*Android App Bundle*, obrigatório na Google Play Store). |
| **Por que agora** | Sem `AndroidManifest.xml`, `build.gradle.kts`, alinhamento 16 KB e assinatura digital válida, o pacote não instala em aparelhos nem é aceito pela Google Play Console. |
| **Arquivos** | Novo: `tools/android_template/`, `apps/editor/export_channel.hpp` (`IExportTarget`), `apps/editor/export_android.hpp`, `apps/editor/android_signing.hpp`. Muda: `apps/editor/export.hpp`, `apps/editor/project_settings.hpp` (`ExportPreset`: `applicationId`, `versionCode`, `versionName`, `minSdk`, `targetSdk`, `outputFormat` [`apk`/`aab`/`toolpack`], `keystorePath`, `keyAlias` — **NUNCA** salvar senhas em texto puro no JSON!). |
| **Passos** | 1. Definir `IExportTarget` (`preparePackage`, `buildArtifact`, `signArtifact`, `validate`) em `export_channel.hpp` para Windows, Linux e Android compartilharem o mesmo empacotamento `.toolpack`.<br>2. Criar `tools/android_template/` com `build.gradle.kts` (`minSdk = 24`, `targetSdk = 36`, `abiFilters += "arm64-v8a"`, alinhamento de páginas de 16 KB, ícones adaptativos `mipmap-anydpi-v26`), `AndroidManifest.xml` (permissões mínimas) e `GameActivity` herdando `SDLActivity`.<br>3. Em `android_signing.hpp`, suportar: (a) **Criar nova Keystore** (`.jks`, RSA 4096 / SHA256withRSA, validade 25 anos) chamando `C:\ANDROID\jdk\...\bin\keytool.exe`; (b) **Assinar APK** via `apksigner sign` (v2/v3/v4) e validar via `apksigner verify --verbose`; (c) **Gerar e assinar AAB** via `gradlew.bat bundleRelease` passando senhas apenas via variáveis de ambiente efêmeras do processo filho (`TOOL_KS_PASS`, `TOOL_KEY_PASS`), nunca em linha de comando visível nem em `project.json`.<br>4. Copiar `libtool_player.so`, `libSDL3.so`, `libscript_*.so` para `jniLibs/arm64-v8a/` e o `.toolpack` / `assets/` para `src/main/assets/`, salvando `<Produto>.apk` / `<Produto>.aab` em `Export/<Produto>-android/`. |
| **Testes** | 1. Teste unitário de `android_signing.hpp` verificando que `project.json` nunca grava `keystorePassword`/`keyPassword` e que `applicationId`/`versionCode` são validados.<br>2. Exportar projeto mínimo em Release assinado com keystore de teste e validar com `apksigner verify --verbose` (APK) e `jarsigner -verify` (AAB) retornando código 0. |
| **Medição** | Tempo total de empacotamento Gradle incremental no PC: meta < 30s após 1º build em cache. |
| **Aceite** | [ ] `.toolpack`, `.apk` e `.aab` gerados sem alterar o núcleo da engine.<br>[ ] `apksigner verify` passa com assinatura v2/v3/v4 válida.<br>[ ] Nenhuma senha de keystore gravada em `project.json` ou nos logs do editor.<br>[ ] `applicationId`, `versionCode`, `versionName` e ícones adaptativos batem com as configurações do projeto. |
| **Riscos** | Perda da keystore pelo desenvolvedor impede atualizar o app na Play Store. Mitigação: aviso explícito na UI recomendando backup da `.jks` + suporte a Play App Signing (upload key). |
| **Como reverter** | Desativar o canal `ExportChannel::Android` em `platformAvailable(3)` sem afetar os canais Windows/Linux. |
| **Leis** | Lei 13, Lei 34, Lei 47, segurança (zero credenciais em disco/log). |

---

## Ficha da Etapa 6 — Integração no `ExportPanel` com `android` CLI

| Campo | Conteúdo |
|---|---|
| **Objetivo** | Habilitar `"Android (ARM64)"` em `platformAvailable(3)` quando SDK/NDK estiverem presentes e oferecer **"Export & Run on Android"** no `ExportPanel` usando `android` CLI. |
| **Por que agora** | Sem integração no editor, o usuário teria que abrir terminal ou Android Studio manualmente toda vez que exportasse. |
| **Arquivos** | Muda: `apps/editor/project_settings.hpp` (`platformAvailable`), `apps/editor/export_panel.hpp` (botão *Export & Run* + aviso claro se `android` CLI / NDK faltar). |
| **Passos** | 1. Detectar `ANDROID_HOME` / `ANDROID_NDK_HOME` / `android` CLI no `platformAvailable(3)` (ou mostrar dica clicável explicando o que falta instalar).<br>2. Adicionar botão **"Export & Run"** quando plataforma == 3: após gerar o projeto/APK, chamar `android run` (ou `android install` + `adb shell am start`) em background (`std::async`), exibindo progresso no `result_` do painel.<br>3. Usar `android emulator` / `android device` para listar alvos disponíveis se nenhum aparelho estiver conectado. |
| **Testes** | Clicar em *Export & Run* no editor com emulador aberto: jogo instala e abre na tela do emulador em 1 clique. |
| **Medição** | Tempo de deploy incremental via `android install`: meta < 5s para APKs pequenos. |
| **Aceite** | [ ] `"Android (ARM64)"` habilitado quando SDK/NDK existem.<br>[ ] Mensagem clara de diagnóstico quando SDK/NDK faltam.<br>[ ] *Export & Run* abre o jogo no emulador/celular e `android screen` captura o quadro rodando. |
| **Riscos** | Travamento da UI se `adb`/`gradle` demorar. Mitigação: já roda em `std::async` no `ExportJob` (`export_panel.hpp:88`). |
| **Como reverter** | Voltar `platformAvailable(3)` para `false`. |
| **Leis** | Lei 13, Lei 34. |

---

## Não verificado

- Nenhuma compilação ou execução Android foi feita nesta rodada (ambiente sem SDK/NDK/JDK/Gradle/`android` CLI).
- Compatibilidade dos shaders atuais do `LightPrism` em GPUs mobile (Adreno/Mali) via Vulkan ou GLES3 ainda não foi medida.
- Leitura de texturas comprimidas (`.dds` BC1/BC4) em GPUs mobile (que preferem ASTC/ETC2) precisa de ajuste no `texture_cache::package` durante a Etapa 4/5.
