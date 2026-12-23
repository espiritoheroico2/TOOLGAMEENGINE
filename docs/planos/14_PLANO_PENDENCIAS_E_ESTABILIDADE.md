# 14 — Pendências e estabilidade

> Criado em 22/12/2026. Complementa o plano 12: aqui fica a **ordem** para fechar o que está pendente sem abrir problema novo. O detalhe das etapas de arquitetura continua no plano 12.
>
> **Estado (22/12, noite):**
> - B, C e D escritos e testados em separado; falta o build único para a prova completa. No C, os 6 shaders divergentes continuam abertos.
> - A (som) em conferência. E é o próximo. F vem depois do E, e G só depois do build.
> - Entraram neste plano duas auditorias de 22/12, conferidas no código (seção 5).

## 1. Por que uma correção abria outro problema

| Causa | Evidência | Resposta |
|---|---|---|
| Arquivos centrais enormes, que quase toda mudança toca | `main.cpp` aparece em 142 dos 308 commits; `editor_state.hpp` tem 4.536 linhas e aparece nos includes de 34 arquivos; `gpu_renderer.hpp` tem 6.241 linhas | Blocos E e F |
| Nenhum teste abria o editor em janela | A queda do Vulkan passou por todos os testes automáticos | Bloco B |
| Regras que o código não declara | A engine liga textura pelo nome; o gerador de GLSL mudou os nomes e nada acusou | Bloco C: a regra vira teste |
| Falha conhecida que fica aberta | `gpu_test_opengl` falha desde o início de dezembro, e por isso um teste vermelho parecia normal | Bloco C: `ctest` sem nenhuma falha |
| Medição curta tratada como defeito | O "engasgo do VSync no Vulkan" era a troca da opção, não o uso | Regra 1 da seção 2 |
| Muita mudança acumulada sem commit | 76 arquivos alterados (+6.405 / −8.958 linhas) antes da integração do som | Um ponto de retorno por bloco |
| Documento que não acompanha o código | A lista antiga ainda pedia para remover esperas da GPU que já não existem | Regra 6 |

## 2. Processo fixo

Vale para todo item, inclusive os feitos por subagente.

1. **Reproduzir.** Medir em regime, duas vezes, separado de troca de opção, abertura de cena e compilação de shader. Sem reprodução, o item é "a remedir", não "defeito".
2. **Mapear do início ao fim.** Listar quem produz o dado, quem consome, nas três APIs, no editor, no Play, nos testes e nos projetos antigos.
3. **Teste que falha.** Escrever antes da correção e ver falhar pelo motivo certo.
4. **Corrigir na origem,** num lugar só. Se a correção pede exceção em outro ponto, o desenho está errado: voltar ao passo 2.
5. **Varredura completa,** uma vez, depois de A a F: build, selftest, `ctest`, editor em janela nas duas APIs principais e abertura das cenas de referência. Até lá não há build da engine: cada lote é provado por teste isolado, fora de `out/`, e por conferência de sintaxe.
6. **Registrar** causa, prova e o que não foi verificado. Atualizar o documento no mesmo bloco.
7. **Ponto de retorno.** O usuário faz o commit do bloco antes de o próximo começar.

**Trabalho de subagente:** cada um recebe arquivos, limites e critérios de aceite. Quem coordena lê o diff, repete os testes e procura teste afrouxado, cópia de código e desvio de escopo. O relatório sozinho não aprova nada.

**Entrega do subagente:** objetivo, commit-base, arquivos, decisões, dependências antes e depois, testes feitos, testes não feitos, riscos e como reverter.

**Pesquisa:** decisão sobre API gráfica, DXGI, Diligent ou C++ é conferida na documentação oficial, sem enviar dados do projeto.

**Regra de parada:** se a mesma área falhar três vezes, parar de corrigir e rever o desenho.

## 3. O que foi reclassificado

| Item | Antes | Agora |
|---|---|---|
| VSync no Vulkan | Defeito aberto | **Não é defeito em uso normal:** 60,0 FPS e p99 de 17,1 ms, igual ao D3D12. Só há engasgo logo após mudar a opção, porque o Vulkan recria a swapchain |
| Espera da GPU ao montar BLAS e TLAS | Pendente | **Já removida.** As esperas que restam em `diligent_device.cpp` são de leitura síncrona de textura e buffer |
| H-1 a H-3 "pendentes de build" | Pendente no `BOOK.md` | **Compilados e testados** em 22/12, às 21:34 |
| `occlusion_gpu_vulkan` intermitente | Falha | Passou na última rodada. **A remedir:** 10 repetições seguidas |

## 4. Ordem de execução

```mermaid
flowchart LR
    A["A. Som: PSS"] --> B["B. Rede de proteção"]
    B --> C["C. Shaders e OpenGL"]
    B --> D["D. Assets"]
    C --> E["E. Editor em .cpp"]
    D --> E
    E --> F["F. Renderizador"]
    F --> G["G. GI, RT e desempenho"]
```

C e D podem ser programados em paralelo, porque não usam os mesmos arquivos. O build é um só, depois de A a F e antes de G.

### Bloco A — PSS como sistema principal de som (em andamento)

Comparação feita antes da troca:

| Recurso atual | Na PSS | Situação |
|---|---|---|
| WAV e MP3 | Sim, e também FLAC, Ogg Vorbis e o áudio de MKV/WebM | Ganho |
| WAV comprimido (ADPCM, A-law, mu-law) | Não lê | **Lacuna:** implementar na PSS |
| Prioridade quando as vozes acabam | Recusa o som novo em vez de tirar o menos importante | **Lacuna:** implementar na PSS |
| Mudo por barramento | Só volume | **Lacuna:** implementar na PSS |
| Saída no Linux e no macOS | Só Windows | **Lacuna:** saída por miniaudio apenas fora do Windows. Não há como testar aqui |
| Caminho com acento | Espera UTF-8; o editor entrega o formato do Windows | Converter na fronteira, com teste |
| Parar o som na hora | A voz termina no quadro seguinte | Ajustar o ciclo do Play |
| Valor fora da faixa em cena antiga | Recusa o som | Validar na fronteira |
| Abertura do dispositivo sem travar o Play | Sim, e reabre ao trocar de fone | Ganho |
| Volume, tom, pan, loop, 3D, limitador | Sim | Igual ou melhor |

- **Não bloqueia,** porque o som atual também não tem: Opus, AAC, AC-3 e DTS.
- **Desligado por padrão:** HRTF. O modelo atual não diferencia bem frente e trás, e ninguém o avaliou de ouvido.
- **Recursos de personagem** (notas, visemas, passos) ficam opcionais, só em quem usar. São o passo seguinte, não esta troca.
- **Fronteira e testes (auditoria de arquitetura):**
  - os módulos da PSS que a engine usa são obrigatórios; desligar um deles para a configuração com mensagem clara;
  - os testes próprios da PSS entram no `ctest` por uma opção, com os de hardware em rótulo separado;
  - o editor fala só com `AudioSystem`, sem tipos `pss::` em `apps/editor`.
- **Aceite:** um único mixer; nenhuma garantia dos testes atuais perdida; cenas antigas soam e salvam igual; selftest e `ctest` sem falhas; avaliação de ouvido pelo usuário.

### Bloco B — Rede de proteção

Vem antes de qualquer refatoração, para a próxima regressão aparecer no teste e não na tela do usuário.

1. **`gpu_window_smoke` no `ctest`,** em D3D12 e Vulkan: abre o editor em janela, carrega uma cena, redimensiona, troca o VSync, entra e sai do Play e fecha. Reprova com qualquer erro da RHI ou perda de dispositivo.
2. **Perda de dispositivo no Vulkan:** hoje só existe `device_loss_d3d12`.
3. **Medidor de desempenho:** descarta os quadros após cada mudança e informa troca e regime separados.
4. **`occlusion_gpu_vulkan`:** 10 repetições; se falhar alguma, investigar a causa.

- **Aceite:** desfazer de propósito a correção de sincronização do Vulkan, numa cópia, faz o teste novo falhar.

**Feito (22/12):** teste em janela, perda de dispositivo no Vulkan e medidor com troca e regime separados. O teste em janela já achou uma queda real:

- **D3D12 caía ao maximizar o editor** (`TOOL-E150`, heap de samplers esgotado). A interface gastava dois samplers dinâmicos por desenho, e o heap do D3D12 tem teto de 2.048.
- **Correção:** os filtros da interface são fixos, então viraram samplers imutáveis, que não ocupam o heap. `check_bindings.py` reprova sampler novo que não seja declarado assim.
- **Prova:** `apps/gpu_test/ui_gpu_test.cpp`, com 602 desenhos por quadro. A prova final é o teste em janela, depois do build.

### Bloco C — Shaders e OpenGL (etapa 3 do plano 12)

**Causa do OpenGL, confirmada em 22/12.** `pbr.hlsl:57-63` declara 7 filtros. No OpenGL, textura e filtro formam um objeto só, e o conversor cria 7 nomes para cada textura, como `SPIRV_Cross_CombinedAlbedoMapTexAniso8`. A engine procura `AlbedoMap` (`diligent_device.cpp:1479`), não encontra e o objeto sai preto. Atinge `pbr.ps` e `pbr_object.ps`, com 15 nomes cada. `fix_names` em `build_glsl.py` só trata dois formatos antigos.

**Prova, numa cópia dos shaders e com o mesmo executável:** com um sampler por textura, o vermelho da textura foi de 12 para 229 (o renderizador de CPU também dá 229), e o lote de 3.000 desenhos passou. O bloom já concordava com a CPU. Ainda falham os testes de filtro e a sombra pontual (28.850 pixels contra 1.527). 

**Estado (22/12, noite):** itens 1 a 3 aplicados. O `gpu_test` passa nas três APIs, sem a tolerância "PENDENTE", num executável isolado. Item 5 aberto.


1. Teste que reprova todo GLSL com nome que a engine não conhece. Falha hoje, sem precisar de GPU.
2. No OpenGL, o filtro passa a acompanhar a textura do material, e o shader usa um sampler por textura. D3D12 e Vulkan não mudam.
3. Sombra pontual e bloom no OpenGL: remedir depois do item 2. O teste os trata como "PENDENTE" (`gpu_test/main.cpp:322-325`); essa tolerância sai.
4. OpenGL com a interface na GPU trava: `main.cpp:268` cria o renderizador do SDL na mesma janela em que o Diligent depois abre o OpenGL. A janela precisa ter um dono só.
5. Seis shaders diferentes entre a biblioteca e `assets/`: `ClusterCullCount`, `ClusterCullFill`, `Cluster`, `ClusterLighting`, `Ibl` e `Shadow`. Classificar cada um como cópia, adaptação da engine ou arquivo próprio; o que for adaptação vira macro ou extensão. Depois, incluí-los no `Shaders.Mirror`.
6. Limite de 8 buffers dinâmicos do Vulkan conferido em todos os pipelines, não só no PBR.

- **Aceite:** `ctest` sem nenhuma falha; diferença máxima de 1/255 por canal em D3D12 e Vulkan.

### Bloco D — Assets

1. **FBX com vértices repetidos:** `fbx.hpp:507` conta cada canto de face como um vértice, e cenas como `BistroExterior.fbx` passam do limite de 8.388.608. Unir vértices iguais antes de contar, sem aumentar o limite.
2. **Texturas de glTF, OBJ e MTL:** seguir a auditoria de assets, com um arquivo de teste por caso.
3. **`kModelImporterVersion`** sobe junto (`model_cache.hpp:29`). Sem isso, o cache antigo esconderia a correção.
4. **Código de erro:** excesso de limite usa `TOOL-E241` em todos os importadores; hoje alguns devolvem `TOOL-E240`.

- **Aceite:** Bistro abre ou informa o motivo exato; modelos atuais ficam idênticos; tempo e memória de importação medidos antes e depois.

### Bloco E — Editor em `.cpp` (etapas 4 a 7 do plano 12)

**Mapa (22/12):** `main.cpp` alcança 227 arquivos do editor numa unidade só. O único ciclo de includes passa por `editor_state.hpp`, que inclui no rodapé (linhas 4255 a 4261) arquivos que o incluem de volta. Por isso a ordem muda em relação ao plano 12: primeiro o ciclo, depois os painéis.

| Lote | O que sai para `.cpp` | Por quê nesta ordem |
|---|---|---|
| E1 | `editor_hier`, `em_sync`, `editor_play`, `scene_logic`, `editor_scripts` e `ecs_test` | Desfaz o ciclo. Sem isso, cada `.cpp` novo arrastaria tudo junto |
| E2 | `selftest.hpp` (5.464 linhas) | Só dois arquivos o incluem; é o maior ganho com o menor risco |
| E3 | `settings_panel`, `inspector_panel`, `hierarchy_panel`, `scene_view_panel` e `assets_spriteui` | Poucos dependentes, entre 2 e 5 cada |
| E4 | `editor_settings_controller`, `editor_workspace_panels` e `editor_view_panels` | Dependem do estado do `main.cpp`; precisam antes de um contexto explícito |
| E5 | `Editor` dividido por responsabilidade (etapa 7) | Só depois que os lotes anteriores mostrarem quem usa o quê |

- **`gi_sync.hpp` no E1:** ele também está no ciclo (medido em 22/12). Continua só cabeçalho, porque o bloco G decide se ele fica, mas sai do rodapé de `editor_state.hpp` e passa a ser incluído por quem usa.
- **Regra:** mover, sem mudar comportamento. Cada lote é compilado em separado; o build é o único do fim.
- **Limites do desenho:** nenhum `editor_core.cpp` gigante, nenhum singleton e nenhum `EditorManager` que só troque o nome do problema.
- **Antes do E5:** inventário dos campos de `Editor` por quem lê e quem escreve. A divisão sai dele, não do palpite.
- **Módulos `INTERFACE` da engine:** desenhar o grafo de dependências e converter no máximo dois pilotos para `.cpp`.
- **Medir antes do E1 e depois de cada lote:** tempo para recompilar após tocar em `main.cpp`, em `settings_panel.hpp` e em `editor_state.hpp`.
- **Aceite:** mesma contagem de verificações do selftest; nenhum ciclo de includes, conferido por um teste; tempo de recompilação menor.

### Bloco F — Renderizador (etapa 8 do plano 12)

Divide `gpu_renderer.hpp` por passe, com identificador estável no lugar de ponteiro no cache de malhas.

1. Contratos dos passes: o que cada um lê, escreve e guarda por vista.
2. Cache de geometria com identificador e geração.
3. Pós-processo, AO, volumétrico e SSR.
4. DDGI.
5. Sombras e reflexos.
6. Geometria e submissão.
7. RenderGraph mínimo, sem reaproveitar memória no começo.

- **Aceite:** imagem e tempos iguais, dentro do ruído, em cada API.

### Bloco G — GI, RT e desempenho (etapas 9 e 10 do plano 12)

| Item | O que fazer primeiro |
|---|---|
| GI antigo na CPU (`gi_sync.hpp` e `gi_probes.hpp`, 885 linhas) | Provar que nenhuma API ou opção ainda depende dele; só então remover |
| `DdgiTraceDxr` preso à BVH de software, sem a normal real | Mapear junto com o item acima |
| Compilação de `sunvis.cs` durante o uso (`TOOL-W206`) | Confirmar se `createPipeline` reaproveita o que foi aquecido |
| Espera de 10 a 41 ms ao abrir a vista Game | Remedir com o Anti-Lag desligado |
| Salto de `presentSwapMs` no modo diferido | Remedir com o Anti-Lag desligado |
| Custo das janelas flutuantes (Q-150 e Q-151) | Remedir em regime |

| AO com cor rebatida (multi-bounce de Jimenez) | Conferir os coeficientes no artigo; medir antes e depois. O especular já tem oclusão própria |
| Custo do RT em cena densa | Remedir com 20 mil objetos e aplicar o teto adaptativo da etapa 10 |

### Defeito achado na conferência da documentação

O gerador da narrativa cria `ToolScript_Cleanup` (`narrative_codegen.hpp:434`), mas `script_host.hpp:337-339` só carrega `Start`, `Update` e `OnEvent`. Os blocos de limpeza nunca rodam. **Em correção (22/12):** carregar a função, chamá-la ao parar o Play e ao recarregar o script, com teste que confira a execução, e não só o texto gerado.

### Pedido de 22/12: triângulos para quads no Mesh Editor

Hoje a abertura da malha só junta triângulos no mesmo plano. Esfera, cilindro e modelo importado curvo continuam em triângulos. A opção "Tris to Quads" junta os melhores pares dentro de um limite de ângulo e respeita seleção, costura de UV e material. **Aplicado;** falta conferir na tela, depois do build, salvar e reabrir, desfazer e dois materiais. Faces de 5 lados ou mais não são guardadas no arquivo.

## 5. Auditorias de 22/12, conferidas no código

Fontes: "Nova Auditoria de Arquitetura" e "Investigação de fundamentos, Light Prism, GI e AO". A segunda usa o commit `b59a8b8`, bem anterior ao código atual, por isso parte dela já estava resolvida.

### Procede e entra na ordem

| Achado | Conferência | Onde |
|---|---|---|
| 65º perfil de subsurface usa o perfil de outro objeto, sem aviso | Confirmado em `editor_state.hpp`. A deduplicação já existe | Em correção |
| Componentes e sincronização da cena moram em `apps/editor` | Confirmado. O jogo exportado é o próprio `ToolEditor.exe` | E5 e etapa 7 |
| Uma imagem de saída para todas as vistas | Confirmado (`attachView` copia) | F, item 1 |
| `ChangeTracker` satura em 4.096 mudanças | Confirmado; depois disso, varre tudo | Plano 04, fase 4 |
| `SimLod`, ReSTIR, névoa por froxel e atlas de sombras sem uso no editor | Confirmado: só os testes os chamam | Ligar só depois do F, um por vez, com medição |
| Escala de objetos móveis | Matriz de 10 mil a 1 milhão: parado, movimento, animação e física; D3D12 e Vulkan; p50, p95 e p99 | Plano 04, fase 4 |
| `*.log` e `out_lp/` no Git | Confirmado: 10 logs e 124 arquivos (7 MB). O `.gitignore` já os ignora, mas eles seguem no índice | Decisão do usuário |
| Sem CI remota | Confirmado | Decisão do usuário |
| Jogo exportado depende do compilador para scripts | Confirmado: compila na hora com o Visual Studio | Plano 05 |
| Precisão a mais de 8 km da origem | Plausível; não medido | Plano 04, depois da matriz |

### Já estava resolvido

- **Espelho planar** não desliga mais o `EntityManager`.
- **Espera da GPU** ao montar BLAS e TLAS, removida.
- **`kOccluderMaxTris`** tem uma definição só, e as chaves `TOOL_*` dos passes ficam em `dev_flags.hpp`.
- **Script com cabeçalho antigo:** a versão da API entra na chave do cache da DLL. As cópias temporárias são apagadas ao descarregar.
- **`net`, `mod` e `pack`** têm testes.
- **AO na luz direta e no especular:** só o difuso leva o AO; o especular usa a oclusão de Lagarde.
- **Rajada de aquecimento do DDGI:** já sobe de 8.192 para 12.288 raios quando há sondas novas.
- **OpenGL:** ver bloco C.

### Não adotado, com o motivo

| Sugestão | Motivo |
|---|---|
| 3 buffers e objeto de latência no D3D12 | Já medido, sem ganho. A causa era o Radeon Anti-Lag. O tearing com VSync desligado ficou |
| `DILIGENT_NO_ARCHIVER=OFF` | O cache nativo quebra ao recarregar no Diligent 2.5.6. O cache próprio de bytecode cumpre o papel |
| Mover `components.hpp` direto para `engine/scene` | Faria a cena depender de render, áudio e editor. Os contratos vêm antes (etapa 7) |
| Micro-sombra na luz direta agora | Exige bent normal, que o AO atual não calcula |
| SSILVB, Screen Probe Gather, LPV e APV agora | Precisam de HDR linear, filtro temporal e passes divididos. Reavaliar depois do G |
| Classes `LightingTier` e `AoMethodMask` prontas | Opções sem uso. Os níveis entram com os recursos, na etapa 10 |

## 6. Decisões do usuário

- **Commit de ponto seguro** ao fim de cada bloco. O primeiro foi feito em 22/12 (`82c3feb`).
- **Tirar do Git os 10 logs e a pasta `out_lp/`,** mantendo os arquivos no disco.
- **Documentos arquivados em `C:\Notused`** não têm versão. Proposta: um `docs/archive/` compacto com um manifesto.
- **CI no GitHub:** só compilação sem GPU, testes de núcleo e conferência de shaders.
- **Nove shaders antigos** na raiz de `assets/shaders/`: nenhum código os usa, porque a engine e as ferramentas leem os de mesmo nome em `assets/shaders/hlsl/`. Mover para `C:\Notused`?
- **Som:** ouvir os exemplos da PSS e a engine depois da troca.

## 7. Limites deste plano

- Sem segunda opinião do Gemini, por falta de créditos.
- Linux e macOS não podem ser testados nesta máquina.
