# Bugcout: contagem de bugs da ToolEngine

Todos os bugs encontrados e tratados que têm registro no projeto, um por linha, em uma frase. Criado em 24/12/2026 a pedido do João.

## 1. Números

<!-- numeros: inicio -->

| Medida | Valor |
|---|---:|
| **Bugs identificados** | **472** |
| **Bugs corrigidos** | **435** (92,2%) |
| Corrigidos em parte | 19 |
| Abertos | 18 |
| Antigos, a reconferir | 0 |
| Suspeitas sem prova (fora da conta) | 12 |
| **Taxa de ocorrência por dia de trabalho** | **10,3** (46 dias com commit) |
| **Taxa de ocorrência a cada 100 commits** | **139,2** (339 commits) |

### Por área

| Área | Identificados | Corrigidos | Parciais | Abertos | A reconferir | Taxa de correção |
|---|---:|---:|---:|---:|---:|---:|
| Editor e UI | 109 | 105 | 2 | 2 | 0 | 96,3% |
| Render | 91 | 84 | 0 | 7 | 0 | 92,3% |
| Scripts e Narrative | 60 | 55 | 2 | 3 | 0 | 91,7% |
| Física | 47 | 42 | 3 | 2 | 0 | 89,4% |
| Cena e arquivos | 45 | 45 | 0 | 0 | 0 | 100,0% |
| Testes e build | 37 | 33 | 1 | 3 | 0 | 89,2% |
| Light Prism e RT | 27 | 27 | 0 | 0 | 0 | 100,0% |
| Partículas | 11 | 11 | 0 | 0 | 0 | 100,0% |
| Editor | 6 | 4 | 2 | 0 | 0 | 66,7% |
| Exportação | 6 | 6 | 0 | 0 | 0 | 100,0% |
| Sprite Editor | 6 | 6 | 0 | 0 | 0 | 100,0% |
| Cena | 5 | 0 | 5 | 0 | 0 | 0,0% |
| Android | 4 | 0 | 3 | 1 | 0 | 0,0% |
| Importação | 3 | 3 | 0 | 0 | 0 | 100,0% |
| Interface | 2 | 2 | 0 | 0 | 0 | 100,0% |
| Jogos 2D | 2 | 2 | 0 | 0 | 0 | 100,0% |
| Som | 2 | 2 | 0 | 0 | 0 | 100,0% |
| Animação | 2 | 2 | 0 | 0 | 0 | 100,0% |
| Canvas | 2 | 2 | 0 | 0 | 0 | 100,0% |
| Script | 1 | 0 | 1 | 0 | 0 | 0,0% |
| Narrative | 1 | 1 | 0 | 0 | 0 | 100,0% |
| World Builder | 1 | 1 | 0 | 0 | 0 | 100,0% |
| Física 2D | 1 | 1 | 0 | 0 | 0 | 100,0% |
| Mesh Editor | 1 | 1 | 0 | 0 | 0 | 100,0% |

### Por período

| Período | Identificados | Corrigidos | Parciais | Abertos | A reconferir | Taxa de correção |
|---|---:|---:|---:|---:|---:|---:|
| Versões 0.4 a 1.0 | 91 | 91 | 0 | 0 | 0 | 100,0% |
| 2026-12 | 381 | 344 | 19 | 18 | 0 | 90,3% |

<!-- numeros: fim -->

## 2. Como ler

- **Identificado:** comportamento errado registrado em algum documento do projeto. Recurso que falta, arquivo grande e lentidão sem defeito não entram.
- **A reconferir:** o registro antigo dizia que estava aberto, e ninguém voltou para olhar. Pode já ter sido resolvido. Não conta como corrigido.
- **Suspeita:** hipótese sem prova. Fica fora da conta.
- **Taxa de ocorrência:** bugs identificados divididos pelos dias em que houve commit, e a cada 100 commits.

**O que estes números não dizem:**

- A contagem vem do CHANGELOG, dos planos, dos processos do Juiz e dos pareceres do Flow. Bug corrigido sem registro não aparece, então o total real é maior.
- As versões 0.4 a 0.7 entraram no Git no mesmo dia, por isso não há taxa por versão.
- Dezembro tem mais bugs em parte porque os testes e as revisões passaram a procurar mais.
- "Corrigido" é o que o registro afirma. Nem toda correção antiga foi testada de novo.

## 3. Como manter

Bug novo: uma linha na seção 4, com o próximo número livre. Bug corrigido: a linha vai para a seção 6 e o estado muda; o número não muda. Depois, atualize a contagem:

```powershell
python tools/docs/bugcout.py
```

## 4. Abertos e corrigidos em parte

| Nº | Data ou versão | Área | O bug em uma frase | Estado | Origem |
|---|---|---|---|---|---|
| BUG-385 | 2026-12-28 | Render | [P1] (`A2` / `968dc0f`) Latência `p99` travada em ~8,3–8,9 ms no Vulkan mesmo com CPU livre (sincronização/pacing; `Flush()` pós-`Present` é obrigatório por `TOOL-E150`). **30/12:** segue acima da meta (mediana de 8,0 ms; faixa de 5,2 a 12,6). Os mesmos picos aparecem no D3D12, com o quadro inteiro cerca de 2x mais lento; causa não provada. | Aberto | [Processo 088](../processos/088_VULKAN_P99_RAM_E_ABERTURA.md) |
| BUG-386 | 2026-12-28 | Render | [P1] (`A3` / `968dc0f`) Consumo de RAM +108 MB no boot do editor vazio em Vulkan (359 MB) comparado ao D3D12 (251 MB). **30/12:** o padrão de 32 MB não valia, porque o CMake forçava 64. Corrigido: 357 → 315 MB na cena de teste (D3D12: 256). Meta de 280 não atingida. | Aberto | [Processo 088](../processos/088_VULKAN_P99_RAM_E_ABERTURA.md) |
| BUG-387 | 2026-12-28 | Editor e UI | [P1] (`A9` / `Q-162` / `968dc0f`) 2º quadro de abertura leva ~655 ms com ~276 ms sem zona de profiler e `Q-162` (GPU 2–4x mais lenta por alguns quadros em vista recém-aberta). **30/12:** 421 a 435 ms no Vulkan e 474 a 499 no D3D12. Com os mapas de sombra criados em paralelo, 291 a 334 ms no Vulkan ([processo 107](../processos/107_ARCH_SEGUNDO_QUADRO_E_RAM.md)). Meta de 250 não atingida. | Aberto | [Processo 088](../processos/088_VULKAN_P99_RAM_E_ABERTURA.md) |
| BUG-408 | 2026-12-30 | Testes e build | [P1] `tool_tests` cai com `0xc0000409` na CI do GitHub. Causa provável corrigida (exceção ao varrer pasta em `test_narrative.cpp`), mas não reproduzida aqui: só fecha com uma execução verde na CI. | Aberto | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-425 | 2026-12-30 | Física | O componente `Projectile` constava como concluído, mas no Play não dispara, não detecta acerto (`editor_play.cpp:458` responde sempre "não") e não desenha os tiros do depósito. Lido no código. | Aberto | [Processo 115](../processos/115_COMPONENTE_PROJECTILE.md) |
| BUG-434 | 2026-12-30 | Scripts e Narrative | No C++ gerado, `savepoint` não salvava (só guardava um número que ninguém lia) e `create` rodava no início do jogo em vez de rodar quando o objeto nasce. Agora quem gera recebe um aviso e o `create` não roda fora de hora; **os dois continuam sem funcionar no C++**, só no grafo. | Parcial | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-436 | 2026-12-30 | Scripts e Narrative | Pedidos de script falhavam sem aviso com código: `particles`, `show`, `color` e `material` num objeto sem o componente, texto do Canvas cortado em 63 bytes, `spriteSet` com campo inexistente e eventos em cadeia demais. Achado pelo Seeker. Agora avisam com S006, S011, S016, S017 e S018. Compilado; sem teste que cubra o caso inteiro. | Aberto | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-437 | 2026-12-30 | Scripts e Narrative | Evento emitido pelo Narrative no último quadro de um Play podia chegar aos scripts no Play seguinte, se a cena nova não tivesse grafo: a fila só era limpa depois da saída antecipada de `startNarrative`. Achado ao corrigir o BUG-426. Compilado; sem teste que cubra o caso inteiro. | Aberto | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-439 | 2026-12-30 | Render | [P1] O autoteste `rt` caiu com falha de segmentação (código 139) no D3D12, depois de 50 verificações certas, logo após "DXR e Light Prism rodam juntos". Visto uma vez, na build das 21:55; causa não investigada ainda. | Aberto | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-442 | 2026-12-31 | Render | [P0] Reflexos e GI por ray tracing de hardware sombreavam com a direção do raio no lugar da normal da superfície, em todos os objetos. Mesmo sintoma do BUG-040 e do BUG-379, fechados sem que alguém preenchesse o `triOffset`. Provado em 31/12: com a normal antiga o teste erra 188 de 255; com o conserto, no máximo 3. | Corrigido | [Processo 121](../processos/121_EMERGENCIA_AUDITORIAS_EXTERNAS.md) |
| BUG-444 | 2026-12-31 | Scripts e Narrative | Chamada de script dentro de outra desligava o vigia da chamada de fora. Sem caminho conhecido que chegue lá hoje. Provado em 31/12: o teste novo falha com o vigia antigo e passa com o novo. | Corrigido | [Processo 121](../processos/121_EMERGENCIA_AUDITORIAS_EXTERNAS.md) |
| BUG-443 | 2026-12-31 | Editor e UI | Dado arrastado para a Hierarchy que não fosse um id fechava o editor (`std::stoull`). Conserto escrito, falta provar. | Aberto | [Processo 121](../processos/121_EMERGENCIA_AUDITORIAS_EXTERNAS.md) |
| BUG-445 | 2026-12-31 | Render | Com GI por DXR ligado, qualquer objeto em movimento fazia a engine varrer a cena inteira a cada quadro: 5 ms com 10 mil objetos. Achado no FPS de teste. Conserto escrito, com autoteste; falta provar. | Aberto | [Processo 121](../processos/121_EMERGENCIA_AUDITORIAS_EXTERNAS.md) |
| BUG-446 | 2026-12-31 | Render | A assinatura das sombras locais refazia a conta de todos os objetos para cada luz: 4 ms com 10 mil objetos. Provado em 31/12: de 4,4 para 1,7 ms na cena Rua; autotestes de assinatura passam. | Corrigido | [Processo 121](../processos/121_EMERGENCIA_AUDITORIAS_EXTERNAS.md) |
| BUG-447 | 2026-12-31 | Cena | Desligar um objeto por script ou pelo Narrative não desligava os filhos: 400 zumbis "desligados" continuavam na física e no desenho. Teste novo `checkActiveTree`; falta rodar no editor compilado. | Parcial | [Plano 025](../arch/025_MULTIDAO_A_PARTIR_DE_UM_MOLDE.md) |
| BUG-448 | 2026-12-31 | Física | O ragdoll procurava cada corpo na lista inteira e refazia a pose de mundo várias vezes por quadro. Com 400 zumbis de pé custava metade da CPU. Teste novo `checkRagdollPair`; falta medir depois do conserto. | Parcial | [Plano 025](../arch/025_MULTIDAO_A_PARTIR_DE_UM_MOLDE.md) |
| BUG-449 | 2026-12-31 | Cena | Criar um objeto com nome repetido lia todos os nomes da cena a cada tentativa: o custo crescia com o quadrado do número de cópias. | Parcial | [Plano 025](../arch/025_MULTIDAO_A_PARTIR_DE_UM_MOLDE.md) |
| BUG-450 | 2026-12-31 | Física | Bonecos animados encostados geravam par de contato entre todas as peças, sem que nada se movesse com isso. Numa horda amontoada a física passava de 5,7 para 43 ms. Teste em `test_newtoon_kinematic`; falta medir. | Parcial | [Processo 124](../processos/124_HORDA_NIVEL_DE_DETALHE.md) |
| BUG-451 | 2026-12-31 | Cena | A cópia de um boneco com lista de membros procurava os nomes do original, e a junta copiada prendia no original. Teste `TestCopyPointsToItsOwnParts`. | Parcial | [Plano 025](../arch/025_MULTIDAO_A_PARTIR_DE_UM_MOLDE.md) |
| BUG-452 | 2026-12-31 | Script | Procurar um objeto pelo nome refazia o índice inteiro a cada nascimento ou morte: 7,3% do quadro com 400 zumbis. Teste `test_script_name_index`. | Parcial | [Processo 124](../processos/124_HORDA_NIVEL_DE_DETALHE.md) |
| BUG-453 | 2026-12-31 | Editor | Uma falha da GPU gravava a API de CPU nas preferências, e o editor passava a abrir sempre nela. Agora procura uma GPU sozinho. | Parcial | [Mudanças](CHANGELOG.md) |
| BUG-454 | 2026-12-31 | Física | "Auto (from mesh)" envolve todo modelo importado numa caixa: tiros batem no vão do poste e o jogador pisa no ar. Relatado pelo João. | Aberto | [Plano 030](../arch/030_COLISAO_PELA_MALHA_E_PERSONAGEM.md) |
| BUG-455 | 2026-12-31 | Editor | Com o Play ligado e a aba Scene aberta, o Canvas aparece igual ao do jogo, mas o clique seleciona um objeto em vez de apertar o botão. Reproduzido no editor das 15:26. Conserto escrito: o Play pedido pela pessoa abre a aba Game (opção em Settings > Interface). Autoteste `runClickActionChecks`; falta compilar e ver na tela. | Parcial | [Plano 047](../flow/047_BOTAO_COM_ACOES.md) |
| BUG-456 | 2026-12-31 | Física | O casco convexo descartava as faces estreitas de peças finas (chapa, placa, haste): o corpo ficava aberto de lado. De 100 caixas finas medidas, 34 saíam erradas; com o conserto, 15, que ganham uma face a mais. Teste `hull_of_a_thin_box_keeps_its_six_sides` falhava antes. | Parcial | [Plano 030](../arch/030_COLISAO_PELA_MALHA_E_PERSONAGEM.md) |
| BUG-457 | 2026-12-31 | Scripts e Narrative | `loadScene` com fade não troca de cena nem avisa: só prepara. O nome enganou quem escreveu os três scripts do FPS, e nenhum botão trocava de cena. Scripts corrigidos; a engine continua calada. | Aberto | [Plano 047](../flow/047_BOTAO_COM_ACOES.md) |
| BUG-458 | 2026-12-31 | Scripts e Narrative | O Animator tem gatilhos e parâmetros, mas nada no jogo conseguia mudá-los: a troca de animação por gatilho nunca acontecia. Ação `play_animation` escrita para botão, componente Actions e Narrative; falta compilar e ver na tela. | Parcial | [Plano 047](../flow/047_BOTAO_COM_ACOES.md) |
| BUG-459 | 2026-12-31 | Testes e build | Os testes vinham sendo rodados pelo `ctest` direto: o histórico `out/test_history.json` não existia, nenhum mapa de resultado era gerado, e os cenários de ECS, ECS com física e World Builder dentro do editor ficavam de fora. | Aberto | [Testes](TESTES.md) |
| BUG-460 | 2026-12-31 | Testes e build | `test_console_features.cpp` não compilava: a função nova usava um apelido declarado só dentro do `main`. Conserto escrito e conferido na cópia; falta a build. | Parcial | [Testes](TESTES.md) |
| BUG-461 | 2026-12-31 | Cena | Ler JSON é lento demais: 668 ms na cena Rua (3,7 MB), contra 152 ms do Python. Cada valor criava um mapa vazio no heap, e toda lista que crescia era copiada em vez de movida. Conserto na cópia: cerca de 115 ms, mesma saída byte a byte; falta a build. | Parcial | [Plano 032](../arch/032_FORMATO_DOS_ARQUIVOS.md) |
| BUG-462 | 2026-12-31 | Android | O jogo caía no primeiro desenho: o DiligentCore deixava lixo nos ponteiros que o Vulkan manda ignorar, e o driver do emulador os lia. Patch `descriptors`. Não testado em aparelho. | Parcial | [Plano 30](../planos/30_PLANO_EXPORTACAO_ANDROID.md) |
| BUG-463 | 2026-12-31 | Android | A GPU era abandonada e o jogo caía para a CPU quando o driver não tem memória com cache para leitura. Patch `readback`; no emulador a placa foi mantida. | Parcial | [Plano 30](../planos/30_PLANO_EXPORTACAO_ANDROID.md) |
| BUG-464 | 2026-12-31 | Android | Os arquivos da Light Prism não eram achados dentro do APK, e a imagem saía girada no Vulkan. Consertos escritos; a imagem ainda precisa ser conferida. | Parcial | [Plano 30](../planos/30_PLANO_EXPORTACAO_ANDROID.md) |
| BUG-465 | 2026-12-31 | Cena | Objeto que perdia o Level of Detail durante o Play ficava com o corte de longe (sombra, som e script) até o Stop. Achado pelo Juiz. Testes em `checkDetailLevel`; falta rodar no editor compilado. | Parcial | [Processo 124](../processos/124_HORDA_NIVEL_DE_DETALHE.md) |
| BUG-466 | 2026-12-31 | Editor e UI | A largura da barra da Scene repetia a lista de botões à mão e esquecia o "Canvas"; e botão só com ícone ficava 5 px fora do centro. Falta ver na tela. | Parcial | [Processo 125](../processos/125_BOTOES_ICONES_E_CABECALHOS.md) |
| BUG-467 | 2026-12-31 | Render | Bloco de shader desconhecido (arquivo de versão mais nova) vira "Constante" sem aviso. Ainda não corrigido. | Aberto | [Plano 044](../flow/044_NOS_DE_SHADER_DOS_RECURSOS.md) |
| BUG-468 | 2026-12-31 | Android | Os perfis gráficos do Android (escala, sombras, luzes, sem RT) eram salvos e mostrados em Settings, mas nenhum código do jogo os lia: o APK rodava com os gráficos do PC em 2400x1080. Achado depois de o João avisar que o APK estava lento até no Treino. Ainda não provado que é a única causa. | Aberto | [Plano 30](../planos/30_PLANO_EXPORTACAO_ANDROID.md) |
| BUG-469 | 2026-12-31 | Testes e build | Quatro programas de teste (abertura e exportação, widgets nativos, configuração e registro de animação da SpriteUI; 113 verificações) passavam sem verificar nada: usavam `assert`, que o Release apaga com `NDEBUG`. Conserto em andamento, com uma regra que reprova teste assim. | Aberto | [Testes](TESTES.md) |
| BUG-470 | 2026-12-31 | Editor e UI | A Malus aparecia duas vezes ao abrir: logo preto e branco na abertura e colorido no carregamento. Agora é um desenho só, colorido. Escrito na cópia; falta a build e ver na tela. | Parcial | [Processo 125](../processos/125_BOTOES_ICONES_E_CABECALHOS.md) |
| BUG-471 | 2026-12-31 | Render | Quadrado branco nos primeiros tiros: a imagem de um sprite só começava a carregar no primeiro uso e, até ficar pronta, a engine desenhava o quadro sem imagem. Visto pelo João no FPS. Conserto em andamento. | Aberto | [Processo 119](../processos/119_FPS_COMO_REFERENCIA.md) |
| BUG-472 | 2026-12-31 | Render | Sangue do tiro sem realismo (preset `blood_hit` e a mancha). Reprovado pelo João no FPS; já tinha sido refeito uma vez. Falta olhar na tela e refazer. | Aberto | [Processo 119](../processos/119_FPS_COMO_REFERENCIA.md) |

## 5. Antigos, a reconferir

| Nº | Data ou versão | Área | O bug em uma frase | Estado | Origem |
|---|---|---|---|---|---|

## 6. Corrigidos

| Nº | Data ou versão | Área | O bug em uma frase | Estado | Origem |
|---|---|---|---|---|---|
| BUG-422 | 2026-12-30 | Scripts e Narrative | O bloco Emit do Narrative ignora o campo `target` durante o Play: todos os scripts recebem o evento (`narrative.hpp:213`). O C++ gerado do mesmo bloco respeita o alvo (`narrative_codegen.hpp:341`). Achado pelo Flow, conferido por leitura; Conserto escrito (30/12). **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-423 | 2026-12-30 | Scripts e Narrative | `Editor::sendEvent` descartava sem aviso o evento com mais de 64 caracteres (`scene_logic.cpp`). Fere a lei 136. Agora avisa com `TOOL-S015`; autoteste em `selftest_scene_flow.hpp`. A outra metade do relato (fila do objeto cheia com 64) não perde nada: a entrega é direta e só os testes leem essa fila. **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-424 | 2026-12-30 | Scripts e Narrative | O C++ gerado a partir do Narrative compara e soma numa cópia própria da variável (`gState.v_*`, `narrative_codegen.hpp:186`, `:338` e `:490`) e nunca lê o valor atual. Variável mudada por um script não é vista, e a soma seguinte grava por cima dela. No Play do editor, o grafo vê. Lido no código, não reproduzido. Conserto escrito (30/12). **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-426 | 2026-12-30 | Scripts e Narrative | A batida física não chega ao bloco `collision` do grafo no Play: `deliverContacts` (`editor_scripts.cpp`) entrega só aos scripts. No C++ gerado, chega. Lido no código, não reproduzido. Conserto escrito (30/12): o contato vai ao bloco, com campo de objeto no Inspector. **Provado** na build das 01:39 de 31/12. | Corrigido | [Plano dos blocos](../flow/021_BLOCOS_DA_SINTAXE_INTUITIVA.md) |
| BUG-427 | 2026-12-30 | Scripts e Narrative | O C++ gerado ignora o modo do bloco `trigger` (uma vez ou várias): `narrative_codegen.hpp` nunca lê `mode`. No Play, o grafo respeita. Lido no código, não reproduzido. Conserto escrito (30/12). **Provado** na build das 01:39 de 31/12. | Corrigido | [Plano dos blocos](../flow/021_BLOCOS_DA_SINTAXE_INTUITIVA.md) |
| BUG-428 | 2026-12-30 | Física | Raycast 2D não achava nada quando o mundo 2D estava parado (só chão e paredes), e via a posição antiga de uma parede movida por script. O passo parado saía antes de montar as formas. Achado pelo autoteste `queries`; conserto escrito em `newtoon_2d.hpp`, teste `raycast_2d_sees_a_world_at_rest` O Juiz achou o caso do quadro sem passo fixo, também corrigido. **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 111](../processos/111_PROXIMA_LEVA_SOM_CONSULTAS_E_BIBLIOTECAS.md) |
| BUG-429 | 2026-12-30 | Interface | O Canvas avisava TOOL-W171 ("variável não existe") no primeiro quadro da cena, antes do `ON_START` que cria a variável. Visto no Pong ao trocar de cena. Conserto escrito em `fx.hpp`, teste `canvas_unknown_variable_warns_once`. **Provado** na build das 01:39 de 31/12. | Corrigido | [Diário do Pong](../finalizados/flow/017_DIARIO_CRIACAO_PONG_3D.md) |
| BUG-430 | 2026-12-30 | Scripts e Narrative | TOOL-W019 reclamava de `static` marcado com `//[visible]`, a forma que a própria ajuda ensina. Conserto escrito em `script_compiler.hpp`, teste em `test_splash_and_export_name.cpp` O Juiz achou o caso do `static` dentro da função, também corrigido. **Provado** na build das 01:39 de 31/12. | Corrigido | [Diário do Pong](../finalizados/flow/017_DIARIO_CRIACAO_PONG_3D.md) |
| BUG-431 | 2026-12-30 | Interface | Texto do botão do Canvas era sempre preto, ilegível em botão escuro. Agora escolhe preto ou branco pelo contraste. Conserto escrito em `canvas_paint.hpp`, teste em `test_canvas_radius.cpp`. **Provado** na build das 01:39 de 31/12. | Corrigido | [Diário do Pong](../finalizados/flow/017_DIARIO_CRIACAO_PONG_3D.md) |
| BUG-432 | 2026-12-30 | Scripts e Narrative | O C++ gerado trava o bloco `onvar` depois do primeiro disparo mesmo no modo `reactivable`, e ignora a histerese; no Play do editor ele rearma. Achado ao corrigir o BUG-427, por leitura. Conserto escrito (30/12) junto com `group`, que o C++ também ignorava. **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-433 | 2026-12-30 | Scripts e Narrative | [P1] No C++ gerado, o bloco `delay` nunca terminava depois de `start`, `trigger`, `onvar`, `input` ou `timer`: a espera só somava tempo no quadro do disparo (`dt = 0` no Start). Achado pelo Arch, conferido no código. Conserto escrito em `narrative_codegen.hpp`, testes `codegen_delay_keeps_waiting_after_start` e `narrative timing parity`. **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-435 | 2026-12-30 | Scripts e Narrative | `destroy(segundos)` guardava o nome do objeto. Se ele sumia antes e outro com o mesmo nome nascia, o novo era apagado. Achado pelo Seeker, conferido no código. Conserto escrito em `editor_scripts.cpp`, com autoteste. **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-438 | 2026-12-30 | Física | O Inspector oferece cinco colisores, mas a leitura da cena só aceitava três: cilindro e cápsula viravam esfera ao reabrir. Conserto escrito em `scene_io_physics.hpp`, autoteste em `selftest_scripts.hpp`. **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-440 | 2026-12-30 | Render | Desligar um efeito por script ou pelo Narrative congelava no ar as partículas que já tinham nascido, em vez de deixá-las terminar. Achado pelo João jogando o FPS, causa em `fx_particles.cpp` (e o mesmo no mundo ECS). Conserto aplicado no código (30/12), com testes em `test_particles.cpp` e `selftest_play_queries.hpp`. **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-441 | 2026-12-31 | Narrative | No Play, quando uma variável mudada pelo jogo disparava um gatilho que alterava outra variável, a sincronização apagava a alteração com o valor antigo do mesmo quadro (`tickNarrative`). Achado pelo teste de paridade entre o grafo e o C++ gerado. Conserto aplicado. **Provado** na build das 01:39 de 31/12. | Corrigido | [Processo 113](../processos/113_SINTAXE_INTUITIVA.md) |
| BUG-411 | 2026-12-30 | Scripts e Narrative | Ações do Narrative (`setPos`, `setRot`, `setScale`, `getParam`, `move`, `ui_show`, `particles_on` e outras) funcionavam no Play do editor, mas no código C++ gerado viravam só uma linha de log; o bloco `move` gerava posição absoluta. **Corrigido** com a ABI de script 11. Testes `narr_codegen_*`, `Editor.NarrativeModel` e autoteste que gera, compila e roda o script (`setScale`, `move`, `getParam`). Canvas e partículas são conferidos só no texto gerado. | Corrigido | [Processo 105](../finalizados/105_FLOW_NARRATIVE_CODIGO_IGUAL_AO_PLAY.md) |
| BUG-416 | 2026-12-30 | World Builder | [P0] Limpar a cidade apagava um objeto dormente do usuário preso a uma peça dela e deixava peças dormentes na cena. **Corrigido** com `World::eachAlive`. Teste em `selftest_dormant.hpp`, que falhou com o código antigo e passa com o novo. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-417 | 2026-12-30 | Cena e arquivos | [P1] Gerar um mapa de chunks novo deixava na cena os chunks dormentes do mapa anterior. **Corrigido** com `World::eachAlive`. Teste em `selftest_dormant.hpp`, que falhou com o código antigo e passa com o novo. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-418 | 2026-12-30 | Cena e arquivos | Um objeto novo podia receber o mesmo nome de um objeto dormente. **Corrigido** com `World::eachAlive`. Teste em `selftest_dormant.hpp`, que falhou com o código antigo e passa com o novo. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-419 | 2026-12-30 | Editor e UI | Apagar uma camada de render não limpava os objetos dormentes; a contagem de objetos por tag também os ignorava. **Corrigido** com `World::eachAlive`. Teste em `selftest_dormant.hpp`, que falhou com o código antigo e passa com o novo. A contagem por tag não tem teste próprio. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-420 | 2026-12-30 | Testes e build | O bot de varredura (`mge_bot.py hotspots`) dizia que nenhuma função passava de 80 linhas; eram 108 só em produção. Ele chamava o contador sem informar arquivo nenhum. O comando `scan` também regravava o BUGCOUT durante a varredura. O teste do bot falhou com o código antigo e passa com o novo. | Corrigido | [LAWANDORDER](LAWANDORDER.md) |
| BUG-421 | 2026-12-30 | Testes e build | O bot de varredura respondia errado ou pela metade sem avisar: não procurava na LightPrism, na Newtoon nem na PrincipiaSound; a cadeia de chamadas mostrava uma chamada por arquivo; as contagens de busca paravam no limite; tipos aninhados e com herança `final` se confundiam; arquivos novos ficavam fora da conferência; e dívida antiga reprovava qualquer mudança. O teste novo `test_bot_truth.py` falhou em 17 de 19 pontos com o código antigo e passa em todos. | Corrigido | [LAWANDORDER](LAWANDORDER.md) |
| BUG-413 | 2026-12-30 | Cena e arquivos | [P0] Apagar um objeto pelo comando `obj.delete` mantendo os filhos apagava junto os filhos dormentes (achado do Seeker). **Corrigido:** esses percursos usam `World::eachAlive`. Teste em `selftest_mcp_cmds.hpp`, que falha com o código antigo e passa com o novo. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-414 | 2026-12-30 | Scripts e Narrative | [P1] Apagar um objeto podia remover o arquivo de script ainda usado por um objeto dormente, se o script fosse o modelo intocado (achado do Seeker). **Corrigido:** esses percursos usam `World::eachAlive`. Teste em `selftest_mcp_cmds.hpp`, que falha com o código antigo e passa com o novo. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-415 | 2026-12-30 | Editor e UI | Apagar camada, ocultar grupo e contar objetos por camada ignoravam os objetos dormentes (achado do Seeker). **Corrigido:** esses percursos usam `World::eachAlive`. Teste em `selftest_mcp_cmds.hpp`, que falha com o código antigo e passa com o novo. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-384 | 2026-12-28 | Render | [P0] (`A12` / `968dc0f`) Pixel não-determinístico (`x=786, y=368`) na vista `Scene` entre execuções idênticas. **30/12:** vista `Scene` idêntica, byte a byte, em 60 execuções do editor (dois projetos, Vulkan 20+20 e D3D12 10+10). Corrigida a ordem de desenho por endereço de memória, causa provável; o pixel original não foi reproduzido antes do conserto. | Corrigido | [Processo 087](../finalizados/087_BUG_384_DETERMINISMO_SCENE.md) |
| BUG-394 | 2026-12-30 | Editor e UI | [P1] Ajustes feitos pelo Configuration Canvas durante o Play ficavam na cena e no projeto depois do Stop. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-395 | 2026-12-30 | Editor e UI | O Reset do Configuration Canvas podia voltar para valores de outro Play ou de outra cena. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-396 | 2026-12-30 | Scripts e Narrative | Objeto com nome começado por `#` ou `id:` (ex.: `#boss`) deixou de ser achado pelo Narrative. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-397 | 2026-12-30 | Scripts e Narrative | Cena que aponta para um grafo do Narrative ausente ou inválido entrava no Play sem nenhum aviso (agora `TOOL-W209`). | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-398 | 2026-12-30 | Cena e arquivos | [P1] Com o streaming por região, objetos dormentes sumiam ou sobravam na cena depois do Stop. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-399 | 2026-12-30 | Cena e arquivos | [P0] Com o streaming por região, salvar a cena apagava do arquivo os objetos dormentes; desfazer, trocar de cena e renomear arquivo também os ignoravam. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-400 | 2026-12-30 | Jogos 2D | `ProjectilePool` reaproveitava um projétil ativo sem invalidar o identificador antigo. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-401 | 2026-12-30 | Scripts e Narrative | Lista de mods podia mudar durante a chamada de um mod e deixar ponteiro inválido (era SUS-010, parte dos mods). | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-402 | 2026-12-30 | Render | `EffectBox` só com névoa não fazia nada. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-403 | 2026-12-30 | Cena e arquivos | A cor da névoa da `EffectBox` não era salva na cena nem aparecia no Inspector. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-404 | 2026-12-30 | Render | Ao ordenar objetos transparentes, a lista de perfis de SSS ficava na ordem antiga. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-405 | 2026-12-30 | Editor e UI | Texto de um Canvas aparecia por cima do Canvas desenhado depois dele (era SUS-012). | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-406 | 2026-12-30 | Editor e UI | A cor A do sol e dos pontos do ciclo aparecia nas janelas, mas não tinha efeito (era SUS-009, parte do sol). | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-407 | 2026-12-30 | Testes e build | [P1] O editor não compilava com `TOOL_WITH_DILIGENT=OFF`, a configuração da CI (conferido em build local: compila e passa 166/166). | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-409 | 2026-12-30 | Testes e build | Os testes do SpriteUI não compilavam desde `2fce00d`: a dica ganhou `moveSlop` e os testes não acompanharam. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-410 | 2026-12-30 | Editor e UI | Configuration Canvas com textos fixos em inglês e botões que podiam ter menos de 24 px. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-412 | 2026-12-30 | Scripts e Narrative | A ação `move` do Narrative ignorava alvo ou vetor inválido sem avisar. | Corrigido | [Processo 104](../processos/104_FECHAMENTO_DOS_BUGS_ABERTOS.md) |
| BUG-062 | 0.7.19-beta | Editor e UI | Campos de texto se apagavam sozinhos (obsoleto/inexistente: UI Dear ImGui removida — 0 ocorrências em `apps/editor/`; `Delete`/`F2` isolados em `CHANGELOG.md:1223`; editor 100% em `SpriteUi::TextField`, `test_elements.cpp:208-315`, `SpriteUI.Upstream099` 37/37, `editor_selftest` 1.651/1.651). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-065 | 0.7.18-beta | Render | No OpenGL, o bloom e a sombra de luz pontual ficavam diferentes do Vulkan (corrigido e validado: `apps/gpu_test/main.cpp:200,320,486` exige `pointOk`/`emOk`/`brightOk` sem exceção OpenGL; `gpu_test_opengl` verde no `ctest` 207/207; `TOOL-W142` em `gpu_renderer_init.cpp:17` sem divergência; `shader-parity` `espelhos_divergentes=0`). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-066 | 0.7.18-beta | Render | Na GPU, o céu não entrava no bloom, ao contrário da CPU (paridade CPU↔GPU atingida: ambos aplicam bloom só sobre emissão — `apps/editor/editor_state_view.cpp:95` usa `applyGlowRgba8` + `glowLinear()`; `apps/gpu_test/main.cpp:301,313`; `CHANGELOG.md:912`; `applyBloomRgba8` sem uso em produção). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-070 | 0.7.2-beta | Testes e build | LeakSanitizer acusava vazamento de 96 bytes em bibliotecas de terceiros (fora do código da engine: inicialização estática de `dlopen`/JACK via `miniaudio` no Linux — `docs/estudos/AUDITORIA_DESEMPENHO.md:37`; no Windows o áudio usa WASAPI nativo e `TOOL_AUDIO_MINIAUDIO` só liga fora do Windows em `engine/audio/src/audio.cpp:116-123`). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-057 | 2026-12-30 | Testes e build | [P1] O teste isolado da grade de sondas da Light Prism falhava (\ProbeGrid\ legado aposentado por decisao A3 do Joao; 3 arquivos em \C:\Notused\probe_grid_legado_29_12\\, \Ddgi2\ intacto, \ctest\ 207/207). | Corrigido | [Processo 086](../finalizados/086_BUGS_PEQUENOS_SHADER_E_CHUNK.md) |
| BUG-012 | 2026-12-24 | Render | [P1] A sombra por ray tracing das luzes pontuais sai clara ou escura demais, porque ignora a cor do material e tira no máximo 75% da luz. | Corrigido | [Plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) |
| BUG-013 | 2026-12-24 | Render | [P1] Com mapas de sombra e sombra por raio ligados juntos, a sombra das luzes pontuais escurece duas vezes. | Corrigido | [Plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) |
| BUG-014 | 2026-12-24 | Render | [P1] A sombra por raio ignora a opção de cada luz de não projetar sombra. | Corrigido | [Plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) |
| BUG-015 | 2026-12-24 | Render | [P1] A sombra por raio considera só as 32 primeiras luzes, e não as mais importantes. | Corrigido | [Plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) |
| BUG-019 | 2026-12-24 | Scripts e Narrative | [P1] Objetos com o mesmo script dividem as variáveis static, e um altera a vida do outro. | Corrigido | [Flow 002](../flow/002_OBJETOS_E_COMPONENTES.md) |
| BUG-035 | 2026-12-23 | Light Prism e RT | [P2] Os modos de depuração "Irradiance" e "Probe State" mostravam só a posição das sondas, com cor fixa. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-038 | 2026-12-23 | Editor e UI | [P2] No Mesh Editor, o arrasto ficava lento em malhas acima de 40 mil triângulos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-039 | 2026-12-23 | Cena e arquivos | Uma textura que falhou ao carregar ficava ausente até reabrir o projeto (o vigia de arquivos ainda não a recarrega sozinho). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-047 | 2026-12-23 | Exportação | Exportar o jogo trava a janela do editor. | Corrigido | `export_panel.hpp:87` (`std::async`; falta barra/Cancelar) |
| BUG-052 | 1.0.0 | Física | Cilindro, cone, cápsula e prismas ganhavam um colisor em forma de caixa. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-053 | 1.0.0 | Editor e UI | Um pedaço de voxel sem malha não podia ser selecionado com o clique. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-388 | 2026-12-28 | Editor e UI | [P1] `drawCanvasAnchorMarkers` (`view_overlays.hpp:318-319`) inverte `(col, 1.5f)` em `out.line(a, b, thickness, col)`, desenhando linhas com ~3e9 px de espessura. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-389 | 2026-12-28 | Scripts e Narrative | [P1] `structSize` inserido no 2º campo de `ToolScriptCtx` (`native_script_api.hpp:21`) desloca offsets binários em relação a DLLs pré-ABI 10. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-390 | 2026-12-28 | Scripts e Narrative | [P2] `emitCustomActionNode` (`narrative_codegen.hpp:214`) faz double-escaping em `escapeCppString(lhs)` nas ações `canvasShow`/`canvasHide`. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-391 | 2026-12-28 | Editor e UI | [P2] `SpritePaint::history` (`sprite_paint.hpp:81`) guarda até 64 snapshots inteiros sem teto em bytes, podendo esgotar RAM em imagens grandes (ex.: 2048x2048). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-392 | 2026-12-28 | Som | [P1] Fonte de som sem som no Play, sem aviso: `Editor::playSource` (`editor_play_lifecycle.cpp:143-154`) sai calado se falta clip/Transform ou se o som nao carrega; fonte 3D fora de `maxDistance` do ouvinte (camera do editor, sem Sound Ear) fica muda; falta teste que mixe um MP3 real e ache amostras nao-zero. | Corrigido | [Processo 090](../finalizados/090_INVESTIGACAO_AUDIO_E_BUGS.md) |
| BUG-393 | 2026-12-29 | Render | [P2] (`SUS-003`) Chave `const Mesh*` + `revision` em `gpu_geometry_cache.hpp:51,124` sujeita a ABA de ponteiro se `Mesh` for realocado no mesmo endereco sem `forget()`; mitigado com `meshUid` (aguarda build/teste `test_gpu_geometry_cache`). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-056 | 0.7.18-beta | Light Prism e RT | Scene e Game apagavam o mapa de sombra uma da outra; na CPU foi corrigido, na GPU ele ainda é compartilhado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-356 | 2026-12-27 | Scripts e Narrative | [P1] (`CB-NAR-01`) `type` e `id` não escapados em `narrative_codegen.hpp:254-255,269` permitem quebra de compilação ou injeção de C++ no `.tool.cpp` gerado. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-357 | 2026-12-27 | Scripts e Narrative | [P1] (`CB-NAR-02`) Variáveis distintas que colidem após `sanitizeIdent` em `narrative_codegen.hpp:318` geram membros duplicados em `NarrativeState`. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-358 | 2026-12-27 | Scripts e Narrative | [P2] (`CB-NAR-03`) `graphName` sem sanitização de `\r`/`\n` no comentário de cabeçalho em `narrative_codegen.hpp:310` pode quebrar a compilação. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-359 | 2026-12-27 | Partículas | [P1] (`CB-PAR-01`) Partículas com `age` ou `life` = `NaN` nunca morrem (`age >= life` é `false` em IEEE 754) em `pool.hpp:49,53` e `gpu_backend.cpp:94-99`. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-360 | 2026-12-27 | Partículas | [P1] (`CB-PAR-02`) `GpuBackend::spawn` (`gpu_backend.cpp:353-356`) envia `count` cego para `upload()` mesmo se o pool encher antes. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-361 | 2026-12-27 | Partículas | [P1] (`CB-PAR-03`) `spawnFromJson` (`json_io.hpp:187`) aceita `max_particles` negativo/extremo sem clamp (wrap para `~4e9` / alocação abusiva). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-362 | 2026-12-27 | Partículas | [P2] (`CB-PAR-04`) `materialFromJson` (`json_io.hpp:256-258`) não filtra `NaN`/`Inf` no array `color`. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-363 | 2026-12-27 | Exportação | [P1] (`CB-EXP-01`) Falha ao copiar DLLs em `export.hpp:94-97` é ignorada e a exportação reporta sucesso (`r.ok = true`). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-364 | 2026-12-27 | Exportação | [P2] (`CB-EXP-02`) `writeTextFile` de `Play.bat`/`play.sh` em `export.hpp:111-113` ignora falha de escrita. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-365 | 2026-12-27 | Exportação | [P2] (`CB-EXP-03`) `baseName()` (`export.hpp:31-36`) descarta bytes não-ASCII, mutilando nomes com acentos. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-366 | 2026-12-27 | Render | [P1] (`CB-B01`) `std::clamp` em `Op::Clamp` (`shader_graph.hpp:619`) não garante `min <= max` (UB/assert em Debug). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-367 | 2026-12-27 | Render | [P1] (`CB-B02`) `normalize()` gerado no codegen HLSL/GLSL (`shader_graph.hpp:897,933`) não protege vetor zero (`NaN` em iluminação/bloom). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-368 | 2026-12-27 | Sprite Editor | [P1] (`CB-B03`) Divisão por `px->w`/`px->h` sem checar zero no clique de região Alfa (`editor_view_sprite.cpp:545-549`). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-369 | 2026-12-27 | Sprite Editor | [P1] (`CB-B04`) `std::clamp` com limite superior negativo se `sliceCols`/`sliceRows <= 0` (`editor_view_sprite.cpp:540`). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-370 | 2026-12-27 | Cena e arquivos | [P1] (`CB-B05`) `restoreState()` (`editor_scene_file.cpp:92-97`) não limpa `isolatedRoot`, `boundsCache_` nem chama `emReset()`. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-371 | 2026-12-27 | Render | [P2] (`CB-B06`) `e.failed` fica preso em `BakeCache::get` (`shader_bake.hpp:172-189`) em falha transitória no mesmo segundo. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-372 | 2026-12-27 | Render | [P2] (`CB-B07`) `Op::NormalMap` degenerado (`shader_graph.hpp:644`) retorna `(0,0,0)` em vez da normal da superfície `cx.tbn[2]`. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-373 | 2026-12-27 | Cena e arquivos | [P0] (`CB-EM-01`) `emSyncScene()` (`em_sync.cpp:173-179`) destrói `emStore_` sem chamar `gpu.setEntityManager(nullptr)` nem limpar `emPrevSelected_` no caminho `assetsChanged` (dangling pointer/UAF). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-374 | 2026-12-27 | Cena e arquivos | [P1] (`CB-ECS-01`) `forEachDense`/`parallelEachDense` (`world.hpp:252-274`) leem fora dos limites se o callback remover componente ou destruir entidade. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-375 | 2026-12-27 | Cena e arquivos | [P1] (`CB-ECS-02`) `eachRead`/`parallelEach` (`world.hpp:243-250,276-291`) iteram `smallestIndices` por referência direta (risco de pular entidade ou data race sob mutação estrutural). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-376 | 2026-12-27 | Render | [P1] (`CB-EM-02`) `EntityManager::remove()` (`entity_manager.hpp:395-398`) não invalida entrada antiga em `movedList_` quando o slot `d` já estava na lista. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-377 | 2026-12-27 | Render | [P2] (`CB-EM-03`) `isAffineFinite()` (`entity_manager.hpp:80-84`) aceita matriz com escala zero (singular). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-378 | 2026-12-27 | Cena e arquivos | [P2] (`CB-EM-04`) `updateRegionStreaming()` (`em_sync.cpp:80-82`) ignora movimento de entidades quando a câmera permanece na mesma célula. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-379 | 2026-12-27 | Light Prism e RT | [P0] (`LP-01`) Normal inventada remanescente (`lerp(-R/-dir, (0,1,0), 0.35)`) em `assets/shaders/hlsl/rt_refl.hlsl:179,238` (mesma causa do `BUG-040`, também pega por `check_engine_invariants.py`). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-380 | 2026-12-27 | Light Prism e RT | [P1] (`LP-02`) `std::memcpy` na stack sem clampar `count <= kMaxListedProbes` (512) em `ddgi_pass.cpp:217-218` (risco de stack buffer overflow). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-381 | 2026-12-27 | Light Prism e RT | [P1] (`LP-03`) `pow(1.0 - NdotV, 5.0)` sem `max(0.0, ...)` em `rt_refl.hlsl:123` e `rt_lightprism.hlsl:413` (risco de `NaN` HLSL). | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-382 | 2026-12-27 | Render | [P1] (`LP-04`) `PointShadowVisibility` (`engine_point_shadow.hlsli:41,48`) sem guarda de faixa em `slot` e divisão por `L.params.z` sem `max(..., 1.0)`. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-383 | 2026-12-27 | Light Prism e RT | [P2] (`LP-05`) Comentário e contrato de `RtInstInfo::layer` desatualizados em `rt_refl.hlsl:26`. | Corrigido | [Resumo Seeker](../seeker/RESUMO_SEEKER_ATIVO.md) |
| BUG-060 | antes da 1.0 | Render | Com Game e Scene abertas, a sombra era refeita a cada quadro porque o reaproveitamento nunca funcionava. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-067 | 0.7.16-beta | Light Prism e RT | A sombra de luz pontual fica incompleta quando o objeto está muito perto da luz. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-011 | 2026-12-24 | Render | [P0] No Bistro, com luz pontual no bar, o editor dá travadas ao andar e editar. | Corrigido | [Processo 071](../finalizados/071_P0_BUGS_011_040.md) |
| BUG-040 | 2026-12-23 | Light Prism e RT | [P0] Com ray tracing por hardware, a luz rebatida sai errada e diferente do modo por software, porque a direção da superfície é inventada (GI e reflexos). | Corrigido | [Processo 071](../finalizados/071_P0_BUGS_011_040.md) |
| BUG-279 | 2026-12-24 | Física | Um colisor com medida inválida (NaN) faz o corpo atravessar o chão sem nenhum aviso. | Corrigido | [Processo 039](../finalizados/039_BUGCOUT_NEWTOON_MESH_SPRITE.md) |
| BUG-280 | 2026-12-24 | Light Prism e RT | Com Scene e Game abertas, o limite de luzes por região da tela nunca se ajusta. | Corrigido | [Processo 007](../processos/007_LIGHT_PRISM.md) |
| BUG-298 | 2026-12-24 | Cena e arquivos | Ao fechar o editor, se salvar a cena falhar, o aviso só aparece no log e o editor fecha. | Corrigido | [Processo 008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) |
| BUG-299 | 2026-12-24 | Editor e UI | Falha ao gravar as configurações do editor não avisa ninguém. | Corrigido | [Processo 008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) |
| BUG-300 | 2026-12-24 | Cena e arquivos | Renomear um arquivo perde as ligações de normal map, script, Animator, Rig, Canvas e das texturas dentro dos materiais. | Corrigido | [Processo 056](../finalizados/056_BUGCOUT_ASSETS_RENAME_DUPLICATE.md) |
| BUG-301 | 2026-12-24 | Cena e arquivos | Renomear um material solta os objetos que o usavam. | Corrigido | [Processo 056](../finalizados/056_BUGCOUT_ASSETS_RENAME_DUPLICATE.md) |
| BUG-302 | 2026-12-24 | Editor e UI | O botão "Assign" da janela Assets só põe o arquivo na lista da cena; a dica diz que ele vai para o objeto selecionado. | Corrigido | [Processo 041](../finalizados/041_PAINTER_SCENES_E_ASSETS_ASSIGN.md) |
| BUG-303 | 2026-12-24 | Editor e UI | Duplicar `Hero.tool.cpp` ou `Main.scene.json` na janela Assets estraga a extensão, e a cópia deixa de ser script ou cena. | Corrigido | [Processo 056](../finalizados/056_BUGCOUT_ASSETS_RENAME_DUPLICATE.md) |
| BUG-304 | 2026-12-24 | Scripts e Narrative | `obj.create` sem posição põe câmera e luz na origem, e não onde o menu Criar põe. | Corrigido | [Processo 042](../finalizados/042_FLOW_OBJETOS_SCRIPTS_E_COPIAS.md) |
| BUG-305 | 2026-12-24 | Editor e UI | A ajuda diz que dá para arrastar arquivo para os campos do Inspector, mas os campos não aceitam. | Corrigido | [Processo 043](../finalizados/043_PAINTER_INSPECTOR_DROP_E_MESH_EDITOR.md) |
| BUG-306 | 2026-12-24 | Física | Objeto desativado durante o Play continua com o corpo físico: some da tela e ainda bate nos outros. | Corrigido | [Processo 009](../finalizados/009_EDITOR_PLAY.md) |
| BUG-307 | 2026-12-24 | Física | Objeto que começa desativado e é ativado no Play fica sem corpo físico, Animator e Rig. | Corrigido | [Processo 009](../finalizados/009_EDITOR_PLAY.md) |
| BUG-308 | 2026-12-24 | Física | Em tela dividida, o raio de simulação e o detalhe da colisão seguem só a primeira câmera. | Corrigido | [Processo 009](../finalizados/009_EDITOR_PLAY.md) |
| BUG-309 | 2026-12-24 | Scripts e Narrative | As variáveis do jogo continuam com o último valor depois do Stop. | Corrigido | [Processo 009](../finalizados/009_EDITOR_PLAY.md) |
| BUG-310 | 2026-12-24 | Scripts e Narrative | Animator com arquivo ilegível é ignorado no Play sem nenhum aviso. | Corrigido | [Processo 009](../finalizados/009_EDITOR_PLAY.md) |
| BUG-311 | 2026-12-24 | Cena e arquivos | Caminho de Narrative ou de código da cena com mais de 160 letras é apagado ao abrir, sem aviso. | Corrigido | [Processo 008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) |
| BUG-312 | 2026-12-24 | Cena e arquivos | O editor grava cena maior que 8 MB, mas não consegue abri-la de volta. | Corrigido | [Processo 008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) |
| BUG-314 | 2026-12-24 | Cena e arquivos | Depois do Stop, a ordem dos objetos na cena salva se inverte. Nada se perde, mas o arquivo muda sem motivo. | Corrigido | `project.hpp:1100` (`reuseInOrder`) |
| BUG-316 | 2026-12-24 | Scripts e Narrative | O primeiro Play compila um script de cada vez e chama o ambiente do Visual Studio em todos: 7 scripts novos travaram o editor por 50 s. Depois ficam em cache. | Corrigido | `script_compiler.hpp:147,236` (`vcvars64` cache + `compileMany`) |
| BUG-317 | 2026-12-24 | Render | A borda de baixo de um sprite vaza como uma linha fina no topo, porque a textura sempre se repete. No exemplo, o recorte do sprite foi encolhido meio pixel. | Corrigido | [Exemplo Plataforma2D](../../samples/Plataforma2D/LEIA-ME.md) |
| BUG-318 | 2026-12-24 | Física 2D | A Tool "On Collision" não funciona com corpos 2D: o mundo 2D gera os eventos e ninguém lê. | Corrigido | [Flow](../finalizados/flow/006_CRIACAO_DE_JOGOS_2D.md) |
| BUG-319 | 2026-12-24 | Animação | Um sprite com nome de animação que não existe fica parado, sem aviso. | Corrigido | [Flow](../finalizados/flow/006_CRIACAO_DE_JOGOS_2D.md) |
| BUG-320 | 2026-12-24 | Canvas | `{nome}` errado num texto mostra 0, sem aviso. | Corrigido | [Flow](../finalizados/flow/006_CRIACAO_DE_JOGOS_2D.md) |
| BUG-321 | 2026-12-24 | Canvas | Texto fica preso ao topo da caixa e não pode ser alinhado: no HUD do exemplo ele fica mais baixo que o ícone. | Corrigido | [Flow](../finalizados/flow/006_CRIACAO_DE_JOGOS_2D.md) |
| BUG-322 | 2026-12-24 | Sprite Editor | Colisor, nome, grade e desfazer não são gravados no arquivo do sprite; trocar de imagem descarta. | Corrigido | [Flow](../finalizados/flow/007_SPRITE_EDITOR_E_MESH_EDITOR.md) |
| BUG-323 | 2026-12-24 | Sprite Editor | Arquivo de sprite ilegível é ignorado sem aviso, e a próxima mudança grava por cima. | Corrigido | [Flow](../finalizados/flow/007_SPRITE_EDITOR_E_MESH_EDITOR.md) |
| BUG-324 | 2026-12-24 | Editor | Ctrl+Z e Ctrl+S no Sprite Editor ou no Mesh Editor agem também na cena. | Corrigido | [Flow](../finalizados/flow/007_SPRITE_EDITOR_E_MESH_EDITOR.md) |
| BUG-325 | 2026-12-24 | Sprite Editor | Mudar colunas ou linhas apaga nomes, pivôs e colisores dos recortes, e as animações passam a apontar para outros quadros. | Corrigido | [Flow](../finalizados/flow/007_SPRITE_EDITOR_E_MESH_EDITOR.md) |
| BUG-326 | 2026-12-24 | Editor | O botão "?" do Sprite Editor e do Mesh Editor não faz nada. | Corrigido | [Flow](../finalizados/flow/007_SPRITE_EDITOR_E_MESH_EDITOR.md) |
| BUG-010 | 2026-12-24 | Testes e build | Um teste do autoteste estourava o limite de tempo quando três partes rodavam ao mesmo tempo. | Corrigido | [Processo 061](../finalizados/061_LEI36_BUG010_TESTES_ORFAOS.md) |
| BUG-017 | 2026-12-24 | Editor e UI | Um texto com {nome} dentro de entradas de inventário, lista ou menu do Canvas não mostra o valor da variável. | Corrigido | [Processo 040](../finalizados/040_FLOW_CANVAS_E_NARRATIVE_SCRIPTS.md) |
| BUG-018 | 2026-12-24 | Scripts e Narrative | Um script preso em laço infinito obriga a fechar o editor. | Corrigido | `script_interrupt.hpp:1-58` (`EXCEPTION_SINGLE_STEP`) |
| BUG-020 | 2026-12-24 | Scripts e Narrative | Com nomes repetidos, o comando do script no próprio objeto acerta outro objeto. | Corrigido | [Processo 042](../finalizados/042_FLOW_OBJETOS_SCRIPTS_E_COPIAS.md) |
| BUG-021 | 2026-12-24 | Scripts e Narrative | Comando dado a um objeto criado no mesmo quadro é descartado. | Corrigido | [Processo 042](../finalizados/042_FLOW_OBJETOS_SCRIPTS_E_COPIAS.md) |
| BUG-022 | 2026-12-24 | Scripts e Narrative | Buscar objeto por nome fica muito lento em cenas com muitos objetos. | Corrigido | `script_targets.hpp:28-43` (`ScriptNameIndex` O(1)) |
| BUG-023 | 2026-12-24 | Scripts e Narrative | Apagar ou copiar com nome errado no script não mostra aviso. | Corrigido | [Processo 042](../finalizados/042_FLOW_OBJETOS_SCRIPTS_E_COPIAS.md) |
| BUG-024 | 2026-12-24 | Scripts e Narrative | O tempo lido pelo script não volta a zero a cada Play. | Corrigido | [Processo 042](../finalizados/042_FLOW_OBJETOS_SCRIPTS_E_COPIAS.md) |
| BUG-025 | 2026-12-24 | Scripts e Narrative | O exemplo da Help faz objetos com índices distantes 256 dividirem o mesmo estado. | Corrigido | `help_samples.hpp:44-76` (`tool::state<T>`) |
| BUG-026 | 2026-12-24 | Scripts e Narrative | A cópia de um modelo desativado nasce desativada, o que impede usar um molde escondido. | Corrigido | [Processo 042](../finalizados/042_FLOW_OBJETOS_SCRIPTS_E_COPIAS.md) |
| BUG-027 | 2026-12-24 | Scripts e Narrative | Cada cópia criada durante o jogo grava e apaga um arquivo de script no disco. | Corrigido | `editor_scripts.cpp:285` + `object_factory.cpp:134` (`shareScript`) |
| BUG-028 | 2026-12-24 | Scripts e Narrative | O Play recusa blocos que o editor oferece, e 16 das 30 amostras do Narrative são rejeitadas. | Corrigido | [Processo 057](../finalizados/057_BUGCOUT_NARRATIVE_BLOCOS.md) |
| BUG-029 | 2026-12-24 | Scripts e Narrative | As outras 14 amostras do Narrative rodam sem executar nenhuma ação. | Corrigido | [Processo 057](../finalizados/057_BUGCOUT_NARRATIVE_BLOCOS.md) |
| BUG-030 | 2026-12-24 | Scripts e Narrative | O C++ gerado ao salvar o grafo do Narrative não compila em 12 das 30 amostras. | Corrigido | [Processo 057](../finalizados/057_BUGCOUT_NARRATIVE_BLOCOS.md) |
| BUG-031 | 2026-12-24 | Scripts e Narrative | Vários blocos, no C++ gerado, só escrevem uma linha de log em vez de agir. | Corrigido | [Processo 057](../finalizados/057_BUGCOUT_NARRATIVE_BLOCOS.md) |
| BUG-032 | 2026-12-24 | Scripts e Narrative | O clique de um botão do Canvas não chega ao script. | Corrigido | [Processo 040](../finalizados/040_FLOW_CANVAS_E_NARRATIVE_SCRIPTS.md) |
| BUG-033 | 2026-12-24 | Scripts e Narrative | O evento emitido por um bloco do Narrative não chega ao script. | Corrigido | [Processo 040](../finalizados/040_FLOW_CANVAS_E_NARRATIVE_SCRIPTS.md) |
| BUG-034 | 2026-12-23 | Editor e UI | No painel Cenas, os botões "Apagar", "Recarregar" e "Guardar" apareciam cortados na largura padrão. | Corrigido | [Processo 041](../finalizados/041_PAINTER_SCENES_E_ASSETS_ASSIGN.md) |
| BUG-036 | 2026-12-23 | Editor e UI | No Mesh Editor, o UV Checker só acendia o botão, sem efeito. | Corrigido | [Processo 043](../finalizados/043_PAINTER_INSPECTOR_DROP_E_MESH_EDITOR.md) |
| BUG-037 | 2026-12-23 | Editor e UI | No Mesh Editor, o pivô "Cursor 3D" era sempre a origem. | Corrigido | [Processo 043](../finalizados/043_PAINTER_INSPECTOR_DROP_E_MESH_EDITOR.md) |
| BUG-041 | 2026-12-23 | Física | Mudar a escala de um objeto por script não muda o colisor. | Corrigido | [Processo 060](../finalizados/060_BUGCOUT_FISICA_PLAY.md) |
| BUG-042 | 2026-12-23 | Física | Objeto criado por cópia durante o jogo não tem corpo físico. | Corrigido | [Processo 060](../finalizados/060_BUGCOUT_FISICA_PLAY.md) |
| BUG-043 | 2026-12-23 | Física | Os blocos de voxel não acompanham o movimento feito por script. | Corrigido | [Processo 060](../finalizados/060_BUGCOUT_FISICA_PLAY.md) |
| BUG-044 | 2026-12-23 | Editor e UI | Desfazer o Apply Transform devolve a malha, mas não a posição, rotação e escala do objeto. | Corrigido | [Processo 043](../finalizados/043_PAINTER_INSPECTOR_DROP_E_MESH_EDITOR.md) |
| BUG-045 | 2026-12-23 | Editor e UI | Se outro programa mudar a imagem enquanto há pintura guardada, salvar apaga essa mudança sem aviso. | Corrigido | [Plano 09](../planos/09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md) |
| BUG-046 | 2026-12-23 | Cena e arquivos | Animação: o pivô gravado em cada recorte é ignorado no Play e o personagem treme. | Corrigido | `sprite_play.hpp:58-78` (`framePivot` + `usePivot`) |
| BUG-048 | 2026-12-23 | Exportação | O jogo exportado com scripts não roda em um PC sem Visual Studio. | Corrigido | `export.hpp:97` + `script_compiler.hpp:204` (`shippedScripts`) |
| BUG-058 | 2026-12-13 | Testes e build | O teste isolado de dois níveis da Light Prism falhava. | Corrigido | [Processo 007](../processos/007_LIGHT_PRISM.md) |
| BUG-016 | 2026-12-24 | Editor e UI | O objeto selecionado fica 25% mais claro mesmo com o contorno de seleção desligado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-348 | 2026-12-26 | Editor e UI | Dropdown longo no Inspector ou Settings que se estende sobre outra janela fechava ao clicar na última opção. | Corrigido | [Processo 033](../finalizados/033_PAINTER_DROPDOWN_E_FULLSCREEN.md) |
| BUG-349 | 2026-12-26 | Editor e UI | O botão Fullscreen iniciava o Play automaticamente em vez de armar tela cheia para o próximo Play. | Corrigido | [Processo 033](../finalizados/033_PAINTER_DROPDOWN_E_FULLSCREEN.md) |
| BUG-350 | 2026-12-26 | Cena e arquivos | Grafos `.shadernodes.json` em `Materials/` colidiam com `MaterialAsset`, podendo ser sobrescritos e impedindo vincular material ao objeto. | Corrigido | [Processo 034](../finalizados/034_FLOW_SHADER_GRAPH_E_MATERIAIS.md) |
| BUG-351 | 2026-12-26 | Cena e arquivos | `Theme::save` gravava `editor_theme.json` direto com truncamento sem `.tmp + flush + rename`, e `SaveProject` exibia "Project saved." mesmo quando `saveScene()` falhava. | Corrigido | [Processo 036](../finalizados/036_CACA_BUGS_PERSISTENCIA_E_RT.md) |
| BUG-352 | 2026-12-26 | Light Prism e RT | `Bvh.cpp` e `TwoLevel.hpp` podiam estourar a pilha de travessia em árvores degeneradas acima de 128 níveis. | Corrigido | [Processo 007](../processos/007_LIGHT_PRISM.md) / [036](../finalizados/036_CACA_BUGS_PERSISTENCIA_E_RT.md) |
| BUG-353 | 2026-12-26 | Editor e UI | Menus de contexto de `Hierarchy` e `Assets` ficavam cortados pelo painel e `routeFramed` registrava janelas flutuantes sempre como `Docked`. | Corrigido | [Processo 037](../finalizados/037_PAINTER_HIERARCHY_E_ASSETS_POPUPS.md) |
| BUG-354 | 2026-12-26 | Editor e UI | Arrastar `.shadernodes.json` nos slots de multimaterial (`meshSlotRows`) era ignorado silenciosamente. | Corrigido | [Processo 038](../finalizados/038_FLOW_SLOTS_SHADERGRAPH_E_ANIM_ENABLED.md) |
| BUG-355 | 2026-12-26 | Animação | Alterar `AnimatorComp::enabled` ou `RigComp::enabled` para falso durante o Play não pausava a animação/rig. | Corrigido | [Processo 038](../finalizados/038_FLOW_SLOTS_SHADERGRAPH_E_ANIM_ENABLED.md) |
| BUG-277 | 2026-12-24 | Física | Virar o volante com o carro parado não mexia as rodas até acelerar. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-278 | 2026-12-24 | Editor e UI | Na SpriteUI, um traço com menos de um pixel, como o hífen, podia sumir. | Corrigido | [Processo 006](../processos/006_SPRITEUI_SEGUNDO_JULGAMENTO.md) |
| BUG-281 | 2026-12-24 | Cena e arquivos | Pelo MCP ou Console, salvar com o nome de outra cena grava por cima dela sem perguntar. | Corrigido | [Plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md) |
| BUG-282 | 2026-12-24 | Scripts e Narrative | Script editado pelo MCP durante o Play só passa a valer depois de parar e rodar de novo. | Corrigido | [Plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md) |
| BUG-283 | 2026-12-24 | Editor e UI | Com o editor ocupado, o MCP responde que ele não está rodando. | Corrigido | [Plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md) |
| BUG-284 | 2026-12-24 | Cena e arquivos | Pelo MCP ou Console, um número grande demais é aceito e se perde ao salvar a cena. | Corrigido | [Plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md) |
| BUG-285 | 2026-12-24 | Scripts e Narrative | O Entity Manager de uma cena nova fica sem o script dele, que então não roda. | Corrigido | [Plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md) |
| BUG-286 | 2026-12-24 | Scripts e Narrative | Um script C++ sem include é conferido como se fosse JavaScript. | Corrigido | [Plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md) |
| BUG-287 | 2026-12-24 | Scripts e Narrative | Conferir um script trava o editor por cerca de 6 segundos. | Corrigido | [Plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md) |
| BUG-289 | 2026-12-24 | Editor e UI | A janela de confirmação cortava a mensagem no fim da linha, até o aviso de que uma cena seria substituída. | Corrigido | [Plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md) |
| BUG-290 | 2026-12-24 | Cena e arquivos | A leitura da cena aceitava valores sem sentido, como aspereza 9, luz negativa e campo de visão de 500 graus. | Corrigido | [Plano 11](../planos/11_PLANO_MCP_FERRAMENTAS.md) |
| BUG-291 | 2026-12-24 | Editor e UI | O botão "Novo material" criava uma pasta com nome de arquivo, e o material não servia para nenhum objeto. | Corrigido | [Flow 005](../flow/005_ASSETS_E_CRIACAO_DE_OBJETOS.md) |
| BUG-292 | 2026-12-24 | Cena e arquivos | Mudar a cópia de um material, ou um material renomeado, gravava no arquivo do original. | Corrigido | [Flow 005](../flow/005_ASSETS_E_CRIACAO_DE_OBJETOS.md) |
| BUG-293 | 2026-12-24 | Cena e arquivos | Salvar com o Play ligado, ou fechar o editor durante o Play, gravava os objetos onde o jogo os deixou e as rodas soltas do carro. | Corrigido | [Processo 008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) |
| BUG-294 | 2026-12-24 | Cena e arquivos | Em cena grande, o desfazer ficava sem nenhum passo até reabrir a cena. | Corrigido | [Processo 008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) |
| BUG-295 | 2026-12-24 | Cena e arquivos | Abrir outro projeto gravava a cena do projeto antigo dentro do novo, por cima de outra de mesmo nome. | Corrigido | [Processo 008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) |
| BUG-296 | 2026-12-24 | Cena e arquivos | Quando nenhuma cena tentada abria, o editor criava uma cena padrão por cima da "Main", mesmo com ela boa. | Corrigido | [Processo 008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) |
| BUG-297 | 2026-12-24 | Cena e arquivos | Se salvar falhasse, trocar de cena, criar cena, renomear ou trocar de projeto descartava o trabalho. | Corrigido | [Processo 008](../finalizados/008_EDITOR_ABRIR_SALVAR_DESFAZER.md) |
| BUG-313 | 2026-12-24 | Cena e arquivos | Salvar durante o Play gravava os campos da cena em outra ordem: o conteúdo era igual, mas o arquivo aparecia como alterado. | Corrigido | [Changelog](CHANGELOG.md) |
| BUG-315 | 2026-12-24 | Física | Corpo 2D com "travar rotação" girava ao encostar em outro: o personagem de plataforma tombava de lado. | Corrigido | [Exemplo Plataforma2D](../../samples/Plataforma2D/LEIA-ME.md) |
| BUG-327 | 2026-12-24 | Editor | Nenhum modelo 3D era reconhecido como modelo na janela Assets: o editor mandava só a extensão para uma função que espera o nome do arquivo. Seis verificações do autoteste do Play acusavam. | Corrigido | [Changelog](CHANGELOG.md) |
| BUG-328 | 2026-12-24 | Render | Linha clara em volta de sprites recortados: a cor guardada nos pontos invisíveis (branca, em muitas folhas) entrava na suavização e na imagem reduzida. | Corrigido | [Plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) |
| BUG-329 | 2026-12-24 | Mesh Editor | Exportar OBJ ou glTF grava sempre no mesmo arquivo, por cima do anterior, sem avisar. | Corrigido | [Processo 039](../finalizados/039_BUGCOUT_NEWTOON_MESH_SPRITE.md) |
| BUG-330 | 2026-12-24 | Sprite Editor | Sem um objeto Sprite selecionado, Cols, Rows e os nove pivôs não fazem nada e não avisam. | Corrigido | [Processo 039](../finalizados/039_BUGCOUT_NEWTOON_MESH_SPRITE.md) |
| BUG-331 | 2026-12-24 | Editor | A dica do botão do Canvas dizia que o clique vai para os scripts; ele vai para o Controlador Narrativo. | Corrigido | [Flow](../finalizados/flow/008_AJUDA_2D_E_EDITORES.md) |
| BUG-332 | 2026-12-24 | Editor e UI | No Sprite Editor, escolher o pivô "embaixo" punha o ponto na cabeça do boneco na cena: a folha conta de cima para baixo e a cena, ao contrário. | Corrigido | [Plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) |
| BUG-333 | 2026-12-24 | Editor e UI | Renomear uma imagem na janela Assets deixava para trás o arquivo dos recortes: cortes e animações sumiam do sprite. | Corrigido | [Plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) |
| BUG-334 | 2026-12-24 | Física | Objeto 2D desativado durante o jogo sumia da tela, mas continuava sólido. | Corrigido | [Plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) |
| BUG-335 | 2026-12-24 | Física | Objeto 3D desativado durante o jogo some da tela, mas o corpo continua sólido e caindo. | Corrigido | [Processo 009](../finalizados/009_EDITOR_PLAY.md) |
| BUG-336 | 2026-12-24 | Física | A Tool "On Collision" não funcionava em corpo 2D, e os avisos de contato 2D se acumulavam na memória. | Corrigido | [Plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) |
| BUG-337 | 2026-12-24 | Editor e UI | No Sprite Editor, com a janela de 1280x720 ou menor, botões da barra de cima ficam um sobre o outro ou somem. | Corrigido | [Painter](../finalizados/painter/001_SPRITE_EDITOR.md) |
| BUG-338 | 2026-12-24 | Cena e arquivos | Duplicar um objeto perde as etiquetas, a sonda de luz, a janela de luz, o espelho plano e o ajuste de pele (SSS). | Corrigido | [Plano 22](../planos/22_PLANO_ECS.md) |
| BUG-339 | 2026-12-24 | Cena e arquivos | Cena com mais de 100 mil objetos abre sem os últimos e sem aviso; salvar depois grava a perda. | Corrigido | [Plano 22](../planos/22_PLANO_ECS.md) |
| BUG-341 | 2026-12-25 | Cena e arquivos | Numa cena com mais de 16 MB de texto (uns 30 mil objetos), Desfazer e Stop deixam a cena vazia: o leitor recusa o texto depois de apagar tudo. | Corrigido | [Plano 22](../planos/22_PLANO_ECS.md) |
| BUG-342 | 2026-12-25 | Cena e arquivos | `layer.create` pelo Console e pelo MCP sempre responde "uso": o nome cai no argumento errado. | Corrigido | [Execução do plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) |
| BUG-343 | 2026-12-25 | Física | Na física 2D, quem cai quica ao pousar (até 3 m/s para cima) e fica sem chão por até 35 passos, mesmo com quique zero. | Corrigido | [Execução do plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) |
| BUG-344 | 2026-12-25 | Física | Na física 2D usada direto pela biblioteca, chão largo ou plataforma móvel não segura quem cai longe do centro. O editor já evitava isso no chão parado. | Corrigido | [Execução do plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) |
| BUG-345 | 2026-12-25 | Física | No autoteste com scripts, os heróis 2D e 3D caíam do chão. Era o teste: outro, anterior, deixava a gravidade puxando de lado (1,5 em X e -3 em Z), e eles escorregavam pela borda. A física e o editor estavam certos. | Corrigido | [Execução do plano 21](../planos/21_PLANO_JOGOS_2D_CANVAS_E_CAMADAS.md) |
| BUG-346 | 2026-12-25 | Editor e UI | Em tela cheia ou no jogo exportado, numa tela em pé ou ultralarga, a imagem saía esticada: largura e altura eram limitadas em separado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-347 | 2026-12-25 | Editor e UI | A resolução do jogo escolhida nas configurações não ia para o jogo exportado; ela ficava só no editor. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-340 | 2026-12-25 | Jogos 2D | Duplicar um sprite, no editor ou por script, perde o componente de sprite: a cópia aparece igual, mas vira malha comum e perde folha, animação e pivô. | Corrigido | [Plano 22](../planos/22_PLANO_ECS.md) |
| BUG-275 | 2026-12-24 | Física | O ragdoll atropelado por um corpo pesado sumia da tela, porque as velocidades iam ao infinito. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-276 | 2026-12-24 | Física | Partes finas do ragdoll atravessavam o chão depois de uma pancada forte. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-001 | 2026-12-24 | Física | Na biblioteca Newtoon 3D, em Release, empurrar um corpo que dorme não o move, e nada avisa. | Corrigido | [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) |
| BUG-002 | 2026-12-24 | Física | A força aplicada a um corpo que dorme se acumula e o arremessa quando ele acorda. | Corrigido | [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) |
| BUG-003 | 2026-12-24 | Física | O efeito de uma força contínua muda com o FPS: a 120 quadros por segundo, ela empurra o dobro. | Corrigido | [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) |
| BUG-004 | 2026-12-24 | Física | Um objeto que apenas dorme ou para gera o aviso de "saiu da colisão" sem ter saído. | Corrigido | [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) |
| BUG-005 | 2026-12-24 | Física | No mundo 2D com tudo dormindo, mover um objeto pelo código não atualiza a colisão nem os raios. | Corrigido | [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) |
| BUG-006 | 2026-12-24 | Física | Um ragdoll ligado sem ser montado diz que deu certo e se desmonta. | Corrigido | [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) |
| BUG-007 | 2026-12-24 | Física | Um carro sem nenhuma roda motriz não anda e não avisa o motivo. | Corrigido | [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) |
| BUG-008 | 2026-12-24 | Física | O mundo 2D aceita dados inválidos sem avisar, enquanto o 3D os recusa. | Corrigido | [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) |
| BUG-009 | 2026-12-24 | Física | A mensagem de erro da física some no quadro seguinte. | Corrigido | [Flow 004](../flow/004_NEWTOON_BIBLIOTECA.md) |
| BUG-273 | 2026-12-24 | Editor e UI | Na SpriteUI, uma letra mais larga que a textura da fonte é gravada fora da memória, em vez de ser recusada. | Corrigido | [Processo 006](../processos/006_SPRITEUI_SEGUNDO_JULGAMENTO.md) |
| BUG-274 | 2026-12-24 | Editor e UI | Se a montagem das letras da interface falha, o editor não mostra nenhum aviso. | Corrigido | [Processo 006](../processos/006_SPRITEUI_SEGUNDO_JULGAMENTO.md) |
| BUG-071 | 2026-12-24 | Física | A moto caía ou rodava em qualquer curva que durasse alguns segundos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-072 | 2026-12-24 | Física | Apagar um objeto durante o Play tirava o desenho, mas o corpo físico ficava invisível no lugar. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-073 | 2026-12-24 | Física | Um objeto que dormia apoiado num corpo removido continuava parado no ar. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-074 | 2026-12-24 | Física | Corpos rápidos paravam antes de encostar, e as pancadas não geravam evento nem quique. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-075 | 2026-12-24 | Física | A força informada da pancada vinha até 48% maior que a real. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-076 | 2026-12-23 | Testes e build | Três verificações do autoteste falhavam por erro dos próprios testes (mensagem antiga e gravidade deixada por outro teste). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-077 | 2026-12-23 | Scripts e Narrative | Variáveis marcadas como visíveis em scripts C++ não apareciam no Inspector. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-078 | 2026-12-23 | Scripts e Narrative | Várias teclas pedidas por scripts nunca respondiam, sem nenhum aviso. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-079 | 2026-12-23 | Física | A física desfazia o movimento que um script dava a um corpo dinâmico. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-080 | 2026-12-23 | Editor e UI | Muitos textos do editor ficavam sem tradução em português e espanhol. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-081 | 2026-12-23 | Testes e build | Um teste de janelas falhava porque clicava na posição antiga do botão de fechar. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-082 | 2026-12-23 | Editor e UI | O primeiro objeto da cena não podia ser selecionado pela Hierarchy. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-083 | 2026-12-23 | Editor e UI | O X da janela encaixada não fechava; quem fechava era a borda direita vazia. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-084 | 2026-12-23 | Editor e UI | Um título longo de janela encostava no botão X. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-085 | 2026-12-23 | Editor e UI | No Mesh Editor, o clique na face só funcionava no marcador central. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-086 | 2026-12-23 | Editor e UI | No Mesh Editor, os botões "Tris to Quads" e "Delete" ficavam fora da barra em janelas baixas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-087 | 2026-12-23 | Editor e UI | A tecla Delete não apagava o objeto selecionado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-088 | 2026-12-23 | Editor e UI | O hífen sumia do texto em tamanhos de fonte quebrados. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-089 | 2026-12-23 | Scripts e Narrative | O envio de evento por script recusava os destinos "todos" e por etiqueta. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-090 | 2026-12-23 | Editor e UI | No Sprite Editor, as letras R, G, B e A ficavam cobertas pelas barras. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-091 | 2026-12-23 | Editor e UI | A janela de Ajuda abria escondida atrás de outra aba. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-092 | 2026-12-23 | Editor e UI | A busca da Ajuda não achava palavras digitadas sem acento. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-093 | 2026-12-23 | Editor e UI | Trocar de imagem, sair ou mudar de projeto no Sprite Editor apagava a pintura não salva sem avisar. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-094 | 2026-12-23 | Cena e arquivos | Renomear uma imagem deixava objetos, sprites e a pintura aberta apontando para o nome antigo. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-095 | 2026-12-23 | Render | Os shaders do OpenGL estavam desatualizados em relação aos originais. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-096 | 2026-12-23 | Editor e UI | No Mesh Editor, o primeiro clique num ponto depois de salvar a cena era ignorado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-097 | 2026-12-23 | Light Prism e RT | A luz do céu vazava para dentro de salas fechadas com a iluminação global ligada. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-098 | 2026-12-23 | Light Prism e RT | No modo Light Prism, a sombra do sol era contada duas vezes. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-099 | 2026-12-23 | Light Prism e RT | A placa cortava os raios da iluminação global em 8.192 sem avisar o usuário. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-100 | 2026-12-23 | Light Prism e RT | O controle de raios de oclusão ambiente ia até 64, mas acima de 32 não tinha efeito. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-101 | 2026-12-23 | Render | Um efeito gráfico que falhava não avisava uma única vez, e a falha do FSR 4 não tinha código próprio. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-102 | 2026-12-23 | Editor e UI | No Mesh Editor, operações como Bevel, Subdivide e Delete abriam frestas na malha ou perdiam a UV. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-103 | 2026-12-23 | Editor e UI | No Mesh Editor, se a gravação da malha falhava, a edição se perdia. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-104 | 2026-12-23 | Editor e UI | No Mesh Editor, faces de 5 lados ou mais não eram salvas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-105 | 2026-12-23 | Editor e UI | No Mesh Editor, objetos com vários materiais perdiam os quads e a seleção se perdia ao trocar de objeto. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-106 | 2026-12-23 | Som | Um som longo que não abria falhava sem nenhum aviso. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-107 | 2026-12-23 | Scripts e Narrative | A rotina de limpeza dos scripts não rodava no Stop, na recarga ou ao apagar o objeto. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-108 | 2026-12-23 | Scripts e Narrative | Um script removido no Inspector durante o Play continuava rodando. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-109 | 2026-12-23 | Cena e arquivos | Criar uma cena durante o Play salvava o estado do jogo na cena. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-110 | 2026-12-23 | Render | Com mais de 63 perfis de pele, o material excedente usava o perfil de outro material. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-111 | 2026-12-23 | Render | No D3D12, o editor caía ao maximizar a janela. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-112 | 2026-12-23 | Render | No OpenGL, objetos com textura saíam pretos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-113 | 2026-12-23 | Render | No OpenGL, a interface ficava parada na tela de abertura. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-114 | 2026-12-23 | Render | No OpenGL, a imagem saía de cabeça para baixo e clara demais. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-115 | 2026-12-23 | Editor e UI | Um editor travado deixava a ponte MCP esperando para sempre. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-116 | 2026-12-23 | Render | Sprites com transparência ligada apareciam brancos na GPU. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-117 | 2026-12-23 | Testes e build | O teste de GPU do sprite era pulado em silêncio e escondia o defeito. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-118 | 2026-12-23 | Render | O relevo sumia ao trocar de API gráfica. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-119 | 2026-12-23 | Render | Quando uma textura não subia para a GPU, o objeto ficava branco sem explicação. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-120 | 2026-12-23 | Render | O programa caía ao compilar shaders em segundo plano, por memória corrompida. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-121 | 2026-12-23 | Render | Dois editores abertos podiam gravar um por cima do outro no cache de shaders. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-122 | 2026-12-23 | Cena e arquivos | O Stop não desfazia mudanças feitas por script ou Narrative, e elas iam para o arquivo da cena. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-123 | 2026-12-23 | Render | Os arquivos de textura guardavam a imagem principal duas vezes e gastavam memória à toa. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-124 | 2026-12-23 | Importação | Gerar mapa de relevo a partir de um DDS lia memória fora dos limites. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-125 | 2026-12-23 | Cena e arquivos | Quebras de linha e tabulações em nomes eram gravadas errado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-126 | 2026-12-23 | Render | O compressor de texturas gravava um arquivo que nunca era usado, com qualidade pior. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-127 | 2026-12-23 | Exportação | A opção "Compress assets" da exportação não fazia nada. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-128 | 2026-12-23 | Render | No Vulkan, o FSR 4 reservava cerca de 1 GB na abertura mesmo sem ser usado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-129 | 2026-12-23 | Scripts e Narrative | Um script em laço sem fim travava o editor sem aviso nem cópia da cena. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-130 | 2026-12-23 | Render | Não dava para voltar ao Vulkan depois de usar o D3D12 na mesma sessão. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-131 | 2026-12-23 | Testes e build | Uma biblioteca do editor não ligava sozinha porque faltavam os comandos do console. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-132 | 2026-12-23 | Testes e build | O teste de troca de API falhava quando a janela de outro programa cobria a janela do teste. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-133 | 2026-12-23 | Render | Se o SSR falhasse logo depois do Light Prism, o bloom leria e escreveria a mesma imagem. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-134 | 2026-12-23 | Render | O reflexo do espelho planar perdia toda a luz ambiente. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-135 | 2026-12-23 | Render | Um objeto errado podia sumir do reflexo do espelho planar. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-136 | 2026-12-23 | Cena e arquivos | Largura ou altura de sprite que não era número inteiro era aceita sem aviso. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-137 | 2026-12-23 | Importação | Arquivos .obj apareciam como "outros", e não como modelo. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-138 | 2026-12-23 | Partículas | Valores inválidos no arquivo de partículas eram trocados sem aviso. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-139 | 2026-12-23 | Testes e build | Os testes de entrada aleatória não compilavam no Visual Studio. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-140 | 2026-12-23 | Física | Corpo estático contra corpo cinemático derrubava o programa. | Corrigido | [Processo 005](../processos/005_NEWTOON_JUNTAS_E_DIVISAO.md) |
| BUG-141 | 2026-12-23 | Física | No carro, a direção positiva virava para a esquerda. | Corrigido | [Processo 005](../processos/005_NEWTOON_JUNTAS_E_DIVISAO.md) |
| BUG-142 | 2026-12-23 | Física | O carro e o chão dinâmico não entravam em repouso juntos. | Corrigido | [Processo 005](../processos/005_NEWTOON_JUNTAS_E_DIVISAO.md) |
| BUG-143 | 2026-12-23 | Física | O carro capotava sozinho em curva rápida no chão plano. | Corrigido | [Processo 005](../processos/005_NEWTOON_JUNTAS_E_DIVISAO.md) |
| BUG-144 | 2026-12-23 | Editor e UI | Depois de uma operação que muda a malha, a seleção antiga apontava para os elementos errados. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-145 | 2026-12-23 | Editor e UI | Depois de editar a malha, os materiais trocavam de face. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-146 | 2026-12-23 | Editor e UI | O Loop Cut cortava sempre no meio do eixo vertical e ignorava a seleção. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-147 | 2026-12-23 | Editor e UI | No modo de aresta, Delete apagava as faces selecionadas em vez das da aresta. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-148 | 2026-12-23 | Editor e UI | Link, More e Less só funcionavam na seleção de vértices. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-149 | 2026-12-23 | Editor e UI | Ao reabrir a malha, um triângulo sem área era descartado e surgia uma fresta. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-150 | 2026-12-23 | Editor e UI | Logo após uma operação de malha, o clique seguinte era ignorado. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-151 | 2026-12-23 | Editor e UI | A seleção de uma face podia se perder no primeiro arrasto depois de reler a malha. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-152 | 2026-12-23 | Editor e UI | Editar um objeto com edição pendente em outro apagava a seleção. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-153 | 2026-12-23 | Testes e build | Uma mudança nos arquivos do Mesh Editor criou um ciclo de includes. | Corrigido | [Processo 001](../finalizados/001_MESH_EDITOR.md) |
| BUG-154 | 2026-12-22 | Testes e build | O teste de GPU no OpenGL falhava. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-155 | 2026-12-22 | Light Prism e RT | O ray tracing destruía estruturas ainda em uso quando a cena crescia. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-156 | 2026-12-22 | Editor e UI | Limpar a seleção não atualizava a árvore da Hierarchy. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-157 | 2026-12-22 | Partículas | Os modelos de fumaça e fogo tinham a turbulência duplicada. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-158 | 2026-12-22 | Render | No OpenGL, texturas, filtros e lotes com milhares de desenhos saíam errados. | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-159 | 2026-12-22 | Render | A cor do material sem iluminação saía lavada, o que desbotava os sprites. | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-160 | 2026-12-22 | Render | No Vulkan com placa AMD o dispositivo gráfico se perdia e o editor caía. | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-161 | 2026-12-22 | Render | No Vulkan, o primeiro uso da imagem da janela não esperava a sincronização correta. | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-162 | 2026-12-22 | Render | O tempo de GPU mostrado no editor contava só o quadro barato e aparecia bem menor que o real. | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-163 | 2026-12-22 | Light Prism e RT | No D3D12 as sondas de iluminação global morriam ao ar livre. | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-164 | 2026-12-22 | Light Prism e RT | A iluminação global perdia força perto do piso. | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-165 | 2026-12-22 | Light Prism e RT | A iluminação global fazia chamadas gráficas inválidas (fim de etapa sem começo). | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-166 | 2026-12-22 | Editor e UI | O texto da interface às vezes mantinha medidas antigas depois de recarregar a fonte. | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-167 | 2026-12-22 | Testes e build | O autoteste caía porque o atlas de texto não era carregado. | Corrigido | [Plano 12](../finalizados/12_PLANO_MELHORIA_ARQUITETURA_10_ETAPAS.md) |
| BUG-168 | 2026-12-14 | Editor e UI | O editor dava travadinhas ao arrastar objetos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-169 | 2026-12-14 | Editor e UI | Painéis diferentes do editor mostravam valores de FPS diferentes. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-170 | 2026-12-14 | Light Prism e RT | A iluminação global mostrava losangos e vincos a 45 graus. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-171 | 2026-12-14 | Light Prism e RT | A iluminação global mantinha um núcleo do processador em 100% sem parar. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-172 | 2026-12-14 | Render | O efeito de pele de um objeto selecionado vazava para a cena e sumia ao desmarcar. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-173 | 2026-12-14 | Editor e UI | A opção de FPS misturava VSync com limite de quadros, e o Profiler rotulava a espera como VSync. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-174 | 2026-12-14 | Editor e UI | O gráfico de CPU do Profiler mostrava uma escala e um valor máximo errados. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-175 | 2026-12-14 | Editor e UI | O editor tinha picos periódicos no tempo de quadro durante o Play. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-176 | 2026-12-13 | Testes e build | Um teste de ray tracing montava o chão virado para o lado errado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-177 | 2026-12-13 | Light Prism e RT | A sombra do sol por ray tracing escurecia também a oclusão ambiente. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-178 | 2026-12-13 | Editor e UI | A interface do editor piscava. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-179 | 2026-12-13 | Editor e UI | A interface do editor aparecia mais escura que o correto. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-180 | 2026-12-13 | Editor e UI | O editor tinha picos de tempo de quadro e travadinhas causados pela própria interface e leitura de disco. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-181 | 2026-12-13 | Física | Com muitos corpos físicos, o jogo tinha picos de tempo de quadro. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-182 | 2026-12-13 | Editor e UI | Clarear uma cor da interface podia gerar uma cor inválida. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-183 | 2026-12-13 | Editor e UI | O clique e o destaque da interface não respeitavam cantos arredondados, recortes e itens desativados. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-184 | 2026-12-13 | Render | Adicionar muitos objetos ficava cada vez mais lento por cópias repetidas de memória. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-185 | 2026-12-13 | Testes e build | O teste de sombra por ray tracing lia um resultado desatualizado da placa de vídeo. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-186 | 2026-12-13 | Render | No D3D12, a cena Bistro caía para cerca de 38 FPS com picos de 60 ms na entrega do quadro. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-187 | 2026-12-13 | Testes e build | O teste de GPU no Vulkan falhava. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-188 | 2026-12-05 | Editor e UI | Rolar a janela Settings também movia a câmera da cena. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-189 | 2026-12-01 | Editor e UI | Soltar uma janela no miolo de outra não as juntava em abas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-190 | 2026-12-01 | Testes e build | Um teste de escala do Canvas contradizia a regra do próprio componente. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-191 | 1.0.0 | Scripts e Narrative | Reiniciar um fluxo do Narrative deixava uma referência inválida. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-192 | 1.0.0 | Render | O dispositivo gráfico nulo aceitava alvos e buffers inválidos (C12). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-193 | 1.0.0 | Editor e UI | Fechar uma janela encerrava o sistema de janelas antes de fechar a última. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-194 | 1.0.0 | Cena e arquivos | A tabela de verificação de dados (CRC) não era segura com várias threads. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-195 | 1.0.0 | Render | A sombra de luz pontual e spot não era ligada à luz certa. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-196 | 1.0.0 | Cena e arquivos | Uma falha no meio da gravação podia corromper o arquivo. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-197 | antes da 1.0 | Editor e UI | Os arquivos de tradução tinham chaves repetidas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-198 | antes da 1.0 | Testes e build | O teste do menu principal usava posições antigas e falhava. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-199 | antes da 1.0 | Testes e build | O teste de janela solta não seguia o arraste pela barra de título e falhava. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-200 | antes da 1.0 | Testes e build | Testes do encaixe de janelas não seguiam a divisão pela borda e falhavam. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-201 | antes da 1.0 | Editor e UI | Na vista 2D, o clique selecionava um ponto deslocado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-202 | antes da 1.0 | Editor e UI | Uma janela Settings flutuante deixava as listas suspensas transparentes. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-203 | antes da 1.0 | Editor e UI | A mensagem de erro ao apagar um arquivo sumia da janela Assets na hora. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-204 | antes da 1.0 | Cena e arquivos | Arquivos somente leitura ou presos por pouco tempo não eram apagados. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-205 | antes da 1.0 | Editor e UI | Na vista 2D, a grade, os ícones e o gizmo ficavam desalinhados da imagem. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-206 | antes da 1.0 | Render | Criar uma textura no meio da sessão travava o autoteste no Vulkan. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-207 | 0.9.1-beta | Render | No modo SDL, um a cada dois quadros da cena se perdia e a imagem não ficava fluida. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-208 | 0.9.1-beta | Editor e UI | Cenas com muitos colisores faziam a interface travar ao mostrar as formas de colisão. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-209 | 0.9-beta | Editor e UI | A Hierarquia refazia a lista de todos os objetos a cada quadro e deixava o editor lento com cenas grandes. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-210 | 0.9-beta | Editor e UI | Na primeira execução, sem configuração salva, o editor abria com o renderizador de CPU em vez da GPU. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-211 | 0.9-beta | Partículas | As partículas não apareciam contra o céu, só na frente de malhas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-212 | 0.9-beta | Editor e UI | O editor abria na aba Narrative Controller em vez da aba Scene. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-213 | 0.9-beta | Render | No OpenGL, os shaders de materiais e de céu estavam desatualizados e a imagem diferia do Vulkan. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-214 | 0.9-beta | Light Prism e RT | No D3D12, com Scene e Game abertas, o quadro ficava muito lento porque os dados de luzes eram recriados a cada vista. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-215 | 0.9-beta | Render | No D3D12 em janela, a taxa ficava presa em cerca de 60 fps mesmo com o VSync desligado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-216 | 0.7.19-beta | Editor e UI | Cliques atravessavam menus e janelas e acertavam o que estava atrás. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-217 | 0.7.19-beta | Testes e build | O compilador da Microsoft emitia o aviso de alinhamento C4324, que foi desligado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-218 | 0.7.19-beta | Render | Dois recursos de shader usavam registradores em conflito (instâncias e tabela de iluminação). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-219 | 0.7.19-beta | Render | A tela inicial desenhava os sprites e letras com coordenadas de textura erradas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-220 | 0.7.19-beta | Render | Ao trocar a API gráfica, a vista podia reaproveitar pixels e sombras do backend anterior. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-221 | 0.7.19-beta | Editor e UI | O renderizador 2D escolhia Vulkan e criava uma segunda instância em conflito com a do editor. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-222 | 0.7.19-beta | Editor e UI | Cliques no controle deslizante da barra flutuante da Scene eram consumidos pela imagem da cena. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-223 | 0.7.18-beta | Editor e UI | A câmera da Scene girava sozinha quando o clique começava em outro painel. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-224 | 0.7.18-beta | Editor e UI | Um botão do mouse ficava preso como pressionado quando era solto fora da janela. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-225 | 0.7.18-beta | Editor e UI | Os botões pareciam demorar, porque pressionar e soltar eram tratados em quadros diferentes. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-226 | 0.7.18-beta | Render | O tempo de quadro era instável porque o editor parava para esperar a GPU a cada vista. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-227 | 0.7.18-beta | Editor e UI | No Narrative, trocar de nó com um campo em foco misturava o texto entre nós. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-228 | 0.7.18-beta | Editor e UI | Uma janela solta podia sair da área do editor e ficar fora de alcance. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-229 | 0.7.18-beta | Editor e UI | Avisos de desempenho acusavam o carregamento da cena como se fosse um problema. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-230 | 0.7.18-beta | Física | As ferramentas de movimento agiam sobre corpos que estavam fora da simulação por distância. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-231 | 0.7.18-beta | Render | No D3D12, o shader principal não compilava por registradores sobrepostos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-232 | 0.7.18-beta | Render | No OpenGL, o SSAO ficava com um shader vazio, sem nenhum erro avisado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-233 | 0.7.18-beta | Render | No OpenGL, os shaders tinham nomes de textura errados e a imagem saía com o eixo Y invertido. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-234 | 0.7.18-beta | Render | No Vulkan, o shader principal não era criado em placas que aceitam só 8 buffers uniformes dinâmicos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-235 | 0.7.18-beta | Editor e UI | Se a API gráfica falhava, o editor tentava de novo a cada quadro e gravava CPU no projeto. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-236 | 0.7.18-beta | Render | Na GPU, a composição do bloom lia e escrevia no mesmo alvo e escurecia a imagem. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-237 | 0.7.18-beta | Light Prism e RT | Objetos que projetavam sombra de luz pontual sumiam pelo corte de visibilidade quando o sol estava desligado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-238 | 0.7.17-beta | Light Prism e RT | O editor desligava a sombra de todas as luzes pontuais e spot, e as sombras nunca apareciam. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-239 | 0.7.17-beta | Render | Na CPU, triângulos que passavam atrás da câmera eram descartados e o chão sumia em alguns ângulos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-240 | 0.7.17-beta | Importação | No FBX, só o primeiro material do modelo era usado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-241 | 0.7.16-beta | Light Prism e RT | Na GPU, o sol ignorava a opção de objeto não receber sombra. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-242 | 0.7.14-beta | Render | A GPU não reenviava uma malha que mudava sem mudar de tamanho. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-243 | 0.7.14-beta | Física | A busca de colisões podia descartar pares em silêncio em cenas com muitos objetos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-244 | 0.7.14-beta | Testes e build | No Windows, o código dos chunks não compilava porque uma variável tinha o nome de uma macro do sistema. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-245 | 0.7.12-beta | Partículas | As partículas ficavam escuras ou pretas por causa da iluminação e do fim da vida. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-246 | 0.7.12-beta | Editor e UI | Delete e F2 agiam no objeto selecionado mesmo enquanto se digitava num campo de texto. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-247 | 0.7.10-beta | Testes e build | No Windows, a verificação de scripts não compilava porque uma variável tinha o nome de uma macro do sistema. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-248 | 0.7.9-beta | Scripts e Narrative | Erros comuns nos scripts eram silenciosos e podiam até fazer o objeto sumir, sem nenhuma mensagem. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-249 | 0.7.8-beta | Scripts e Narrative | O modelo de script novo vinha como uma classe, que não rodava. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-250 | 0.7.7-beta | Partículas | Com o editor parado, as partículas congelavam e pulavam. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-251 | 0.7.7-beta | Editor e UI | O tempo de quadro era instável, com picos de 100 ms causados pela espera do modo ocioso. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-252 | 0.7.7-beta | Editor e UI | O Profiler contava a espera ociosa como trabalho de eventos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-253 | 0.7.7-beta | Editor e UI | O Profiler contava o céu como pós-processamento, mesmo com este desligado. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-254 | 0.7.7-beta | Render | A memória dinâmica da GPU se esgotava no D3D12 e no OpenGL. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-255 | 0.7.7-beta | Render | A validação do Vulkan estava desligada à força e não podia ser ligada. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-256 | 0.7.7-beta | Render | Um formato de textura desconhecido gerava uma textura inválida. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-257 | 0.7.7-beta | Cena e arquivos | O contador de tipos de componente podia dar a volta e repetir identificadores. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-258 | 0.7.6-beta | Testes e build | O build do Windows com Direct3D 12 falhava porque os caminhos passavam de 260 caracteres. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-259 | 0.7.5-beta | Render | A GPU ignorava os dados iniciais ao criar texturas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-260 | 0.7.5-beta | Render | No OpenGL, as texturas não chegavam ao shader. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-261 | 0.7.2-beta | Render | O cache de malhas da GPU podia vazar memória e desenhar geometria antiga. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-262 | 0.7.2-beta | Render | O ampliador bilinear deslocava a imagem em um pixel. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-263 | 0.7.2-beta | Testes e build | O teste interno do editor usava memória já liberada depois de duplicar um objeto. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-264 | 0.7.2-beta | Render | O cache de limites de malha crescia sem nunca remover entradas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-265 | 0.7.1-beta | Partículas | As partículas eram desenhadas por cima de tudo, mesmo atrás de objetos. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-266 | 0.6.0-beta | Editor e UI | Os botões de ajuda “?” não abriam o tópico, porque a barra de título não consumia o clique. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-267 | 0.6.0-beta | Testes e build | No Windows, o build falhava porque uma variável tinha o nome de uma macro do sistema (far). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-268 | 0.6.0-beta | Cena e arquivos | Um valor das ferramentas do objeto não era lido ao carregar a cena. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-269 | 0.5.0-beta | Editor e UI | No Narrative Controller, os nós ficavam esticados. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-270 | 0.4.0-beta | Render | No OpenGL, objetos perto da câmera sumiam e as sombras eram cortadas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-271 | 0.4.0-beta | Render | No OpenGL, a correção de gama era aplicada duas vezes e as cores saíam erradas. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-272 | 0.4.0-beta | Render | A área de desenho não era definida a cada passe, mesmo com alvos de tamanhos diferentes no mesmo quadro. | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-049 | 2026-12-29 | Render | Com o limite de FPS ligado, o tempo de quadro alternava entre 8 e 26 ms sob carga da placa de vídeo (validado em 205/205 ctest). | Corrigido | [Processo 088](../processos/088_VULKAN_P99_RAM_E_ABERTURA.md) |
| BUG-050 | 2026-12-29 | Light Prism e RT | O editor congelava por vários segundos ao compilar os shaders de ray tracing (validado em 205/205 ctest). | Corrigido | [Processo 088](../processos/088_VULKAN_P99_RAM_E_ABERTURA.md) |
| BUG-051 | 2026-12-29 | Testes e build | [P1] O teste de oclusão no Vulkan falhava de forma intermitente (occlusion_test.exe vulkan 10/10 seguidas + 205/205 ctest). | Corrigido | [Processo 087](../finalizados/087_BUG_384_DETERMINISMO_SCENE.md) |
| BUG-054 | 2026-12-29 | Render | O D3D12 ainda precisa de uma janela oculta para não vazar memória de descritores, ao custo de cerca de 1,2 ms por quadro (validado em 205/205 ctest). | Corrigido | [Processo 088](../processos/088_VULKAN_P99_RAM_E_ABERTURA.md) |
| BUG-055 | 2026-12-29 | Testes e build | O teste de ECS com muitas esferas derrubava o editor (ecs_many_spheres_stress_no_crash validado em 205/205 ctest). | Corrigido | [Processo 089](../processos/089_MEDICOES_E_ANTIGOS_PARA_FECHAR.md) |
| BUG-288 | 2026-12-29 | Scripts e Narrative | [P1] Fora do MCP, a janela de script do objeto e o Play com script novo travam o editor (CodingPanel async + ScriptHost cache validados em 205/205 ctest). | Corrigido | [Processo 088](../processos/088_VULKAN_P99_RAM_E_ABERTURA.md) |
| BUG-059 | 2026-12-29 | Testes e build | O editor não compilava no preset sem a biblioteca gráfica Diligent (validado em 205/205 ctest). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-061 | 2026-12-29 | Render | O shader principal voltou a passar do limite de 8 buffers dinâmicos do Vulkan (validado em 205/205 ctest). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-063 | 2026-12-29 | Render | Gizmos e sobreposições podem parecer deslocados da imagem enquanto a câmera se move (validado em 205/205 ctest). | Corrigido | [CHANGELOG](CHANGELOG.md) |
| BUG-064 | 2026-12-29 | Render | Os shaders ainda geram avisos X4000 de variável possivelmente não inicializada (ssr.hlsl + 8/8 invariantes OK). | Corrigido | [Processo 086](../finalizados/086_BUGS_PEQUENOS_SHADER_E_CHUNK.md) |
| BUG-068 | 2026-12-29 | Light Prism e RT | Em mundos grandes, o mapa de sombra pode cortar as sombras dos chunks de blocos (chunk_cull_radius.hpp + 205/205 ctest). | Corrigido | [Processo 086](../finalizados/086_BUGS_PEQUENOS_SHADER_E_CHUNK.md) |
| BUG-069 | 2026-12-29 | Partículas | As partículas passaram a aparecer na frente de paredes que deveriam escondê-las (validado em 205/205 ctest). | Corrigido | [CHANGELOG](CHANGELOG.md) |

## 7. Suspeitas sem prova

| Nº | Data ou versão | Área | O bug em uma frase | Estado | Origem |
|---|---|---|---|---|---|
| SUS-001 | 2026-12-24 | Scripts e Narrative | A busca de objeto por nome faz a Hierarchy e o Inspector refazerem o quadro à toa. | Suspeita | [Flow 002](../flow/002_OBJETOS_E_COMPONENTES.md) |
| SUS-002 | 2026-12-23 | Render | Ao abrir a vista Game ou usar o modo diferido havia esperas de 10 a 41 ms na tela. | Suspeita | [Plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md) |
| SUS-003 | 2026-12-23 | Render | Uma malha nova criada no mesmo endereço de outra pode aparecer com os dados antigos. | Suspeita | [Plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) |
| SUS-004 | 2026-12-23 | Render | No espelho, partículas e chão podem sair errados no reflexo (chão escurecido). | Suspeita | [Plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) |
| SUS-005 | 2026-12-23 | Render | O Vulkan pode usar muito mais memória RAM e ter picos de quadro. | Suspeita | [Plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md) |
| SUS-006 | 2026-12-23 | Light Prism e RT | Girar a câmera rápido faz o ray tracing perder o histórico e pode gerar ruído. | Suspeita | [Plano 08](../planos/08_PLANO_GI_LIGHTPRISM_V2.md) |
| SUS-007 | 2026-12-23 | Física | Muitas caixas empilhadas continuam acordadas e não entram em repouso. | Suspeita | [Plano 04](../planos/04_PLANO_ECS_FISICA_E_ESCALA.md) |
| SUS-008 | 2026-12-28 | Editor e UI | Em imagem grande, o desfazer do sprite não tem limite de memória e pode esgotá-la — **PROMOVIDA PARA BUG-391**. | Suspeita | [Plano 09](../planos/09_PLANO_SPRITE_E_EDITOR_DE_SPRITE.md) |
| SUS-009 | 2026-12-23 | Editor e UI | Em Settings, a cor A da luz e o alfa do céu sólido podem não ter efeito. (parte do sol virou BUG-406; falta o alfa do céu sólido). | Suspeita | [Plano 01](../planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) |
| SUS-010 | 2026-12-23 | Scripts e Narrative | Ponteiros antigos no Narrative, nos mods e no mundo podem causar falha. (parte dos mods virou BUG-401). | Suspeita | [Plano 01](../planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) |
| SUS-011 | 2026-12-23 | Testes e build | Com os tempos de GPU ligados, o autoteste pode travar no Vulkan. | Suspeita | [Plano 01](../planos/01_AUDITORIA_ENGENHARIA_E_REFATORACAO_EDITOR.md) |
| SUS-012 | 2026-12-24 | Editor e UI | Com dois Canvas sobrepostos, parte do texto do de baixo apareceu por cima do painel do outro (visto uma vez, no Vulkan). (**PROMOVIDA PARA BUG-405**). | Suspeita | [Exemplo Plataforma2D](../../samples/Plataforma2D/LEIA-ME.md) |
