# Plano 32 — Avaliação e Migração Segura para C++23 (Processo 070)

> **Data:** 27/12/2026  
> **Estado:** **Etapas 0–3 concluídas em 27/12/2026** (`TOOL_CXX23` escopado nos alvos da MGE; `third_party/*` mantido em C++17/20; fallback C++20 via `engine/core/include/tool/core/cpp23_compat.hpp`; build `-DTOOL_CXX23=ON` `EXIT 0` e `tool_tests`/`Core.SingleThread`/`Editor.ShadowSignatures` verdes).  
> **Autor:** Coordenador (Neon) — submetido ao **Juiz** antes de qualquer edição de código/CMake.  
> **Regra de ouro:** Só migrar se **não quebrar** nenhuma dependência (`DiligentCore`, `SDL3`, `LightPrism`, `Newtoon`, `SpriteUI`, `PrincipiaSound`) nem o target **Android NDK 30**.

---

## 1. Análise Honesta: C++23 dá ganho automático de desempenho?

**Não automaticamente.** Mudar a flag de `/std:c++20` para `/std:c++23` mantém o mesmo otimizador MSVC/Clang; o ganho vem de **recursos específicos do C++23** aplicados nos pontos certos da MGE:

| Recurso C++23 | Onde ajuda na MGE | Ganho real |
|---|---|---|
| `[[assume(expr)]]` / `std::unreachable()` | Hot loops em `Newtoon`, `LightPrism` (BVH/clusters), `SoftRenderer`, `PrincipiaSound` | Elimina branches redundantes e melhora vetorização SIMD |
| `std::expected<T, E>` | Substitui `Result<T, E>` artesanal em `engine/core` e loaders | Padrão zero-overhead sem exceções (Lei 25) |
| `std::move_only_function` | Callbacks de render/UI/eventos sem cópia e menor overhead | Menos alocações indiretas em `EventBus` e UI |
| `std::mdspan` | Grids 2D/3D (DDGI probes, froxels, heightfields, tiles de textura) | Acesso multidimensional zero-overhead com bounds claros |
| `std::byteswap` / `std::to_underlying` | Serialização binária (`.tpak`, `.ntbc`, snapshots ECS do `SK-16`) | Portável, 1 instrução `bswap`/`rev` |
| Deducing `this` | Elimina duplicação `const`/non-`const` em getters de `World`, `Scene`, `Mesh` | Menos linhas (ajuda Lei 13/14) |
| `std::stacktrace` | Diagnóstico de crash/watchdog (`script_watchdog.hpp`) | Rastreio legível sem depender de DbgHelp manual |

---

## 2. Viabilidade Técnica no Ambiente Atual (27/12/2026)

- **Windows (host):** MSVC `14.51.36231` (Visual Studio 18 2026) + CMake `>= 3.25` — suporta C++23 (`/std:c++23preview` ou `/std:c++23` conforme versão do CMake).
- **Android:** NDK `30.0.16248370` (`Clang 19+`, `libc++`) — suporta `-std=c++23`.
- **Bibliotecas próprias:** `LightPrism` declara `CMAKE_CXX_STANDARD 17` (`third_party/LightPrism/CMakeLists.txt:4`); `Newtoon`, `SpriteUI`, `PrincipiaSound` são C++17/20 limpos.
- **Risco real (ponto crítico):** `third_party/DiligentCore` v2.5.6 + `glslang` + `SPIRV-Tools` + `SDL3` podem usar APIs removidas/depreciadas no C++23 (ex.: `std::aligned_storage`, `std::allocator<const T>`, `std::codecvt`) se `CMAKE_CXX_STANDARD 23` for aplicado **globalmente** no `CMakeLists.txt` raiz.

---

## 3. Estratégia Segura (Zero Quebra — Opt-in Escopado)

### Etapa 0 — Porta de segurança (antes de tocar no padrão)
1. **Nunca** forçar `CMAKE_CXX_STANDARD 23` globalmente sobre `third_party/DiligentCore`, `glslang`, `SPIRV-Tools` e `SDL3`.
2. Manter `set(CMAKE_CXX_STANDARD 20)` global no `CMakeLists.txt` raiz para terceiros, e criar uma opção controlada:
   ```cmake
   option(TOOL_CXX23 "Habilitar C++23 nos alvos proprios da MGE" OFF)
   ```
3. Aplicar `target_compile_features(<alvo> PUBLIC cxx_std_23)` (ou `INTERFACE` em um alvo `tool::cxx_standard`) **apenas** nos alvos da MGE (`engine/*`, `apps/editor`, `tests/*`, `SpriteUI` se desejado), mantendo terceiros isolados em C++17/20.

### Etapa 1 — Validação de compatibilidade (sem alterar lógica)
1. **Verificação obrigatória da flag real no MSVC (Lacuna 2):** após configurar com `-DTOOL_CXX23=ON`, inspecionar o `.vcxproj` / `compile_commands.json` para confirmar se o CMake gerou `/std:c++23preview` (ou `/std:c++23`) e **nunca** `/std:c++latest` silenciosamente. Caso CMake 3.25 mapeie `cxx_std_23` para `/std:c++latest`, aplicar explícito `$<$<CXX_COMPILER_ID:MSVC>:/std:c++23preview>` em `tool::cxx_standard` (e `-std=c++23` em Clang/NDK).
2. **Alinhamento de cache e ABI de scripts (Lacuna 1):** em `apps/editor/script_compiler.hpp:211-213, 228`, além de passar a flag C++23 quando `TOOL_CXX23=ON`, **incluir a string do padrão C++ em `keyText`** (hash de cache de DLLs) para que alternar `TOOL_CXX23` ON/OFF nunca reaproveite DLLs compiladas sob outro padrão. (A fronteira `native_script_api.hpp` / `script.hpp` permanece `extern "C"` POD + `<string.h>`, sem `std::string`/`std::vector`.)
3. **Auditoria de fronteira STL `engine/*` ↔ `third_party/*` (Lacuna 3):** validar antes de virar o default que tipos STL (`std::string`, `std::vector`, `std::function`) que cruzam entre `engine/*` (`/std:c++23preview`) e `LightPrism` (`/std:c++17`), `DiligentCore`/`PrincipiaSound` (`/std:c++20`) usam exatamente o mesmo toolset MSVC e runtime `/MT` (`CMakeLists.txt:7`), sem `static_assert`/ODR mismatch nem macros de debug divergentes; documentar a matriz de chamadas cruzadas na revisão pré-build.
4. Testar compilação completa (`preset dev` + `editor-gpu-dx12`) com `-DTOOL_CXX23=ON` e rodar `ctest` completo (199/199) + teste de compilação de script `.tool.cpp`.

### Etapa 2 — Adoção cirúrgica (onde há ganho medido)
1. Só substituir construções por C++23 (`[[assume]]`, `std::byteswap`, `std::move_only_function`, `std::mdspan`) com benchmark antes/depois (Lei 32/55) e verificando que o NDK 30 (`libc++`) também implementa o recurso usado (ex.: checar `__cpp_lib_expected`, `__cpp_lib_mdspan`, `__cpp_lib_move_only_function`).
2. Quando 100% verde em Windows (MSVC) e Android (NDK 30), mudar o default de `TOOL_CXX23` para `ON`.

---

## 4. Critérios de Aceite para o Juiz
- [ ] Risco de quebra em `DiligentCore` / `glslang` / `SPIRV-Tools` isolado por escopo de target.
- [ ] Flag MSVC verificada explicitamente (`/std:c++23preview` ou `/std:c++23`, nunca `/std:c++latest` silencioso).
- [ ] `keyText` de cache em `script_compiler.hpp:211-213` inclui o padrão C++ (sem reutilizar DLL antiga ao alternar `TOOL_CXX23`).
- [ ] Fronteira STL (`engine/*` ↔ `LightPrism`/`DiligentCore`/`PrincipiaSound`) validada sob mesmo toolset e `/MT` antes de ativar por padrão.
- [ ] Compatibilidade de `libc++` no Android NDK 30 verificada para cada feature C++23 adotada.
- [ ] Rollback em 1 flag (`-DTOOL_CXX23=OFF`) sem reverter código.

---

## 5. Auditoria de Fronteira STL (Juiz)

> **Data:** 27/12/2026 — varredura estática somente leitura sobre headers públicos de terceiros e `CMakeLists.txt` (sem build).

| Biblioteca | Padrão C++ (`CMakeLists.txt`) | Override CRT / Debug? | Headers públicos com STL | Tipos STL na fronteira |
|---|---|---|---|---|
| `LightPrism` | C++17 (`third_party/LightPrism/CMakeLists.txt:4`) | Não (herda `/MT` raiz) | **22** | `std::vector` (126), `std::unique_ptr` (7), `std::string` (7), `std::function` (4) |
| `PrincipiaSound` | Herda C++20 raiz | Não (herda `/MT` raiz) | **16** | `std::vector` (39), `std::shared_ptr` (33), `std::unique_ptr` (13), `std::string` (8), `std::span` (2), `std::function` (1) |
| `Newtoon` | Herda C++20 raiz | Não (herda `/MT` raiz) | **20** | `std::vector` (301), `std::shared_ptr` (8), `std::string` (7), `std::function` (2), `std::map` (2) |
| `DiligentCore` (`Graphics/GraphicsEngine/interface`) | Herda C++20 raiz | Não (herda `/MT` raiz) | **1** (`GraphicsTypesX.hpp`) | `std::vector` (27), `std::string` (17), `std::unique_ptr` (2) |

### Parecer técnico sobre risco de ABI / ODR
1. **Toolset e CRT alinhados:** nenhuma das 5 dependências (`LightPrism`, `PrincipiaSound`, `Newtoon`, `DiligentCore`, `SpriteUi`) sobrescreve `CMAKE_MSVC_RUNTIME_LIBRARY`, `/MD`/`/MT` ou `_ITERATOR_DEBUG_LEVEL`; todas herdam o runtime estático `/MT` (`CMakeLists.txt:7`) e o mesmo toolset MSVC.
2. **MSVC STL (`/std:c++23preview` vs `/std:c++17|/std:c++20`):** no MSVC moderno (v143/v145, ABI binária estável desde VS 2015), o layout de `std::string`, `std::vector`, `std::unique_ptr`, `std::shared_ptr`, `std::function` e `std::span` **não muda** entre `/std:c++17`, `/std:c++20` e `/std:c++23preview` sob o mesmo toolset e `/MT`.
3. **Pontos de atenção obrigatórios no build de teste (Etapa 1):**
   - `LightPrism` (C++17) + `Newtoon` (301 usos de `std::vector`) + `PrincipiaSound` (33 `std::shared_ptr`, 2 `std::span`) são os pontos com maior tráfego STL; validar com `-DTOOL_CXX23=ON` e **linkar sem avisos LNK4098/LNK4099** e `ctest` verde.
   - **Proibir `/std:c++latest` silencioso** (pode ligar ABI/features experimentais C++26) e **não alterar `_ITERATOR_DEBUG_LEVEL`** por target.
   - **Android NDK 30 (`libc++`):** garantir que `std::vector`/`std::string`/`std::span` nos alvos MGE e em `third_party/*` não misturem `__ndk1` com flags de hardening divergentes.

---

## 6. Plano de Adoção Cirúrgica C++23 (Etapa 2)

> **Estado:** somente planejamento (zero alteração C++/HLSL/CMake durante a build da Fase 1).
> **Regra de ouro:** toda primitiva C++23 entra atrás de guarda oficial de feature-test (`__cpp_lib_*` ou `__has_cpp_attribute(assume)`) com fallback C++20 **bit-a-bit idêntico**, garantindo rollback em 1 flag (`-DTOOL_CXX23=OFF`) e portabilidade total entre **MSVC 14.51 (`/std:c++23preview`)** e **Android NDK 30 (`libc++`, Clang 19+ `-std=c++23`)**.

### 6.1 `std::byteswap` (`<bit>`) — leitores/escritores binários
- **Alvos inspecionados:**
  - `engine/core/include/tool/core/sha256.hpp:23`: leitura big-endian manual de 16 palavras `u32` (`(u32(p[i*4]) << 24) | ...`).
  - `engine/pack/` (leitores/escritores `.tpak`, a usar helper compartilhado caso ainda façam shifts manuais).
- **Adoção:** criar helper `constexpr inline u32 loadBE32(const u8* p)` (e `storeBE32`) em `engine/core/include/tool/core/` usando:
  - `#if defined(__cpp_lib_byteswap) && __cpp_lib_byteswap >= 202110L` → `std::memcpy` + `std::byteswap` em `std::endian::little`.
  - Fallback C++20 → shift manual atual (zero regressão e zero UB de strict-aliasing/alinhamento).
- **Ganho:** código mais claro, instrução nativa `bswap` garantida sem heurística do otimizador.

### 6.2 `std::to_underlying` (`<utility>`) — enums de render e RHI
- **Alvos inspecionados:**
  - `engine/render/include/tool/render/frame_graph.hpp:21`: `static_cast<size_t>(FramePass::Count)`.
  - `engine/render/include/tool/render/render_stats.hpp:39,42`: `kRenderPassCount = static_cast<std::size_t>(RenderPassId::Count)` e `kRenderViewCount = static_cast<std::size_t>(RenderViewId::Count)`.
  - Demais índices de tabela por enum em `engine/rhi/` e `engine/render/include/`.
- **Adoção:** helper `template <class E> constexpr auto toUnderlying(E e) noexcept`:
  - `#if defined(__cpp_lib_to_underlying) && __cpp_lib_to_underlying >= 202102L` → `return std::to_underlying(e);`.
  - Fallback C++20 → `return static_cast<std::underlying_type_t<E>>(e);`.
- **Ganho:** elimina casts explícitos divergentes de largura (`u8`/`u32`/`size_t`) sem alterar tipo de retorno público.

### 6.3 `std::unreachable()` (`<utility>`) e `[[assume(...)]]` — invariantes provadas
- **Alvos candidatos (somente onde a invariante é matematicamente garantida):**
  - `engine/render/`: `switch` fechados sobre enums internos (`RenderPassId`, `FramePass`, `Backend`) e acessos a tabelas indexadas por `clamp`/`min` já validados.
  - `third_party/Newtoon/`: hot loops de narrow-phase/BVH com índices já validados (`count <= 8`, `axis in 0..2`).
- **Adoção:** macros/helpers finos em `engine/core/include/tool/core/cpp23_compat.hpp`:
  - `TOOL_UNREACHABLE()`: usa `std::unreachable()` sob `#if defined(__cpp_lib_unreachable) && __cpp_lib_unreachable >= 202202L`; fallback `__assume(0)` (MSVC) / `__builtin_unreachable()` (Clang/GCC).
  - `TOOL_ASSUME(expr)`: usa `[[assume(expr)]]` sob `#if defined(__has_cpp_attribute) && __has_cpp_attribute(assume) >= 202207L`; fallback no-op (nunca avaliar `expr` com efeito colateral!).
- **Regra de segurança:** em debug (`TOOL_DEBUG_LEVEL >= 2`), manter `assert(expr)` antes de `TOOL_ASSUME(expr)` para que invariante quebrada falhe ruidosamente em teste em vez de virar UB.

### 6.4 `std::move_only_function` (`<functional>`) — callbacks sem cópia
- **Alvos inspecionados:**
  - `engine/core/include/tool/core/parallel.hpp:106,205`: `std::function<void(size_t)>` no hot path do pool de threads (**zero necessidade de cópia**).
  - `engine/events/include/tool/events/events.hpp:110`: `EventBus::Handler = std::function<void(const std::any&)>` (manter `std::function` se houver necessidade de cópia de handlers; migrar apenas onde ownership é único!).
  - `engine/core/include/tool/core/log.hpp:107`: `Sink = std::function<void(LogLevel, std::string_view)>` (avaliar compatibilidade com lambdas move-only).
- **Adoção:** alias `tool::MoveOnlyFn<Sig>` em `cpp23_compat.hpp`:
  - `#if defined(__cpp_lib_move_only_function) && __cpp_lib_move_only_function >= 202110L` → `std::move_only_function<Sig>`.
  - Fallback C++20 → `std::function<Sig>`.
- **Risco controlado:** não alterar `EventBus::Handler` nem `Logger::Sink` se algum teste/chamador copiar o callback; começar por `parallel.hpp` onde o lifetime é local/estrito.

### 6.5 Novo teste unitário — `tests/test_cpp23_primitives.cpp`
- **Registro:** `tests/CMakeLists.txt` (alvo `tool_tests`, sem GPU, todas as funções `<= 80L`).
- **Casos obrigatórios:**
  1. Verificação de macro de padrão: quando `TOOL_CXX23_ENABLED=1`, confirmar `_MSVC_LANG >= 202302L` (ou `> 202002L` no preview MSVC) / `__cplusplus >= 202302L` (Clang/GCC).
  2. `loadBE32` / `storeBE32` (`std::byteswap` vs fallback) — round-trip e vetores conhecidos (`0x01020304`).
  3. `toUnderlying` (`std::to_underlying` vs fallback) em enums `u8` e `u32` (incl. `RenderPassId::Count`).
  4. `TOOL_UNREACHABLE()` e `TOOL_ASSUME(x > 0)` em ramo válido sem warning em `-DTOOL_CXX23=ON` e `OFF`.
  5. `tool::MoveOnlyFn<int(int)>` capturando `std::unique_ptr<int>` sob `TOOL_CXX23=ON` (e invocação básica no fallback `OFF`).

### 6.6 Critérios de aceite da Etapa 2
1. Build e `ctest` 100% verdes tanto com `-DTOOL_CXX23=OFF` quanto com `-DTOOL_CXX23=ON` (zero aviso `LNK4098`/`LNK4099`).
2. `python tools/leis/check_laws.py` = `pioras: 0`.
3. `tests/test_cpp23_primitives.cpp` passando em ambos os modos.

---

## 7. Plano de Melhorias Avançadas C++23 (Etapa 3 — v2)

> **Estado:** somente planejamento (zero alteração C++/HLSL/CMake durante a build da Etapa 0/1/2).
> **Foco:** redução de alocações heap, localidade de cache, eliminação de boilerplate e diagnósticos mais ricos — sempre atrás de guardas de feature-test (`__cpp_lib_*` / `__cpp_explicit_this_parameter`) com fallback C++20/NDK limpo.

### 7.1 Contêineres contíguos (`std::flat_map` / `std::flat_set` ou `FlatMap` fallback)
- **Alvos seguros por valor (Lote A — zero retenção de referência/ponteiro durante inserção):**
  - `engine/events/include/tool/events/events.hpp:93-97`: `rules_`, `busyGroups_`, `consumed_`, `seenMessages_`, `lastFire_` (tabelas pequenas consultadas a cada `emit()`).
  - `engine/render/include/tool/render/mesh_simplify.hpp:109-110,142,257`: `edgeCount`, `edgeFace`, `std::vector<std::unordered_set<uint32_t>> nb(nv)` (maior oportunidade de ganho em tempo de simplificação e memória).
  - `engine/render/include/tool/render/motion_vectors.hpp:116`: `prev`/`next` (`std::unordered_map<u64, Mat4>` — alocação por entidade a cada frame com motion vectors).
  - `engine/render/include/tool/render/entity_manager.hpp:760,766`: `meshIndex_`, `groupIndex_` (**condicional**: incluir somente se provado sem retenção de `&`/`*` durante inserção).
- **Excluídos do `std::flat_map` (revisão do Juiz — risco de dangling reference/ponteiro em realocação):**
  - `engine/render/include/tool/render/gpu_geometry_cache.hpp:226-227` (`meshes_`, `dyn_` — retornam `GpuMesh&` direto para dentro do mapa).
  - `engine/render/include/tool/render/gpu_renderer.hpp:779,859,981,1126` (`emBlasCache_`, `hizSets_`, `texs_`, `targets_`).
- **Ganho real:** troca pointer-chasing + 1 alocação heap/nó por 1–2 vetores contíguos (`O(log N)` em cache L1/L2, zero fragmentação).
- **Fallback C++20/NDK:** `#if defined(__cpp_lib_flat_map) && __cpp_lib_flat_map >= 202207L` usa `std::flat_map`/`std::flat_set`; fallback usa `tool::SmallFlatMap<K,V>` (vetor ordenado minimal) ou mantém `std::unordered_map` nas tabelas gigantes (`> 4k` entradas).

### 7.2 `std::mdspan` (`<mdspan>`) — views 2D/3D sem cópia
- **Alvos concretos sobre buffers planos:**
  - `engine/render/include/tool/render/alpha_fill.hpp:26,40`: acesso `rgba[i * 4u + c]` em pixels 2D.
  - `engine/render/include/tool/render/bc_encode.hpp:54,86,110,129,144`: blocos 4×4 RGBA (`px[t * 4 + c]`) com aritmética manual repetida.
  - `engine/render/include/tool/render/gpu_geometry_cache.hpp:161` e `gpu_scene.hpp:284`: stride de UV (`2 * i + 1`).
  - `engine/render/include/tool/render/gpu_renderer_types.hpp:83,104`: inversão 4×4 sobre `double m[16]`.
- **Ganho real:** índices `(y, x, c)` tipados e seguros sem overhead de runtime nem cópia de buffer.
- **Fallback C++20/NDK:** `#if defined(__cpp_lib_mdspan) && __cpp_lib_mdspan >= 202207L` expõe `std::mdspan`; no fallback mantém wrapper `inline` simples `at(y, x)` com o mesmo stride.

### 7.3 `std::expected<T, E>` (`<expected>`) — loaders/parsers sem parâmetro de saída
- **Alvos concretos:**
  - `engine/assets/include/tool/assets/inflate.hpp:229`: `bool zlibDecompress(const u8*, size_t, std::vector<u8>&, size_t, std::string* err)`.
  - APIs irmãs em `engine/pack/` (leitura de entradas `.tpak`) e `engine/assets/` (GLTF/FBX/OBJ) que retornam `bool + std::string* err`.
- **Ganho real:** elimina caminhos de erro silenciosamente ignorados (`err == nullptr`) e torna o fluxo `value()` / `error()` explícito e componível.
- **Fallback C++20/NDK:** alias `tool::Expected<T, E>` usando `std::expected<T, E>` sob `#if defined(__cpp_lib_expected) && __cpp_lib_expected >= 202211L`; no fallback manter `bool + std::string*` ou struct `Result<T,E>` mínima (migrar só APIs internas primeiro para não quebrar callers externos).

### 7.4 Deducing `this` (`__cpp_explicit_this_parameter`) — eliminação de pares duplicados
- **Alvos concretos encontrados:**
  - `engine/ecs/include/tool/ecs/world.hpp:175,183`: `get(Entity e)` (`const` e não-`const`).
  - `engine/ecs/include/tool/ecs/world.hpp:193,199`: `getByIndex(u32 index)` (`const` e não-`const`).
  - `engine/ecs/include/tool/ecs/world.hpp:436,437`: `get(u32 i)` (`const` e não-`const`).
  - `engine/scene/include/tool/scene/scene.hpp:189,190`: `world()` (`const` e não-`const`).
- **Ganho real:** corta 50% da duplicação desses pares críticos no ECS/Scene e reduz risco de divergência entre overloads.
- **Fallback C++20/NDK:** macro/bloco `#if defined(__cpp_explicit_this_parameter) && __cpp_explicit_this_parameter >= 202110L`; mantém os dois overloads clássicos quando `TOOL_CXX23=OFF`.

### 7.5 `std::stacktrace` (`<stacktrace>`) — diagnóstico de crash e watchdog
- **Alvos:**
  - `engine/debug/include/tool/debug/debug.hpp` (268L): captura opcional de stacktrace em erros críticos `TOOL-Exxx`.
  - `apps/editor/script_watchdog.hpp` (143L): registrar pilha no aviso de script preso (somente no caminho de timeout, custo zero no hot path).
- **Guardas:** `#if defined(__cpp_lib_stacktrace) && __cpp_lib_stacktrace >= 202011L`; **desligado no Android/NDK** caso `libc++` não forneça `std::stacktrace` completo (fallback: string vazia).

### 7.6 Expansão de `MoveOnlyFn`, `TOOL_ASSUME` e `unreachable()`
- **Próximos pontos quentes após `parallel.hpp`:**
  - `engine/render/include/tool/render/gpu_renderer.hpp` / `gpu_renderer_end.cpp`: `switch` fechados sobre `RenderPath` / `ScreenPassKind`.
  - `third_party/Newtoon/include/tool/physics/newtoon_world_contacts.hpp`: `TOOL_ASSUME(cnt <= 8)` no loop de cópia dos contatos (invariante já garantida por `std::min<size_t>(..., 8)`).
  - Filas de comandos one-shot / jobs assíncronos em `apps/editor/` usando `tool::MoveOnlyFn<void()>` para aceitar lambdas com `std::unique_ptr`.

### 7.7 Ordem sugerida de execução (pós-build Etapa 2)
1. **Lote A (maior ROI de memória/cache):** `motion_vectors.hpp` + `mesh_simplify.hpp` (`nb`) + `events.hpp` (`rules_`/`consumed_`).
2. **Lote B (API/manutenção limpa):** `world.hpp` / `scene.hpp` (deducing `this`) + `inflate.hpp` (`Expected`).
3. **Lote C (diagnóstico/hot loops):** `debug.hpp` / `script_watchdog.hpp` (`stacktrace`) + `newtoon_world_contacts.hpp` (`TOOL_ASSUME`) + `bc_encode.hpp` (`mdspan`).



