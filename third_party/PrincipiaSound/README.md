# Principia Sound System

Biblioteca de áudio 3D em C++20, escrita do zero, independente de engine. Você chama `render()` no callback de áudio (ou deixa o `pss::device` chamar); ela devolve estéreo em `float`.

## Recursos

- **Mixer em tempo real:** centenas de vozes, buses em árvore com mudo, limitador, vozes virtuais e roubo de voz por prioridade. O callback não aloca, não trava e não faz I/O.
- **Espaço:** distância, Doppler, absorção do ar (ISO 9613-1), oclusão por ganho e filtro.
- **HRTF e reverb:** ambisonics de ordem 3 no bus (cabeça esférica calculada; o conjunto é trocável) e reverb FDN com envio por voz.
- **Acústica:** oclusão por vários raios com transmissão em três bandas, salas e portais.
- **Conteúdo:** impactos, passos, vento e motor gerados na hora; música em camadas na amostra exata; ADPCM próprio (3,8 vezes menor que PCM).
- **Saída de som:** WASAPI próprio (Windows), que sobrevive à troca ou perda do dispositivo. Nos outros sistemas, você fornece um `IAudioEndpoint`.
- **Formatos, com leitores próprios:** WAV (PCM, float, IMA e MS ADPCM, A-law e mu-law), FLAC, MP3, Ogg Vorbis e o áudio de MKV/WebM, inclusive escolha de trilha. Leitura do arquivo em pedaços e streaming por thread de trabalho.
- **Síntese:** seno, quadrada, serra e triangular sem aliasing audível, ruído branco, rosa e marrom, envelope ADSR.
- **Análise:** nota com erro abaixo de 0,1 cent em sinal limpo, energia, bandas e visemas para animar personagens. Ligada só nas vozes que você escolher.
- **SIMD:** SSE2 e AVX2 escolhidos em tempo de execução, com resultado idêntico ao escalar, bit a bit.
- **Zero dependências**, inclusive nos testes.

## Uso

```cpp
#include "pss/core/mixer.hpp"
#include "pss/formats/decoder.hpp"

pss::Mixer mixer;                                   // 48 kHz, 256 vozes, 64 reais

// Thread de audio (callback do dispositivo):
mixer.render(out, frames);                          // estereo intercalado

// Thread do jogo:
std::shared_ptr<const pss::Sound> passo;
std::string motivo;
if (pss::loadSoundFile("passo.flac", passo, {}, &motivo) != pss::Status::Ok) log(motivo);

pss::PlayParams p;
p.spatial = true;
p.space.position = {3, 0, -2};
const pss::VoiceHandle v = mixer.play(passo, p);
mixer.setListener({.position = camera, .right = cameraDireita});
mixer.setPosition(v, novaPosicao, velocidade);      // o Doppler sai da velocidade
mixer.update();                                     // uma vez por quadro
```

Música em streaming:

```cpp
pss::StreamWorker worker;
std::unique_ptr<pss::IDecoder> dec;
pss::openDecoderFile("tema.ogg", dec);             // le em pedacos
std::shared_ptr<pss::StreamSource> musica;
pss::StreamSource::create(std::move(dec), /*loop*/ true, musica);
worker.add(musica);
mixer.play(musica);
```

Boca do personagem a partir de fala gravada:

```cpp
const pss::VoiceTrack trilha = pss::bakeVoiceTrack(*fala);   // na importacao
const pss::VoiceFrame f = trilha.at(segundos);               // por quadro: f.viseme, f.mouthOpen, f.midi
```

## Compilar

```powershell
cmake -S . -B build
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
```

| Opção | Padrão | O que faz |
|---|---|---|
| `PSS_BUILD_FORMATS` | ON | `pss::formats` |
| `PSS_BUILD_SYNTH` | ON | `pss::synth` |
| `PSS_BUILD_ANALYSIS` | ON | `pss::analysis` |
| `PSS_BUILD_DEVICE` | ON | `pss::device` (backend próprio só no Windows) |
| `PSS_BUILD_SPATIAL`, `PSS_BUILD_ACOUSTICS` | ON | `pss::spatial`, `pss::acoustics` |
| `PSS_BUILD_PROCEDURAL`, `PSS_BUILD_MUSIC`, `PSS_BUILD_CODEC` | ON | `pss::procedural`, `pss::music`, `pss::codec` |
| `PSS_BUILD_TESTS`, `PSS_BUILD_TOOLS` | ON só como projeto principal | Testes, medição e `pss_tool` |
| `PSS_SANITIZE` | OFF | AddressSanitizer |

Em outro projeto: `add_subdirectory(PrincipiaSound)` e `target_link_libraries(app PRIVATE pss::core pss::formats)`.

`pss_tool` inspeciona arquivos: `pss_tool info|decode|notes|visemes <arquivo>`.

## Ouvir

Use fones e comece baixo. Todos aceitam `--volume 0..1` (padrão 0,2) e `--seconds s`.

```powershell
$t = ".\build\Release\pss_tool.exe"
& $t tone 440
& $t play musica.ogg --rt60 1.5      # --rt60 liga o reverb
& $t orbit                           # fonte girando; compare com --no-hrtf
& $t door                            # fonte na sala ao lado, porta abrindo e fechando
& $t impact                          # 5 materiais, 3 forcas
& $t steps                           # grama, cascalho, madeira, metal, concreto
& $t wind
& $t engine
& $t music                           # camadas entrando na virada, e ducking
& $t adpcm efeito.wav                # original e ADPCM alternados
```

## Estrutura

```
PrincipiaSound/
├── docs/PLANO.md          # arquitetura, contratos, orçamento, marcos, licenças
├── docs/INTEGRACAO_TOOLENGINE.md  # como a ToolEngine usa a biblioteca
├── include/pss/
│   ├── core/              # mixer, som, streaming, contas espaciais, fila SPSC, SIMD, FFT, notas
│   ├── device/ spatial/ acoustics/ procedural/ music/ codec/
│   ├── formats/           # decoder.hpp: abrir, listar trilhas, carregar, gravar WAV
│   ├── synth/             # oscilador, ruído, ADSR, ToneSource
│   └── analysis/          # nota, VoiceAnalyzer, NoteTracker, VoiceTrack
├── src/                   # um diretório por módulo
├── tests/                 # CTest sem framework; data/ tem arquivos gerados por generate.py
└── tools/                 # pss_tool.cpp e as demonstracoes com som
```

## Números

Xeon E5-2666 v3, AVX2, um núcleo, blocos de 128 quadros a 48 kHz (2667 µs), com o computador dividido com outro trabalho (a faixa é a variação entre rodadas):

| Carga | Tempo por bloco |
|---|---|
| 64 vozes mono 44,1 kHz, 3D, sinc e filtro do ar | 86 a 129 µs |
| 256 vozes iguais | 301 a 323 µs |
| Convolução HRTF | 39 a 72 µs |
| 3 reverbs | 11 a 22 µs |
| 32 impactos | 92 µs |
| Análise de voz | 135 a 152 µs a cada 10 ms, por personagem |

Rode `pss_bench tests/data` para medir na sua máquina.

## Limites

- Saída estéreo. A HRTF usa uma cabeça esférica sem orelha: esquerda/direita funciona, frente/trás e altura quase não.
- `busPeak` não inclui as vozes que passam pela HRTF.
- Opus, AAC, AC-3 e DTS são reconhecidos, mas ainda não decodificam: o erro diz qual codec faltou.
- Abrir um MKV percorre a trilha inteira uma vez.
- Visemas TH, DD, kk, nn e RR ficam em zero; na voz sintética testada, e/i e o/u se confundem.
- `pss::device` só tem backend próprio no Windows. ARM usa o caminho escalar.
- Só foi compilada com MSVC (Visual Studio 18) em Windows x64.
- Com `PSS_SANITIZE=ON` no MSVC, a pasta do `cl.exe` x64 precisa estar no `PATH` para rodar os testes (lá fica a DLL do AddressSanitizer).

## Créditos

As tabelas de Huffman do MP3 são os números da norma ISO 11172-3, convertidos das tabelas do dr_mp3/minimp3 (domínio público, CC0). Todo o resto do código foi escrito para esta biblioteca.

## Licença

MIT. Veja [LICENSE](LICENSE).
