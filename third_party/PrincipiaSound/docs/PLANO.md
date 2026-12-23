# Principia Sound System (PSS): plano

Biblioteca de áudio em C++20, escrita do zero, sem depender de engine nem de dispositivo de som. Quem usa entrega um callback; a PSS devolve estéreo em `float`. Nasce em `third_party/PrincipiaSound` e pode virar repositório próprio sem mudança.

Situação em 22/12/2026: v0.1, v0.3 e v0.4 têm código e teste; da v0.2 existem a saída de som (`pss::device`) e a leitura em pedaços. Faltam o decodificador Opus, o NEON e a ligação com a engine. Nada foi avaliado de ouvido.

## 1. Decisões

| Tema | Decisão | Por quê |
|---|---|---|
| Threads | Uma thread controla, outra faz áudio, com fila SPSC entre elas; uma terceira decodifica streams | O áudio nunca espera o jogo. Sem trava, sem alocação, sem I/O no callback |
| Bloco interno | 128 quadros (2,67 ms a 48 kHz), qualquer tamanho de callback | Tamanho fixo simplifica SIMD e filtros |
| Muitos sons | Vozes virtuais: só as mais audíveis são processadas, o resto anda no tempo | É o que [FMOD](https://www.fmod.com/docs/2.03/api/managing-resources-in-the-core-api.html) e Wwise fazem |
| Doppler | Muda a velocidade de leitura da voz, em vez de uma linha de atraso variável | Usa o reamostrador que já existe e não gasta memória por voz. Perde o atraso de propagação (trovão depois do raio), que o jogo cria com `delayFrames` |
| Ar | Atenuação da ISO 9613-1 resumida a um passa-baixa por voz | Um filtro barato segue a curva física perto do corte |
| Obstáculos | Raios contra uma interface de cena própria (`IAcousticScene`), não a `wallMask` | Ver seção 4 |
| Notas | McLeod Pitch Method, por FFT | Preciso e sem treino; erra 0,02 cent no pior caso limpo |
| Lip sync | Visemas por formantes, no formato de 15 visemas do OVR LipSync | Rigs prontos já usam essa lista |
| Codec próprio | ADPCM primeiro; MDCT com quantização vetorial só se um protótipo ganhar; neural por último | Ver seção 8 |

## 2. Módulos

Cada módulo é um alvo CMake com opção própria. Só o `core` é obrigatório, e nenhum depende da engine.

| Módulo | Alvo | Situação | O que entrega |
|---|---|---|---|
| core | `pss::core` | v0.1 | Mixer, buses, limitador, vozes virtuais, distância, Doppler, ar, streaming, SIMD, FFT |
| formats | `pss::formats` | v0.1 | WAV, FLAC, MP3, Ogg Vorbis; áudio de MKV/WebM |
| synth | `pss::synth` | v0.1 | Seno, quadrada, serra, triangular, ruído, ADSR |
| analysis | `pss::analysis` | v0.1 | Nota, energia, bandas, visemas, trilha pronta para fala gravada |
| device | `pss::device` | v0.2 (só Windows) | Saída WASAPI própria, conversão de taxa, troca e perda de dispositivo |
| spatial | `pss::spatial` | v0.3 | HRTF por ambisonics no bus, reverb FDN com envio por voz |
| acoustics | `pss::acoustics` | v0.3 | Oclusão e transmissão por raios, salas e portais, RT60 estimado (Sabine) |
| procedural | `pss::procedural` | v0.4 | Impacto por síntese modal, vento, motor, passos |
| music | `pss::music` | v0.4 | Camadas, transição no compasso, ducking |
| codec | `pss::codec` | v0.4 | ADPCM; MDCT com VQ não foi feito |

Regra de dependência: todos usam `core`; `acoustics` só conhece `IAcousticScene`; nada usa `analysis`.

## 3. Contratos

### Áudio

- Toda função de `pss::Mixer`, menos `render()`, é da thread de controle. `render()` é da thread de áudio.
- Um pedido vale no bloco seguinte. Fila cheia devolve `false`; nada bloqueia. Um quarto da fila é reservado para `stop()`: uma rajada de posições não prende um loop tocando.
- Som, fonte e tap ficam vivos enquanto a voz existir. A memória dos três sai em `update()`, uma vez por quadro, na thread de controle.
- A voz real é escolhida por prioridade e depois por volume, com 25% de histerese. Diálogo e música usam prioridade alta para nunca virarem virtuais.
- `ISource::read()` roda na thread de áudio: não pode alocar, travar nem ler disco. `StreamSource` cumpre isso copiando de um anel que a `StreamWorker` enche.
- Na engine o mixer fica fixo em 48 kHz, e o backend converte para a taxa do dispositivo. Trocar de fone não mexe em voz nenhuma. A biblioteca aceita de 8 a 192 kHz, mas o orçamento só vale a 48.
- Se o dispositivo para, alguém continua chamando `render()` e descarta a saída; sem isso a fila enche.
- A saída atrasa 128 quadros por causa do limitador (`latencyFrames()`); a animação soma a isso o atraso do dispositivo.
- Voz virtual de stream continua consumindo o anel e volta no ponto certo, mas segue custando decodificação. Som ambiente repetido deve ser `Sound` em memória, não stream.

### Personagem e animação

A análise é **opt-in por personagem que fala**. Som comum não cria analisador e não paga nada.

```cpp
PlayParams p;
p.tap = std::make_shared<AnalysisTap>();   // so na voz deste personagem
mixer.play(fala, p);

analyzer.pump(*p.tap);                     // job de animacao, nunca a thread de audio
const VoiceFrame& f = analyzer.latest();
```

| Campo de `VoiceFrame` | Uso |
|---|---|
| `time` | Segundos desde o início da voz, no centro da janela |
| `rms`, `level` | Energia absoluta e relativa (0 a 1): intensidade do gesto |
| `hz`, `midi`, `clarity` | Nota, nota com fração e confiança |
| `mouthOpen` | Abertura da boca, 0 a 1 |
| `viseme[15]` | Pesos que somam 1, prontos para blend shapes |
| `band[6]` | Fração da energia por faixa |

- **Fala gravada:** `bakeVoiceTrack()` na importação e `VoiceTrack::at(tempo)` no jogo. Custo em jogo perto de zero e sem atraso. É o caminho recomendado.
- **Voz ao vivo:** `AnalysisTap` e `VoiceAnalyzer`. A janela de 2048 amostras atrasa a boca cerca de 21 ms.
- **Gatilho de gameplay:** `NoteTracker` avisa quando uma nota durou o bastante. Som criado pelo `synth` já sabe a própria frequência e não precisa de análise.
- **Limite honesto:** a v0.1 gera silêncio, PP, FF, CH, SS, aa, E, ih, oh e ou. TH, DD, kk, nn e RR ficam em zero, porque exigem reconhecer transições. Os testes usam vogais e fricativas sintéticas; falta calibrar com vozes reais.

## 4. O que dá para reaproveitar do Light Prism

Li o código, não só a documentação.

| Peça | Existe? | Serve para som? |
|---|---|---|
| `Rt::ProbeGrid` | Sim, na CPU, em thread própria na engine | Só como inspiração |
| `wallMask` (6 bits) | Sim, mas é **privada** e só sai em `PackGpu` | Não. Só é preenchida com `surfaceBias > 0`, com probes a 1 ou 2 m, sem material e sem dizer onde está a abertura |
| Mapas octaédricos de distância | Sim, privados | Ideia boa para estimar o tamanho da sala; os dados não |
| DDGI novo (`DdgiVolume`) | Sim, só na GPU | Não: ler de volta custa latência |
| `Bvh`, `FlatBvh` e `TwoLevel` | Sim, na CPU | **Sim**, por um adaptador de `IAcousticScene` |
| `BVH4` do Newtoon | Sim, na CPU | Sim, e já contém os colisores do jogo |

Conclusão: o som usa **raios contra a BVH**, atrás de uma interface pequena. O `ProbeGrid` pode mudar sem quebrar o áudio.

```cpp
struct IAcousticScene {                    // implementada pela engine
    // Todos os pontos em que o segmento entra e sai de solidos: a espessura decide a transmissao.
    virtual std::uint32_t raycast(Vec3 from, Vec3 to, std::span<AcousticHit> hits) const = 0;
};
```

`AcousticHit` traz distância, normal e material. Superfície sem verso conta como parede fina, com espessura do material. Quem implementa garante uma BVH que não muda durante a consulta (cópia do quadro ou trava de leitura). Os raios são divididos entre quadros.

Som que contorna parede não sai de um raio reto. A v0.3 usa salas e portais; em cena aberta, A* numa grade acústica própria e grossa. A simulação de ondas pré-calculada, como no [Project Acoustics](https://learn.microsoft.com/en-gb/gaming/acoustics/what-is-acoustics), fica fora: o cálculo offline é pesado demais para este projeto. O [Steam Audio](https://valvesoftware.github.io/steam-audio/doc/unity/guide.html) mostra que raios com transmissão em três bandas já convencem.

**Documento anterior:** procurei em `docs/`, inclusive nos finalizados, por um texto sobre "sound prism" ou "principia" e não achei. O que existe é uma linha em `docs/planos/05_PLANO_FERRAMENTAS_EDITOR_E_FUTURO.md` (item 15.2.7) pedindo HRTF, oclusão, Doppler, eventos, reverb e filtros por zona. Este plano cobre todos.

## 5. Orçamento

Alvo: 64 vozes reais em até 25% de um núcleo Haswell, isto é, 0,67 ms de cada bloco de 2,67 ms.

Medido em 22/12/2026, Xeon E5-2666 v3, AVX2, com o computador dividido com outro trabalho: os valores variam até o dobro entre rodadas, e a faixa abaixo é a vista.

| Item | Alvo por bloco | Medido |
|---|---|---|
| 64 vozes mono 44,1 kHz, 3D, sinc e ar | 0,20 ms | 0,086 a 0,129 ms |
| 256 vozes iguais | 0,60 ms | 0,30 a 0,32 ms |
| HRTF por ambisonics no bus (ordem 3) | 0,15 ms | 0,039 a 0,072 ms só a convolução |
| Reverb, até 3 | 0,25 ms | 0,011 a 0,022 ms |
| 64 vozes com HRTF e 3 reverbs | 0,67 ms | 0,17 a 0,29 ms |
| 32 impactos ao mesmo tempo | 0,2 ms | 0,092 ms |
| Decodificar ADPCM, uma voz mono | menos que reamostrar (0,8 a 1,4 µs com sinc) | 0,70 µs |
| Análise, por personagem | 2% de um núcleo, fora do áudio | 0,135 a 0,152 ms a cada 10 ms |
| Raios acústicos | 0,2 ms por quadro, em job | não medido (depende da cena da engine) |

| Memória | Medido ou calculado |
|---|---|
| Mixer com 256 vozes | 724 KB |
| Tabelas do sintetizador (uma vez) | cerca de 0,5 MB |
| Analisador mais tap, por personagem | 142 KB + 64 KB |
| Stream de música | 0,5 s de anel: 192 KB em estéreo, mais a janela de leitura do arquivo |

## 6. Marcos

### v0.1: base (feita)

Critério: compila sem avisos em `/W4`, tudo coberto por teste.

| Critério | Exigido | Medido |
|---|---|---|
| Heap na thread de áudio | 0 | 0, com 3 s de estresse em duas threads |
| SIMD igual ao escalar | bit a bit | bit a bit |
| Nota, sinal limpo (65 a 4186 Hz) | 10 cents | pior caso 0,02 cent |
| Nota, ruído a 20 dB | 10 cents | pior caso 2,1 cents |
| Aliasing das ondas | −60 dB | −83 dB no pior caso |
| FLAC contra o original | exato | exato |
| MP3 e Vorbis contra o ffmpeg | 90 dB | 118 a 133 dB |
| Arquivos estragados | nenhuma leitura inválida | nenhuma, com AddressSanitizer |

### v0.2: dentro da engine (parcial)

Vem antes do som espacial de propósito: troca de dispositivo, pausa e perda de foco só aparecem no jogo real.

| Item | Situação |
|---|---|
| Saída própria (`pss::device`, WASAPI compartilhado) | Feita. Tocou segundos sem falha; perda de dispositivo testada com um dispositivo falso, não desconectando um fone |
| Leitura de arquivo em pedaços | Feita |
| Decodificador Opus | **Não feito.** `UnsupportedCodec`, como antes |
| NEON | Não feito |
| Adaptador em `engine/audio` (seção 9) | Não feito. Aceite: os testes de áudio da engine passam no novo, e uma hora de jogo não tem falha de leitura |
| Visemas com falas reais em português | Não feito. Só voz sintética do Windows: a, e, i, o, u saem como aa, ih, ih, ou, ou |

### v0.3: espaço (feita, com uma ressalva)

| Critério | Exigido | Medido |
|---|---|---|
| HRTF, ambisonics ordem 3 com MagLS, convolução no bus | até 0,15 ms por bloco, com um conjunto real | 0,072 ms no pior caso, mas com um conjunto **calculado** (cabeça esférica) |
| Reverb FDN, envio por voz | RT60 a menos de 10% | 0,30, 1,00, 2,50 e 6,00 s pedidos; 0,29, 1,00, 2,50 e 6,00 medidos |
| Oclusão com vários raios e três bandas | porta muda o ganho em rampa, sem degrau | passa |
| Salas e portais | direção aponta para o portal; trocar de portal não muda o tom | passa (velocidade radial 0,000 m/s na troca) |

A ressalva: não há conjunto de HRTF medido na máquina. `makeSphericalHeadSet` (modelo de Brown e Duda) dá atraso e sombra entre os ouvidos, mas **não tem orelha**: frente/trás e cima/baixo quase não se distinguem. `HrirSet` é trocável. As "zonas" de reverb são os envios (até 3): quem escolhe o nível por voz é o jogo.

### v0.4: conteúdo (feita)

| Critério | Exigido | Medido |
|---|---|---|
| Procedural: impacto, passos, vento, motor | 32 impactos em 0,2 ms por bloco | 0,092 ms |
| Música em camadas, relógio na thread de áudio | erro de 0 amostras a 115 BPM | 0 em 301 compassos |
| ADPCM próprio (4,25 bits por amostra) | decodificar custa menos que reamostrar | 0,70 µs contra 0,8 a 1,4 µs |

### Depois da v0.4: só com medição

- MDCT com VQ entra se um protótipo empatar com Opus em teste cego e custar metade da CPU. Sem isso, Opus e ADPCM bastam.

## 7. Formatos, licenças e patentes

Isto é leitura técnica, não parecer jurídico.

| Formato | Situação | Licença |
|---|---|---|
| WAV/PCM, FLAC, Ogg Vorbis | Leem na v0.1 | Livres |
| MP3 | Lê na v0.1 | O [programa de licenças terminou em 23/04/2017](https://www.iis.fraunhofer.de/en/ff/amm/consumer-electronics/mp3.html) |
| MKV/WebM | Demux na v0.1 | Livre |
| Opus | **1º da fila** | Livre de royalties, segundo a especificação; não reverifiquei |
| AAC-LC e MP4 | **2º da fila**, só se algum vídeo do jogo exigir | Em 2026 a [Via LA ainda licencia AAC](https://via-la.com); Opus em WebM evita o problema |
| ALAC | 3º, se houver demanda | Código de referência aberto |
| AC-3, E-AC-3, DTS, TrueHD | Só com pedido concreto | Proprietários em parte |

Codec sem decodificador devolve `UnsupportedCodec` e uma frase com o nome dele, por exemplo `Opus (A_OPUS) na trilha 1`.

**Fora da v0.1:** WAV comprimido (ADPCM, mu-law), Vorbis com floor 0 (só arquivos do ano 2000), MP3 free-format. Desde a v0.2, `openDecoderFile` lê o arquivo em pedaços (um MKV de 64 MB usa 250 KiB de pico); o MKV é percorrido uma vez na abertura, para validar. `openDecoder` sobre bytes continua recebendo o arquivo inteiro.

## 8. Codec próprio: o que é realista

- **Neural hoje não serve para efeitos.** [EnCodec](https://arxiv.org/abs/2210.13438) e [SoundStream](https://arxiv.org/abs/2107.03312) rodam em tempo real gastando perto de um núcleo por stream. Um jogo tem dezenas de vozes.
- **O que vale copiar** deles, e da NTC, é a quantização vetorial residual treinada por projeto. Sobre MDCT, decodificar vira busca em tabela mais uma IMDCT, que já existe aqui.
- **Neural fica para fala**, decodificada antes de tocar, se houver NPU ou GPU livre.

## 9. Ligação com a engine (v0.2)

Nada foi alterado fora desta pasta. Quando for a hora:

1. No `CMakeLists.txt` raiz, ao lado do Light Prism: `add_subdirectory(third_party/PrincipiaSound)`. Testes e ferramenta ficam desligados sozinhos.
2. Em `engine/audio`, um adaptador fino liga `pss::core` e `pss::formats`. O callback do `miniaudio_device.cpp` passa a chamar `pss::Mixer::render(out, frames)`.
3. `tool::BusId` vira filhos do master: Music 1, Sfx 2, Voice 3 (é o padrão de `busParents`).
4. `mixer.update()` uma vez por quadro. O componente de áudio guarda `VoiceHandle`, posição e velocidade.
5. O componente de personagem ganha a opção "analisar voz". Só ela cria tap ou `VoiceTrack`.
6. O mixer atual, protegido por mutex, sai quando os testes de áudio da engine passarem no novo.

## 10. Riscos

| Risco | Resposta |
|---|---|
| Decodificador próprio com falha rara | Mutação com AddressSanitizer no CTest; comparação com o ffmpeg. Falta uma coleção grande de arquivos reais |
| Lip sync abaixo do esperado sem aprendizado de máquina | Prometer boca coerente, não fonemas. Se faltar, trocar só o gerador de visemas: o contrato fica |
| HRTF genérica não serve para todos | Permitir trocar o conjunto e manter estéreo simples como opção |
| Escopo do codec próprio | Só depois da v0.4 e com ganho medido em protótipo |
| Uma thread de controle só | Está no contrato. Jobs juntam pedidos e o quadro principal envia |
| Igualdade bit a bit em NEON | Os laços somam e multiplicam em passos separados, sem FMA; o CMake desliga a contração em GCC e Clang |
| ARM sem SIMD | Roda em escalar; NEON não foi feito (não há máquina ARM para testar) |

## 11. Referências

- McLeod e Wyvill, "A Smarter Way to Find Pitch", ICMC 2005.
- [Visemas do OVR LipSync](https://developers.meta.com/horizon/documentation/unity/audio-ovrlipsync-viseme-reference/) (produto encerrado; a lista continua em uso).
- [Rhubarb Lip Sync](https://github.com/DanielSWolf/rhubarb-lip-sync): seis formas básicas e três extras, offline, por reconhecimento de fala.
- ISO 9613-1 e 9613-2; especificações públicas de FLAC (RFC 9639), Vorbis I, Ogg (RFC 3533) e Matroska (RFC 9559).
