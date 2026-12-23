# Principia Sound System na ToolEngine

A ToolEngine tem um sistema de som só: `tool::AudioSystem` (`engine/audio/include/tool/audio/audio.hpp`), que é o único dono do `pss::Mixer`, do `StreamWorker` e do `OutputDevice`. O dispositivo é destruído primeiro, porque a thread dele chama o mixer.

## Quem usa e para onde foi cada recurso

| Antes | Agora | Usado por |
|---|---|---|
| `tool::Mixer` com mutex no callback | `pss::Mixer`, por `tool::AudioSystem` | `Editor::audio` (`editor_state.hpp`) |
| `PlayParams`, `Listener`, `BusId` | `tool::PlayParams`, `tool::AudioListener`, `tool::BusId`, `kBusMaster/Sfx/Music/Voice` (apelidos dos tipos da PSS) | `playSource`, `updateListener` |
| `SoundPtr`, `loadWav`, `decodeAudioFile` | `AudioClipPtr`, `loadAudioClip` | `AssetLib::sound` (`project.hpp`) |
| `MiniaudioDevice`, `NullAudioDevice` | `AudioSystem::openDevice()` (WASAPI da PSS) | `startPlay`, `previewSound` |
| `ensureAudio`, `pollAudio`, `audioOk/Tried/Settled` | `openDevice()`, `output()` | Settings, linha "Audio output" |
| Posição só no início do som | `updateAudio()`, uma vez por quadro em `Editor::tick()` | Laço do `main.cpp` |
| `.wav` e `.mp3` | `isAudioExtension()`: também `.flac .ogg .mka .mkv .webm` | `kindOf`, import, painel Assets, ajuda |
| ~22 blocos `TOOL_WITH_MINIAUDIO` no CMake do editor | `tool_audio` traz tudo por `tool_editor_engine` | `engine/CMakeLists.txt` |

O componente `AudioSource` e o formato salvo da cena não mudaram.

## Decisões

- **Uma thread de controle.** Todos os chamadores estão na thread principal: `Editor::tick()` e os botões e comandos rodam no laço do `main`. A única coisa que chega de outra thread é a fila de importação (diálogo do SDL), que tem trava própria e é lida no laço.
- **Vozes cheias.** Sai a de menor prioridade; no empate, a mais antiga. Se todas forem mais importantes, `play()` devolve handle nulo. A roubada some em 10 ms, numa folga de vozes (`maxVoices` e mais até 256).
- **Parar vale na hora.** `Mixer::release()` mata o handle já e desliga o som no fade, com ou sem dispositivo. O fim natural de um som aparece em `update()`.
- **Valores fora da faixa** são corrigidos em um lugar só (`sane()` em `audio.cpp`): a biblioteca recusa, a engine corrige e toca. O pitch mínimo passou de 0,01 para 1/16, e o volume máximo de uma fonte é 4.
- **Arquivos.** Limite de 256 MB. Até 60 s de som fica decodificado. Acima disso, os bytes do arquivo ficam na memória e cada voz decodifica aos poucos; o arquivo não fica aberto, para o editor poder apagá-lo. Não há mais limite de 10 minutos.
- **Caminhos** vão para a biblioteca em UTF-8 (`u8string()`). O projeto guarda caminhos em ANSI, então o import recusa, com mensagem, nome que não cabe nessa página de código.
- **Sem dispositivo** o tempo dos sons continua andando, sai um aviso só, e o som volta sozinho quando um dispositivo aparece.
- **Pré-visualização.** O volume do ouvido vale só no Play; ao parar, o Master volta a 1.

## Diferenças que se ouvem

- Os últimos 20% até `maxDistance` descem suaves até zero; antes o som cortava seco.
- O ar não abafa agudos por padrão (`absorption = 0`), como antes. 
- Há um limitador no master, e a saída atrasa 128 quadros (2,7 ms) por causa dele.
- Pan estéreo continua o padrão. A HRTF é opcional: passe um `pss::MixerConfig` com `spatializer` ao construir o `AudioSystem`. Ela é uma cabeça esférica sem orelha.

## Módulos e build

`tool_audio` usa e exige três módulos: `pss::core`, `pss::formats` e `pss::device`. Se `PSS_BUILD_FORMATS` ou `PSS_BUILD_DEVICE` estiver desligada, o CMake para e diz qual opção ligar. Os outros módulos (`spatial`, `acoustics`, `procedural`, `music`, `analysis`, `synth`, `codec`) não são usados pela engine, então não entram na ligação e podem ficar desligados.

Fora de `engine/audio` e dos testes, nenhum código cita `pss::`: o editor usa só nomes de `tool::`.

`TOOL_BUILD_PSS_TESTS` (padrão: o valor de `TOOL_BUILD_TESTS`) põe os 11 testes da biblioteca no CTest da engine, com o prefixo `Pss.`. Nenhum deles abre um dispositivo de som.

## Fora do Windows

`engine/audio/src/miniaudio_endpoint.cpp` é um `pss::IAudioEndpoint` sobre o miniaudio, compilado só fora do Windows. A biblioteca continua sem dependências. **Não foi testado em Linux nem em macOS**; a lógica dele foi exercitada no Windows, num executável à parte.

## Próximos passos

Prontos na PSS e ainda não usados pela engine: oclusão e portais, reverb, passos e impactos, música em camadas, visemas. Quem fizer o primeiro componente liga o módulo dele em `tool_audio` e acrescenta ao `AudioSystem` só as chamadas de que precisar; o mixer não é exposto. Opus, AAC, AC-3 e DTS continuam sem decodificador, e o erro diz qual codec faltou.
