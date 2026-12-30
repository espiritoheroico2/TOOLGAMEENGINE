# 12 — Melhoria de arquitetura em 10 etapas (ToolEngine + Light Prism)

> Criado em 2026-12-22. Planejado por Claude (Opus) e Gemini Neon, a partir de duas auditorias externas conferidas contra o código atual.
> **Estado (23/12/2026):** Etapa 1 com build e testes feitos às 21:34 (selftest 1.161/0, ctest 140/141), faltando conferir os baselines S0 a S3; Etapa 2 feita; Etapa 3 quase completa (OpenGL e shaders unificados aprovados no build de 23/12; faltam os avisos X3571, X3577, X4000 e X4714 do compilador). Etapa 4 feita (lotes E1 a E4 do plano 14). Etapa 5 em andamento (E5, partes 1 e 2). Etapa 6 feita, menos o gate local único. Etapa 7 só com o inventário dos campos. Etapa 8 em andamento junto com o render graph da etapa 10, começando pelo bloom. Etapa 9 não iniciada. Etapa 10: passos 1 e 2 do render graph feitos (ver "Ordem de execução" no plano 03). Os baselines S0 a S3 da etapa 1 continuam sem conferência. As duas auditorias de 22/12 estão conferidas na seção 5 do [plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md).

**Fontes**

- Auditoria A: `TOOLGAMEENGINE_Auditoria_Organizacao_Arquitetura_2026-12-21.md` (organização, compilação, fronteiras).
- Auditoria B: `investiga_o_mge_toolengine_auditoria_light_prism_gi_lumen_e_ambient_occlusion.md` (Light Prism, GI, AO).
- Planos já ativos: 01 (editor), 02 e 08 (GI), 03 (GPU, RenderGraph e shaders), 04 (ECS, física e partículas).

Este plano define a **ordem** e os **critérios de aceite**. O detalhe técnico que já existe nos planos acima continua lá.

---

## 1. Resumo

As auditorias acertam no principal: a engine ficou cara de mudar. Um único arquivo compilado (`apps/editor/main.cpp`) carrega o editor inteiro, `gpu_renderer.hpp` passa de 6 mil linhas e os shaders da Light Prism existem em cópias que já divergem.

Alguns achados já estavam resolvidos ou eram baseados em versão antiga, e algumas soluções propostas criariam problemas novos. Por isso cada item foi conferido no código antes de entrar aqui (seções 2 e 3).

A ordem segue três regras:

1. **Medir antes de mexer.** Sem baseline não dá para provar ganho nem perceber regressão.
2. **Baratear a mudança primeiro.** Com build e testes mais rápidos, todas as etapas seguintes custam menos.
3. **Dividir o renderer antes de acrescentar GI e AO.** Recurso novo dentro do arquivo monolítico teria de ser movido depois.

---

## 2. Achados da Auditoria A

| ID | Achado | Conferência no código | Gravidade adotada | Etapa |
|---|---|---|---|---|
| A-01 | Headers do editor usados como unidades de implementação | Procede. O CMake compila `main.cpp` e `image_io.cpp`; `editor_state.hpp` ainda inclui 7 implementações no rodapé | Crítica | 4 e 5 |
| A-02 | `Editor` concentra responsabilidades demais | Procede. Fica depois de A-01, que sozinho já reduz o build | Alta | 7 |
| A-03 | `selftest.hpp` monolítico e CMake repetitivo | Procede | Alta | 6 |
| A-04 | Sem fonte única de shaders | Procede e é pior que o relatado: 6 arquivos já divergem | Alta | 3 |
| A-05 | Duas arquiteturas de partículas | Procede em parte. O comentário do CMake está desatualizado | Média | 10 |
| A-06 | Documentação divergente | Procede | Média | 6 |
| A-07 | Logs na raiz e saída de build misturada | Procede. Qualquer pasta de build grava em `Projeto Final/` | Alta | 2 |
| A-08 | Fronteiras nominais entre módulos | Em parte. Headers pequenos podem continuar assim; o defeito real é `tool_physics` recompilado por consumidor | Média | 4 |
| A-09 | Sem CI, CODEOWNERS e modelo de PR | Em parte. Um gate local resolve o fluxo atual; CI remota é opcional | Baixa | 6 |

## 3. Achados da Auditoria B

| Achado | Conferência no código | Decisão | Etapa |
|---|---|---|---|
| `Present` alto no D3D12 | Correção antiga se perdeu: `third_party/DiligentCore` foi extraído de novo e não é versionado | Remedir; depois patch versionado aplicado pelo CMake | 2 |
| OpenGL falhando | Procede (`gpu_test_opengl`) | Corrigir | 3 |
| Limite de 8 buffers dinâmicos no Vulkan AMD | Procede; `pbr.hlsl` já está no limite | Checagem automática em `check_bindings.py` | 3 |
| `gpu_renderer.hpp` monolítico | Procede | Dividir por passe | 8 |
| `rt_lightprism` caro | Procede em parte | Teto adaptativo e aviso X4714 | 10 |
| DDGI sem orçamento dinâmico | Em parte. Near e Far já dividem o orçamento | Falta tratar corte de câmera e repouso | 9 |
| Cache de shaders | Já existe cache próprio de bytecode. O archiver do Diligent continua desligado | Nada agora; PSO do driver fica no plano 03 | — |
| AO aplicado em luz direta | Já corrigido: só no difuso, com oclusão especular de Lagarde | Manter | — |
| Espelho planar e perfis SSS repetidos | Já corrigidos | Falta só o aviso quando passar de 64 perfis | 10 |
| SSILVB (AO com luz indireta) | Boa ideia, mas o código sugerido tem erros: bent normal não calculada, raio fixo em UV, sem Reversed-Z, energia em dobro | Adiar até haver HDR linear e filtro temporal de GI | Futuro |

**Fora do plano:** LPV, HBAO, HDAO, APV, Radiance Cascades 3D, VXGI e cards/SDF no estilo Lumen. Froxel, ReSTIR e atlas de sombras só voltam à pauta depois da etapa 8. Motivo: custo alto para a RX 6500 XT ou sobreposição com o que já existe.

---

## 4. Regras de execução

Valem as [140 leis](../140_LEIS_DE_ENGENHARIA.md). Abaixo fica só o que é próprio deste plano.

- **Papéis:** Opus e Gemini Neon planejam e revisam. Hydrogen e Helium programam, em arquivos disjuntos. Claude valida, compila e testa.
- **Segunda opinião:** todo diagnóstico e toda conclusão de etapa passam pelo Neon, quando houver créditos. Sem ele, a conferência é na documentação oficial.
- **Build:** um só, depois das etapas 3 a 8 (ordem de 22/12), Release, `--parallel 5`, com o editor fechado. Antes dele, testes isolados fora de `out/`.
- **Testes por bloco:** `ctest` completo e `ToolEditor.exe --selftest`. Nenhum check é afrouxado para passar.
- **Git:** o usuário faz commit e push. Remoções vão para `C:\Notused`, com confirmação.
- **Cena de medição:** `Meu Jogo2` pode ser aberta e medida, nunca salva.

### 4.1 Medição antes e depois

Cenários de cerca de 60 segundos, mediana de 3 rodadas.

| Cenário | O que mede |
|---|---|
| S0 | Build incremental após tocar em um painel, e número de objetos recompilados |
| S1 | Present, GI e AO na cena principal (D3D12 e Vulkan) |
| S2 | Ray tracing contra Light Prism |
| S3 | ECS, física e memória |

Uma etapa sem mudança visual **reprova** se a média piorar mais de 5% e mais de 0,25 ms, ou se o p99 piorar mais de 10%. Variações abaixo de 3% ou 0,15 ms contam como ruído. Esses limites são estimativa inicial e devem ser ajustados com a dispersão medida na etapa 1.

---

## 5. As 10 etapas

| # | Etapa | Depende de | Ganho principal |
|---|---|---|---|
| 1 | Estabilização e baseline | — | Testes confiáveis |
| 2 | Present D3D12 e saída de build | 1 | Fluidez e segurança do executável |
| 3 | Shaders: fonte única, OpenGL e limites | 1 | Três backends coerentes |
| 4 | Editor em `.cpp`, parte 1 | 1 | Build incremental |
| 5 | Editor em `.cpp`, parte 2 | 4 | Build incremental |
| 6 | Selftest modular, CMake e documentação | 5 | Testes rápidos e filtráveis |
| 7 | Contextos do `Editor` e fronteira com a engine | 5 | Menos acoplamento |
| 8 | Divisão do `gpu_renderer` | 3 | Base para GI, AO e RenderGraph |
| 9 | GI e AO da Light Prism | 2, 7, 8 | Qualidade e custo de GPU |
| 10 | RenderGraph, partículas, orçamento de RT e validação | 8, 9 | Memória de GPU e fechamento |

As etapas 2, 3 e 4 podem ser programadas em paralelo, exceto nos arquivos `CMakeLists.txt`, que entram em sequência. O build e os testes continuam um por vez.

### Etapa 1 — Estabilização e baseline

- **Objetivo:** suíte verde e números de partida.
- **Feito (no build de 22/12, 21:34):** crash do selftest (atlas de texto não carregado); chamadas `end()` sem `begin()` no DDGI; teste de face invertido no `DdgiTraceDxr`, que matava as sondas ao ar livre no D3D12.
- **Também feito:** cor do material Unlit, que passava por tonemap e lavava os sprites; confiança das sondas, que caía perto do piso; cena de medição do GI, que não reagia ao defeito das sondas e agora falha quando ele volta.
- **Falta:** gravar S0 a S3 (não verificado nesta revisão). Build e testes completos: feitos em 22/12, 21:34.
- **Arquivos:** `selftest.hpp`, `selftest_gi_measure.hpp`, `gpu_renderer.hpp`, `soft_renderer.hpp`, `pbr.hlsl`, `DdgiTraceDxr.compute.hlsl` e `DdgiSample.hlsli` (cópias em `third_party/` e `assets/`).
- **Aceite:** selftest sem falhas em D3D12 e Vulkan; no `ctest`, só `gpu_test_opengl` pode falhar (etapa 3); baselines gravados.
- **Volta atrás:** reverter cada correção em separado.

### Etapa 2 — Present D3D12 e saída de build

- **Objetivo:** provar onde o tempo do `Present` é gasto e corrigir de forma que não se perca de novo.
- **Trabalho:**
  1. Medir por dentro `SwapChainD3D12Impl::Present()`: `Flush`, `WaitForFrame`, `Present` do DXGI e `FinishFrame`. Hoje tudo entra em `presentSwapMs`.
  2. Remedir no código atual. Só seguir se o problema aparecer.
  3. Comparar variantes: `FLIP_DISCARD`; tearing permitido apenas sem VSync e fora de tela cheia; espera única em vez de duas; 3 buffers.
  4. Guardar a variante vencedora como patch versionado no repositório, aplicado e conferido pelo CMake.
  5. Criar a opção `TOOL_OUTPUT_TO_FINAL`, ligada só no preset principal. Ignorar logs e pastas de build no `.gitignore`.
- **Aceite:** menor p50 e p99 de `presentSwapMs` em S1; nenhum erro da RHI em 3 ciclos de redimensionar, tela cheia e troca de API; build secundário não toca em `Projeto Final/`.
- **Risco:** alto em redimensionamento, porque a flag de tearing precisa estar também em `ResizeBuffers`.
- **Volta atrás:** desligar o patch no CMake.

**Resultado parcial (22/12/2026)**

O `Present` é o sintoma. A amostragem da pilha da thread principal mostrou que quase todo o tempo é gasto **dentro do driver da AMD** (`amdxc64.dll`), em espera proposital. O registro mostra o **Radeon Anti-Lag ligado** na RX 6500 XT. Ele atrasa a CPU tentando prever o quadro.

| Evidência na cena Main, D3D12, com o Anti-Lag ligado | Valor |
|---|---|
| Média do editor | cerca de 42 FPS |
| Quadros alternados na GPU | 9 ms e 24 ms, com o mesmo trabalho |
| GPU parada antes de cada quadro lento | cerca de 15 ms; o clock cai e os primeiros passes ficam de 4 a 5 vezes mais lentos |
| Amostras da thread principal no driver | cerca de 9 em cada 10 |

- **Confirmado:** com o Anti-Lag desligado pelo usuário, a mesma cena foi de 43 para cerca de 125 FPS e o p95 caiu de 39 para 9 ms. É configuração do usuário; a engine não a altera.
- **Descartado por medição:** `FLIP_DISCARD`, 3 buffers, objeto de latência, prioridade do processo e swapchain D3D11 anterior do SDL. Uma rodada isolada deu 100 FPS e não se repetiu nas 10 medições seguintes, em 4 aberturas do editor.
- **Mantido:** tearing com VSync desligado, em `cmake/patches/`. No programa mínimo, sempre 75 contra 109 FPS. No editor, sozinho, não resolve.
- **Medidor corrigido:** `gpuFrameMs` mostrava só o quadro barato quando dois quadros eram lidos juntos. Agora usa a média (cerca de 17 ms em vez de 9).
- **Queda do Vulkan, causa encontrada:** os shaders da interface usavam `0xFFFFFFFF` como "sem recorte". O driver da AMD antecipa a leitura `ClipVolumes[0xFFFFFFFF]` para antes do `if`, acessa uma página não mapeada e o dispositivo é perdido. O `ERROR_OUT_OF_HOST_MEMORY` na swapchain era consequência.
- **Correções estruturais, escritas em 22/12:**
  - **Tabelas da GPU sem sentinela:** o registro 0 é neutro e todo índice é válido; ter ou não ter é um bit separado. Vale para recorte e material da interface, sombras de luz e luz volumétrica.
  - **Perda de dispositivo:** o DiligentCore guarda o primeiro erro fatal (`GetDeviceStatus`), a RHI expõe `IDevice::isLost()` e reporta `TOOL-E155`, e o editor recria o dispositivo. Se perder de novo em menos de 60 s, vai para a CPU.
  - **Sincronização da janela no Vulkan:** a primeira barreira da imagem espera os mesmos estágios do semáforo de aquisição.
  - **Leitura fora do limite:** `robustBufferAccess` ligado por padrão (`DeviceInfo::robustBufferAccess`).
  - **Patches do DiligentCore:** `present` e `vulkan`, em `cmake/patches/`; o configure para com erro se um deles não entrar.
- **Feito:** `.gitignore` e `TOOL_OUTPUT_TO_FINAL` (desligado nos presets `full` e `beta`). Conferido na configuração: desligado, o editor sai em `<build>/Projeto Final`.
- **Testes do build de 22/12, 21:34, com tudo acima:**
  - selftest com 1.161 verificações e nenhuma falha;
  - ctest com 140 de 141. Falha só `gpu_test_opengl` (textura, filtros e lote de 3.000 desenhos saem errados), antiga, da etapa 3;
  - aceite em janela aprovado nas duas APIs, com 0 erros da RHI: Vulkan de 111 a 126 FPS, D3D12 de 112 a 130 FPS, VSync desligado;
  - Vulkan aberto 7 vezes (cenas `teste`, `Main` e `teste world builder`): nenhuma queda e nenhum `TOOL-E155`;
  - recuperação testada com perda real só em D3D12 (`device_loss_d3d12`). Falta o equivalente em Vulkan.
- **VSync no Vulkan, corrigido em 22/12:** o registro anterior de defeito estava errado. Em regime são 60,0 FPS e p99 de 17,1 ms, igual ao D3D12. O engasgo medido (p99 perto de 68 ms) é só dos quadros logo após mudar a opção, quando o Vulkan recria a swapchain.
- **Ordem das pendências:** ver o [plano 14](../planos/14_PLANO_PENDENCIAS_E_ESTABILIDADE.md).
- **Auditoria de gambiarras, 22/12.** Corrigidas:
  - objetos da GPU liberados pela fence do quadro, e não por uma contagem de 4 quadros;
  - `TOOL_RT_TLAS_EVERY_FRAME`, `TOOL_RT_DXR_BACKFACE` e a global de shader `gSunFromRt` removidas; as outras chaves `TOOL_*` do editor lidas só em `dev_flags.hpp`;
  - material de partícula com um formato só, sem bit de "legado";
  - `Json::find` com versão `const`, no lugar de 15 `const_cast` na narrativa;
  - apagar um asset não pausa mais a interface;
  - SpriteUI configurada num bloco só, alvo `tool_editor_engine` no lugar de 35 listas repetidas, e o build não escreve mais na pasta de fontes;
  - teste `Shaders.Mirror` para os 20 shaders que devem ser iguais aos da Light Prism.
- **Auditoria, trabalho grande que fica nas etapas:** 6 shaders divergentes (3), editor em `.cpp` e estado global (4, 5 e 7), dois caminhos de desenho da interface e quatro mecanismos de ponteiro (7), `gpu_renderer` e três caminhos de cena (8), GI antigo na CPU (9), buffers todos dinâmicos na RHI e envios extras (10).
- **Não é gambiarra:** `shrink = 0` nos layouts (uso normal de flexbox).
- **Corrigido junto:** o cache de texto da interface reconhecia atlas recarregado pelo endereço de memória e às vezes mantinha medidas antigas. Agora usa `TextAtlasSet::revision()`.
- **Para a etapa 4:** recompilar após mudar o DiligentCore leva de 9 a 14 minutos. São 151 links, que somam 2.544 s, contra 208 s de compilação. O maior ganho está em ligar menos executáveis, não só em dividir o editor em `.cpp`.

### Etapa 3 — Shaders: fonte única, OpenGL e limites

- **Objetivo:** uma origem para cada shader e três backends coerentes.
- **Trabalho:**
  1. Fonte única em `third_party/LightPrism/shaders`. O espelho em `assets/` é gerado e conferido por SHA-256 no `ctest`.
  2. **Feito em 23/12.** Reconciliar os 6 divergentes: `ClusterCullCount`, `ClusterCullFill`, `Cluster.hlsli`, `ClusterLighting.hlsli`, `Ibl.hlsli`, `Shadow.hlsli`. O que é da engine vira macro ou vai para `engine_shadows.hlsli`. `PointShadow.hlsli` fica na engine.
  3. Corrigir `gpu_test_opengl`. **Feito em 22/12,** provado em executável isolado nas três APIs; falta o `ctest` do build único.
  4. `check_bindings.py` reprova qualquer pipeline acima de 8 UBOs ou 8 SSBOs dinâmicos. Hoje a contagem não cobre todos os pipelines.
  5. Tratar os avisos X3571, X3577, X4000 e X4714.
- **Aceite:** `ctest` totalmente verde, incluindo OpenGL; editar só o espelho faz o teste falhar; diferença máxima de 1/255 por canal antes e depois, em D3D12 e em Vulkan.
- **Volta atrás:** o espelho atual é preservado até a imagem ser validada.

### Etapa 4 — Editor em `.cpp`, parte 1

- **Objetivo:** tirar do `main.cpp` os painéis independentes (`settings_panel`, `inspector_panel`) e os módulos menos acoplados, que ainda usam `Editor`.
- **Trabalho:** converter `settings_panel`, `inspector_panel`, `selftest`, `editor_persistence` e `editor_menu_controller`; criar `selftest_types.hpp` para quebrar o ciclo com `editor_settings_controller`; tornar `tool_physics` uma biblioteca estática; criar `add_editor_test()` no CMake.
- **Aceite:** mesma contagem de checks; meta inicial de S0 em até 50% do baseline; nenhuma mudança visível no editor.
- **Risco:** definições duplicadas e ordem de inicialização de globais.
- **Volta atrás:** por módulo; cada conversão é independente.

### Etapa 5 — Editor em `.cpp`, parte 2

- **Objetivo:** remover do rodapé de `editor_state.hpp` as 7 implementações incluídas e o bloco do Mesh Editor.
- **Trabalho:** criar `tool_editor_core` com `editor_hier`, `em_sync`, `gi_sync`, `editor_play`, `scene_logic`, `editor_scripts`, `ecs_test` e `console_commands`; depois os três controladores grandes, com `EditorHostState` no lugar dos `extern` e do namespace anônimo.
- **Aceite:** alterar um painel não recompila o editor inteiro; `editor_state.hpp` sem implementação no rodapé.
- **Volta atrás:** por módulo.

### Etapa 6 — Selftest modular, CMake e documentação

- **Objetivo:** rodar só a parte afetada durante o trabalho, sem perder a suíte completa.
- **Trabalho:** `SelfTestRegistry` com 6 suítes (projeto e assets; cena, ECS e play; render; painéis; scripts; world builder); manter `--selftest-filter`; gate local único (build, bindings, `ctest`, selftest); atualizar índice, `BOOK.md`, `README.md` e comentários defasados do CMake.
- **Aceite:** contagem total de checks igual ou maior; cada suíte roda sozinha; CI remota só se o usuário quiser.
- **Estado (23/12):** feito com sete suítes, pelo tema dos arquivos que já existiam: `project` 214 verificações, `play` 242, `world` 80, `render` 90, `light` 335, `rt` 152 e `content` 64. A soma é 1.177, igual à rodada completa. Rodar separado mostrou dois testes que dependiam de objetos criados por outra parte; os dois foram corrigidos. Falta o gate local único.

### Etapa 7 — Contextos do `Editor` e fronteira com a engine

- **Objetivo:** dividir `Editor` por responsabilidade.
- **Antes:** inventário dos campos de `Editor` por quem lê e quem escreve. Sem singletons nem `EditorManager`.
- **Trabalho:** extrair, um por lote, `EditorUiContext`, `EditorSessionContext`, `EditorSceneContext` e `EditorRenderContext`; criar `tool::scene_components` e `tool::scene_sync`.
- **Ajuste sobre a auditoria:** não mover `components.hpp` e `em_sync.hpp` direto para `tool::scene`, porque isso faria a cena depender de render, áudio e editor.
- **Aceite:** projetos antigos abrem e salvam igual; ordem de destruição dos recursos de GPU preservada; painéis sem incluir `gpu_renderer.hpp`.
- **Risco:** alto no contexto de render, que por isso fica por último.

### Etapa 8 — Divisão do `gpu_renderer`

- **Objetivo:** permitir mexer em um passe sem recompilar nem arriscar os outros.
- **Trabalho:** trocar o cache de malhas por ponteiro (`const Mesh*`) por identificador com geração, para uma malha recriada no mesmo endereço não reaproveitar dados velhos; mover a implementação para `.cpp` em biblioteca estática; extrair primeiro pós-processo, AO, volumétrico/SSR e DDGI; depois RT, sombras/espelho e geometria.
- **Aceite:** diferença máxima de 1/255 por canal antes e depois, em cada backend; tempos de CPU e GPU dentro do ruído; nenhuma mudança de comportamento no mesmo lote.
- **Risco:** barreiras de recurso no Vulkan. Rodar com validação ligada.
- **Junto com o render graph (decisão de 23/12):** cada passe extraído já declara leitura e escrita. A ordem dos passes está no [plano 03](../planos/03_PLANO_GPU_END_TO_END_RENDERGRAPH_E_SHADERS.md). O corte automático e o reaproveitamento de memória continuam na etapa 10.

### Etapa 9 — GI e AO da Light Prism

- **Objetivo:** GI estável e mais barato, e AO mais fiel.
- **GI (detalhe no plano 08):** confiança das sondas, gamma, histerese, limiar contínuo, grupos 8x8, formato R11G11B10F, filtro temporal, corte de câmera, repouso e amostragem de uma luz por raio. No DXR entram aqui a normal real do triângulo, instâncias com escala negativa e o teste de face dos reflexos (`rt_refl.hlsl`).
- **AO:** multi-bounce de Jimenez e aviso X3571; depois bent normal no GTAO e micro-sombra.
- **Aceite:** metas de tempo e de variação de luminância do plano 08; tempo de GPU do GI menor que o baseline em S1 e S2; cada item com chave própria.
- **Volta atrás:** cada item desliga por configuração.

### Etapa 10 — RenderGraph, partículas, orçamento de RT e validação

- **Objetivo:** fechar a base e validar tudo junto.
- **Trabalho:** RenderGraph mínimo, primeiro sem reaproveitar memória (`TOOL_RG_NO_ALIAS`); alvo de cor HDR linear (RGBA16F) com tonemap no pós-processo, conforme o plano 03; um contrato único de partículas; teto adaptativo do RT; três níveis de qualidade (Compatível, Padrão e Entusiasta); aviso de limite de perfis SSS.
- **Aceite:** protocolo de 5 minutos sem crescimento contínuo de memória; S0 a S3 comparados com a etapa 1; relatório final com o que melhorou, o que não mudou e o que piorou.

---

## 6. Principais riscos

| Risco | Onde | Como reduzir |
|---|---|---|
| Limite de descritores no Vulkan AMD | 3, 8, 9 | Checagem automática antes de acrescentar buffer |
| Redimensionamento e tela cheia | 2 | Teste manual e troca de API na mesma sessão |
| Definições duplicadas e ciclos de include | 4, 5, 7 | Um módulo por vez, com teste de contagem |
| Barreiras de recurso | 8, 10 | Camada de validação e comparação de imagem |
| Projetos e shaders antigos | 3, 7 | Abrir e salvar projetos existentes no aceite |

## 7. Depois deste plano

- Física do Newtoon na GPU, experimental: ver o [plano 13](../planos/13_PLANO_NEWTOON_GPU.md) e `docs/estudos/NEWTOON_GPU.md`.
- Escala de ECS e do Newtoon (repouso por ilha e `ChangeTracker`): continua no plano 04.
- SSILVB, froxel, ReSTIR e atlas de sombras: reavaliar com os números da etapa 10.
