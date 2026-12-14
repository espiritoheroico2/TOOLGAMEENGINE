# 68 - GI por sondas e GTAO (Q-174, Q-177, Q-167)

Estado em 2026-12-07: **Concluido.** Codigo pronto, selftest (`979/0`) e `tool_tests` (`293/0`) passando, custo das sondas e FPS medidos na RX 6500 XT 8 GB, debug visual **Debug: show GI probes** integrado e `docs/livro/Engine_Book.docx` (cap. 24) gerado com sucesso.

Plano e primeira versao do codigo: Gemini Hydrogen. Revisao, correcoes, integracao, testes e medicao: Opus.

## 1. O que existe

**GI por sondas (sem ray tracing).** Uma thread de CPU de baixa prioridade calcula uma grade de 16 x 8 x 16 sondas, a 2 m uma da outra, que acompanha a camera. Cada sonda lanca 64 raios por atualizacao, ate 48 atualizacoes, e para quando a luz assenta. A placa de video so le as 8 sondas em volta de cada pixel, em meia resolucao, e amplia.

**GTAO.** Oclusao de ambiente em meia resolucao. O SSAO em resolucao cheia voltou como opcao (doc 70): Settings > Shadows > Ambient occlusion method, ou `aoMethod` no Console. O padrao e o GTAO.

As duas funcionam em D3D12 e Vulkan. No OpenGL e no renderizador de CPU nao ha sondas e o SSAO continua.

| Parte | Arquivo |
|---|---|
| Grade, raios e testes | `third_party/LightPrism`: `Rt/ProbeGrid`, `tests/test_probe_grid.cpp` |
| Thread e troca de dados | `engine/render/include/tool/render/gi_probes.hpp`, `apps/editor/gi_sync.hpp` |
| Leitura na GPU | `assets/shaders/hlsl/gi_probes.hlsl`, `assets/shaders/lightprism/Rt/ProbeGrid.hlsli` (copia da Light Prism: manter iguais) |
| GTAO | `assets/shaders/hlsl/gtao.hlsl`; referencia de CPU em `Post/Gtao` |

## 2. Onde ligar

Settings > Light > Global illumination (light probes): liga/desliga, **Indirect light intensity** (0 a 4), **Minimum ambient light** (0 a 1, padrao 0,2), **Probe spacing** (1 a 4 m) e **Debug: show GI probes** (visualiza a grade na cena 3D como esferas coloridas pela irradiancia capturada, em 1 draw call instanciada via `gi_sync.hpp`/`editor_state.hpp`, e esferas pequenas vermelho-escuras para sondas desativadas dentro de geometria). No Console: `probeGi`, `probeGiIntensity`, `probeGiMinAmbient`, `probeGiSpacing` e `probeGiDebug` (ex.: `settings.set probeGiDebug on`).

Presets: ligada em High, Ultra e Ultimate; desligada em Ultra Low, Low e Standard. Projeto antigo abre com ela desligada.

## 3. Decisoes

- **Minimum ambient light.** Na sala de teste o resultado fisico e bem escuro (media 0,0143 na referencia tracada, contra cerca de 0,25 do ambiente uniforme). O controle deixa uma parte do ambiente em qualquer lugar; 0 e o resultado fisico.
- **RT ligado junto com as sondas.** A GI por raio nao e somada, porque contaria a mesma luz duas vezes. AO, reflexos e sombras por raio continuam.

## 4. Defeitos corrigidos na revisao

1. **Pontos brancos, linhas no teto e cantos claros.** Paredes em metros inteiros caiam em cima dos planos da grade, e o pixel lia a celula do lado de fora. A celula agora sai do ponto afastado pela normal, e a grade da engine fica fora dos multiplos redondos.
2. **Sondas dentro de objetos** eram empurradas para o piso e desligadas. Agora saem pelo lado livre mais perto, ou sao desligadas.
3. **Mancha clara de uns 8 x 8 pixels num canto.** Quando nenhuma sonda enxergava o ponto, a divisao pela soma dos pesos trazia a luz de fora inteira. Agora o ponto fica escuro. Corrigido no C++ e no shader, e validado nas verificacoes do selftest (`979/0`).

Alarme falso, para nao repetir: pontos brancos nas capturas com GI + GTAO vinham do script de captura. O GDI+ trata a cor (13,11,12) como transparente num bitmap com alfa. Com `Format32bppRgb` eles somem.

## 5. Medidas

Sondas contra a referencia tracada, sala de teste (erro medio da raiz da luminancia; menor e melhor):

| Posicao da grade | No inicio da revisao | Agora |
|---|---|---|
| Alinhada com as paredes | 0,3126 | 0,0261 |
| A que a engine usa (0,4; 0,3; 0,4) | 0,0244 | 0,0183 |

Sala fechada nos testes da Light Prism: media de 0,0000 a 0,0008 em cinco posicoes de grade (o ideal e 0).

AO contra oclusao por raios, 320 x 180 (menor e melhor):

| Metodo | Erro medio | Correlacao |
|---|---|---|
| SSAO antigo, 16 amostras, resolucao cheia | 0,0095 | 0,892 |
| GTAO, 8 amostras | 0,0088 | 0,916 |
| GTAO, 16 amostras | 0,0085 | 0,925 |
| GTAO, 32 amostras | 0,0087 | 0,922 |

Memoria: 320 bytes por sonda, 640 KiB na grade inteira.

Tempo de GPU e FPS medidos em 2026-12-07 (RX 6500 XT 8 GB, projeto de teste, vista Game em Play; passes em D3D12 como medianas, FPS como medias):

| Passe (D3D12) | Mediana GPU |
|---|---|
| GTAO (8 / 16 / 32 amostras) | 0,40 ms / 0,50 ms / 0,70 ms |
| SSAO | 0,70 ms (0,80 ms no Vulkan) |
| Leitura das sondas de GI | 0,30 ms |
| Luz volumetrica | 0,90 ms |
| Passe RT na tela (com RT GI + `rtTemporal`) | 1,60 ms + 0,60 ms |
| Passe RT na tela (sondas assumem a GI) | 0,70 ms |

| Cenario em Play (vista Game) | D3D12 (FPS) | Vulkan (FPS) |
|---|---|---|
| So GTAO | 367 | 284 |
| + Sondas GI | 321 | 254 |
| + Sondas GI + Volumetrica | 253 | 206 |
| + RT + Sondas GI + Volumetrica | 216 | 182 |
| + RT + Volumetrica (sem Sondas GI) | 190 | 161 |

`p99` em D3D12 ficou entre **3,1 e 5,9 ms** em todas as combinacoes (abaixo dos 8,3 ms de um monitor de 120 Hz). Com o RT ligado, as sondas aumentam o FPS porque substituem a GI por ray tracing.

Documentacao final: capitulo 24 incorporado em `docs/livro/Engine_Book.docx` (gerado via `mkbook.py` com 0 avisos nos trechos novos e 247 titulos).

## 6. Limites conhecidos

- Detalhe menor que o espacamento das sondas nao aparece na luz indireta; o GTAO cobre os cantos.
- Objeto em movimento recebe a luz das sondas, mas nao rebate.
- Materiais transparentes ficam fora da grade. Teto de 400 mil triangulos, com aviso `TOOL-W157`.
- Luz que muda leva alguns instantes para assentar.

## 7. Salto de luz ao andar e vazamento por malha de um lado so (2026-12-09)

Sem rodar (o lider compila e mede). Arquivos: `engine/render/include/tool/render/gi_probes.hpp`, `third_party/LightPrism/src/Rt/ProbeGrid.cpp/.hpp`, `assets/shaders/lightprism/Common/ClusterLighting.hlsli` (Q-047), `apps/editor/gi_sync.hpp` (so comentario).

Salto ("congelou e pulou"):
- **Histerese na publicacao**: `ProbeGrid::PackGpuSmooth` mantem o valor MOSTRADO por sonda e o aproxima do calculado com `alpha = 1 - exp(-dt/0,18)` (~90% em 0,4 s, independe da taxa de publicacao). Sonda nova ou recem-ligada recebe o valor direto. A thread publica a cada 60 ms ate a suavizacao parar (`converged` so vale com ela parada).
- **Rolagem**: `setView` so acorda a thread quando a camera passa de 0,75 celula do centro (antes 1,5 celula, ia a 2-3 celulas de uma vez). A thread anda 1 celula por eixo por passo (`giStepOrigin`); teleporte (>4 celulas) e a primeira grade vao direto. `Recenter` leva junto o valor mostrado; sonda nova da borda nasce com o valor da vizinha mais proxima.
- **Touch**: luz ou geometria mudou nao reabre mais tudo: a media volta so para `maxSamples/2`; geometria invalida por regiao (`InvalidateRegion`, raio 4 celulas) usando a caixa dos objetos que diferem entre a cena velha e a nova (`giChangedBounds`). O valor mostrado segue ate a sonda recalculada chegar.
- **giReset sem join**: `GiProbes::stop()` pede parada e solta o trabalho (`Job` por `shared_ptr`, thread desacoplada); a thread velha termina sozinha e o resultado dela e descartado.

Vazamento:
- Raio que acerta o verso de uma face conta como oclusao (luz zero, distancia entra na visibilidade).
- Sonda com >25% de versos fica desligada (peso 0). `FindExit` (empurrava a sonda atraves da superficie) foi removido; o afastamento de sonda colada so anda para o lado da frente, no maximo 0,45 x espacamento.
- Leitura por pixel (CPU `Irradiance` e `gi_probes.hlsl`) ja pesava por normal, plano da superficie e Chebyshev; o teste de plano virou `ProbeGrid::PlaneWeight` (mesma conta do shader).
- Q-047: `ClusterLighting.hlsli` pula a leitura de sombra CSM/pontual quando a contribuicao da luz e zero (NoL <= 0).

Testes (escritos, nao rodados): `third_party/LightPrism/tests/test_probe_grid.cpp` (suavizacao, rolagem, um lado so, peso de plano) e `tests/test_gi_probes.cpp` (passo de rolagem, caixa do que mudou).

Riscos: sondas dentro de paredes finas agora ficam desligadas em vez de realocadas (pode mudar `TestInsideGeometry`/`TestWindowCorners`); a thread velha pode terminar depois do `stop()`.
