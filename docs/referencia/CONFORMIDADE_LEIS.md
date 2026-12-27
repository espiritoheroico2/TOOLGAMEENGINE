# Conformidade com as 140 leis

> Medido em 23/12/2026, no código posterior ao commit `1097b3a`, **com o build de 23/12**. Leis: [`140_LEIS_DE_ENGENHARIA.md`](../140_LEIS_DE_ENGENHARIA.md). Ordem de trabalho: [plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md).

> **Conferido em 27/12/2026 (varredura estática sem build):** `python tools/leis/check_laws.py` = `13: 2, 15: 0, 32: 0, 36: 0, 136: 0 | pioras: 0`. Monólitos da Lei 13 caíram de 13 para **2** (**0 arquivos de produção**; `gpu_renderer.hpp` em `1.133L` e `editor_state.hpp` abaixo de `1.200L`). **Lei 36 zerada (`36: 0`).** Nova suíte automática `tools/tests/check_engine_invariants.py` (7 invariantes) automatiza verificações de Leis 15/16 (0 includes cruzados), balanço HLSL, regressão de normal falsa/Fresnel `NaN`, higiene CRT/C++23 de terceiros, links de governança e unicidade de IDs do `BUGCOUT.md`. As demais classificações sem nova medição permanecem de 23/12.

**A engine ainda não cumpre as leis.** Das 100 obrigatórias, 13 estão cumpridas, 34 em parte, 17 não, e 32 nunca foram medidas.

| Situação | Leis 1–100 | Leis 101–140 |
|---|---:|---:|
| Cumpre | 13 | 4 |
| Parcial | 34 | 15 |
| Não cumpre | 17 | 3 |
| Não medido | 32 | 15 |
| Do usuário | 4 | 3 |

- **Não medido** quer dizer que ninguém verificou. Não é aprovação.
- **Do usuário** são leis sobre rotina, divulgação e ritmo pessoal.
- As classificações vêm de busca e leitura do código, não de auditoria completa. Só as leis 13, 15, 32, 36 e 136, e parte da 18 e da 27, têm verificação automática.

## Problemas mais graves hoje

1. **Resolvido em 24/12: o commit `a0d1326` (23/12, 16:21) tem um defeito no Mesh Editor** (lei 85). Quem coordena tinha recolocado o defeito de propósito, para provar que o teste o pega, e o commit foi feito nesse intervalo. Depois de salvar a cena, o primeiro clique num ponto é ignorado; o autoteste falha em 3 verificações. A correção está em `mesh_edit_session.hpp` e entrou no commit `8fe18fb`. Só o `a0d1326`, sozinho, continua com o defeito.
2. **Script preso obriga a fechar o editor** (leis 83 e 131). A cena é salva antes, mas o laço não é interrompido.
3. **Arquivos gigantes** (leis 13 e 14). São a principal causa de uma correção abrir outro defeito.
4. **Nada roda sozinho** (leis 29, 49, 50, 51, 53 e 58). Sem CI, uma regressão só aparece quando alguém executa os testes.
5. **Não há imagem de referência por backend** (lei 48). O OpenGL ficou com objetos pretos desde o início de dezembro, e a janela invertida só foi vista por uma foto.
6. **glTF perde ossos e animações** (lei 76).

## Dívida grande e data proposta (lei 92)

As datas são proposta, com folga, e dependem do aceite do usuário.

| Dívida | Leis | Onde | Data |
|---|---|---|---|
| Divisão de `editor_state` e `gpu_renderer` (o `selftest` foi dividido em 23/12) | 13, 14, 23 | Plano 14, E e F | 2027-06-22 |
| CI, clang-tidy, ASan, fuzzing e cobertura | 29, 49 a 51, 53, 58 | Depende da decisão sobre o GitHub | 2027-03-31 |
| Imagens de referência por backend | 48 | Plano 14, base | 2027-03-31 |
| Ossos e animações do glTF | 76, 77 | Planos 10 e 14 | 2027-05-31 |
| Determinismo da Newtoon e modo de uma thread | 75, 103, 110 | Plano 14, base | 2027-03-31 |

## Onde as leis e as ordens do usuário se cruzam

- **Um só build no fim × `main` sempre compilável (lei 85).** O build foi feito em 23/12. Daqui em diante cada lote termina com build e testes.
- **Commits, tags e mensagens (leis 86 a 88)** são do usuário. O agente só propõe.
- **Pedidos fora dos pilares (lei 4)** entram quando o usuário decide, e ficam registrados aqui.

## Verificador automático

`python tools/leis/check_laws.py` compara o código com `tools/leis/baseline.json`. A dívida antiga é tolerada e só pode diminuir. Os testes `Laws.Check` e `Laws.SelfTest` rodam no `ctest`.

<details><summary>Arquivos acima de 1.200 linhas (5 arquivos em 27/12/2026 — 2 de produção + 3 de teste)</summary>

| Arquivo | Linhas | Tipo |
|---|---:|---|
| `engine/render/include/tool/render/gpu_renderer.hpp` | 2.001 | produção |
| `apps/editor/editor_state.hpp` | 1.995 | produção |
| `third_party/SpriteUi/tests/test_main.cpp` | 1.637 | teste |
| `third_party/SpriteUi/tests/Visual/ElementCaptures.cpp` | 1.504 | teste |
| `tests/test_render.cpp` | 1.410 | teste |

</details>

## Lei a lei

### Fundamentais de Foco e Escopo

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 1 | Uma feature só entra no main quando estiver “done”. | Parcial | O código de 23/12 passou por build, selftest e `ctest`. Falta ouvir o som novo, e parte dos recursos antigos não tem medição |
| 2 | Nunca comece uma feature nova se existirem mais de 3 bugs críticos abertos. | Cumpre | Nenhum crítico aberto conhecido em 23/12. OpenGL na janela, script preso, objetos pretos e queda do D3D12 foram corrigidos e testados no build |
| 3 | Toda feature nova deve ter um plano de no máximo 2 páginas antes de qualquer linha de código. | Parcial | Os planos 12 e 14 passam de 2 páginas. São filas de trabalho, mas o limite não é respeitado |
| 4 | Corte ou adie qualquer feature que não sirva a um dos três pilares atuais: Render estável multi-backend · Editor utilizável · Escala comprovada. | Parcial | O som novo (PSS) e o plano de física na GPU não servem a nenhum dos três pilares; entraram a pedido do usuário |
| 5 | Não implemente “frame generation”, “path tracing completo” ou “animação avançada” até o OpenGL estar estável e o glTF com bones funcionando. | Não cumpre | Já há código de frame generation (opção desabilitada) e grafo de animação, com OpenGL não provado no build e glTF sem ossos. Nada novo nessas áreas até fechar as duas pendências |
| 6 | A cada 4 semanas, faça um “Feature Freeze” de 5 dias só para estabilidade e limpeza. | Não cumpre | Nunca houve. Os blocos A a F do plano 14 funcionam como o primeiro |
| 7 | Se uma feature não pode ser demonstrada em menos de 30 segundos no editor, ela ainda não está pronta para ser anunciada. | Não medido | — |
| 8 | Priorize features que reduzem o tempo de iteração do desenvolvedor (hot-reload, selftest rápido, compile incremental). | Parcial | Recarga de C++ existe. Tocar em `editor_state.hpp` recompila quase todo o editor |
| 9 | Nunca adicione uma dependência externa nova sem um documento de justificativa e plano de saída. | Parcial | Há lista de licenças, sem plano de saída por dependência |
| 10 | O número máximo de sistemas “core” ativos ao mesmo tempo deve ser controlado. Mais de 12 sistemas simultâneos sem orquestração clara é dívida técnica. | Parcial | 24 módulos em `engine/`. Não há mapa de quantos rodam ao mesmo tempo nem de quem os ordena |
| 11 | Toda decisão arquitetural importante deve ser escrita no `docs/planos/` antes de ser implementada. | Cumpre | Decisões em `docs/planos/` |
| 12 | Se você não consegue explicar a feature em 3 frases para um programador sênior, ela está complexa demais. | Não medido | — |

### Arquitetura e Modularidade

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 13 | Nenhum arquivo fonte pode ultrapassar 1.200 linhas. | Não cumpre | 5 arquivos acima de 1.200L em 27/12/2026 (`check_laws.py`: `13: 5`, `pioras: 0`). Apenas 2 de produção restantes (`gpu_renderer.hpp` 2.001L e `editor_state.hpp` 1.995L) + 3 de teste |
| 14 | Todo monólito (`gpu_renderer.hpp`, `selftest.hpp`, `editor_state.hpp`) deve ser quebrado em no máximo 6 meses. | Não cumpre | Em 27/12/2026: `gpu_renderer.hpp` caiu de 5.020L para **2.001L** (510 → 262 campos; falta `end()`), `editor_state.hpp` caiu de 3.540L para **1.995L** (falta `renderScene()`). `diligent_device.cpp` (6 `.cpp` <= 800L), `main.cpp` (189L), `selftest.hpp`, `console_commands.hpp`, `coding_panel.hpp`, `sprite_editor_panel.hpp`, `shader_graph_panel.hpp`, `scenes_spriteui.hpp` e `soft_renderer.hpp` saíram da Lei 13 |
| 15 | A regra de dependência “para baixo” deve ser enforceada por ferramenta (ou script de CI). | Cumpre | `tools/leis/check_laws.py` reprova dependência para cima. Roda no `ctest`; não há CI |
| 16 | O núcleo (`engine/core` + `engine/ecs` + `engine/rhi`) deve compilar e passar testes sem o editor. | Parcial | O preset `test` compila sem o editor. Não foi executado nesta rodada |
| 17 | Interfaces públicas devem ser estáveis. Mudanças que quebram a API pública exigem major version bump. | Não cumpre | Versão fixa em 1.0.0. Nada acusa quebra da API pública |
| 18 | Nunca exponha Diligent, SDL ou Newtoon diretamente para o código de jogo. | Parcial | Diligent e SDL só aparecem em `rhi_diligent` e `platform`, com verificação automática. Newtoon não tem verificação |
| 19 | Todo sistema deve ter um ponto claro de inicialização, update e shutdown. | Não medido | — |
| 20 | Prefira composition over inheritance em quase todos os casos (especialmente em ToolObject e materiais). | Não medido | — |
| 21 | Handles generacionais são obrigatórios para qualquer objeto que possa ser destruído e recriado. | Parcial | Entidades e vozes de som usam geração. O cache de malhas do renderizador ainda usa ponteiro |
| 22 | Dados quentes (hot data) e dados frios (cold data) devem ser separados fisicamente. | Não medido | — |
| 23 | Sistemas que precisam de dados de outros sistemas devem usar queries explícitas, nunca acesso global escondido. | Não cumpre | O `Editor` é um objeto único que quase tudo lê e escreve. Lote E5 |
| 24 | O EventBus deve ter política clara de ownership e lifetime dos eventos. | Cumpre | Contrato escrito em `events.hpp`: síncrono, payload válido só durante o `emit()`, handlers do barramento até ele ser destruído. Testes em `test_events.cpp` |
| 25 | Toda alocação em hot path deve ser medida e justificada. | Não cumpre | Não há contador de alocação |
| 26 | O SoftRenderer deve continuar existindo como referência de correção (golden image tests). | Parcial | O `SoftRenderer` existe e o `gpu_test` compara com ele. Faltam imagens de referência |
| 27 | Backend de render (Vulkan/DX12/OpenGL) nunca deve vazar detalhes para camadas superiores. | Cumpre | Nenhum `Diligent::` fora de `rhi_diligent`, na engine e no editor |
| 28 | Toda feature de GPU deve ter fallback CPU ou modo “off” funcional. | Não medido | Falta percorrer recurso por recurso |

### Qualidade de Código e Manutenibilidade

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 29 | clang-format + clang-tidy devem rodar no CI e bloquear merge se falharem. | Não cumpre | Sem CI e sem `.clang-tidy`. Existe `.clang-format`, mas nada confere |
| 30 | Toda função pública deve ter documentação mínima (o quê + pré-condições + pós-condições). | Não medido | — |
| 31 | Proibido código “temporário” que fica mais de 14 dias. | Não medido | — |
| 32 | TODO e FIXME devem ter responsável e data de expiração. | Cumpre | Nenhum TODO, FIXME ou HACK solto; verificação automática |
| 33 | Magic numbers são proibidos em código de produção. Use named constants ou enums. | Não medido | — |
| 34 | Funções com mais de 80 linhas devem ser justificadas ou quebradas. | Não cumpre | `tools/leis/function_lines.py` em 26/12/2026: `apps/editor` (produção) 113 funções > 80L (`Editor::renderScene` 1.299L, `helpScriptTopics` 735L, `drawIcon` 354L) + 43 em `apps/editor/tests`; `engine/render` 19 funções > 80L (10 em `gpu_renderer.hpp`, maior `end` 891L); `engine/rhi_diligent` 3 funções > 80L (todas em `diligent_device.cpp`, maior 109L); `engine/ecs` 0 funções > 80L |
| 35 | Complexidade ciclomática acima de 15 em funções críticas deve ser reduzida. | Não medido | Falta ferramenta |
| 36 | Nunca use `new`/`delete` cru em código novo. Prefira containers e smart pointers da engine. | Cumpre (automático) | `check_laws.py` em 27/12/2026: `36: 0` (zerado no Processo `061` via RAII + ajuste de `operator new/delete` no verificador) |
| 37 | Todos os erros recuperáveis devem usar o sistema de diagnósticos `TOOL-Exxx`. | Parcial | O sistema `TOOL-xxx` existe. A cobertura não foi medida |
| 38 | Logs de erro devem conter contexto suficiente para reproduzir o problema. | Não medido | — |
| 39 | Código morto deve ser removido, não comentado. | Parcial | 9 shaders antigos sem uso em `assets/shaders/`. Sistemas usados só por testes: SimLod, ReSTIR, névoa por froxel e atlas de sombras. Juntas, ragdoll e rodas da Newtoon, antes sem uso, agora funcionam no editor. XPBD, `SkeletalPhysicsSolver` e `DynamicBone` têm teste, mas nenhum uso no editor. Motor de veículo e `MoveKinematic` (24/12) têm teste na biblioteca; o editor ainda não os usa |
| 40 | Nomes devem ser precisos. `Manager`, `Helper`, `Utils`, `Data` genéricos são suspeitos. | Não medido | — |
| 41 | Prefira `explicit` em construtores de um argumento. | Não medido | — |
| 42 | `const` e `noexcept` devem ser usados agressivamente onde possível. | Não medido | — |
| 43 | Toda classe com ownership de recursos deve seguir a Rule of Five (ou Zero). | Não medido | — |
| 44 | Evite herança múltipla de classes com estado. | Não medido | — |
| 45 | O editor não pode depender de detalhes internos do render ou da física. | Não medido | Os painéis incluem cabeçalhos internos do render; falta medir quantos |

### Testes e Estabilidade

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 46 | Selftest deve continuar passando 100% antes de qualquer merge no main. | Cumpre | 1.222 verificações sem falha no build de 23/12, 20:20. O commit `a0d1326` não passa (ver lei 85) |
| 47 | Todo bug corrigido deve gerar um teste de regressão. | Parcial | Seguida nas correções de 22/12. O histórico anterior não foi conferido |
| 48 | Testes de GPU devem ter golden images (ou hashes) para pelo menos os backends principais. | Não cumpre | Nenhuma imagem ou hash de referência por backend |
| 49 | O teste de Device Lost Recovery deve rodar periodicamente no CI. | Parcial | Há testes de perda em D3D12 e Vulkan. Sem CI, rodam só quando alguém executa o `ctest` |
| 50 | Fuzzers devem ser executados pelo menos uma vez por semana em builds noturnos. | Parcial | Rodaram pela primeira vez no Windows em 23/12, com ASan: 6 alvos, 600 mil execuções, 0 falhas. Antes nem compilavam no Visual Studio. Falta a rotina semanal |
| 51 | Cobertura de testes do núcleo (core + ecs + rhi) deve ser medida e nunca cair. | Não cumpre | Cobertura nunca medida |
| 52 | Testes que demoram mais de 2 segundos devem ser marcados como “slow” e separados. | Parcial | Só o `editor_selftest` passa de 2 s, e não tem o rótulo `slow` |
| 53 | O preset `asan` deve ser executado regularmente (pelo menos 2x por mês). | Parcial | Primeira execução no Windows em 23/12, com o preset novo `asan-msvc`: 27 de 27 testes do núcleo, 0 erros de memória. O editor e a GPU ficam de fora. Falta a rotina |
| 54 | Nenhum teste pode depender de ordem de execução. | Não medido | — |
| 55 | Testes do editor devem ser capazes de rodar em modo headless sempre que possível. | Parcial | O selftest roda sem janela. Os testes de GPU exigem placa |
| 56 | Toda correção de OpenGL deve vir acompanhada de teste que falhava antes. | Cumpre | `gpu_test_opengl`, `gpu_window_smoke_opengl` e `window_api_switch` reprovavam o código antigo e passam no build de 23/12 |
| 57 | Crie um “Smoke Test” de 30 segundos que abre o editor, carrega uma cena e fecha. | Cumpre | `gpu_window_smoke` abre, monta cena, redimensiona, dá Play e fecha, em D3D12, Vulkan e OpenGL, pelo `ctest` |
| 58 | Regressões de performance (frame time) devem falhar o CI se ultrapassarem um threshold. | Não cumpre | Nenhum limite automático de tempo de quadro |
| 59 | Testes de serialização/deserialização de cenas e blueprints são obrigatórios. | Parcial | O selftest cobre salvar e abrir cenas. A cobertura de blueprints não foi conferida |
| 60 | O número de testes deve crescer mais rápido que o número de linhas de código de produção. | Não medido | — |

### Render, RHI e Performance

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 61 | OpenGL deve ser estabilizado antes de qualquer feature nova de render avançado. | Parcial | Imagem e janela corretas no build de 23/12, com teste. Ainda sem tempo de GPU e com cerca de metade do FPS do Vulkan |
| 62 | Todo path de render deve ter um modo “debug visualization”. | Não medido | — |
| 63 | Frame time do editor em cena vazia deve ser < 4 ms no hardware de referência. | Não medido | Nunca medido em cena vazia |
| 64 | Entity Manager GPU deve ter métricas expostas no Profiler. | Não medido | — |
| 65 | Nunca faça sync forçado CPU-GPU em hot path sem medição e justificativa. | Não medido | Há leituras síncronas de textura em `diligent_device.cpp`; o custo não foi medido |
| 66 | Light Prism deve ter um modo “minimal” que desliga features caras automaticamente sob pressão. | Não cumpre | Não há modo mínimo automático sob pressão |
| 67 | Ray Tracing só deve ser default em hardware que realmente o suporte bem. | Não medido | — |
| 68 | Toda textura e buffer deve ter lifetime e ownership claros. | Não medido | — |
| 69 | Shader compilation deve ser cacheada e assíncrona sempre que possível. | Parcial | Há cache próprio de bytecode. Compilação durante o uso ainda aparece (`TOOL-W206`). O cache nativo do Diligent fica desligado porque quebra ao recarregar |
| 70 | O número de draw calls em cenas de teste deve ser monitorado. | Parcial | O Profiler conta e exporta draw calls. Nenhum teste as acompanha |
| 71 | Hi-Z, culling e LOD devem ter toggles independentes e métricas. | Não medido | — |
| 72 | Espelho planar não pode desligar o Entity Manager permanentemente. Isso é regressão de arquitetura. | Cumpre | O espelho planar não desliga mais o `EntityManager`, conferido na leitura do código |
| 73 | SoftRenderer deve ser usado como oracle de correção visual para features novas. | Parcial | Usado no `gpu_test`, não em todo recurso novo |
| 74 | Nunca otimize sem medir primeiro (Profiler + timestamps de GPU). | Parcial | Regra seguida nos planos. Faltam as medições do bloco G |

### Física, Animação e Conteúdo

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 75 | Newtoon deve ter testes de determinismo (mesma seed = mesmo resultado). | Cumpre | `test_newtoon_determinism.cpp`: 600 corpos, 180 passos, poses iguais bit a bit entre execuções e com 1, 3 ou todas as threads. Vale para a mesma máquina e o mesmo executável |
| 76 | glTF deve importar bones, animações e texturas de forma correta antes de qualquer feature nova de animação. | Não cumpre | `gltf.hpp` ignora animações, ossos, texturas embutidas, metálico/rugosidade e oclusão, com aviso |
| 77 | Skinning deve migrar para GPU assim que o pipeline de animação estiver estável. | Não cumpre | Skinning na CPU. Depende da lei 76 |
| 78 | Toda forma de colisão deve ter visualização de debug. | Parcial | Existe "Ver collision shape" por objeto. Nem toda forma foi conferida |
| 79 | LOD de colisão deve ser testado sob carga (muitos objetos). | Não medido | — |
| 80 | O sistema de partículas deve respeitar o espelho planar ou documentar explicitamente a limitação. | Não medido | — |
| 81 | Blueprints e prefabs devem ser serializáveis de forma estável entre versões. | Parcial | A cena tem versão 2. Blueprints e prefabs não foram conferidos |
| 82 | Narrative Controller deve gerar código C++ que passa nos mesmos testes de qualidade do resto da engine. | Não medido | — |
| 83 | Scripts `.tool.cpp` devem ter sandbox de erros (não podem derrubar o editor facilmente). | Parcial | Queda no script é contida. Script preso é avisado (`TOOL-E005`) e a cena é salva, mas o editor precisa fechar |
| 84 | Conteúdo de exemplo (samples) deve ser atualizado sempre que a API pública mudar. | Não medido | — |

### Processo, Build e Responsabilidade

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 85 | O main branch deve estar sempre compilável e com selftest verde. | Parcial | O commit `a0d1326` falha em 3 verificações do Mesh Editor (problema 1); corrigido no `8fe18fb`. Os commits de 22/12 depois das 21:34 não foram testados sozinhos |
| 86 | Commits devem ser atômicos e com mensagens claras (o quê + porquê). | Não cumpre | Commits grandes, com mensagens como "att novas correções". O usuário faz os commits; o agente propõe a mensagem |
| 87 | Use Conventional Commits ou um padrão equivalente. | Não cumpre | Sem padrão de mensagem |
| 88 | Crie tags de versão semântica (mesmo que ainda seja 1.x). | Parcial | Tags `beta` e `beta1.0`, fora do padrão semântico |
| 89 | O script `build_editor.bat/.sh` deve continuar sendo o caminho mais fácil de entrada. | Parcial | Os scripts existem. O `.bat` não foi executado nesta rodada |
| 90 | Documente claramente quais presets CMake são suportados oficialmente. | Cumpre | `COMPILAR.md` separa os presets oficiais (`editor-gpu-dx12` e `asan-msvc`) dos que não têm garantia |
| 91 | Linux e macOS devem ser pelo menos “compila e roda o núcleo” em no máximo 6 meses. | Não medido | Impossível conferir nesta máquina |
| 92 | Toda dívida técnica grande deve ter um item no plano 14 (ou sucessor) com data alvo. | Parcial | As dívidas estão no plano 14; a do Newtoon e a dos outros arquivos grandes só entraram em 23/12 (ordem 13). As datas da tabela abaixo são proposta |
| 93 | Você é o único mantenedor. Portanto, proteja seu tempo: diga não para features que não servem aos pilares. | Do usuário | — |
| 94 | Meça seu próprio progresso semanalmente com métricas concretas (testes passando, arquivos quebrados, frame time, bugs críticos). | Parcial | Este documento é a primeira medição |
| 95 | Nunca prometa datas públicas sem buffer de 40%. | Do usuário | — |

### Documentação, Visibilidade e Legado

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 96 | O README principal deve ser excelente em português e ter uma versão forte em inglês. | Cumpre | `README.md` e `README_EN.md`, conferidos em 23/12 |
| 97 | Toda feature importante deve ter um parágrafo de documentação + um exemplo mínimo. | Não medido | — |
| 98 | Crie um vídeo curto (60–90 segundos) a cada milestone mostrando o que melhorou. | Do usuário | Nenhum vídeo no repositório |
| 99 | Mantenha o BOOK.md e o CHANGELOG atualizados. | Parcial | BOOK, CHANGELOG e README em dia em 23/12. O livro (`Engine_Book.docx`) ainda descreve o som antigo |
| 100 | Trate a ToolEngine como um produto de engenharia, não apenas como um experimento pessoal. | Do usuário | — |

### Concorrência, Threads e Determinismo

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 101 | Todo acesso a dados compartilhados entre threads deve ser explicitamente documentado e protegido. | Não medido | — |
| 102 | Nenhum sistema pode assumir que está rodando na main thread sem declarar isso. | Não medido | — |
| 103 | Operações de física e de culling GPU devem ter modo determinístico (mesma seed = mesmo resultado). | Não medido | — |
| 104 | Race conditions descobertas devem gerar teste de regressão que force a condição. | Não medido | — |
| 105 | O pool de threads persistente deve ter métricas de utilização e tempo de fila. | Não cumpre | O pool de threads não expõe uso nem tempo de fila |
| 106 | Nunca faça `join` ou `wait` em hot path sem medição prévia. | Não medido | — |
| 107 | Jobs longos devem ser canceláveis e reportar progresso. | Não medido | — |
| 108 | Dados que atravessam fronteiras de thread devem ser copiados ou usar handles thread-safe. | Não medido | — |
| 109 | O EventBus deve declarar claramente se é thread-safe ou single-threaded. | Cumpre | `events.hpp` declara: uma thread só, sem trava |
| 110 | Toda feature que usa paralelismo deve ter um modo “single-thread only” para debug. | Parcial | `TOOL_THREADS=1` limita `parallelFor` e o rasterizador da CPU; `Core.SingleThread` testa o núcleo assim. Tarefas em segundo plano ainda usam thread própria |

### Asset Pipeline e Conteúdo

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 111 | Todo formato de asset deve ter versão e caminho de migração documentado. | Parcial | Cena com versão. Os outros formatos não foram conferidos |
| 112 | Importadores (glTF, OBJ, etc.) devem falhar de forma clara e recuperável, nunca crashar o editor. | Parcial | FBX e glTF têm limites e erro claro. `.obj` funciona, mas `kindOf()` não o reconhece |
| 113 | Assets corrompidos ou incompletos não podem derrubar o editor. | Parcial | Há limites e fuzzing. Faltam casos corrompidos para todos os formatos |
| 114 | O pipeline de assets deve ser idempotente (rodar duas vezes produz o mesmo resultado). | Não medido | — |
| 115 | Texturas e meshes devem ter validação de tamanho e formato na importação. | Parcial | Malhas têm limite. Texturas não foram conferidas |
| 116 | Hot-reload de assets deve ser seguro e não vazar memória. | Não medido | — |
| 117 | Todo asset de exemplo nos samples deve continuar funcionando após mudanças de API. | Não medido | — |
| 118 | O sistema de pacotes (.tpak) deve ter verificação de integridade (hash). | Cumpre | `.tpak` com SHA-256 por entrada e da tabela |

### Experiência do Desenvolvedor (DX) e Produtividade

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 119 | O tempo desde “abrir o projeto” até “ver uma cena rodando” deve ser medido e reduzido continuamente. | Não medido | Sem número atual |
| 120 | Mensagens de erro do editor devem ser acionáveis (dizer o que fazer, não só o que falhou). | Não medido | — |
| 121 | Compile incremental do editor e dos scripts `.tool.cpp` deve ser prioridade alta. | Parcial | O editor ainda é uma unidade enorme. Lotes E1 a E5 |
| 122 | O Profiler deve mostrar não só tempo, mas também contadores de alocação e draw calls. | Parcial | Mostra tempo e draw calls. Falta alocação |
| 123 | Todo comando do console deve ter ajuda integrada (`help comando`). | Cumpre | `help <comando>` em `console_cmd.hpp` |
| 124 | O selftest deve poder rodar em modo “rápido” (subset) e “completo”. | Cumpre | Completo: `--selftest`. Rápido: `--selftest-suite <parte>` roda uma das sete partes com um editor novo |
| 125 | Mudanças que aumentam o tempo de compile do núcleo em mais de 15% precisam de justificativa. | Não medido | — |
| 126 | O editor deve ter um modo “safe mode” que desliga features experimentais. | Não cumpre | Não existe |
| 127 | Documentação de API deve ser gerada ou verificada automaticamente sempre que possível. | Não cumpre | Não existe |
| 128 | O fluxo “criar projeto → salvar → reabrir → continuar” deve ser testado em todo release. | Não medido | Sem roteiro de versão que exija o teste |

### Robustez, Segurança e Recuperação

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 129 | Nenhum input externo (arquivo, rede, script, MCP) pode ser confiado sem validação. | Parcial | MCP confinado ao projeto, com lista de extensões. Sem revisão completa |
| 130 | O canal MCP e o pipe nomeado devem ter limites estritos de tamanho e timeout. | Parcial | O pipe tem limite de tamanho e de inatividade. A ponte MCP espera no máximo 11 minutos por pedido (`kReplyTimeoutMs`, em `mcp_bridge.hpp`) |
| 131 | O editor deve sobreviver a scripts `.tool.cpp` que crasham ou entram em loop infinito (com watchdog). | Parcial | Queda é contida. Laço infinito é avisado em 5 s, com a cena salva, mas não é interrompido |
| 132 | Alocações que falham devem ser tratadas; nunca assuma que `new` sempre funciona. | Não medido | — |
| 133 | Estados inválidos detectados em runtime devem ser reportados com `TOOL-Exxx` e, se possível, recuperados. | Parcial | Existe em várias áreas, sem medição |
| 134 | Serialização deve ser resiliente a campos novos e campos removidos (forward/backward compatibility básica). | Parcial | Campo ausente usa o padrão. Versão futura não foi testada |
| 135 | O sistema de device lost deve ser testado sob condições reais (TDR, remoção de GPU, etc.). | Parcial | Remoção forçada em D3D12 e erro simulado em Vulkan. Nenhum TDR real |
| 136 | Nunca engula exceções silenciosamente em código de produção. | Cumpre (automático) | `check_laws.py` em 26/12/2026: `136: 0` (0 ocorrências em código de produção) |

### Sustentabilidade Solo e Longo Prazo

| Lei | Enunciado | Situação | Evidência |
|---:|---|---|---|
| 137 | Você deve ter um “Definition of Done” pessoal escrito e revisado trimestralmente. | Parcial | Lei 1 e seção 2 do plano 14. Falta marcar a revisão trimestral |
| 138 | Reserve tempo explícito (ex: 20% do ciclo) apenas para redução de dívida técnica. | Do usuário | — |
| 139 | Se uma decisão técnica só faz sentido se você continuar sozinho para sempre, documente o risco de bus factor = 1. | Do usuário | O risco de um só mantenedor existe e não está documentado em outro lugar |
| 140 | Meça não só o progresso da engine, mas também sua própria energia e ritmo. Burnout é a maior ameaça a projetos solo ambiciosos. | Do usuário | — |
