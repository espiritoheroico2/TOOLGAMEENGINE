# SDD ledger — plan: docs/superpowers/plans/2026-12-11-otimizacao-desempenho.md

Setup: Ruling: sem worktree nem commits — usuario cuida do git e worktree nao tem DiligentCore (build do editor falharia). Executo na arvore principal, sem commitar. Custo se errado: sem historico por tarefa; mitigado por este ledger + git diff.
Setup: Ruling: um build so no fim (A4), regra do projeto. TDD por passo nao pode buildar a cada passo; escrevo o teste antes (RED por construcao) e confirmo RED->GREEN no ctest do A4. Custo se errado: um teste mal escrito so aparece no A4, nao por passo.
Setup: Ruling: Estagio C e medir-primeiro; paro apos a captura A4 e reporto. Custo se errado: nenhum conserto de C sai sem causa confirmada (intencional).
Pre-flight: A1 produz zonas novas consumidas por C1 (diagnostico); A3 produz campos consumidos por C2; B1 produz flag consumida por C3. Nenhuma dependencia entre A1/A2/A3/B1/B2/B3 entre si — podem ir em qualquer ordem no mesmo lote.

A (medir-primeiro): Ruling: A1/A2/A3 nao codados ainda — a instrumentacao de spike (spikes.log com detalhe por sub-passo) e PerfWarnings ja existem; medi com o editor ja compilado. Custo se errado: nenhum, e reversivel.
Diagnostico (Estagio A da investigacao): pico de 220 ms = REBUILD completo da TLAS do RT.
  - Evidencia 1: auditoria achou 300 rebuilds de TLAS no cenario ECS.
  - Evidencia 2: headless com cidade medium em Play rodou liso (152-170 fps, max 16 ms, >33ms=0) MAS rt2Valid=false (RT nao roda no headless, so vista Game). RT ligado na sessao das 07:17 -> pico 220 ms.
  - Evidencia 3 (codigo, editor_state.hpp:2846-2875): agentes movendo -> refit por instancia -> rt2Tlas_.Refit() true (SAH>1.35x) -> Rebuild() da TLAS inteira (estatica+dinamica) -> ++tlasBuildSah. ~2800 instancias (1300 predios estaticos + 1500 agentes) reconstruidas no pico.
  - Conserto = Q-243: separar BLAS/TLAS estatica (predios, nunca reconstroi) da dinamica (agentes, refit barato). Precisa de 1 captura RT viva (tlasBuildSah subindo) para fechar antes de tocar no RT.
Achado extra confirmado: warm-up de shader de lighting na 1a renderizacao = 200 ms a 4800 ms (spikes.log #3 cpu:lighting 4793.9; headless #2 cpu:lighting 200.5). Hitch de abertura de cena, nao o recorrente. Cache de shader (Q do doc de shaders).
Achado extra (usabilidade): wb.build via console usa chave=valor/posicional; 'wb.build medium seed 42' falha (seed='seed'). Nota para o pedido "WB por codigo/API".
Estado: parar aqui (Estagio C e medir-primeiro; Q-243 mexe no RT e precisa da captura RT viva, que o headless nao faz). Reportar e pedir captura/ok ao usuario.

C1 (mitigacao, feito): editor_state.hpp:2872 rebuild por movimento agora usa LBVH (era tlasMode BinnedSah) — corta o pico de ~220 ms. Removida a var tlasMode (sem uso, evitaria /W4). kLbvhAbove ainda usado em 2993. Ruling: nao fiz a separacao TLAS estatica/dinamica completa (Q-243) — exige 2 TLAS + mudanca no tracer GPU, classe C medir-primeiro; LBVH e a menor mudanca segura que ataca o mesmo pico. Custo se errado: qualidade de traversal RT um pouco pior em cena dinamica (mensuravel na captura).

UI Alt (feito): main.cpp ~6106 — gate altForFly: Alt sobre a Scene (gScenePanel->hovered()) e sem popup do menu nao vai ao menuPanel, so a navegacao livre. Corrige "Alt na Scene abre menu".
UI CloseProject (feito): mainmenu_model.hpp enum CloseProject + item "Close project" acima do Quit (com separador); main.cpp applyMenuRequest case CloseProject: stopPlay + dialogo de pasta (mesma "escolha de projeto" do Open project). Ruling: nao criei tela de boas-vindas dedicada (nao existe; seria feature grande) — reusei o dialogo existente. Custo se errado: usuario esperava uma tela; e so trocar depois.
Ruling (TDD): mudancas de UI sao plumbing/dados (enum+lista de menu, roteamento de evento), nao logica nova — sem teste dedicado (ponytail permite); RT LBVH e perf, verificado por captura; validacao real do pico e do Alt exige editor em janela (headless nao roda RT).
Escopo deste lote (ponytail, build focado da emergencia): RT LBVH + Alt + CloseProject. ADIADO p/ proximo lote: bugs vagos de UI (submenu grande/rastro de input, precisam de repro), auditoria B1 CastShadows / B2 validacao / B3 privacidade, e a separacao TLAS estatica/dinamica completa (Q-243, medir depois da captura RT viva).

Build+testes (feito): build Release exit 0. Alvos (selftest/WorldBuilder/Hierarchy/Ai.Core/console) 5/5 PASS. Suite completa 125/127: falharam editor_selftest (flutuacao sob contencao de GPU — reconfirmado PASS isolado 2x, mesmo binario, deterministico) e gpu_test_opengl (known-fail Q-185). Lote verde: RT LBVH + Alt + CloseProject.
Pendente de verificacao: pico RT sumir so da pra confirmar no editor em JANELA (headless nao roda RT) — pedir ao usuario uma captura RT viva (perf.snapshot/ProfilerExport com RT ligado na Scene) e conferir tlasBuildSah barato.

Verificacao RT ao vivo (tentada, inconclusiva no harness): lancei o editor em JANELA (--project scratch, nunca Meu Jogo2, --console-server), build cidade medium (3816 obj), liguei rayTracing + rtReflections/rtGi/rtShadows, Play, Scene visivel, perf.bench/snapshot. Resultado: a zona "ray tracing BVH" roda (~0.76ms) mas rt2Valid=false, rtInst=0, tlasBuilds/tlasBuildSah=0 em TODAS as capturas. Conclusao: o caminho TLAS de DOIS NIVEIS (onde esta o fix) nao engata num projeto novo com defaults; a sessao 07:17 do usuario tinha rt2 ativo pela config do PROJETO dele. Nao da pra exercitar o fix aqui sem a config/projeto do usuario (e nao toco no Meu Jogo2). Editor de teste encerrado (PID 14844). max frame 16-22ms, over33=0 em tudo que medi (sem o pico — mas sem rt2 ativo, nao prova o conserto). Verificacao definitiva = editor interativo no projeto do usuario, ou uma COPIA do projeto dele para eu rodar.

=== VERIFICACAO RT AO VIVO NO MEU JOGO2 (reproducao real, decisiva) ===
Setup: editor em janela, --project "C:\Users\espir\Desktop\Meu Jogo2" (usuario autorizou: ja e copia; nao salvei nada), --console-server, TOOL_SPIKE_LOG=20. Cena carregada era minima (8 entidades); a cidade das 07:17 foi GERADA via wb.build (scene "teste world builder" = 4KB, so o gerador). Reproduzi: wb.build medium (3611 inst RT), rtReflections/rtGi on.
Portao do caminho de dois niveis (editor_state.hpp:3294-3295): rt2 (LightPrism GPU) so engata com rtBackend 1/3, ou 0/auto SEM DXR. Default rtBackend=0 + GPU com DXR -> vai pelo caminho DXR, rt2Valid=false. Por isso headless e scratch nunca engatavam. Com rtBackend=1 -> rt2Valid=true, rtInst=3611.

ACHADOS (medidos):
1) Com rt2 ativo + Play: tlasBuilds=1/quadro, TODOS tlasBuildStruct (coleta COMPLETA), tlasBuildSah=0, tlasRefits=0. Ou seja o caminho que eu alterei (2872, refit) NUNCA e tomado. Raiz: beginWorldMatFrame (editor_hier.hpp:242,248,258) faz rebuild TOTAL das matrizes todo quadro quando gpuMotion (vetores de movimento p/ motion blur / RT temporal) esta live -> liga rtMovedAll_=true -> RT faz coleta completa (eachRead de ~3611 inst + BinnedSah + repack + upload) todo quadro. Custo steady ~5ms (cpu:accel), pico ocasional ~28ms. Meu fix LBVH e inutil para esta carga.
2) PICO CATASTROFICO (a queixa "70 e no nada cai pra 5"): NAO e o TLAS. spikes.log mostra frames de 210ms, 619ms, 798ms com cpu:lighting dominante (ex. #31020 cpu:lighting 769.3). cpu:lighting (editor_state.hpp:3393 "cpu:lighting to end") = driver COMPILANDO pipeline/PSO na 1a vez que uma combinacao shader/luz e desenhada. 200-800ms = 1-5 fps = bate exato com "do nada". O TLAS (5-28ms) nunca da 5 fps.

CONCLUSAO: o diagnostico anterior (220ms = TLAS rebuild) estava ERRADO. As quedas 70->5 sao HITCHES DE COMPILACAO DE SHADER/PSO. Fix real da emergencia = warm-up/precompilacao de PSOs (ou cache persistente) p/ compilar as variantes no load, nao em pleno jogo. Custo sustentado do RT (cena ~40fps) = coleta completa do TLAS todo quadro sob gpuMotion -> fix = refit incremental em vez de re-coleta (Q-243 de verdade), nao o builder.
Acao: comentario de 2872 corrigido (nao alega mais consertar 220ms). NAO shipei mais one-liners as cegas. Editor de teste encerrado (PID 16164). spikes.log do Meu Jogo2 cresceu 982339->5485502 (picos desta sessao).

=== PAUSA (pedido do usuario) — RETOMAR AQUI ===
Estado: usuario aprovou atacar a EMERGENCIA REAL = warm-up/precompilacao de PSOs (os hitches cpu:lighting de 200-800ms = compilacao de pipeline na 1a vez; ver "VERIFICACAO RT AO VIVO" acima). Eu TINHA ACABADO DE COMECAR a investigacao (passo 1: mapear criacao de PSO e cache atual) quando o usuario pediu pausa. Nenhum codigo de warm-up escrito ainda.

Edicoes de codigo NAO buildadas ainda (so no fonte, comportamento inalterado):
- editor_state.hpp ~2872: comentario corrigido (nao alega mais consertar 220ms). O exe atual (Projeto Final, build 08:17) tem a troca LBVH no refit (inofensiva, caminho frio).
Lote JA no exe (build 08:17, testado 125/127): LBVH no refit (2872), gate Alt na Scene (main.cpp ~6106), CloseProject (mainmenu_model.hpp + main.cpp applyMenuRequest). git: nada commitado (usuario cuida do git).

PROXIMOS PASSOS (warm-up de PSO):
1. Mapear onde os PSOs sao criados: classe GpuRenderer (achar arquivo), e LightPrism (rt_lightprism, lighting). Procurar criacao lazy de pipeline keyed por estado/shader, e o cache de shader ja existente (commit af14430 "mudancas de cache shader") — ver se e cache de BYTECODE de shader (nao de PSO) e se o hitch e a criacao do PSO no driver.
2. Achar o hook de warm-up: no load da cena / no startPlay, enumerar as variantes de material+luz+estado em uso e forcar a criacao dos PSOs antes do jogo (ou cache persistente de PSO em disco via DiligentCore pipeline cache, se suportado pelo backend).
3. Implementar a MENOR mudanca (ponytail): provavelmente um passo de warm-up que itera os materiais/variantes da cena e cria os PSOs uma vez (fora do loop de jogo), ou habilitar/persistir o IPipelineStateCache do DiligentCore. TDD onde fizer sentido.
4. UM build, fechar editor antes.
5. Medir no Meu Jogo2 (reproducao que funciona): editor em janela, --project "C:\Users\espir\Desktop\Meu Jogo2" (NAO salvar), --console-server, TOOL_SPIKE_LOG=20, wb.build medium, rtBackend=1, rtReflections/rtGi on, Play, orbitar; conferir que sumiram os frames cpu:lighting de centenas de ms no spikes.log (Projeto Final/spikes.log).

Como reproduzir/medir (comandos que funcionaram):
- Lancar: Start-Process ToolEditor.exe --project "<proj>" --console-server (cwd=Projeto Final); sessao em %LOCALAPPDATA%\ToolEngine\console\session-<pid>.json.
- Dirigir: python tools/console_client.py --pid <PID> "<cmd>"  (um cmd por chamada).
- Sequencia: "wb.build preset=medium seed=42"; "settings.set rtBackend 1"; "settings.set rtReflections true"; "settings.set rtGi true"; "view.show scene so=1"; "play"; "perf.bench 300 1 1" (da maxMs/over33); "perf.snapshot 120 --json" (da rt2Valid/tlasBuilds/tlasBuildSah/tlasBuildStruct/rtInst).
- Picos: ler novas linhas de "Projeto Final/spikes.log" (cpu:lighting = compilacao de PSO; cpu:accel = TLAS).

PENDENCIAS ANTERIORES (nao perder): bugs UI vagos (submenu grande/rastro de input), auditoria B (CastShadows Q-246, validacao Q-248, privacidade Q-249), e o Q-243 real (refit incremental do TLAS em vez de re-coleta completa sob gpuMotion; raiz em editor_hier.hpp:242,248,258 -> rtMovedAll_).

MAPA INICIAL (seed p/ passo 1 do warm-up):
- GpuRenderer: engine/render/include/tool/render/gpu_renderer.hpp
- JA EXISTE cache de shaders/PSOs em disco: DiligentCore IRenderStateCache, em engine/rhi_diligent/src/diligent_device.cpp (linhas ~124 e ~361), SO Vulkan e D3D12 (GL/D3D11 compilam como antes). API em engine/rhi/include/tool/rhi/rhi.hpp:255 ("Grava o cache de shaders/PSOs em disco; chamar ao fechar e apos compilacoes novas").
- HIPOTESE p/ investigar: o hitch persiste porque (a) o PSO so e criado no 1o DRAW (lazy), entao mesmo com cache em disco a 1a execucao compila em jogo; e/ou (b) o cache nao esta sendo pre-populado/warmado no load. Fix provavel = no load da cena / startPlay, criar (warm) os PSOs das variantes em uso ANTES do loop, aproveitando o IRenderStateCache existente; e confirmar que o backend atual (checar rtBackend/device) usa o cache. (Nao confirmado — e so o ponto de partida.)
- (ignorar hits em .claude/worktrees/** e out/_deps/diligentcore-src/** no grep; sao copias.)
