# 65 - Frame pacing: pesquisa e o que falta na engine

2026-12-06. Frame pacing e entregar quadros em intervalos iguais. Uma media de 120 FPS com um quadro de 40 ms no meio ainda parece travada.

## 1. O que foi corrigido com base na pesquisa

**O jogo rodava em camera lenta com limite de FPS.** O `dt` media so o trabalho do quadro, e a espera do limitador ficava de fora. Valia para Play, scripts, fisica, particulas e tambem para o jogo exportado (mesmo laco).

| Limite (Settings > Quality > Frame rate limit) | Velocidade do jogo antes | Depois | FPS antes | FPS depois |
|---|---|---|---|---|
| Sem limite | 99,7% | 100% | 141,1 | 141,1 |
| 120 | **29,9%** | 100% | 119,7 | 119,98 |
| 60 | **17,9%** | 100% | 59,6 | 60,00 |
| 30 | **10,4%** | 100% | 29,1 | 30,00 |

Medido em D3D12, Play, ~6,3 s por linha: `playSec` (soma dos `dt`) contra `realSec`, os dois em `profiler.stats`.

- `frame_pacing::FrameClock`: `dt` = tempo entre os inicios de dois quadros, no maximo 0,25 s. O tempo em que o editor dorme ocioso nao conta.
- `frame_pacing::Limiter`: prazos numa grade fixa. O atraso de um quadro e descontado do seguinte; depois de um quadro lento a grade recomeca, sem correr para compensar.
- `ed.time` (animacao de shaders) vem do inicio do quadro, em nanossegundos. Antes eram milissegundos inteiros.
- Teste: `Editor.FramePacing`.

**Atencao:** quem ajustou velocidades, forcas ou tempos de script com o limite ligado vai ver o jogo mais rapido agora. A velocidade certa e a de agora.

## 2. Tecnicas e estado da engine

| Tecnica | Para que serve | Na engine | Fila |
|---|---|---|---|
| `dt` de inicio a inicio do quadro | o jogo anda junto com o relogio | feito | Q-160 |
| Limitador com prazos fixos | o ritmo nao acumula atraso | feito | Q-160 |
| Passo fixo de fisica com interpolacao | movimento igual em qualquer FPS | ja existia (no maximo 3 passos por quadro). Abaixo de 30 FPS a fisica anda mais devagar que os scripts | Q-165 |
| Teto do tempo do quadro | uma travada nao vira um salto | feito, 0,25 s | Q-160 |
| Esperar a fila de apresentacao no **inicio** do quadro, antes da entrada | menos atraso entre o controle e a tela | falta. O Diligent espera dentro do `Present`; nao conferimos se esse modo esta ativo | Q-161 |
| Latencia maxima explicita (1 = menor atraso, 2 = mais folga) | equilibrio entre atraso e estabilidade | 2 quadros em voo, por fence nosso | Q-161 |
| `dt` pela hora real de exibicao | tira a oscilacao que sobra com VSync | falta | Q-163 |
| Compilar pipelines antes do primeiro uso | sem travada na primeira vez que algo aparece | parcial: a vista Game desenha 3 quadros escondidos depois de carregar a cena | Q-164 |
| Nada de disco, dispositivo ou driver na thread principal | sem quedas isoladas | audio, monitor do sistema e `spikes.log` sairam dela | Q-154, Q-156 |

Ordem sugerida: Q-162 (a maior queda que resta), Q-164, Q-161, Q-163.

## 3. Fontes

Lidas:

- [Unity: correcao do Time.deltaTime](https://unity.com/blog/engine-platform/fixing-time-deltatime-in-unity-2020-2-for-smoother-gameplay): marcar o tempo logo depois da espera do quadro anterior; o ideal e a hora real de exibicao.
- [NVIDIA: swap chains](https://developer.nvidia.com/blog/advanced-api-performance-swap-chains): 1 ou 2 buffers a mais que os quadros na fila, com latencia maxima explicita.
- [Microsoft: latencia com DXGI 1.3](https://learn.microsoft.com/en-us/previous-versions/windows/apps/dn448914(v=win.10)) (artigo antigo): esperar no inicio do quadro, antes da entrada.
- [Gaffer On Games: Fix Your Timestep](https://gafferongames.com/post/fix_your_timestep/): acumulador, interpolacao e teto de 0,25 s.
- [Microsoft: CreateWaitableTimerExW](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw): temporizador de alta resolucao, Windows 10 1803 ou mais novo.

Lidas so em parte (resumo ou trecho da busca); conferir antes de implementar:

- [VK_EXT_present_timing](https://docs.vulkan.org/features/latest/features/proposals/VK_EXT_present_timing.html): agenda a apresentacao e informa a hora de exibicao no Vulkan.
- [Intel: flip model em D3D12](https://intel.com/content/www/us/en/developer/articles/code-sample/sample-application-for-direct3d-12-flip-model-swap-chains.html): latencia 2 como equilibrio.
- [Epic: PSO precaching](https://dev.epicgames.com/documentation/unreal-engine/pso-precaching-for-unreal-engine): compilar pipelines antes do uso.
