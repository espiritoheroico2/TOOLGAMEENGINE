# Varredura Sistemática — Blocos E, F e G (`SK-16` a `SK-25`)

> **Data:** 27/12/2026 · **Auditor:** Seeker-2 (modo somente leitura) · **Escopo:** Core/ECS, Play/Stop, Física Newtoon, PrincipiaSound, Plataforma2D, Mobile/Touch, glTF/Anim, Scripting C++20, Console/MCP, Testes e CI.
> **Restrição:** Nenhuma alteração em código C++/HLSL, nenhum build executado, nenhum comando git de escrita. Todos os achados abaixo têm prova direta em `arquivo:linha`.

---

## Resumo Executivo

| ID | Bloco | Tema | Classificação | Achado principal |
|---|---|---|---|---|
| **SK-16** | E | Play/Stop ~0,2 s | **INAPTO (dívida alta)** | Dupla serialização JSON + 1 parse + recriação completa do ECS no Stop (`editor_play_lifecycle.cpp:13,82` + `editor_scene_file.cpp:96`). |
| **SK-17** | E | Newtoon + `samples/Fisica` | **APTO COM DÍVIDA** | Alocação heap `std::vector<Pt> localPts` em loop paralelo (`newtoon_world_contacts.hpp:217-218`, Lei 25). Determinismo cobre só caixas/esferas (`test_newtoon_determinism.cpp`). |
| **SK-18** | E | Escala Plano 04 (1M objetos) | **APTO COM DÍVIDA** | `DynamicHeapSize` Vulkan fixo em 64 MiB por padrão (`rhi.hpp:424`, `diligent_device_init.cpp:24`); `ChangeTracker` satura em 4.096 (Plano 04); `Tier::CrowdMass` já existe 100% GPU (`ecs_test.cpp:434`). |
| **SK-19** | F | PrincipiaSound + `engine/audio` | **APTO COM DÍVIDA** | Mixer `render()` lock-free e allocation-free (`SpscRing`, `FlushDenormals`). Opus/AAC/AC-3/DTS/TrueHD/ALAC são detectados mas `canDecode()` retorna `false` (`decoder.cpp:45-50`). `wasapi.cpp` é Windows-only. |
| **SK-20** | F | Pipeline 2D e `Plataforma2D` | **APTO COM DÍVIDA** | `Heroi.tool.cpp:78` soma `self.input.axis("moveX")` com `tecla(ctx,"Right","Right")` (typo duplicado e possível soma dupla). 1º Play bloqueia editor por ~50 s (`LEIA-ME.md:38`). |
| **SK-21** | F | Mobile/Touch | **APTO COM DÍVIDA** | `touch.hpp` trata `fingerId` reciclado e `game_pointers.hpp` não gera clique em `Cancel`. Falta analógico virtual, layout responsivo 9:16 e teste em hardware real (Plano 23). |
| **SK-22** | F | glTF e `engine/anim` | **INCOMPLETO** | `gltf.hpp:458-459` ignora `animations` e `skins`; texturas embutidas GLB e `metallicRoughness`/`occlusion` não carregam (`gltf.hpp:10,268`). Skinning é 100% CPU (`rig.hpp:133`). |
| **SK-23** | G | Watchdog de script e recovery | **INAPTO (dívida alta)** | `script_watchdog.hpp:96-99` grava `.recovery` com `std::ios::trunc` direto (não atômico — risco de corrupção se morrer no meio). `ScriptInterrupt` vaza memória alocada pelo script. |
| **SK-24** | G | Segurança Console/Pipe e MCP | **APTO** | Pipe nomeado com `PIPE_REJECT_REMOTE_CLIENTS`, `FIRST_PIPE_INSTANCE`, token CSPRNG 32 B (`BCryptGenRandom`), limite de frame/cmd e 5 tokens ruins (`console_proto.hpp:23-26`). `mcp_files.hpp` bloqueia reparse points, nomes reservados e faz gravação atômica. |
| **SK-25** | G | Testes, ASan e CI | **INAPTO (lacuna)** | Zero workflows em `.github/`. `asan-msvc` herda de `base` (`TOOL_WITH_EDITOR=OFF`, `CMakePresets.json:77-86`), por isso não cobre o editor. `test_script_objects.cpp` compila DLL real dentro de `tool_tests` e `Core.SingleThread` (candidato a > 2 s, Lei 52). |

---

## Bloco E — ECS, Play/Stop, Escala e Física Newtoon

### `SK-16`: Custo de ~0,2 s no Play e Stop

**Caminho medido por leitura de código:**

1. **`startPlay()` (`apps/editor/editor_play_lifecycle.cpp:32-69`)**
   - `gpu.warmUpForPlay()` (linha 33).
   - `audio.openDevice()` (linha 34, zona `play:audio`).
   - **Snapshot JSON completo da cena** (`play:snapshot`, linhas 38-42): chama `captureState()` (`editor_play_lifecycle.cpp:6-14`), que executa **`saveAllEntities(scene).dump()`** — serializa todos os componentes não-`WbTransient` para árvore `tool::Json` e depois para `std::string`.
   - `scriptWatchdog->start(sceneFileText(sceneInfo, play.snapshot), ...)` (linha 44): cópia adicional da string JSON inteira com cabeçalho da cena.
   - `collectPhysicsLinks(*this)` (linha 46) e `startPhysics()` (`editor_play.cpp:225-272`): reconstrói `play.world.Rebuild(...)`, `buildPhysicsLinks`, `buildPhysics2D` e `markPlayBodiesSynced`.
   - `wbAi.snapshot(scene.world())` (linha 50): **contraste positivo** — copia vetores densos binários diretamente em `wb_ai_runtime.hpp:66-114`, sem JSON.
   - `startSpriteAnims()`, `startAnimators()`, `startRigs()`, `startNarrative()`, `startScripts()`.

2. **`stopPlay()` (`apps/editor/editor_play_lifecycle.cpp:71-86`)**
   - Chama `restoreState(UndoState{play.snapshot, play.snapshotSel})` (linha 82).
   - **`restoreState()` (`apps/editor/editor_scene_file.cpp:85-98`)**:
     - Linha 86: `parseSessionEntities(st.data)` — **parse completo do JSON**.
     - Linha 92: `clearScene(scene, true)` — **destrói todas as entidades** (exceto `WbTransient`).
     - Linha 93: `loadAllEntities(scene, *j)` — **recria entidades e componentes do zero**.
     - **Linha 96: `undoStack.rebase(captureState());`** — **CRÍTICO:** chama `saveAllEntities(scene).dump()` **uma segunda vez** no mesmo Stop, só para re-alinhar a base da pilha de Undo!
   - `wbAi.restore(scene.world())` (linha 83): restauração binária direta dos componentes de IA e `syncTransforms`.

**Veredito `SK-16`:** O gargalo principal do Play/Stop não é a cópia de ECS em si nem o `wbAi` (que já é binário), mas o **round-trip JSON completo (1 serialização no Play + 1 parse + destruição/recriação + 2ª serialização no Stop)**. Recomendação: eliminar o `captureState()` redundante na linha 96 (reusar `st` já capturado) e evoluir o snapshot de Play/Stop para formato binário por componente denso (mesmo padrão de `wb_ai_runtime.hpp`).

---

### `SK-17`: Auditoria `third_party/Newtoon` + `engine/physics/` + `samples/Fisica`

1. **Alocação heap em hot path paralelo (Lei 25):**
   - `third_party/Newtoon/include/tool/physics/newtoon_world_contacts.hpp:217-218`:
     ```cpp
     std::vector<Pt> localPts;
     localPts.reserve(16);
     ```
     Alocado na heap a cada bloco de pares processado. Deve virar array fixo na stack ou buffer scratch pré-alocado por worker.
2. **Contrato numérico e sanitização:**
   - `newtoon_world_step.hpp:10-25` valida igualdade estrita entre `tf`/`rb`/`col` e finitude de `dt`, `fixedDt`, `stepBudgetMs` e `maxStepsPerFrame`.
   - `SanitizeVelocityAndForces` e `SanitizePose` (`newtoon_world_step.hpp:118-151`) zeram `NaN`/`Inf` impedindo cascata.
   - `editor_play.cpp:240-241` configura `emitStayEvents = false`, `maxStepsPerFrame = 3` e `stepBudgetMs = 4.f` (proteção contra espiral de morte).
3. **Juntas e grupos ligados:**
   - `newtoon_world_joints.hpp:91-127` (`UpdateJointGroups`) reconstrói union-find e `jointBodyIndex_` a cada passo. Escala bem para centenas de corpos ligados, mas `RemoveJointsOf` (linha 35) aloca `std::vector<JointId> gone` a cada remoção.
4. **Determinismo bit-a-bit (Lei 75):**
   - `tests/test_newtoon_determinism.cpp:15-57` compara `std::memcmp` de 600 caixas/esferas entre 1, 3 e 0 (todas) threads.
   - **Lacuna:** não cobre juntas, motores, quebra, ragdoll, veículos, CCD nem `CustomConvex`.
5. **Escopo `samples/Fisica`:**
   - Contém 8 cenas (`1 Juntas` a `8 Carro Realista`) e `Ator.cpp`. Não foi possível medir custo em ms por veículo sem rodar build/bench (fora da regra somente leitura).
6. **Débitos já registrados no Plano 04 (`docs/planos/04_PLANO_ECS_FISICA_E_ESCALA.md`):**
   - Falta colisor `TriMesh` estático e `SphereCast`/`BoxCast`/`CapsuleCast`/cápsula.
   - Defeitos catalogados em `docs/flow/004_NEWTOON_BIBLIOTECA.md` ainda pendentes de correção.

---

### `SK-18`: Gargalos do Plano 04 (1M objetos)

1. **Dynamic Heap do Vulkan:**
   - `engine/rhi/include/tool/rhi/rhi.hpp:423-425`: padrão `TOOL_DYNAMIC_HEAP_MB 64` (64 MiB).
   - `engine/rhi_diligent/src/diligent_device_init.cpp:24-25`: `ci.DynamicHeapSize = info.dynamicHeapMB << 20; ci.DynamicHeapPageSize = 1u << 20;`.
   - `engine/render/include/tool/render/gpu_scene.hpp:448` já mitiga uploads grandes de scatter usando `USAGE_DEFAULT` (`dynamic = false`). Em D3D12, `GPUDescriptorHeapDynamicSize[0] = 131072` (`diligent_device_init.cpp:82`).
2. **Saturação de `ChangeTracker` em 4.096 mudanças:**
   - Registrado no Plano 04 (seção 2 e Etapa 3): acima de 4.096 escritas, `changedSince` devolve falso e `em_sync.cpp` + `editor_hier.cpp` caem em varredura total O(N) — gargalo direto para 100k móveis em CPU.
3. **`Tier::CrowdMass`:**
   - Implementado em `apps/editor/ecs_test.cpp:434-475` (`startCrowdTest`, `emCrowd_`, `emGrass_`). Cria proxies direto no `EntityManager` GPU-driven (0 entidades ECS, 0 loop CPU/frame, culling/LOD na GPU). Limite explícito de segurança em `startTerrain2Test`: `planes * grassPerTile > 1000000` (`ecs_test.cpp:480`).

---

## Bloco F — Subsistemas Novos e Lacunas

### `SK-19`: Arquitetura e Real-Time Safety (`PrincipiaSound` + `engine/audio/`)

1. **Real-time safety no callback do mixer (`third_party/PrincipiaSound/src/core/mixer.cpp`):**
   - Comunicação lock-free via `SpscRing<Command> commands` e `SpscRing<std::uint32_t> endedVoices` (linhas 162-163).
   - Buffers de trabalho pré-alocados com `alignas(32)` (linhas 165-173).
   - `FlushDenormals` (FTZ/DAZ via `_mm_setcsr`) ativo em x64 (linhas 46-52).
   - Busca por `mutex|lock_guard|new |malloc|push_back|resize(` em `mixer.cpp` e `reverb.cpp` confirmou **zero locks e zero alocações no hot path `render()`** (os `push_back`/`resize` estão apenas no construtor/setup fora da thread de áudio).
   - `engine/audio/src/audio.cpp:17-31` (`sane`) valida/clampa `gain`, `pitch`, `pan`, `minDistance`/`maxDistance` e protege contra `NaN`/`Inf`.
2. **Decodificadores (`third_party/PrincipiaSound/src/formats/decoder.cpp:45-50`):**
   - Containers reconhecidos: WAV, FLAC, MP3, Ogg, Matroska/WebM, MP4/M4A.
   - Codecs **decodificados (`canDecode() == true`)**: `Pcm`, `Flac`, `Mp3`, `Vorbis`, `ALaw`, `MuLaw`, `ImaAdpcm`, `MsAdpcm`.
   - Codecs **NÃO decodificados**: `Opus`, `Aac`, `Ac3`, `Eac3`, `Dts`, `TrueHd`, `Alac`, `Mp2` (retornam `false` em `canDecode()`).
   - Extensões aceitas em `engine/audio/src/audio.cpp:36`: `.wav`, `.mp3`, `.flac`, `.ogg`, `.mka`, `.mkv`, `.webm`.
3. **Resampling e limitador:**
   - Banco sinc de 8 faixas (`kBankRatio{1.0f..16.0f}`, `mixer.cpp:27-36`) para anti-aliasing; teto de limitador configurável (`0.98f` ligado, `1.0f` desligado em `audio.cpp:74`).
4. **Portabilidade:**
   - `third_party/PrincipiaSound/src/device/wasapi.cpp` é estritamente Windows (COM/WASAPI/MMCSS). Em Android/Linux requer outro endpoint (`IAudioEndpoint`).
5. **Checklist curto de validação auditiva manual:**
   - [ ] Reproduzir WAV 16/24-bit, MP3 CBR/VBR, FLAC, OGG Vorbis e WebM/MKV com Vorbis.
   - [ ] Confirmar erro claro (sem crash) ao tentar abrir `.ogg` Opus ou `.m4a` AAC.
   - [ ] Estressar 32+ vozes simultâneas com limiter ligado/desligado (checar ausência de clipping/crackling).
   - [ ] Testar mudança de dispositivo padrão de saída no Windows durante Play (`DefaultWatcher`).
   - [ ] Testar HRTF + doppler + reverb com fonte 3D passando atrás do listener.

---

### `SK-20`: Pipeline 2D e `samples/Plataforma2D`

1. **Bug real de entrada em `samples/Plataforma2D/Assets/Scripts/Heroi.tool.cpp:78`:**
   ```cpp
   if (livre) quer = fmaxf(-1.0f, fminf(1.0f, self.input.axis("moveX") + (tecla(ctx, "Right", "Right") ? 1.0f : 0.0f) - (tecla(ctx, "Left", "Left") ? 1.0f : 0.0f)));
   ```
   - **Typo:** `tecla(ctx, "Right", "Right")` e `tecla(ctx, "Left", "Left")` checam a mesma tecla duas vezes (provavelmente era para aceitar `"D"`/`"Right"` e `"A"`/`"Left"`).
   - **Risco:** se o Mapa de botões já vincular as setas a `moveX`, soma-se `1.0 + 1.0` (clampado em `1.0`), e pressionar Left+Right com analógico gera comportamento inconsistente.
2. **Reinício de inimigos em `Heroi.tool.cpp:45-51` e `Inimigo.tool.cpp:15`:**
   - `Inimigo.tool.cpp` usa `ctx->timeNow` absoluto (não o tempo desde `Start`/`recomecar`). Ao reiniciar a fase com `R`, inimigos reativados reaparecem numa fase arbitrária da patrulha.
3. **UX de primeiro Play:**
   - `samples/Plataforma2D/LEIA-ME.md:38`: *"O primeiro Play compila os scripts e o editor fica parado; aqui levou 50 segundos."* (compilação síncrona bloqueando a thread da UI).
4. **Pontos positivos:**
   - `Moeda.tool.cpp` é mínimo e legível (10 linhas), usa `tool::entered(evento)` + `self.send("moeda")` + `active = false`.
   - `buildPhysics2D` / `stepPhysics2D` (`editor_play.cpp:126-188`) isolam o plano XY (`rot[2]` em graus) e respeitam `lockedAxes` e `sensor` (`isTrigger`).

---

### `SK-21`: Mobile/Touch (`docs/planos/23_PLANO_MOBILE_E_TOUCH.md` + `engine/input/` + `game_pointers.hpp`)

1. **`fingerId` reciclado:** **OK.** `engine/input/include/tool/input/touch.hpp:66-69` ignora contatos com `c.ended == true` em `find(id)`, evitando colisão se o SO reciclar o mesmo ID no toque seguinte.
2. **Touch Cancel / perda de foco:** **OK.** `apps/editor/game_pointers.hpp:132-139` só emite `out.clicks` quando `ev.kind == Event::Kind::Up`; `Event::Kind::Cancel` apenas chama `drop()` sem clicar. `cancelAll()` limpa tudo.
3. **Roteamento SDL:** `apps/editor/editor_view_panels.cpp:165-184` (`forwardTouch`) ignora `SDL_MOUSE_TOUCHID` e `SDL_PEN_TOUCHID` (evita toque fantasma de mouse/caneta) e mapeia `fingerID + 1u` para nunca colidir com `kMouse = 0`.
4. **Lacunas abertas (Plano 23):**
   - Analógico virtual na tela ainda não existe (só botões).
   - Em **9:16**, os textos do Canvas se sobrepõem (largura e altura esticam separadas).
   - Nunca compilado/testado em Android real ou tela de toque física.
   - `TouchState` e `game_pointers` ainda sem suporte a DPI/safe-area notch.

---

### `SK-22`: Diagnóstico `gltf.hpp` e `engine/anim/`

1. **`engine/assets/include/tool/assets/gltf.hpp`:**
   - **Skins/joints/inverseBindMatrices:** **NÃO suportado.** Linha 459: `if (!d.json["skins"].items().empty()) res.model.warnings.push_back("skins/ossos ignor...");`
   - **Animations/channels/samplers:** **NÃO suportado.** Linha 458: `if (!d.json["animations"].items().empty()) res.model.warnings.push_back("animacoes ignor...");`
   - **Texturas embutidas GLB (`bufferView` / `data:`):** **NÃO suportado.** Linha 10 documenta explicitamente a lacuna.
   - **Texturas PBR `metallicRoughnessTexture` e `occlusionTexture`:** **NÃO suportadas.** Linha 268 detecta a presença mas não carrega os mapas.
2. **`engine/anim/`:**
   - `runtime.hpp` (FSM + blend trees) é limpo e pré-aloca buffers no construtor (`step()` não aloca).
   - `rig.hpp:133` (`skinMesh`) faz **Linear Blend Skinning 100% na CPU**, embora `matrixPalette` (`world(pose) * inverseBind`, linha 84) já esteja pronta.
3. **Plano mínimo para tirar skinning da CPU (Leis 76–77):**
   1. Adicionar loader de `skins` (`joints`, `inverseBindMatrices`) e `animations` (samplers/channels TRS) em `gltf.hpp`.
   2. Enviar `matrixPalette` (até N ossos por instância) via StructuredBuffer/SSBO global no frame.
   3. Mover o LBS de `rig.hpp:133` para vertex shader (atributo `JOINTS_0`/`WEIGHTS_0`), mantendo `skinMesh` CPU apenas como referência de teste/shadow fallback ou colisão.

---

## Bloco G — Scripting C++20, Segurança MCP, Testes e CI

### `SK-23`: Watchdog de script travado e recuperação de cena

1. **Escrita NÃO atômica do `.recovery` (CRÍTICO):**
   - `apps/editor/script_watchdog.hpp:94-100`:
     ```cpp
     std::ofstream f(file_, std::ios::binary | std::ios::trunc);
     f.write(scene_.data(), static_cast<std::streamsize>(scene_.size()));
     f.close();
     if (f) h.saved = file_;
     ```
     Não usa `.tmp + rename`. Se o processo for morto ou faltar espaço em disco durante a gravação, o arquivo `.recovery` anterior é truncado/perdido.
2. **Interrupção de script travado (`script_interrupt.hpp:3-55`):**
   - Windows x64-only: `SuspendThread` → checa se `Rip` está no range da DLL → seta Trap Flag (`EFlags |= 0x100`) → `ResumeThread` → `EXCEPTION_SINGLE_STEP` capturado pelo SEH em `script_host.hpp`.
   - Em outras plataformas, `tryOnce()` retorna `false` (apenas avisa).
3. **Risco de corrupção se o script mutou parcialmente o `World`:**
   - Como o próprio cabeçalho de `script_watchdog.hpp:3` admite, memória alocada na heap pelo script vaza ao interromper. Se o script já tiver alterado estado global/estático da DLL ou escrito em disco, o `restoreState` do Stop **não desfaz** esses efeitos colaterais.

---

### `SK-24`: Segurança Console/Pipe e MCP Server

1. **Transporte e autenticação (`apps/editor/console_server.hpp`):**
   - Named Pipe local do Windows (sem TCP loopback), `PIPE_REJECT_REMOTE_CLIENTS`, `FIRST_PIPE_INSTANCE`.
   - Token CSPRNG de 32 bytes (64 chars hex) via `BCryptGenRandom` (`console_server.hpp:51-59`).
   - Sessão gravada em `%LOCALAPPDATA%\ToolEngine\console\session-<pid>.json` (fora do repositório) e removida no `stop()`.
   - Thread de I/O isolada com timeout ocioso de 60 s; nunca toca no `Editor`.
2. **Limites e proteção contra abuso (`apps/editor/console_proto.hpp:23-26, 241-272`):**
   - `kMaxLineBytes = 4096`, `kMaxCmdBytes = 4096`, `kMaxFrameBytes = 512 KiB`, `kMaxBadTokens = 5` (encerra conexão após 5 falhas).
   - Comparação de token em tempo dedicado via `tokenEquals()`.
   - Observação: nenhuma ocorrência de log imprimindo `token_` foi encontrada na varredura.
3. **Arquivos MCP (`apps/editor/mcp_files.hpp`):**
   - Confinamento na raiz com `weakly_canonical(root)` (linha 270).
   - Bloqueio de `..`, `.git`, `.tool_trash`, binários, nomes reservados Windows (`CON`, `PRN`, `AUX`, `NUL`, `COM1-9`, `LPT1-9`) e **reparse points/symlinks/junctions** em cada segmento (`isReparsePoint`, linhas 136-145, 294, 499, 516, 545, 843).
   - Limite de arquivo `kMaxFileBytes = 256 KiB` (linha 41); lixeira `.tool_trash/` e `FileUndoStack` (50 passos / 8 MiB).
   - **Nota:** ponto mais sólido de todo o bloco auditado.

---

### `SK-25`: Matriz de Testes, ASan e CI

1. **Matriz real (`tests/CMakeLists.txt`):**
   - `tool_tests` (CPU + `test_spriteui_rhi.cpp` se `TOOL_WITH_SPRITEUI`) + `Core.SingleThread` (`TOOL_THREADS=1`, com `RESOURCE_LOCK tool_tests_temp`).
   - Executáveis separados no `ctest`: `tool_physics_tests`, `tool_canvas_tests`, `sprite_file_tests`, `tool_json_nonfinite_tests`, `tool_mass_degenerate_tests`, `tool_camera_math_tests`, `tool_particles_tests`, `tool_particles_ecs_tests`, `tool_ai_tests`, `tool_anim_tests`, `tool_rig_tests`, `tool_particles_gpu_tests` (condicional a `TOOL_WITH_DILIGENT`).
   - Benchmarks/testes manuais (sem `add_test`): `tool_newtoon_scale_test`, `tool_physics_boxes_bench`, `tool_particles_bench`, `tool_particles_bench_v2`, `tool_gpu_sphere_physics_bench`, `tool_hybrid_physics_bench`.
2. **Candidato principal a teste > 2 s (Lei 52):**
   - `tests/test_script_objects.cpp` (linha 3 de `tests/CMakeLists.txt`): **compila uma DLL C++ real** durante a execução de `tool_tests` — e roda duas vezes (`tool_tests` e `Core.SingleThread`). Recomenda-se separar em executável próprio ou marcar label `slow`.
3. **Por que `asan-msvc` não roda no editor:**
   - `CMakePresets.json:77-86`: o preset `asan-msvc` herda de `base` (`TOOL_WITH_SDL3=OFF`, `TOOL_WITH_MINIAUDIO=OFF`, `TOOL_WITH_EDITOR=OFF`, `TOOL_WITH_DILIGENT=OFF`). Ele cobre apenas o núcleo e `fuzz_targets`, nunca `apps/editor`.
4. **CI automático:**
   - **Inexistente:** o diretório `.github/` está vazio / não existe.
5. **Mínimo para o 1º workflow de CI automático + smoke test 30 s (Lei 57):**
   - Job 1 (`core-windows`): `cmake --preset test` → build → `ctest --output-on-failure --timeout 30`.
   - Job 2 (`core-asan-msvc`): `cmake --preset asan-msvc` → build → `ctest` nos testes de núcleo.
   - Smoke test do editor (quando houver runner Windows com GUI ou headless): lançar editor com `--selftest` ou abrir `samples/Plataforma2D` em modo headless por 30 s verificando exit code 0 e ausência de erros `TOOL-E*`.

---

## Não verificado

- Nenhum build, benchmark ou `ctest` foi executado (proibição explícita de build nesta varredura).
- Tempos exatos em ms de Play/Stop, custo por veículo em `samples/Fisica` e duração exata de `tool_tests` precisam de rodada Release dedicada.
- Comportamento real de toque/controle em Android físico e audição humana dos 5 decodificadores de `PrincipiaSound` não foram executados.
