# Changelog

Mudanças notáveis da Principia Sound System. Formato inspirado em Keep a Changelog.

## Não lançado

### Adicionado
- Roubo de voz por prioridade quando `maxVoices` está cheio (`MixerStats::stolenVoices`), `Mixer::release()` (para e larga a voz na hora) e `Mixer::setBusMuted()`.
- WAV com IMA ADPCM, MS ADPCM, A-law e mu-law.
- `pss::device` compila fora do Windows, com o `IAudioEndpoint` de quem usa.
- `pss::device`: saída WASAPI própria, conversão de 48 kHz para a taxa do dispositivo e recuperação de perda de dispositivo.
- `openDecoderFile` e `listTracksFile`: leitura em pedaços.
- `pss::spatial`: HRTF por ambisonics (ordem 3, MagLS, cabeça esférica) e reverb FDN. No core: `ISpatializer`, envios por voz, ganho em três bandas, orientação do ouvinte.
- `pss::acoustics`: oclusão e transmissão por raios, salas, portais, Doppler pelo caminho.
- `pss::procedural`, `pss::music`, `pss::codec` (ADPCM, arquivo "PSSA").
- `pss_tool`: `play`, `tone`, `orbit`, `door`, `impact`, `steps`, `wind`, `engine`, `music`, `adpcm`; escala de formantes em `visemes`.

### Alterado
- Os testes no CTest têm o prefixo `Pss.`.
- `play()` com todas as vozes ocupadas toma o lugar da menos importante; antes devolvia sempre handle inválido.

### Corrigido
- `Mixer::render()` com ponteiro nulo não faz nada; antes derrubava o programa.
- `for (... : bakeVoiceTrack(som).frames())` percorria um temporário destruído; `pss_tool visemes` e `notes` saíam vazios.

## 0.1.0

### Adicionado
- `pss::core`: mixer com threads de controle e de áudio ligadas por fila SPSC, sem alocação nem trava no callback; buses em árvore, limitador com um bloco de antecipação, vozes virtuais por prioridade e volume.
- Reamostrador sinc de 16 pontos com filtro contra aliasing e Hermite de 4 pontos; SSE2 e AVX2 iguais ao escalar bit a bit.
- Atenuação por distância, Doppler, absorção do ar pela ISO 9613-1, oclusão por ganho e corte.
- Streaming com thread de trabalho e contagem de falhas de leitura.
- `pss::formats`: leitores próprios de WAV, FLAC, MP3 (MPEG 1, 2 e 2.5) e Ogg Vorbis; demux de MKV/WebM com escolha de trilha; gravação de WAV. Codec sem decodificador devolve erro com o nome dele.
- `pss::synth`: ondas de banda limitada, ruído branco, rosa e marrom, ADSR e `ToneSource`.
- `pss::analysis`: nota (McLeod), energia, bandas, visemas, `NoteTracker` e `VoiceTrack` para fala gravada.
- Seis testes no CTest, inclusive arquivos estragados por mutação, e `pss_bench`.
