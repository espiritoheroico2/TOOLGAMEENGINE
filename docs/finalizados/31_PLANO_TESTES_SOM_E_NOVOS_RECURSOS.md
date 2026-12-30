# Plano 31 — Auditoria e Novos Testes Automatizados (Som + Recursos Novos)

> Criado em 27/12/2026, a pedido do usuário (João). Segue [MODELO_DE_PLANO.md](../planos/MODELO_DE_PLANO.md).

## Capa

1. **Objetivo:** Garantir que a biblioteca de som (`third_party/PrincipiaSound` + `engine/audio`) e os recursos novos dos processos `031`, `044`, `046`, `048`, `056`, `057`, `060` e `061` tenham cobertura automatizada real no `ctest`, pegando regressões de DSP/áudio (denormals, `Inf`, distância zero HRTF, perda de dispositivo, concorrência `SpscRing` e vazamento de streams) e de editor/Narrative antes de chegarem ao usuário.
2. **É necessário?** Sim. A auditoria no código provou que:
   - Os 11 testes `Pss.*` rodam no `ctest` quando `TOOL_BUILD_TESTS=ON` (`CMakeLists.txt:57-62`), mas deixam buracos críticos: sem teste de `Inf`/denormals no `Mixer` e `FdnReverb`, sem distância zero e polos na HRTF, sem teste de `SpscRing::skip()` e capacidade mínima `2`, e sem teste em `engine/audio` para perda/reabertura de dispositivo ou loop longo interrompido com `StreamWorker` ativo.
   - Nos recursos novos, `test_hierarchy_model.cpp` e `test_lock_state.cpp` não testam `applyReorder` com `isLocked` + `Undo`/`Redo`; `toolbar_row.hpp` não tem teste; `Auto-Canvas` em `editor_workspace_hierarchy.cpp:236-270` e clip de filhos de `Window` não têm teste; `test_narrative.cpp` cobre só `loop` e `damage` dos 14+ tipos novos do `057`; e `SdlWindow` RAII não tem teste de ciclo de vida/erro.
3. **Estado real:**

| Área / Processo | Situação | Prova (arquivo e função/linha) |
|---|---|---|
| `Pss.*` no `ctest` | Pronto (11 alvos) | `CMakeLists.txt:57-62`, `third_party/PrincipiaSound/tests/CMakeLists.txt:9-47` |
| `Mixer` + `FdnReverb` (`NaN`, `Inf`, denormals) | Em parte (`NaN` só no `Mixer`) | `test_mixer.cpp:360-380` (`Bad`), `test_spatial.cpp:193-229` |
| HRTF distância zero e polos | Não existe | `test_spatial.cpp:139-175` (só testa `{-1,0,0}`, `{1,0,0}`, `{0,0,-1}`) |
| `SpscRing` (`skip`, cap=2, concorrência) | Em parte | `spsc_ring.hpp:19-90`, `test_mixer.cpp:477-501` |
| `engine/audio` (device loss, stream loop+stop, HRTF) | Em parte | `tests/test_audio.cpp:181-190, 290-330` |
| `031` / `056` (Assets + Rename/Duplicate) | Pronto | `apps/editor/CMakeLists.txt:204, 385` (`Editor.AssetsView`, `Editor.AssetsModel`) |
| `044` (Auto-Canvas + Window clip) | Em parte (`canvas_elems` isolado) | `apps/editor/editor_workspace_hierarchy.cpp:236-270`, `third_party/SpriteUi/tests/test_window_panel.cpp` |
| `046` (`applyReorder` + `isLocked` + `Undo`/`Redo`) | Em parte (sem `applyReorder`) | `apps/editor/editor_workspace_hierarchy.cpp:310`, `test_hierarchy_model.cpp`, `test_lock_state.cpp` |
| `048` (Tempo B: `toolbar_row`, `setFontScale`) | Em parte (`WindowFrame`/`ToolShell` OK) | `apps/editor/toolbar_row.hpp:37`, `test_sui_text_cache.cpp:173` |
| `057` (Narrative: novos blocos + codegen) | Em parte (só `loop` e `damage`) | `tests/test_narrative.cpp:258, 270`, `narrative_codegen.hpp` |
| `060` (Física no Play) | Pronto | `apps/editor/CMakeLists.txt:702` (`Editor.PlayBodySync`) |
| `061` (`SdlWindow` RAII + `PrincipiaSound`) | Em parte (`Sound`/`Hrtf` OK) | `tests/test_backends.cpp:14`, `docs/processos/061_LEI36_BUG010_TESTES_ORFAOS.md` |

4. **Fora do escopo:**
   - Refatoração ou adição de novas features na `PrincipiaSound` (ex.: expor `pause()` em `tool::AudioSystem` fica para decisão futura se João pedir).
   - Testes visuais que exijam janela aberta ou placa de vídeo física (tudo roda headless).
5. **Depende de:** `SENTENCA: APROVADO` do Juiz-3 no Processo `065` antes de editar qualquer `.cpp` ou `CMakeLists.txt`.
6. **Etapas:**

| Ordem | Etapa | Situação | Tamanho | O que libera |
|---|---|---|---|---|
| 1 | `PrincipiaSound` DSP, HRTF extrema e `SpscRing` | Planejada | M | Blindagem contra `Inf`/denormals, distância zero HRTF e bugs de concorrência no ring buffer |
| 2 | `engine/audio` ciclo real (device loss, stream loop+stop, HRTF) | Planejada | M | Garantia de zero vazamento de vozes/streams e recuperação limpa de placa de som |
| 3 | Narrative (`057`): novos blocos e `narrative_codegen` | Planejada | M | Cobertura dos 14+ blocos novos (`input`, `collision`, `timer`, `move`, `spawn`, `audio`, `ui`, etc.) |
| 4 | Editor (`044`, `046`, `048`, `061`): `ToolbarRow`, `applyReorder`, `Auto-Canvas` + clip, `SdlWindow` RAII | Planejada | M | Fechamento das lacunas de regressão no Editor e plataforma |

7. **Decisões do usuário:**
   - Manter `Pss.corrupted` com 1.5s/arquivo por padrão no `ctest` ou criar perfil rápido? **Recomendação:** manter `1.5s` (já está estável dentro do timeout de 180s) e adicionar casos determinísticos de corrupção de header/chunk nos testes unitários.

---

## Ficha da Etapa 1 — `PrincipiaSound` DSP, HRTF extrema e `SpscRing`

| Campo | Conteúdo |
|---|---|
| Objetivo | Cobrir `+Inf`/`-Inf`/denormals no `Mixer` e `FdnReverb`, ângulos extremos e distância zero na HRTF, e `skip()`/capacidade mínima no `SpscRing` |
| Por que agora | `test_mixer.cpp` só injeta `NaN` (não `Inf` nem subnormais); `test_spatial.cpp` nunca coloca fonte em `{0,0,0}` nem nos polos `{0,±1,0}`; `spsc_ring.hpp` após migração RAII do `061` não testa `skip()` nem `capacity == 2` sob contenção |
| Arquivos | `third_party/PrincipiaSound/tests/test_mixer.cpp`, `third_party/PrincipiaSound/tests/test_spatial.cpp` |
| Passos | 1. Em `test_mixer.cpp::limiter()`: injetar `+Inf`, `-Inf` e denormals (`1e-38f`) via `ISource` e checar saída finita e sem travamento do limitador/filtros.<br>2. Em `test_mixer.cpp::ring()`: adicionar teste de `SpscRing<uint32_t>(2)` com produtor/consumidor concorrente usando `write`, `read` e `skip`.<br>3. Em `test_spatial.cpp::inMixer()`: testar fonte em `{0,0,0}` (distância zero), `{0,1,0}`, `{0,-1,0}` e `{0,0,1}`, validando energia finita e ausência de `NaN`.<br>4. Em `test_spatial.cpp::reverb()`: injetar `NaN`, `Inf` e denormals em `FdnReverb::process()` e validar recuperação limpa. |
| Testes | `Pss.mixer`, `Pss.spatial` (já no CTest). Falhariam antes se qualquer filtro/HRTF dividisse por zero na distância zero ou propagasse `NaN`/`Inf` no feedback do reverb |
| Medição | Não se aplica (testes unitários determinísticos com `AllocGuard`, zero alocações no áudio) |
| Aceite | - [ ] `Pss.mixer` passa sem alocações na thread de áudio<br>- [ ] `Pss.spatial` passa com distância zero e polos finitos |
| Riscos | Baixo; só adiciona casos em executáveis de teste existentes |
| Como reverter | Reverter os blocos adicionados em `test_mixer.cpp` e `test_spatial.cpp` |
| Leis | Lei 34 (funções `<= 80` linhas — criar helpers locais `ringEdgeCases()`, `spatialExtremes()`); Lei 47 (todos no CTest) |

---

## Ficha da Etapa 2 — `engine/audio` ciclo real (device loss, stream loop+stop, HRTF)

| Campo | Conteúdo |
|---|---|
| Objetivo | Validar `tool::AudioSystem` em perda/reabertura de dispositivo, streaming longo em loop interrompido sem vazamento de vozes/memória, e integração com `HrtfSpatializer` |
| Por que agora | `tests/test_audio.cpp:181-190` só testa `NoDevice` (falha estática), não testa `AudioSystem` com `FakeEndpoint` perdendo e recuperando a placa, nem `AudioClip` longo em `loop` parado antes do fim para provar que `StreamWorker` e `AudioSystem` não vazam vozes |
| Arquivos | `tests/test_audio.cpp`, `tests/CMakeLists.txt` (linkar `pss::spatial` em `tool_tests`) |
| Passos | 1. Criar `RecoveringDevice` (`IAudioEndpoint` falso) que abre, entrega blocos, falha (`wait` retorna `false`), recusa 1 reabertura (`Output::Missing`) e reabre (`Output::Ready`).<br>2. Testar `AudioSystem` com `AudioClip` longo (`> 60s`) em `loop = true`, chamando `stop()` após alguns blocos e destruindo `AudioSystem` com outro stream ainda ativo (sem deadlock/crash).<br>3. Testar `AudioSystem` configurado com `pss::HrtfSpatializer` (verificando lateralidade esquerda/direita e distância zero segura). |
| Testes | `tool_tests` / `Core.SingleThread` (`tests/test_audio.cpp`). Falharia antes se `AudioSystem` travasse no destrutor com `StreamWorker` ativo ou não atualizasse `output()` após perda de dispositivo |
| Medição | Não se aplica (teste headless determinístico) |
| Aceite | - [ ] `tool_tests` passa com `RecoveringDevice`, stream abortado e HRTF<br>- [ ] `activeVoices() == 0` após `stop()` + `update()` |
| Riscos | Baixo; depende apenas de `pss::spatial` estar linkado ou opcional em `tests/CMakeLists.txt` (checar linkagem de `pss::spatial` em `tool_tests` na implementação) |
| Como reverter | Reverter as adições em `tests/test_audio.cpp` |
| Leis | Lei 34 (funções `<= 80` linhas); Lei 47 (rodando em `tool_tests`) |

---

## Ficha da Etapa 3 — Narrative (`057`): novos blocos e `narrative_codegen`

| Campo | Conteúdo |
|---|---|
| Objetivo | Garantir compilação e execução em runtime dos blocos adicionados no `057` (`input`, `collision`, `timer`, `cleanup`, `move`, `spawn`, `destroy`, `audio`, `material`, `particle`, `ui`, `camera`, `dialogue`, `quest`) e validar a saída do `narrative_codegen.hpp` |
| Por que agora | `tests/test_narrative.cpp` hoje só exercita `damage` e `loop` (`flow_21`). Os demais 12 tipos e o transpilador C++ (`narrative_codegen.hpp`, alvo do `BUG-030`/`BUG-031`) não têm regressão automatizada |
| Arquivos | `tests/test_narrative.cpp`, `apps/editor/tests/test_narrative_model.cpp`, `apps/editor/CMakeLists.txt` |
| Passos | 1. Em `tests/test_narrative.cpp`: adicionar testes para gatilhos `input`, `collision`, `timer` (avanço de `rt.update(dt)`), `cleanup` e despacho de `Op::Action` para `move`, `spawn`, `destroy`, `audio`, `material`, `particle`, `ui`, `camera`, `dialogue`, `quest`.<br>2. Em `apps/editor/tests/test_narrative_model.cpp`: adicionar verificação de transpilação (`narrative_codegen.hpp`) para `emit` (3 args `sendEvent`), `destroy` (3 args `destroyObject`), `move` (5 args `setPosition`) e `spawn` (`spawnCopy`), garantindo que os bugs `BUG-030` e `BUG-031` não voltem. |
| Testes | `tool_tests` (`tests/test_narrative.cpp`) e `Editor.NarrativeModel` (`apps/editor/tests/test_narrative_model.cpp`). Falhariam antes do `057` com `TOOL-E200` ou assinaturas C++ erradas |
| Medição | Não se aplica (compilação e execução de grafos JSON em memória) |
| Aceite | - [ ] Todos os 33 tipos de nó aceitos sem `TOOL-E200`<br>- [ ] `narrative_codegen` gera chamadas com aridade correta de `NativeScriptApi` |
| Riscos | Baixo; testes puramente em memória |
| Como reverter | Reverter adições em `tests/test_narrative.cpp` e `test_narrative_model.cpp` |
| Leis | Lei 34 (`<= 80` linhas); Lei 47 (todos registrados no CTest) |

---

## Ficha da Etapa 4 — Editor (`044`, `046`, `048`, `061`): lacunas de UI, hierarquia e `SdlWindow`

| Campo | Conteúdo |
|---|---|
| Objetivo | Fechar as 4 lacunas restantes dos recursos novos: `044` (Auto-Canvas + clip de filhos de `Window`), `046` (`applyReorder` + `isLocked` + `Undo`/`Redo`), `048` (`ToolbarRow` + `view_painter::setFontScale`) e `061` (`SdlWindow` RAII) |
| Por que agora | Sem esses testes, travamentos ou regressões de lock na hierarquia, corte visual de janelas SpriteUI, escala de fonte de barra de ferramentas ou vazamento em `SdlWindow` passam despercebidos no `ctest` |
| Arquivos | `apps/editor/tests/test_hierarchy_model.cpp`, `apps/editor/tests/test_toolbar_row.cpp` (novo), `apps/editor/CMakeLists.txt`, `third_party/SpriteUi/tests/test_window_panel.cpp`, `apps/editor/selftest_light.cpp`, `tests/test_backends.cpp` |
| Passos | 1. (`044` Window clip) Em `third_party/SpriteUi/tests/test_window_panel.cpp`: testar que filhos fora dos limites internos de `Window` são recortados/ignorados no hit-test/render list.<br>2. (`044` Auto-Canvas) Em `apps/editor/selftest_light.cpp`: testar `Auto-Canvas` integrado (`addUiElemFromHierarchy` sem Canvas selecionado cria novo Canvas, e com Canvas bloqueado cria novo Canvas livre).<br>3. (`046`) Em `apps/editor/tests/test_hierarchy_model.cpp` (ou `test_lock_state.cpp`): testar reordenação respeitando `isLocked` e reversão via `CommandHistory` (`Undo`/`Redo`).<br>4. (`048`) Criar `apps/editor/tests/test_toolbar_row.cpp` (registrado como `Editor.ToolbarRow` em `apps/editor/CMakeLists.txt` sob `if(TOOL_WITH_SPRITEUI)`) instanciando `view::ShapeList out;` e `view::ShapePainter painter;` headless (sem `SDL_Renderer*`, usando `EDITOR_FONT_PATH` como `Editor.AssetsView`) para testar `ToolbarRow::iconButton`, `separator()`, `x()`, e validar `painter.setFontScale(1.5f)` comparando a largura retornada por `row.iconButton(...)` / `painter.measure(...)` entre escala `1.0f` e `1.5f`.<br>5. (`061`) Em `tests/test_backends.cpp`: testar construção/destruição repetida de `SdlWindow` RAII (incluindo dimensões inválidas/mínimas sem crash nem leak). |
| Testes | `Editor.HierarchyModel` / `Editor.LockState`, `Editor.ToolbarRow` (novo no CMake), `Editor.SpriteUi` / `test_window_panel`, `editor_selftest` (Auto-Canvas), `tool_tests` (`tests/test_backends.cpp`). Falhariam antes sem cobertura de regressão para clip de `Window`, `Auto-Canvas` com lock, `isLocked` no reorder, escala de fonte na `ToolbarRow` e ciclo RAII de `SdlWindow` |
| Medição | Não se aplica (testes headless) |
| Aceite | - [ ] `Editor.ToolbarRow` registrado no CMake (Lei 47)<br>- [ ] Todos os 4 subitens com asserções explícitas e determinísticas |
| Riscos | Médio baixo: `ToolbarRow` depende de `ShapePainter`/`SpriteUI` headless; se exigir fonte, usar `EDITOR_FONT_PATH` como `Editor.AssetsView` |
| Como reverter | Remover `test_toolbar_row.cpp` do `apps/editor/CMakeLists.txt` e reverter os casos adicionados |
| Leis | Lei 13 (não inflar arquivos > 1.200 linhas); Lei 34 (`<= 80` linhas); Lei 47 (nenhum teste órfão) |
