# Processo 069 — Debug Visual de Som na Cena + Configurações Expandidas da `PrincipiaSound`

**Responsável:** Professor Flow (`Gemini Hydrogen Medium`)  
**Porteiro (Juiz):** Juiz-1 (`22bfabc3-c951-4c55-818b-84275e7dc8af`)  
**Status:** SENTENÇA: APROVADO (auditoria pós-entrega do Juiz-1)

---

```
PLANO 069 — Debug Visual de Som na Cena + Configurações Expandidas da PrincipiaSound

RESUMO:
1. Hoje a cena só mostra os círculos de alcance (minDistance/maxDistance) do AudioSource quando ele está selecionado,
   sem indicador de estado (tocando vs parado/mudo) e sem marcador do AudioListener.
2. A aba Sound em Settings (kTabSound = 9) só expõe formato, estéreo, modo de escuta e 3 canais (Master/SFX/Music),
   sem aplicar esses valores na PrincipiaSound nem expor maxVoices, HRTF, Doppler, Reverb, Limiter ou Debug visual.
3. Vamos criar o overlay dedicado `audio_debug_overlay.hpp` (<= 80L/função) e ligar os controles reais da PrincipiaSound
   em engine/audio, project_settings.hpp, Settings e editor_play_lifecycle.cpp, com traduções e testes unitários.
```

---

## 1. HOJE (Diagnóstico com Prova `arquivo:linha`)

1. **Debug visual de som (`apps/editor/view_overlays.hpp:581-588`):**
   - `buildGizmos` desenha `circleXZ(proj, p, 0.3f, col, out)` para cada `AudioSource`, e só desenha `a.minDistance` e `a.maxDistance` se `e == ed.selected && a.spatial`.
   - Não há toggle `debugAudioSources`, não mostra estado tocando vs parado/mudo, nem desenha posição/frente do `AudioListener` (`CameraComp` com `soundEar`).
2. **Runtime de áudio (`engine/audio/include/tool/audio/audio.hpp:29, 49-85`, `engine/CMakeLists.txt:35`):**
   - `AudioSystem` define `kBusMaster=0, kBusSfx=1, kBusMusic=2, kBusVoice=3` (falta `kBusAmbient = 4`), não linka `pss::spatial` (`HrtfSpatializer` e `FdnReverb`), e não possui `applySettings(...)` para `maxVoices`, `hrtfEnabled`, `dopplerFactor`, `reverbEnabled`/`reverbWet`/`reverbRoomSize`, `limiterEnabled`.
3. **Settings & Play (`apps/editor/project_settings.hpp:71-76`, `editor_settings_internal.hpp:93`, `editor_settings_rows.cpp:533-550`, `editor_settings_requests.cpp:501-537`, `editor_play_lifecycle.cpp:56, 129-140`):**
   - `AudioSettings` tem apenas `format`, `stereo`, `outputMode`, `channels` (`Master`, `SFX`, `Music`).
   - `editor_play_lifecycle.cpp` só aplica `kBusMaster` (`earVolume`) e não aplica volumes/mutes dos outros canais nem `dopplerFactor`/`reverb`/`hrtf`.

---

## 2. PROPOSTA (Arquivos Alvo e Funções `<= 80L`)

1. **Overlay visual de som (`apps/editor/audio_debug_overlay.hpp` [novo] + `apps/editor/view_overlays.hpp:581-588`):**
   - Criar `apps/editor/audio_debug_overlay.hpp` com helpers `<= 80L` (`drawSourceDebug`, `drawListenerDebug`, `drawAudioDebugOverlay`).
   - Quando `ed.projSettings.audio.debugAudioSources` (e gizmos) estiver ativo:
     - Desenhar para **todos** os `AudioSource` na cena: círculo `minDistance` (verde vivo se `ed.audio.playing(a.voice)`, amarelo se parado, cinza se mudo/volume 0) e `maxDistance` (cor suave), além de anel/ícone indicador de estado.
     - Desenhar o `AudioListener` ativo (`CameraComp` com `soundEar`, ou câmera da cena em Play) com marcador + seta de frente (`forward`).
   - Em `view_overlays.hpp:581`: chamar `audio_debug_overlay::draw(ed, proj, out)` em 1 linha sem crescer `buildGizmos` além do necessário.
2. **Configurações em `engine/audio/` (`engine/CMakeLists.txt`, `engine/audio/include/tool/audio/audio.hpp`, `engine/audio/src/audio.cpp`):**
   - Linkar `pss::spatial` em `tool_audio` (`engine/CMakeLists.txt:35`).
   - Adicionar `inline constexpr BusId kBusAmbient = 4;` e `struct AudioRuntimeSettings` (`maxVoices`, `hrtfEnabled`, `dopplerFactor`, `reverbEnabled`, `reverbWet`, `reverbRoomSize`, `limiterEnabled`).
   - Adicionar `AudioSystem::applySettings(const AudioRuntimeSettings&)` (atualiza `FdnReverb::setParams`, `dopplerFactor` padrão no `play()`, `MixerConfig` com 5 buses `{0,0,0,0}`, `maxVoices`, `HrtfSpatializer` e `limiterCeiling`).
3. **Settings + Play + Traduções (`apps/editor/project_settings.hpp`, `editor_settings_internal.hpp`, `editor_settings_rows.cpp`, `editor_settings_requests.cpp`, `editor_play_lifecycle.cpp`, `assets/lang/en.json`, `pt-BR.json`, `es.json`):**
   - Expandir `AudioSettings` (retrocompatível no `fromJson`) com `maxVoices` (16..512, padrão 256), `hrtfEnabled` (false), `dopplerFactor` (1.f), `reverbEnabled` (false), `reverbWet` (0.3f), `reverbRoomSize` (1.2f), `limiterEnabled` (true), `debugAudioSources` (false), e canais padrão incluindo `Voice` e `Ambient`.
   - Expor novos IDs em `editor_settings_internal.hpp:93` (`kSndMaxVoices`, `kSndHrtf`, `kSndDoppler`, `kSndReverb`, `kSndReverbWet`, `kSndReverbRoom`, `kSndLimiter`, `kSndDebugSources`), linhas em `editor_settings_rows.cpp::addSoundRows`, e handlers em `editor_settings_requests.cpp::applySoundFormRequest`.
   - Aplicar `ed.projSettings.audio` em `ed.audio` no Play (`editor_play_lifecycle.cpp`) e ao editar na aba Sound.
   - Traduzir todas as novas chaves em `assets/lang/{en,pt-BR,es}.json`.
4. **Testes (Lei 47):**
   - `tests/test_audio.cpp`: testar `kBusAmbient` e `AudioSystem::applySettings` (HRTF, FdnReverb, `maxVoices`, `limiterEnabled`).
   - `apps/editor/tests/test_project_engine_settings.cpp` (ou `test_settings_changes.cpp`): testar round-trip JSON de `AudioSettings` expandido e `audio_debug_overlay.hpp` headless.

---

## 3. Critérios Obrigatórios (1 a 7)

1. **Ajuda o usuário?** Sim, dá visibilidade espacial de todas as fontes/ouvinte na cena e controle real sobre buses, vozes, HRTF, reverb e limitador da `PrincipiaSound`.
2. **Funciona hoje?** Não; `debugAudioSources` não existe, só a fonte selecionada mostra alcance e `kTabSound` não configura a `PrincipiaSound`.
3. **Limita expansão?** Não; `AudioRuntimeSettings` e `audio_debug_overlay.hpp` são modulares.
4. **Exige revisão maior?** Não; apenas linkar `pss::spatial` em `tool_audio` (`engine/CMakeLists.txt`).
5. **Afeta desempenho?** Mínimo: overlay só desenha quando `debugAudioSources` está ligado; HRTF/Reverb só entram quando ativados pelo usuário.
6. **Bem documentada?** Sim, comentários curtos em português e traduções em 3 idiomas.
7. **Blocos e código alinhados?** Sim.

---

**MUDANÇAS FEITAS:**
1. `apps/editor/audio_debug_overlay.hpp` (novo) + `apps/editor/view_overlays.hpp:581`: overlay de depuração para todos os `AudioSource` (`minDistance`/`maxDistance`, cor verde tocando / amarelo parado / cinza mudo) e `AudioListener` ativo quando `debugAudioSources` está ligado.
2. `engine/CMakeLists.txt:35`, `engine/audio/include/tool/audio/audio.hpp`, `engine/audio/src/audio.cpp`: linkado `pss::spatial` em `tool_audio`, adicionado `kBusAmbient = 4`, `AudioRuntimeSettings` e `AudioSystem::applySettings(...)` (maxVoices, HRTF, Doppler, FdnReverb wet/RT60, limiter).
3. `apps/editor/project_settings.hpp`, `editor_settings_internal.hpp:93-94`, `editor_settings_rows.cpp:548-558`, `editor_settings_requests.cpp:501-565`, `editor_play_lifecycle.cpp:55-64`: expostos, salvos em `project.json` e aplicados no Play/Settings todos os controles da `PrincipiaSound` e os 5 barramentos (`Master`, `SFX`, `Music`, `Voice`, `Ambient`).
4. `assets/lang/en.json`, `pt-BR.json`, `es.json`: traduzidas todas as 9 novas chaves.
5. `tests/test_audio.cpp` (`audio_069_runtime_settings_reverb_and_ambient_bus`) e `apps/editor/tests/test_settings_panel.cpp` (round-trip JSON de `AudioSettings`).
6. Verificações estáticas:
   - `python tools/leis/check_laws.py` -> `Divida conhecida (lei: casos): 13: 5, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`.
   - `python tools/leis/function_lines.py` -> todas as funções novas e editadas `<= 79L` (Lei 34 cumprida).
   - `python tools/editor/check_translations.py` -> `es: 1567 frases no codigo, 0 sem traducao`, `pt-BR: 1567 frases no codigo, 0 sem traducao`.  
**NÃO VERIFICADO:** Compilação e execução de `ctest` / `ToolEditor.exe` (proibidas neste ciclo sem build).  
**COMO REVERTER:** Remover `docs/processos/069_FLOW_SOM_DEBUG_VISUAL_E_CONFIGS.md`.
