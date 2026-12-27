# Processo 065 — Auditoria e Plano de Novos Testes Automatizados (Som + Recursos Novos)

**Responsável:** Professor Flow (`Gemini Hydrogen Medium`)  
**Porteiro (Juiz):** Juiz-3 (plano) / Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`, pos-entrega)  
**Status:** SENTENÇA: APROVADO (auditoria pós-entrega do Juiz-1)

---

```
PLANO 31 / PROCESSO 065 — Auditoria e Plano de Novos Testes Automatizados (Biblioteca de Som + Novos Recursos)

RESUMO:
Auditamos todos os testes da PrincipiaSound, engine/audio e dos recursos novos (031, 044, 046, 048, 056, 057, 060, 061).
Os 11 testes Pss.* ja rodam no CTest, mas faltam testes de Inf/denormals em DSP/reverb, distancia zero na HRTF,
recuperacao de placa e streaming longo abortado em engine/audio, alem de lacunas pontuais no Narrative (057), Editor (044/046/048) e SdlWindow RAII (061).

HOJE:
1. Biblioteca de Som (third_party/PrincipiaSound/ + engine/audio/):
   - CTest: CMakeLists.txt:57-62 ativa PSS_BUILD_TESTS quando TOOL_BUILD_TESTS=ON (11 alvos Pss.*: kernels, mixer, synth,
     analysis, formats, corrupted [1.5s/arq, timeout 180s], bigfile, spatial, acoustics, content, device).
   - test_mixer.cpp:360-380 testa NaN via ISource, mas nao testa +Inf/-Inf nem denormals (1e-38f) no Mixer nem em FdnReverb (test_spatial.cpp:193-229).
   - test_spatial.cpp:139-175 testa {-1,0,0}, {1,0,0}, {0,0,-1}, mas nao testa distancia zero {0,0,0}, polos {0,±1,0} nem tras {0,0,1}.
   - spsc_ring.hpp:64-70 tem skip(), e test_mixer.cpp:477-501 testa SpscRing<uint32_t>(1000), mas nao testa skip() nem capacity=2 sob contencao.
   - engine/audio/src/audio.cpp + tests/test_audio.cpp:181-190 testam NoDevice (falha imediata), mas nao testam perda/reabertura de dispositivo
     via AudioSystem, stream longo em loop parado antes do fim com StreamWorker ativo, nem AudioSystem + HrtfSpatializer.
2. Recursos novos:
   - 031 e 056: cobertos por Editor.AssetsView (apps/editor/CMakeLists.txt:385), Editor.AssetsModel (:204) e test_asset_refs.cpp.
   - 044: test_canvas_elems.cpp cobre canvas_elems_model.hpp, mas falta teste de Auto-Canvas (editor_workspace_hierarchy.cpp:236-270) e clip de filhos de Window (test_window_panel.cpp).
   - 046: test_hierarchy_model.cpp e test_lock_state.cpp nao testam applyReorder (editor_workspace_hierarchy.cpp:310) com isLocked + Undo/Redo.
   - 048: Editor.WindowFrame (:117), Editor.ToolShell (:320) e test_sui_text_cache.cpp:173 (setFontScale) rodam, mas falta teste para ToolbarRow (apps/editor/toolbar_row.hpp:37) e view_painter::setFontScale.
   - 057: tests/test_narrative.cpp:258,270 cobre apenas damage e loop (flow_21); faltam input, collision, timer, cleanup, move, spawn, destroy, audio, material, particle, ui, camera, dialogue, quest e narrative_codegen.hpp.
   - 060: coberto por Editor.PlayBodySync (apps/editor/CMakeLists.txt:702).
   - 061: Sound::create e HrtfSpatializer::create ja cobertos; SdlWindow (tests/test_backends.cpp:14) nao testa ciclo RAII repetido/falha.

PROPOSTA (4 etapas no docs/planos/31_PLANO_TESTES_SOM_E_NOVOS_RECURSOS.md):
- Etapa 1 (PrincipiaSound DSP, HRTF extrema e SpscRing):
  Alvos: third_party/PrincipiaSound/tests/test_mixer.cpp, third_party/PrincipiaSound/tests/test_spatial.cpp.
  Falha esperada antes: possivel NaN/Inf propagado no FdnReverb/HRTF em distancia zero ou erro de indice em SpscRing(2) com skip().
  Aprovacao depois: Pss.mixer e Pss.spatial passam com AllocGuard == 0 e saida 100% finita.
- Etapa 2 (engine/audio ciclo real):
  Alvos: tests/test_audio.cpp, tests/CMakeLists.txt (linkar pss::spatial em tool_tests).
  Falha esperada antes: se AudioSystem travar no destrutor com StreamWorker ativo ou nao recuperar Output::Ready apos queda do endpoint.
  Aprovacao depois: tool_tests e Core.SingleThread passam com RecoveringDevice, stream abortado sem vazamento e HRTF.
- Etapa 3 (Narrative 057):
  Alvos: tests/test_narrative.cpp, apps/editor/tests/test_narrative_model.cpp.
  Falha esperada antes: qualquer regressao em input/collision/timer/actions ou aridade errada em narrative_codegen.hpp (BUG-030/031).
  Aprovacao depois: tool_tests e Editor.NarrativeModel validam os 33 nos e o C++ gerado.
- Etapa 4 (Editor 044/046/048/061):
  Alvos: third_party/SpriteUi/tests/test_window_panel.cpp (clip de Window), apps/editor/selftest_light.cpp (Auto-Canvas),
  apps/editor/tests/test_hierarchy_model.cpp (applyReorder + isLocked + Undo/Redo),
  apps/editor/tests/test_toolbar_row.cpp (novo, usando view::ShapeList + view::ShapePainter headless sem SDL_Renderer* e EDITOR_FONT_PATH, validando ToolbarRow + painter.setFontScale),
  apps/editor/CMakeLists.txt (registrar Editor.ToolbarRow), tests/test_backends.cpp (SdlWindow RAII).
  Falha esperada antes: ausencia de teste de regressao (e risco de teste orfao pela Lei 47 se test_toolbar_row.cpp nao for registrado).
  Aprovacao depois: todos os novos casos registrados no CMakeLists.txt e passando headless.

ITENS:
1. PrincipiaSound DSP/HRTF/SpscRing (Etapa 1) — sugerir/mudar (adicionar testes) —
   1. Ajuda o usuario? Sim, protege o jogo contra estouro de audio, NaN no reverb e falhas de thread de som.
   2. Funciona hoje? Parcialmente; buracos provados em test_mixer.cpp:360,477 e test_spatial.cpp:139,193.
   3. Limita expansao? Nao; testes isolados em executaveis ja existentes no CTest.
   4. Exige revisao maior? Nao; nao altera API publica nem codigo de runtime.
   5. Afeta desempenho? Nao; executa apenas nos binarios de teste, mantendo AllocGuard == 0.
   6. Bem documentada? Sim, no Plano 31 Etapa 1.
   7. Blocos e codigo alinhados? Nao se aplica a esta etapa (audio puro).

2. engine/audio ciclo real (Etapa 2) — sugerir/mudar (adicionar testes) —
   1. Ajuda o usuario? Sim, garante que troca/perda de placa de som e musica longa em loop nao vazam nem travam.
   2. Funciona hoje? Parcialmente; tests/test_audio.cpp:181-190 so testa NoDevice estatico.
   3. Limita expansao? Nao; usa IAudioEndpoint falso (RecoveringDevice) sem hardware real.
   4. Exige revisao maior? Nao (se precisar de pss::spatial em tool_tests, e apenas 1 linha em tests/CMakeLists.txt).
   5. Afeta desempenho? Nao.
   6. Bem documentada? Sim, no Plano 31 Etapa 2.
   7. Blocos e codigo alinhados? Sim.

3. Narrative 057 (Etapa 3) — sugerir/mudar (adicionar testes) —
   1. Ajuda o usuario? Sim, evita que blocos do editor voltem a falhar no Play ou gerar C++ invalido.
   2. Funciona hoje? Parcialmente; tests/test_narrative.cpp:258,270 so testa damage e loop.
   3. Limita expansao? Nao; cobre os 33 tipos de NarrativeModel::nodeTypes().
   4. Exige revisao maior? Nao.
   5. Afeta desempenho? Nao.
   6. Bem documentada? Sim, no Plano 31 Etapa 3.
   7. Blocos e codigo alinhados? Sim (alinha diretamente blocos Narrative ao runtime e codegen).

4. Editor 044/046/048/061 (Etapa 4) — sugerir/mudar (adicionar testes) —
   1. Ajuda o usuario? Sim, fecha lacunas de regressao em Window clip, lock+Undo, ToolbarRow e SdlWindow RAII.
   2. Funciona hoje? Parcialmente; sem cobertura especifica em test_window_panel.cpp, test_hierarchy_model.cpp, toolbar_row.hpp e test_backends.cpp.
   3. Limita expansao? Nao.
   4. Exige revisao maior? Nao; respeita Lei 13, Lei 34 e Lei 47.
   5. Afeta desempenho? Nao (todos headless).
   6. Bem documentada? Sim, no Plano 31 Etapa 4.
   7. Blocos e codigo alinhados? Sim (Auto-Canvas e Window alinhados ao editor).

DEVOLVIDO AO PLANEJADOR:
Nenhum item exige revisao maior de arquitetura. Nota de observacao para o Coordenador:
tool::AudioSystem (engine/audio/include/tool/audio/audio.hpp) atualmente nao expoe pause(VoiceId) na API publica
(apenas pss::Mixer::setPaused existe internamente); nao adicionamos API nova neste plano de testes para nao misturar escopo.

MUDANCAS FEITAS:
1. Etapa 1 (`PrincipiaSound`):
   - `third_party/PrincipiaSound/tests/test_mixer.cpp`: adicionados `dspNonFiniteAndDenormals()` (+Inf, -Inf, subnormais 1e-38f no Mixer + oclusao) e `ringEdgeCases()` (SpscRing<uint32_t>(2) com skip() e pop() sob contencao produtor/consumidor).
   - `third_party/PrincipiaSound/tests/test_spatial.cpp`: adicionados `spatialExtremes()` (distancia zero {0,0,0}, polos {0,±1,0}, tras {0,0,1}) e `reverbNonFiniteAndDenormals()` (NaN, ±Inf, 1e-38f em FdnReverb::process()).
2. Etapa 2 (`engine/audio`):
   - `tests/CMakeLists.txt`: linkado `pss::spatial` em `tool_tests` sob `if(TARGET pss_spatial)` com `TOOL_TEST_PSS_SPATIAL=1`.
   - `tests/test_audio.cpp`: adicionados `RecoveringDevice` + `audio_device_loss_and_recovery`, `audio_long_loop_abort_and_destroy_safe` e `audio_hrtf_spatializer_integration`.
3. Etapa 3 (`Narrative 057`):
   - `tests/test_narrative.cpp`: adicionado `narr_057_entries_and_all_actions` (input, collision, timer, cleanup + move, audio, material, particle, ui, camera, dialogue, quest, destroy).
   - `apps/editor/tests/test_narrative_model.cpp`: adicionado `testCodegenArity()` validando `editor::narrative_code::transpile` para `spawnCopy`, `setPosition`, `sendEvent`, `destroyObject`.
4. Etapa 4 (`Editor 044/046/048/061`):
   - `third_party/SpriteUi/tests/test_window_panel.cpp`: adicionado `TestWindowClipAndContentRect()`.
   - `apps/editor/selftest_light.cpp`: adicionados `testAutoCanvasHelper()` e `testHierarchyReorderLockHelper()` (<= 55L cada, sem engordar `selfTestLight`).
   - `apps/editor/tests/test_toolbar_row.cpp` (novo) + `apps/editor/CMakeLists.txt`: registrado `Editor.ToolbarRow` sob `if(TOOL_WITH_SPRITEUI)`, testando `ToolbarRow` e `ShapePainter::setFontScale` headless.
   - `tests/test_backends.cpp`: adicionado `sdl3_window_raii_repeated_and_min_size`.
5. Verificacoes estaticas:
   - `python tools/leis/check_laws.py` -> `Divida conhecida (lei: casos): 13: 5, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`.
   - `python tools/leis/function_lines.py` -> todas as funcoes novas/editadas `<= 76` linhas (Lei 34 cumprida).

ENSINO:
Testar audio e UI sem abrir janela nem caixa de som usa "dublês" (IAudioEndpoint falso e listas de formas 2D).
Assim o CTest consegue simular ate um cabo de fone sendo arrancado no meio da musica em poucos milissegundos.

NAO VERIFICADO:
Compilacao e execucao de binarios (`cmake --build`, `ctest`) — proibidas neste ciclo de analise e plano.

COMO REVERTER:
Apagar docs/planos/31_PLANO_TESTES_SOM_E_NOVOS_RECURSOS.md e docs/processos/065_FLOW_TESTES_SOM_E_NOVOS_RECURSOS.md.
```
