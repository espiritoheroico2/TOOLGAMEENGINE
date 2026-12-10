# 76 - Plano: grafo de passes, GI e maximo de fps com qualidade maxima (2026-12-10)

Continua o doc 75 (Bistro). Base: medidas do doc 75 sec. 9-10, leitura de `engine/render/include/tool/render/gpu_renderer.hpp` (`end()`, ~1617-2360) e pesquisa (Gemini 3.8 Flash + referencias abaixo). Os ganhos citados sao HIPOTESES ate medir.

## 1. Meta e protocolo de medida (decisao do usuario)

- Meta: o maximo de fps com a melhor qualidade visual (configuracoes no maximo), sem FSR.
- Cenas: Bistro (`mj2_rt`, cena `teste`), `test ecs N` e `test ecsf N` (N fixo, registrado em cada medida; usar o mesmo N antes/depois).
- Resolucao: uma vista visivel = 1920x1080; duas vistas visiveis = 1280x720 cada. Vista em aba fechada/oculta NAO renderiza.
- GI e obrigatorio e medido nos dois caminhos: GI por DXR e GI pela Light Prism (LP). O RT pode usar sondas (probes).
- Toda medida: D3D12 e Vulkan, `perf.snapshot 300` + `perf.bench 300 1`, quadro medio, p99, cpu work, GPU total e zonas. Exe Release (`_CrtDbgReport` ausente).

## 2. Grafo atual (por quadro)

```mermaid
flowchart LR
  EM[EM upload] --> CSM[CSM + pontuais] --> CULL[cull] --> PRE[prepasso<br/>normal+depth, re-desenha tudo 1,34 ms]
  PRE --> MV[vetores de movimento<br/>passe separado] --> SV[sol por raio] --> AO[SSAO/GTAO 0,7-0,86]
  AO --> OP[opaco PBR 2,5-2,6<br/>le AO e SunVis] --> SKY[skybox] --> TR[transparentes]
  TR --> RT[RT LP/DXR: GI/AO/reflexo<br/>GI por pixel 2,6-2,8] --> SSR[ssr] --> PART[particulas] --> VOL[volumetrica] --> BL[bloom] --> FX[fxaa / pos] --> UI[UI]
```

Problemas estruturais:
1. Geometria desenhada 2x (prepasso + opaco) e uma 3a vez parcial no passe de velocidade.
2. Tudo em serie numa fila so: CSM (limitado por raster) nao se sobrepoe a AO/sol por raio (limitados por ALU).
3. GI por pixel: custo cresce com a resolucao (1080p = 2,25x 720p) e com o numero de raios.
4. Pos-processo em varios passes de tela cheia (bloom em cadeia, fxaa, pos), cada um le/escreve a imagem inteira.
5. Lacuna nao explicada: quadro 8,7 ms > GPU 5,7 + CPU 1,0 (Present ~4,3 ms de espera).

## 3. Grafo alvo

```mermaid
flowchart LR
  PRE[prepasso: depth + normal + VELOCIDADE (MRT)] --> SPLIT{{fila grafica / fila compute}}
  SPLIT --> CSM[CSM - grafica]
  SPLIT --> AOSV[AO + sol por raio num dispatch - compute async]
  CSM --> OP[opaco PBR, early-Z do prepasso]
  AOSV --> OP
  PRB[GI por sondas: raios LP ou DXR amortizados] --> OP
  OP --> TR[transparentes/particulas/vol] --> SPD[bloom: 1 dispatch SPD] --> UBER[uber pos: bloom+tonemap+grade+fxaa] --> UI[UI direto no backbuffer]
```

Respostas as perguntas do usuario:
- "SSAO antes ou junto da sombra?" Junto: AO e sol por raio leem o mesmo GBuf e podem ser UM compute (le o GBuf uma vez) e rodar em paralelo com o CSM numa fila compute (async). Sem fila async no RHI, a fusao em um dispatch ja ajuda (menos leituras de banda; a 6500 XT tem barramento de 64 bits).
- "Vetor de movimento separado?" Nao: gravar a velocidade como 2o alvo (MRT) do prepasso elimina o passe `motion` (que re-desenha objetos).
- "UI e bloom direto na GPU?" Sim: bloom com um dispatch de downsample (FidelityFX SPD) + upsample curto; tonemap, composicao do bloom, grade e fxaa num passe so (uber); a UI desenha por cima do backbuffer final, sem copia intermediaria.
- GI: sondas atualizadas por raio e amortizadas (estilo DDGI: atlas octaedrico de irradiancia + distancia, N raios por sonda por quadro) tiram o GI da resolucao de tela. O mesmo atualizador de sondas serve LP (BVH em compute) e DXR (ray query), com a interface de raio comum.

Referencias: Majercik et al. 2019 "Dynamic Diffuse Global Illumination with Ray-Traced Irradiance Fields" (JCGT); AMD GPUOpen FidelityFX SPD; AMD GPUOpen "Async compute" (RDNA); Killzone Shadow Fall (GDC 2014, velocidade no GBuffer); DOOM 2016 (SIGGRAPH 2016, pos-processo).

## 4. Regras para os subagentes (obrigatorias)

1. Primeira acao: invocar a skill `ponytail`. Bug: seguir `superpowers:systematic-debugging` (causa raiz antes de corrigir).
2. Medir antes e depois, com o protocolo da sec. 1, e colar os numeros no relatorio. Sem medida, a tarefa nao esta pronta. Ganho previsto que nao aparecer: reportar, nao forcar.
3. Uma tarefa = um conjunto de arquivos. Dois agentes nunca editam o mesmo arquivo ao mesmo tempo; so UM agente por vez faz build em `out` (o prompt diz quem). Build pelo PowerShell com paralelismo LIMITADO (PC de 16 GB: o build sem limite esgotou a RAM): `cmake --build out --config Release --parallel 3 -- /nr:false /v:m /p:CL_MPCount=2`. Poucos builds (juntar as mudancas e construir uma vez por rodada); nunca rodar o editor durante um build nem varias instancias do editor ao mesmo tempo.
4. Nunca tocar `C:\Users\espir\Desktop\Meu Jogo2`; medir na copia `%LOCALAPPDATA%\Temp\mj2_rt`. Sem git commit/push. Sem apagar arquivos sem confirmacao.
5. Qualidade visual nao pode cair: toda fusao/reordenacao tem um check no selftest (`apps/editor/selftest.hpp`) que compara a imagem com o caminho antigo (tolerancia declarada). Checks que mudam camera/estado restauram ao sair.
6. Paridade de backends: D3D12 e Vulkan sempre; GLSL (`assets/shaders/glsl`, OpenGL) atualizado quando o shader HLSL muda (OpenGL tem Q-185 aberto, nao bloqueia).
7. Contrato de buffers do RT (licao do Q-187): todo buffer lido por shader tem tamanho suficiente para o maior indice possivel naquele modo; verificar no lado da CPU ao gravar comandos.
8. Duvida de tecnica ou de API: consultar o Gemini antes de inventar. Na pasta do projeto: `gemini -m gemini-3.8-flash -p "pergunta"` (carregar a chave antes no PowerShell: `$env:GEMINI_API_KEY=[Environment]::GetEnvironmentVariable("GEMINI_API_KEY","User")`); alternativa `python tools/ask_gemini.py -m gemini-3.5-flash-lite "pergunta"`. Citar no relatorio o que veio do Gemini e conferir no codigo.
9. Comentarios em portugues ASCII, curtos, dizendo o porque. Atalho com limite conhecido: `// shortcut: <limite>, <quando melhorar>`.
10. Docs: atualizar a linha da tarefa no doc 62 e a secao de resultados deste doc ao terminar.
12. Verificacao VISIVEL pelo Console (pedido do usuario): cada tarefa e verificada no editor com janela, nao em teste escondido. Abrir `Projeto Final\ToolEditor.exe --project "%LOCALAPPDATA%\Temp\mj2_rt" --scene teste --api d3d12 --console-server` (sem `--console-script`, que roda sem janela) e mandar os comandos com `python tools/console_client.py --project "%LOCALAPPDATA%\Temp\mj2_rt" "<comando>"` (feature.*, settings.set, view.show, perf.snapshot, camera.orbit...). Guardar a sequencia em `tools/console_tests/<Q-xxx>.txt` para o usuario repetir. Fechar o editor ao terminar.
13. Selftest e ctest sao a rede de seguranca do BLOCO, nao de cada tarefa: rodam uma vez no fim do bloco (pelo Opus), nao a cada mudanca. O agente so roda o selftest se mexeu nele.
14. Gemini (regra 8) e obrigatorio antes de: escolher uma tecnica nova, mexer numa API do RHI/Diligent que nao conhece, ou tentar uma 2a correcao para o mesmo defeito.
11. Relatorio final curto: arquivos com linha, medida antes/depois, testes (selftest N/0, ctest), o que nao foi verificado.

## 5. Fases e tarefas (ordem)

| Fase | Tarefa | Fila | Aceite |
|---|---|---|---|
| F0 | T1: lacuna quadro x GPU+CPU: zona de GPU do quadro inteiro; soma das zonas; zonas para o que estiver fora (UI, blit da vista, copias, leitura de queries) | Q-188 | zonas cobrem >= 95% do quadro de GPU nos 2 backends; doc diz para onde iam os 2 ms |
| F0 | Protocolo: `perf_roteiro.py`/console medem a 1080p com uma vista e 720p com duas, preset de qualidade maxima, GI LP e GI DXR, Bistro + ecs + ecsf | Q-189 | um comando gera a tabela base da sec. 6 |
| F1 | Vistas: so renderiza vista visivel (aba fechada/oculta = 0 desenho); resolucao 1080p com uma vista, 720p cada com duas | Q-190 | `vistas desenhadas` no bench bate com o que esta visivel; teste no selftest |
| F2 | Velocidade como MRT do prepasso; remover o passe `motion` separado | Q-191 | zona `motion` some; FSR4/TAA/RT temporal iguais no selftest |
| F2 | AO + sol por raio num dispatch (le GBuf uma vez) | Q-192 | soma ssao+sunvis cai; imagem igual |
| F2 | Pos: bloom com SPD (1 dispatch), uber pass (bloom+tonemap+fxaa/pos), UI direto no backbuffer | Q-193 | zonas de pos somadas caem >= 30%; imagem igual |
| F3 | GI por sondas atualizadas por raio (LP e DXR), amortizado, com distancia contra vazamento; GI por pixel vira opcional de perto | Q-194 | GI LP e DXR <= 1 ms a 1080p no Bistro, sem vazamento nos testes do selftest |
| F4 | Provar gargalo (renderScale 1 vs 0.5); se geometria: prepasso so de oclusores grandes ou culling por cluster/LOD nas malhas grandes | Q-195 | prepasso <= 0,7 ms e opaco <= 1,8 ms (720p) ou decisao escrita de que o gargalo e pixel |
| F5 | Fila compute assincrona no RHI (Diligent: contexto imediato de compute) para AO/sol por raio/sondas em paralelo ao CSM | Q-196 | sobreposicao visivel no tempo; ganho medido |
| F6 | Vulkan p99 e RAM (Q-162); Q-184 (BLAS demais na edicao); Q-182 rebaixado (CPU do Bistro ja ~1 ms) | - | p99 Vulkan <= 1,2x D3D12; RAM <= 1,3x |

Dependencias: F0 antes de tudo (sem medida confiavel nada se compara). F1 e F2 independentes entre si. F3 depois de F0. F4 depois de F2 (Q-191 muda o prepasso). F5 depois de F2 (o dispatch fundido e o que vai para a fila async).

## 6. Resultados (preencher)

| Medida | Antes | Depois |
|---|---|---|
| Bistro 1080p, uma vista, max, GI LP | D3D12 76,2 fps, avg 13,12, p99 22,1 (15,0 no 2o run), cpu 0,96, GPU 12,23 (zonas 12,15): rt_lightprism 5,38, opaque 2,99, rt_accum 2,46 (dentro de rt_lightprism), prepass 1,38, volumetric 0,68. Vulkan 75,4 fps, avg 13,26, p99 15,0, cpu 0,98, GPU 12,24: mesmas zonas | - |
| Bistro 1080p, uma vista, max, GI DXR | D3D12 103,6 fps, avg 9,65, p99 10,3, cpu 0,95, GPU 9,05: opaque 2,84, rt_screen 1,81, prepass 1,37, volumetric 0,68, gtao 0,60. Vulkan 102,2 fps, avg 9,78, p99 10,9, cpu 0,96, GPU 8,98 | - |
| Bistro 720p x2 vistas, GI LP | nao medido (o roteiro headless desenha uma vista; usar o editor visivel com 2 vistas e `perf.snapshot`) | - |
| test ecs 10000 (sem fisica), 1080p, GI LP | D3D12 32,3 fps, avg 30,99, p99 48,2, cpu 27,5, GPU 27,1: rt_lightprism 15,0, shadow 7,6, rt_accum 2,6, motion 1,15. Vulkan 29,7 fps, avg 33,7, cpu 27,6, GPU 29,1 | - |
| test ecsf 10000 (fisica), 1080p, GI LP | D3D12 30,4 fps, avg 32,9, p99 42,4, cpu 31,6, GPU 21,5: rt_lightprism 12,7, rt_accum 2,7, shadow 2,5, motion 1,4. Vulkan 30,0 fps, avg 33,4, p99 53,6, cpu 31,9, GPU 22,2 | - |

Protocolo (Q-189): `python tools/perf_roteiro.py --baseline --project "%LOCALAPPDATA%\Temp\mj2_rt" --ecs-n 10000` (1920x1080 via `--bench-render`, `preset.perf all` + tier 3 + rtScale 0 + FSR/frameGen off, 300 quadros, `--ui-gpu`). GI LP = `rtBackend 1`, GI DXR = `rtBackend 2`, ambos com `feature.on rt.gi`. ecs = `--ecs-mover 10000`, ecsf = `--ecs 10000` (cena `Main`, sem Bistro; `test ecs` nao existe como comando de roteiro). Tabela completa em `docs/diag/perf_roteiro/baseline_20261210_042135.md`. Comandos para repetir no editor visivel: `tools/console_tests/Q-188.txt` e `Q-189.txt`.

### Q-188: para onde iam os ~2 ms (resolvido)
- Medida (Bistro 720p, LP, headless como antes): quadro medio 8,5-8,7 ms, GPU 5,75-5,9 ms (zona `frame_total` nova), soma das zonas 5,70-5,76 = cobertura 97-99% (D3D12 e Vulkan; antes das zonas `upload`/`sunvis`/`mirror` era 92-93%). cpu work ~1,0 ms.
- Nao era trabalho de GPU fora das zonas. A GPU ficava ociosa 2,2-2,7 ms por quadro (`gpuIdleMs`, contadores absolutos de timestamp entre o fim de um quadro e o inicio do seguinte).
- Causa: o `SDL_RenderPresent` do renderer SDL por software do caminho headless (`--console-script`/`--bench-*` sem `--ui-gpu`) bloqueia a CPU ~6,5 ms (fora do RHI: flush 0,13 + fence 0,2 + FinishFrame 0,4 ms) depois de enviar o quadro; a CPU so grava o proximo quadro depois, entao a GPU espera. Prova: com `--ui-gpu` o mesmo Bistro 720p LP vai de 8,5 ms/117 fps para 6,47 ms/155 fps (GPU 5,77, ociosidade 0,70 ms), p99 7,5 ms.
- E artefato do harness headless, nao custo do motor: no editor visivel (UI na GPU) a ociosidade era 0,94 ms e a cobertura 95,8% (GPU quadro 8,84 ms incluindo UI). O `perf_roteiro --baseline` ja usa `--ui-gpu`. Ainda aberto: fazer `--console-script` implicar `--ui-gpu` em `main.cpp` (nao feito, uma linha).
- D3D12 headless sem `--ui-gpu` tem ainda o `swapchain->Present(0)` bloqueando ~4,2 ms (D3D12 headless cria swapchain); com `--ui-gpu` Vulkan mostrou swap 5,1 ms (espera de apresentacao do quadro anterior).

### Abertura do editor (Q-197)
- Medida (Bistro `teste`, `--frames 1 --ui-gpu`, D3D12, tempo de parede): antes 18,8-20,6 s; depois fria 13,8 s, quente 10,2-11,1 s; Vulkan quente 5,1 s. Linhas `Startup:` do log agora trazem `t=` (ms desde o processo) e as fases: FBX (parse+zlib em paralelo 0,46-0,56 s, antes 2,6 s; malhas 0,6 s), cache lido em 0,8-1,0 s (140 MB), texturas 94 em 0,4 s (antes 4,3 s) + 0,2 s de caminhos (antes 2,9 s).
- Cache: `<pasta do asset>/.cache/<arquivo>.tmc` (o export ignora pastas com ponto). Invalida por nome, tamanho, mtime, `kModelImporterVersion` (subir ao mudar o importador), opcoes de import e tamanhos de Material/Mat4; hash de 64 bits do arquivo; escrita atomica (.tmp + rename).
- Maior item que resta: dispositivo+shaders = 7,8 s no D3D12 (2,2 s Vulkan). O cache de shader/PSO (Q-164) esta compilado fora neste build (`DILIGENT_NO_ARCHIVER ON`), entao toda abertura recompila o HLSL. Decidir: ligar o archiver (rebuild do DiligentCore) ou cache proprio de bytecode.
- Primeiros quadros: o 1o quadro custa ~300 ms (headless; 2o 4 ms, depois ~0). Os ~4 FPS do editor visivel nao foram perfilados (so o laco headless).
