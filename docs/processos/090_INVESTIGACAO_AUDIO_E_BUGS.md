# Processo 090 - Investigacao: MP3 + AudioSource mudo no Play, e varredura do BUGCOUT

Modo SOMENTE LEITURA (28/12/2026). Nada foi compilado nem executado; nenhum C++/HLSL/CMake editado. Unica escrita fora deste arquivo: `BUG-392` em `docs/referencia/BUGCOUT.md` (via `tools/docs/bugcout.py`).
Build de `tool_editor.exe` quebrado por 2 erros conhecidos (nao tratados aqui): `viewport_tools.hpp:189` (membros de `VoxelChunk`) e `AnimRegistry.hpp:12` (redefinicao de `Easing`).

## 1. Caminho ponta a ponta (o que li)

| Etapa | Onde | Veredito por leitura |
|---|---|---|
| Importar .mp3 | `project.hpp:60` (`isAudioExtension`), `audio.cpp:36` | ok, `.mp3` e aceito |
| Cache e decodificar | `project.hpp:277-285` `Library::sound`; `audio.cpp:44-70` `loadAudioClip` -> `pss::openDecoder`/`loadSound` (`third_party/PrincipiaSound/src/formats/mp3.cpp:619`) | ok; falha vira `logError("could not load ...")` (`project.hpp:517`) e fica em cache de falha |
| Campo do Inspector | `inspector_panel_components.cpp:1127-1146`: `assetRow(..., a.clip, sizeof a.clip)`; `scene_io_misc.hpp:46-55` grava/le `clip` | ok. Campo correto e **`playOnStart`** (nao existe `playOnAwake`) |
| Play | `editor_play_lifecycle.cpp:35` `audio.openDevice()`; `:53-65` busses + `updateListener()` + `playSource` para quem tem `playOnStart` | ok em tese |
| `playSource` | `editor_play_lifecycle.cpp:143-154` | **3 retornos silenciosos** (sem clip/Transform; `lib.sound` nulo; `audio.play` devolve voz nula) |
| Ouvinte | `:127-141` `updateListener` | sem `CameraComp.soundEar`, o ouvinte e a **camera do editor** (`view.sceneCamera`) |
| Dispositivo | `audio.cpp:113-123` `openDevice`; Windows: `third_party/PrincipiaSound/src/device/wasapi.cpp`; Linux: `engine/audio/src/miniaudio_endpoint.cpp` | **SDL nao e usado** para som: `SDL_AUDIODRIVER=dummy` nao influi. `tried_` impede nova tentativa de abrir, mas `output.cpp:117-136` reabre a cada 500 ms |
| Aviso de saida | `audio.cpp:157-164` `update()` | avisa uma vez `No audio output device available` (so se `Output::Missing`) |

## 2. Causa raiz provavel (ranqueada)

Sem rodar o editor, nao ha causa **provada**. Ranking por leitura:

1. **Fonte 3D fora do alcance e sem diagnostico** (mais provavel). `AudioSource` nasce com `spatial = true`, `maxDistance = 30` (`components.hpp:515-521`). Sem camera com Sound Ear, o ouvinte e a camera do editor (`editor_play_lifecycle.cpp:130-131`). Objeto a mais de 30 m dela toca em silencio. O rotulo "3D sound (needs a Sound Ear)" (`inspector_panel_components.cpp:1131`) nao diz isso com clareza e nada avisa no Console.
2. **Falha calada em `playSource`** (`editor_play_lifecycle.cpp:144-153`): clip vazio, objeto sem `Transform`, ou `audio.play` devolvendo `VoiceId` nulo (mixer cheio/recusa) nao geram nenhum log. `TOOL-W110` so cobre clip nulo e stream longo (`audio.cpp:133,145`).
3. **Dispositivo ausente/ocupado**: so aparece 1 aviso em `logWarn` (`audio.cpp:161`), sem codigo `TOOL-W`, e so depois do 1o `update()`. Se o aviso saiu antes do Console abrir, o joao nao viu.
4. **MP3 real diferente do `tom.mp3` de teste** (ID3v2 grande, Xing/VBR, mono 44,1 kHz): o selftest so prova `!= nullptr`. Sem teste que mixe o resultado, nao ha prova de amostras nao-zero. Falha de carga, se ocorrer, sai como `logError` (nao silenciosa).
5. Descartados por leitura: bus Master mudo (`project_settings.hpp:69-70` volume 1, muted false; `updateListener` usa `earVolume` 1.0), `playOnStart` ignorado (`:65` dispara), campo que nao grava caminho (`assetRow` grava em `a.clip`).

## 3. Falta de log/diagnostico (lacunas)

- `playSource`: nenhum aviso nos 3 retornos (`editor_play_lifecycle.cpp:144-153`).
- Nenhum log de "voz criada: clip, volume, distancia ao ouvinte, spatial" nem de "fonte muda por distancia".
- Aviso de dispositivo sem codigo `TOOL-W` e sem repeticao quando o dispositivo cai depois (`warned_` e unico, `audio.cpp:157-160`).
- `Output` (`Closed/Opening/Ready/Missing`) nao aparece na UI do Play.

## 4. Testes existentes (cobertura real)

- `tests/test_import_models.cpp:393-403` `audio_decode_wav_and_mp3`: so decodifica; nao mixa.
- `tests/test_audio.cpp:34,325`: renderiza sem dispositivo (`NoDevice`, `a.render`), mas com WAV/ondas sinteticas; nao ha MP3.
- `selftest_project.cpp:476,643-675`: `lib.sound("Assets/tom.mp3") != nullptr` e `playOnStart`; roda com `SDL_AUDIODRIVER=dummy` (`apps/editor/CMakeLists.txt:855`), que nem e o caminho do som (WASAPI). **Nenhum teste exercita dispositivo real.** Existe MP3 em `assets/samples/tom.mp3` e `third_party/PrincipiaSound/tests/data/{cbr128,vbr2,mpeg2,mpeg25}.mp3`.

## 5. Receita de correcao (cada funcao <= 80 linhas; lei 34)

A. `Editor::playSource` (hoje ~12 linhas): tres `tool::debug().report("TOOL-W111"...)` com o nome do objeto e o motivo (sem clip / sem Transform / som nao carregou / mixer recusou). Codigo `TOOL-W111` precisa ser reservado no catalogo de codigos antes (lei de codigos unicos; confirmar livre).
B. Nova funcao pura `audioHint(const AudioSource&, listenerPos, sourcePos)` em `audio_debug_overlay.hpp` (ou arquivo novo): devolve aviso se `spatial && distancia > maxDistance`. `playSource` loga uma vez por fonte.
C. `AudioSystem::update` (`audio.cpp:157`): trocar `logWarn` por `debug().report("TOOL-W112", ...)` e reavisar quando `Output` cair de `Ready` para `Missing`.
D. Inspector: rotulo "3D sound (needs a Sound Ear)" -> texto que cite a distancia maxima e a camera usada; nota em vermelho se o clip nao carrega.
E. `audio.hpp` e `audio.cpp` ja estao abaixo de 1.200 L; `editor_state.hpp` tem ~1.193 L (lei 13: **nao crescer**; por isso A-B vao em `editor_play_lifecycle.cpp`).

## 6. Testes CPU-only que provam

1. **C++ (sem dispositivo)** em `tests/test_audio.cpp`: `AudioSystem a; auto c = loadAudioClip(sample("tom.mp3")); a.play(c, {spatial=false}); a.render(out, N)` e conferir `max(|out|) > 1e-4`. Repetir com os 4 MP3 de `third_party/PrincipiaSound/tests/data`. Depois com `spatial=true`, fonte a 5 m e a 500 m do ouvinte: 1o > 0, 2o ~ 0 (prova a causa 1).
2. **C++**: `playSource` com clip inexistente devolve voz nula **e** registra `TOOL-W111` (ler `tool::debug()`).
3. **Python (`tests/py/test_audio_mp3.py`, sem build, so se `tool_tests` ja existir)**: abre `assets/samples/tom.mp3`, confere cabecalho de quadro MPEG (`0xFFEx`) apos ID3v2, tamanho > 0; falha se o arquivo de amostra sumir. Nao decodifica (decodificador e C++).
4. **Selftest** `selftest_project.cpp`: depois de `playSource`, `audio.render` offline com `openDevice(NoDevice)` e amostras nao-zero (o selftest atual usa dispositivo real/dummy e nao prova nada).

## 7. Criterios de aceite

- Play com MP3 real e `AudioSource` a <= `maxDistance`: render offline com amostras nao-zero (teste 1).
- Fonte a > `maxDistance`, clip vazio, clip invalido, sem Transform: cada um gera um aviso `TOOL-W111` com nome do objeto e motivo (teste 2).
- Sem dispositivo: `TOOL-W112` no Console, mesmo apos abrir o Console depois.
- `python tools/leis/check_laws.py` = 0; nenhuma funcao > 80 L; nenhum arquivo > 1.200 L cresce.

## 8. Nao verificado

- Se o joao esta no Windows (WASAPI) ou Linux (miniaudio); se o mixer mixa o MP3 dele (nao rodei); distancia real do objeto a camera; o conteudo do `.mp3` dele; log do Console da sessao dele. **Pedir ao joao:** o texto do Console apos o Play e a posicao do objeto e da camera.
- Compilacao/execucao: proibidas neste ciclo.

## 9. Tarefa 2: BUGCOUT (so o que mudou de estado, confirmado por leitura)

| Bug | Antes | Agora | Prova |
|---|---|---|---|
| BUG-388 (`drawCanvasAnchorMarkers`) | Aberto | **Corrigido** (chamada `out.line({..},{..}, 1.5f, col)` na ordem certa) | `apps/editor/view_overlays.hpp:325` |
| BUG-389 (`structSize` desloca offsets) | Aberto | **Corrigido** (agora e o ultimo campo) | `engine/core/include/tool/core/native_script_api.hpp:86` |
| BUG-390 (escape duplo `canvasShow/Hide`) | Aberto | **Corrigido** (`lhs` escapado uma vez; `arg` so no ramo vazio) | `apps/editor/narrative_codegen.hpp:201,214` |
| BUG-391 (historico do `SpritePaint`) | Aberto | **Corrigido** (teto de 128 MB) | `apps/editor/sprite_paint.hpp:135,147` |
| BUG-047 (exportar trava) | Parcial | **Parcial, mas com Cancelar** (botao e flag existem; barra nao conferida) | `apps/editor/export_panel.hpp:331-332` |

Os demais abertos/parciais/reconferir (BUG-012..015, 019, 035, 038, 039, 049..057, 059..070, 288, 384..387) nao foram reconferidos nesta rodada: a varredura cobriu somente os 5 acima. O `BUGCOUT.md` **nao** teve esses estados alterados por mim (decisao do Coordenador).
Novo: `BUG-392` registrado (Aberto), contagem recalculada: 392 bugs, 355 corrigidos, 19 abertos.

## 10. Denuncias fora do processo

- `audio.cpp:157-164`: aviso unico (`warned_`) nunca reaparece se o dispositivo cair depois.
- `selftest` de som roda com `SDL_AUDIODRIVER=dummy`, variavel sem efeito no caminho de som da engine; cria falsa sensacao de cobertura.

## 11. Como reverter

Esta rodada nao alterou codigo. Para desfazer o registro: remover a linha `BUG-392` de `docs/referencia/BUGCOUT.md` e rodar `python tools/docs/bugcout.py`.

## 12. Parecer do Juiz (28/12/2026): DEVOLVIDO, receita reescrita abaixo (substitui secoes 5 e 6 onde divergir)

Conferido no codigo: `components.hpp:513-519` (AudioSource, `spatial=true`, `maxDistance=30`; a citacao `:515-521` estava 2 linhas deslocada), `editor_play_lifecycle.cpp:143-154` (3 retornos mudos), `audio.cpp:157-164`, `selftest_project.cpp:476`. `TOOL-W110` so em `audio.cpp:133,145`; W111/W112 sem uso em codigo (reservar no catalogo, `docs/CHANGELOG.md`, antes).

**Lacunas achadas**
1. Teste 4 usa `openDevice(NoDevice)`: **nao existe** (`audio.hpp:73` so aceita endpoint). Sem `openDevice`, `AudioSystem::render` mixa offline (`audio.hpp:95-96`). Mas `Editor::play` abre o dispositivo (`:35`); entao o teste de mixagem vai em `tests/test_audio.cpp` (sistema isolado), nao no selftest do Play.
2. Teste 3 (Python, cabecalho MPEG) nao prova nada de decodificacao: **cortado** (Lei 5: prova ponta a ponta e a mixagem do teste 1).
3. "`playSource` loga uma vez por fonte" sem estado: nao precisa de flag. `playSource` roda uma vez por fonte por Play; basta logar ali. Nao adicionar campo em `AudioSource` (serializacao) nem em `editor_state.hpp` (1.193 L, Lei 13).
4. Aviso de distancia exige o ouvinte: `playSource` deve chamar o calculo com a posicao do ouvinte ja definida por `updateListener` (`:53-65` chama `updateListener` antes de `playSource`; manter a ordem).
5. Escrita em `docs/referencia/BUGCOUT.md` foi feita; ok, mas nao e do escopo de codigo.

**Receita final (aceita)**
- A. `playSource`: 4 motivos distintos -> `tool::debug().report("TOOL-W111", Severity::Warning, nome + ": " + motivo)`: sem clip, sem Transform, som nao carregou, mixer recusou. Funcao <= 80 L (hoje ~12).
- B. `audioHint(const AudioSource&, Vec3 ouvinte, Vec3 fonte)` pura, em arquivo novo `apps/editor/audio_hint.hpp` (nao em `audio_debug_overlay.hpp` sem checar tamanho). Devolve texto se `spatial && dist > maxDistance`; `playSource` reporta como `TOOL-W111`.
- C. `AudioSystem::update`: `logWarn` -> `debug().report("TOOL-W112", ...)`; trocar `warned_` bool por reaviso na transicao `Ready -> Missing` (guardar ultimo `Output`).
- D. Inspector: rotulo com distancia maxima e camera usada (texto i18n, ambos idiomas sincronizados).
- **Padrao `spatial`: manter `true`, so avisar.** Mudar para `false` (1) viola Lei 28 (esconde o erro de posicao em vez de dize-lo), (2) muda o som 3D de projetos que gravam a flag ausente: `scene_io_misc.hpp:54` le `ser::flag(o,"spatial",true)`, entao cena antiga sem a chave mudaria de comportamento (Lei 17), (3) 3D e o uso normal de fonte no mundo. Cenas que gravam `spatial` explicito nao seriam afetadas, mas o risco nao compensa.

**Testes (substituem a secao 6)**
1. `tests/test_audio.cpp`: `AudioSystem` sem `openDevice`; `play(tom.mp3, spatial=false)`; `render`; `max|out| > 1e-4`. Repetir com `cbr128/vbr2/mpeg2/mpeg25.mp3`. Falha antes? Ainda nao provado (nao rodado); registrar.
2. Mesmo arquivo: `spatial=true`, fonte a 5 m (>0) e a 500 m (~0, `maxDistance=30`): prova a causa 1.
3. `audioHint`: teste puro (dentro/fora de `maxDistance`, `spatial=false` nunca avisa).
4. `playSource`/W111: teste no selftest do editor com clip inexistente: `tool::debug()` contem `TOOL-W111` com o nome do objeto. W112: endpoint falso que falha ao abrir (`openDevice(std::unique_ptr<IAudioEndpoint>)`), `update()` -> `TOOL-W112`; fechar/reabrir -> reaviso.

**Aceite** igual a secao 7, mais: `selftest_project.cpp:476` continua e nenhum teste e afrouxado. **Nao verificado**: build, execucao, existencia do catalogo W em `docs/CHANGELOG.md` alem de `:249`, nome exato do tipo de relato no `debug()`. **Veredito: DEVOLVIDO** ate a defesa reapresentar os autos com a receita acima e o campo "quem pode editar o que" (faltava: liberar `apps/editor/editor_play_lifecycle.cpp`, `audio_hint.hpp` novo, `engine/audio/src/audio.cpp`, `audio.hpp` se for preciso o ultimo `Output`, `tests/test_audio.cpp`, `selftest_project.cpp`, i18n).
