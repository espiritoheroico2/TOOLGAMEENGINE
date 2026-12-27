# Plano 32 — Avaliação e Migração Segura para C++23 (Processo 070)

> **Data:** 27/12/2026  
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

