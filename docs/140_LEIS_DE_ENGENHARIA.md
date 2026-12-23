# 140 Leis de Engenharia para a ToolEngine

**Versão:** 1.0  
**Autor:** joao vitor dias da silva  
**Data:** 22 de dezembro de 2026  
**Objetivo:** Elevar a ToolEngine a nota ≥ 9 em todas as dimensões de qualidade, manutenibilidade, completude, documentação, visibilidade e potencial.

Este documento contém 140 leis de engenharia específicas para o estágio atual da ToolEngine (C++20, multi-backend via Diligent, ECS próprio, física Newtoon, editor SpriteUI, hot-reload de C++ nativo, Narrative Controller, etc.).

As leis estão organizadas por categorias. As primeiras 100 formam o **núcleo obrigatório**. As leis 101–140 são extensões de alto valor para robustez de longo prazo, concorrência, assets, experiência do desenvolvedor e sustentabilidade solo.

---

## 1. Leis Fundamentais de Foco e Escopo (1–12)

### Lei 1

**Uma feature só entra no main quando estiver “done”.**  
Done significa: testada (selftest + ctest), documentada minimamente, sem regressão nos testes existentes e sem quebrar o editor. Feature “quase pronta” não deve ser mergeada. Isso evita o acúmulo de código semi-funcional que depois se torna dívida.

### Lei 2

**Nunca comece uma feature nova se existirem mais de 3 bugs críticos abertos.**  
Bugs críticos (crash, corrupção de dados, device lost não recuperado, selftest quebrado) têm prioridade absoluta. Começar feature nova com bugs críticos abertos dilui o foco e aumenta o risco de regressões em cascata.

### Lei 3

**Toda feature nova deve ter um plano de no máximo 2 páginas antes de qualquer linha de código.**  
O plano deve conter: objetivo, escopo, riscos, critérios de aceite e estimativa grosseira. Planos longos demais viram procrastinação; planos inexistentes geram código desordenado.

### Lei 4

**Corte ou adie qualquer feature que não sirva a um dos três pilares atuais: Render estável multi-backend · Editor utilizável · Escala comprovada.**  
Esses três pilares são a base para qualquer evolução futura. Features que não reforçam pelo menos um deles devem ser adiadas, por mais interessantes que pareçam.

### Lei 5

**Não implemente “frame generation”, “path tracing completo” ou “animação avançada” até o OpenGL estar estável e o glTF com bones funcionando.**  
Essas features avançadas dependem de fundações sólidas. Implementá-las antes cria código que depois precisa ser reescrito quando as bases mudam.

### Lei 6

**A cada 4 semanas, faça um “Feature Freeze” de 5 dias só para estabilidade e limpeza.**  
Durante o freeze só se corrige bugs, reduz dívida técnica, melhora testes e documentação. Isso evita o efeito “sempre adicionando, nunca consolidando”.

### Lei 7

**Se uma feature não pode ser demonstrada em menos de 30 segundos no editor, ela ainda não está pronta para ser anunciada.**  
A capacidade de demonstração rápida é um indicador de maturidade. Features que exigem muitos passos manuais ou configuração obscura ainda estão imaturas.

### Lei 8

**Priorize features que reduzem o tempo de iteração do desenvolvedor (hot-reload, selftest rápido, compile incremental).**  
Velocidade de iteração é o multiplicador de produtividade mais importante em um projeto solo. Cada segundo economizado no ciclo edit-compile-test se multiplica ao longo dos meses.

### Lei 9

**Nunca adicione uma dependência externa nova sem um documento de justificativa e plano de saída.**  
Toda dependência é um risco de longo prazo (manutenção, licença, breaking changes). O documento deve explicar por que não é possível fazer internamente e como remover a dependência se necessário.

### Lei 10

**O número máximo de sistemas “core” ativos ao mesmo tempo deve ser controlado. Mais de 12 sistemas simultâneos sem orquestração clara é dívida técnica.**  
Muitos sistemas interagindo sem um coordenador explícito geram acoplamento escondido e bugs de ordem de inicialização/update.

### Lei 11

**Toda decisão arquitetural importante deve ser escrita no `docs/planos/` antes de ser implementada.**  
Decisões só na cabeça do autor se perdem. Documentar antes de codificar força o pensamento e cria histórico auditável.

### Lei 12

**Se você não consegue explicar a feature em 3 frases para um programador sênior, ela está complexa demais.**  
Complexidade excessiva é o inimigo da manutenibilidade. Se a explicação não cabe em 3 frases claras, simplifique o design antes de implementar.

---

## 2. Leis de Arquitetura e Modularidade (13–28)

### Lei 13

**Nenhum arquivo fonte pode ultrapassar 1.200 linhas.**  
Arquivos de 4.000+ linhas (como `gpu_renderer.hpp`, `editor_state.hpp`, `selftest.hpp`) são praticamente impossíveis de navegar, revisar e testar isoladamente. Quebre-os.

### Lei 14

**Todo monólito (`gpu_renderer.hpp`, `selftest.hpp`, `editor_state.hpp`) deve ser quebrado em no máximo 6 meses.**  
Defina um plano de extração de classes/responsabilidades e execute-o de forma incremental. Não espere “o momento ideal”.

### Lei 15

**A regra de dependência “para baixo” deve ser enforceada por ferramenta (ou script de CI).**  
`scene → events/ecs → debug → core` deve ser respeitada. Dependências invertidas criam ciclos e tornam o núcleo impossível de testar isoladamente.

### Lei 16

**O núcleo (`engine/core` + `engine/ecs` + `engine/rhi`) deve compilar e passar testes sem o editor.**  
Isso garante que o núcleo continua utilizável em aplicações headless, tools e testes automatizados. O editor é um cliente do núcleo, não o contrário.

### Lei 17

**Interfaces públicas devem ser estáveis. Mudanças que quebram a API pública exigem major version bump.**  
Mesmo em versão 1.x, mudanças breaking devem ser conscientes e documentadas. Usuários (e o próprio editor) dependem de estabilidade.

### Lei 18

**Nunca exponha Diligent, SDL ou Newtoon diretamente para o código de jogo.**  
Sempre através de abstrações da ToolEngine. Isso permite trocar ou atualizar backends sem reescrever código de gameplay e scripts.

### Lei 19

**Todo sistema deve ter um ponto claro de inicialização, update e shutdown.**  
Ciclo de vida explícito evita recursos vazados, ordem de destruição indefinida e bugs difíceis de reproduzir no fechamento do editor.

### Lei 20

**Prefira composition over inheritance em quase todos os casos (especialmente em ToolObject e materiais).**  
Herança profunda cria hierarquias rígidas e frágeis. Composition permite combinar comportamentos de forma mais flexível e testável.

### Lei 21

**Handles generacionais são obrigatórios para qualquer objeto que possa ser destruído e recriado.**  
Referências “dangling” são uma das maiores fontes de bugs em engines. Handles com geração detectam uso de objetos já reciclados.

### Lei 22

**Dados quentes (hot data) e dados frios (cold data) devem ser separados fisicamente.**  
Dados acessados todo frame (transform, velocity) devem estar em arrays contíguos. Dados raramente acessados (nome, tags de editor) devem ficar separados para melhor cache locality.

### Lei 23

**Sistemas que precisam de dados de outros sistemas devem usar queries explícitas, nunca acesso global escondido.**  
Acesso global escondido cria dependências invisíveis e torna o fluxo de dados impossível de rastrear. Queries explícitas documentam as dependências.

### Lei 24

**O EventBus deve ter política clara de ownership e lifetime dos eventos.**  
Quem aloca o evento? Quem o destrói? Eventos que vivem além do frame atual precisam de regras explícitas para evitar use-after-free.

### Lei 25

**Toda alocação em hot path deve ser medida e justificada.**  
Alocações no meio do frame geram stuttering e pressão no allocator. Prefira pools, arenas ou alocação prévia.

### Lei 26

**O SoftRenderer deve continuar existindo como referência de correção (golden image tests).**  
Ele é o oracle de correção visual independente de GPU. Use-o para validar que Vulkan/DX12/OpenGL produzem resultados equivalentes nos casos básicos.

### Lei 27

**Backend de render (Vulkan/DX12/OpenGL) nunca deve vazar detalhes para camadas superiores.**  
Código de scene, materiais e editor não deve conter `#ifdef VULKAN` ou tipos específicos de Diligent. A abstração RHI deve ser suficiente.

### Lei 28

**Toda feature de GPU deve ter fallback CPU ou modo “off” funcional.**  
Isso permite rodar em hardware limitado, facilitar debug e manter o SoftRenderer como caminho de validação.

---

## 3. Leis de Qualidade de Código e Manutenibilidade (29–45)

### Lei 29

**clang-format + clang-tidy devem rodar no CI e bloquear merge se falharem.**  
Consistência de estilo e detecção precoce de problemas simples reduzem atrito em revisões e evitam discussões inúteis sobre formatação.

### Lei 30

**Toda função pública deve ter documentação mínima (o quê + pré-condições + pós-condições).**  
Documentação não precisa ser longa. Três linhas claras evitam mal-entendidos e uso incorreto da API.

### Lei 31

**Proibido código “temporário” que fica mais de 14 dias.**  
Código marcado como “temporário” ou “hack” tende a se tornar permanente. Se não foi removido em 14 dias, transforme-o em solução adequada ou remova.

### Lei 32

**TODO e FIXME devem ter responsável e data de expiração.**  
`// TODO: corrigir isso` sem dono e sem prazo é dívida invisível. Use `// TODO(joao): corrigir X até 2027-01-15`.

### Lei 33

**Magic numbers são proibidos em código de produção. Use named constants ou enums.**  
Números soltos (64, 0.001f, 16) escondem significado e dificultam ajustes. Nomeie-os.

### Lei 34

**Funções com mais de 80 linhas devem ser justificadas ou quebradas.**  
Funções longas concentram responsabilidades demais e dificultam testes unitários e compreensão.

### Lei 35

**Complexidade ciclomática acima de 15 em funções críticas deve ser reduzida.**  
Alta complexidade ciclomática aumenta drasticamente a chance de bugs e dificulta cobertura de testes.

### Lei 36

**Nunca use `new`/`delete` cru em código novo. Prefira containers e smart pointers da engine.**  
Ownership manual é fonte clássica de leaks e double-free. Encapsule alocação em abstrações da ToolEngine.

### Lei 37

**Todos os erros recuperáveis devem usar o sistema de diagnósticos `TOOL-Exxx`.**  
Padronizar códigos de erro permite filtrar, documentar e testar tratamentos de erro de forma sistemática.

### Lei 38

**Logs de erro devem conter contexto suficiente para reproduzir o problema.**  
“Erro ao carregar textura” é inútil. “Erro ao carregar textura ‘assets/foo.png’: formato não suportado (got DXT5, expected BC7)” é acionável.

### Lei 39

**Código morto deve ser removido, não comentado.**  
Código comentado apodrece e confunde. Use controle de versão para recuperar histórico se necessário.

### Lei 40

**Nomes devem ser precisos. `Manager`, `Helper`, `Utils`, `Data` genéricos são suspeitos.**  
Nomes vagos indicam responsabilidade vaga. Prefira nomes que digam exatamente o que a classe faz.

### Lei 41

**Prefira `explicit` em construtores de um argumento.**  
Conversões implícitas são fonte de bugs sutis. Torne-as explícitas por padrão.

### Lei 42

**`const` e `noexcept` devem ser usados agressivamente onde possível.**  
Eles documentam intenções, permitem otimizações e capturam erros em tempo de compilação.

### Lei 43

**Toda classe com ownership de recursos deve seguir a Rule of Five (ou Zero).**  
Se você define destrutor, define também copy/move constructor e assignment, ou delete-os explicitamente.

### Lei 44

**Evite herança múltipla de classes com estado.**  
Herança múltipla de interfaces (sem estado) é aceitável. Herança múltipla com estado gera ambiguidade e complexidade desnecessária.

### Lei 45

**O editor não pode depender de detalhes internos do render ou da física.**  
O editor deve usar apenas APIs públicas. Isso permite evoluir render e física sem quebrar o editor a cada mudança interna.

---

## 4. Leis de Testes e Estabilidade (46–60)

### Lei 46

**Selftest deve continuar passando 100% antes de qualquer merge no main.**  
O selftest com 1.161+ verificações é um dos maiores ativos do projeto. Nunca o ignore ou “pule só dessa vez”.

### Lei 47

**Todo bug corrigido deve gerar um teste de regressão.**  
Sem teste de regressão, o mesmo bug tende a voltar meses depois. O teste é a prova de que o bug foi realmente eliminado.

### Lei 48

**Testes de GPU devem ter golden images (ou hashes) para pelo menos os backends principais.**  
Validação visual automatizada captura regressões de shading, culling e post-process que testes lógicos não veem.

### Lei 49

**O teste de Device Lost Recovery deve rodar periodicamente no CI.**  
Device lost é um cenário real (TDR no Windows, remoção de GPU, driver crash). O caminho de recuperação precisa ser exercitado.

### Lei 50

**Fuzzers devem ser executados pelo menos uma vez por semana em builds noturnos.**  
Fuzzing encontra crashes e asserts em caminhos que testes manuais quase nunca exercitam (inputs malformados, combinações extremas).

### Lei 51

**Cobertura de testes do núcleo (core + ecs + rhi) deve ser medida e nunca cair.**  
Cobertura não é objetivo final, mas queda de cobertura é sinal de alerta. Monitore e aja quando cair.

### Lei 52

**Testes que demoram mais de 2 segundos devem ser marcados como “slow” e separados.**  
Testes lentos desencorajam a execução frequente. Separe-os para que o conjunto rápido continue sendo executado a cada mudança.

### Lei 53

**O preset `asan` deve ser executado regularmente (pelo menos 2x por mês).**  
AddressSanitizer encontra use-after-free, buffer overflow e leaks que testes normais não capturam.

### Lei 54

**Nenhum teste pode depender de ordem de execução.**  
Testes que só passam quando rodados em certa ordem são frágeis e escondem estado compartilhado indesejado.

### Lei 55

**Testes do editor devem ser capazes de rodar em modo headless sempre que possível.**  
Isso permite CI em máquinas sem GPU/display e acelera o feedback loop.

### Lei 56

**Toda correção de OpenGL deve vir acompanhada de teste que falhava antes.**  
OpenGL está quebrado há tempo. Cada correção deve ser protegida por teste para não regredir novamente.

### Lei 57

**Crie um “Smoke Test” de 30 segundos que abre o editor, carrega uma cena e fecha.**  
É o teste mínimo de sanidade. Se ele falhar, nada mais importa até ser corrigido.

### Lei 58

**Regressões de performance (frame time) devem falhar o CI se ultrapassarem um threshold.**  
Performance é feature. Regressões silenciosas de frame time se acumulam até o editor ficar inutilizável.

### Lei 59

**Testes de serialização/deserialização de cenas e blueprints são obrigatórios.**  
Perder dados ao salvar/carregar é um dos piores bugs possíveis em um editor. Esses testes protegem o trabalho do usuário.

### Lei 60

**O número de testes deve crescer mais rápido que o número de linhas de código de produção.**  
Isso garante que a confiança no código aumenta junto com a complexidade, em vez de diminuir.

---

## 5. Leis de Render, RHI e Performance (61–74)

### Lei 61

**OpenGL deve ser estabilizado antes de qualquer feature nova de render avançado.**  
Manter um backend quebrado por meses cria a ilusão de multi-API. Estabilize OpenGL ou remova-o oficialmente do suporte.

### Lei 62

**Todo path de render deve ter um modo “debug visualization”.**  
Visualizar overdraw, bounding boxes, light clusters, Hi-Z, etc. acelera dramaticamente o diagnóstico de problemas de render.

### Lei 63

**Frame time do editor em cena vazia deve ser < 4 ms no hardware de referência.**  
Editor lento destrói a produtividade. O custo fixo do editor precisa ser constantemente vigiado.

### Lei 64

**Entity Manager GPU deve ter métricas expostas no Profiler.**  
Sem métricas (objetos culled, LODs escolhidos, tempo de compute) é impossível saber se o sistema está ajudando ou atrapalhando.

### Lei 65

**Nunca faça sync forçado CPU-GPU em hot path sem medição e justificativa.**  
`vkQueueWaitIdle` / `ID3D12CommandQueue::Signal` + wait em todo frame destrói o paralelismo. Meça o impacto antes de sincronizar.

### Lei 66

**Light Prism deve ter um modo “minimal” que desliga features caras automaticamente sob pressão.**  
Quando o frame time estoura, o sistema deve degradar gracefully (desligar volumetrics, reduzir quality de RT, etc.) em vez de engasgar.

### Lei 67

**Ray Tracing só deve ser default em hardware que realmente o suporte bem.**  
Ativar RT por padrão em GPUs fracas gera experiência ruim e reclamações. Detecte capacidade e escolha defaults sensatos.

### Lei 68

**Toda textura e buffer deve ter lifetime e ownership claros.**  
Vazamentos de recursos de GPU são difíceis de diagnosticar e levam a device lost. Ownership explícito é obrigatório.

### Lei 69

**Shader compilation deve ser cacheada e assíncrona sempre que possível.**  
Compilar shaders no meio do frame ou a cada abertura do editor gera stuttering e tempo de startup alto.

### Lei 70

**O número de draw calls em cenas de teste deve ser monitorado.**  
Explosão de draw calls é um dos indicadores mais claros de regressão de performance de render.

### Lei 71

**Hi-Z, culling e LOD devem ter toggles independentes e métricas.**  
Só assim é possível isolar qual técnica está contribuindo (ou prejudicando) o frame time.

### Lei 72

**Espelho planar não pode desligar o Entity Manager permanentemente. Isso é regressão de arquitetura.**  
Features não devem desativar sistemas inteiros de forma permanente. Encontre uma solução que preserve a arquitetura.

### Lei 73

**SoftRenderer deve ser usado como oracle de correção visual para features novas.**  
Antes de confiar no resultado de Vulkan/DX12, valide a lógica de shading e interpolação no SoftRenderer.

### Lei 74

**Nunca otimize sem medir primeiro (Profiler + timestamps de GPU).**  
Otimização baseada em intuição frequentemente otimiza o caminho errado. Meça, identifique o gargalo real, depois otimize.

---

## 6. Leis de Física, Animação e Conteúdo (75–84)

### Lei 75

**Newtoon deve ter testes de determinismo (mesma seed = mesmo resultado).**  
Física não-determinística torna replay, networking e debugging extremamente difíceis. Garanta determinismo nos modos que precisam dele.

### Lei 76

**glTF deve importar bones, animações e texturas de forma correta antes de qualquer feature nova de animação.**  
O importador atual ignora bones e animações. Essa é uma fundação. Conserte-a antes de construir sistemas de timeline ou state machine em cima.

### Lei 77

**Skinning deve migrar para GPU assim que o pipeline de animação estiver estável.**  
Skinning em CPU não escala. Mas só migre depois que o pipeline de dados de animação estiver correto e testado.

### Lei 78

**Toda forma de colisão deve ter visualização de debug.**  
Sem visualização, bugs de colisão (tamanho errado, offset, LOD inadequado) demoram muito mais para serem encontrados.

### Lei 79

**LOD de colisão deve ser testado sob carga (muitos objetos).**  
LOD que só funciona com poucos objetos é inútil. Teste com centenas ou milhares de corpos.

### Lei 80

**O sistema de partículas deve respeitar o espelho planar ou documentar explicitamente a limitação.**  
Limitações não documentadas viram bugs reportados. Se partículas não refletem, isso deve estar claro na UI e na documentação.

### Lei 81

**Blueprints e prefabs devem ser serializáveis de forma estável entre versões.**  
Quebrar a serialização de blueprints destrói o trabalho de usuários (e o seu próprio). Planeje versionamento.

### Lei 82

**Narrative Controller deve gerar código C++ que passa nos mesmos testes de qualidade do resto da engine.**  
Código gerado de baixa qualidade contamina o projeto. O gerador deve produzir código legível, const-correct e testável.

### Lei 83

**Scripts `.tool.cpp` devem ter sandbox de erros (não podem derrubar o editor facilmente).**  
Script de usuário com acesso nativo é poderoso e perigoso. Watchdog, captura de exceções e isolamento são necessários.

### Lei 84

**Conteúdo de exemplo (samples) deve ser atualizado sempre que a API pública mudar.**  
Samples desatualizados ensinam o uso errado da engine e geram frustração em quem está aprendendo.

---

## 7. Leis de Processo, Build e Responsabilidade (85–95)

### Lei 85

**O main branch deve estar sempre compilável e com selftest verde.**  
Main quebrado para o único desenvolvedor e para qualquer pessoa que clone o repositório. Proteja-o.

### Lei 86

**Commits devem ser atômicos e com mensagens claras (o quê + porquê).**  
Commits grandes demais dificultam bisect e revisão. Mensagens vagas (“fix”, “update”) destroem o valor do histórico.

### Lei 87

**Use Conventional Commits ou um padrão equivalente.**  
Padronizar mensagens facilita geração de changelog e compreensão rápida do histórico.

### Lei 88

**Crie tags de versão semântica (mesmo que ainda seja 1.x).**  
Tags permitem que usuários e você mesmo voltem a estados conhecidos. Sem tags, o histórico vira um rio contínuo sem pontos de referência.

### Lei 89

**O script `build_editor.bat/.sh` deve continuar sendo o caminho mais fácil de entrada.**  
Se o caminho de build ficar complicado, a barreira de entrada sobe e a frequência de testes manuais cai.

### Lei 90

**Documente claramente quais presets CMake são suportados oficialmente.**  
Presets experimentais ou quebrados devem ser marcados como tal. Usuários (e você no futuro) precisam saber o que é suportado.

### Lei 91

**Linux e macOS devem ser pelo menos “compila e roda o núcleo” em no máximo 6 meses.**  
Suporte multiplataforma começa pelo núcleo. Não precisa do editor completo no dia 1, mas o núcleo não pode ser Windows-only para sempre.

### Lei 92

**Toda dívida técnica grande deve ter um item no plano 14 (ou sucessor) com data alvo.**  
Dívida sem prazo é dívida eterna. Coloque datas realistas e revise-as.

### Lei 93

**Você é o único mantenedor. Portanto, proteja seu tempo: diga não para features que não servem aos pilares.**  
A tentação de adicionar “só mais uma feature legal” é constante. O custo é dispersão e burnout.

### Lei 94

**Meça seu próprio progresso semanalmente com métricas concretas (testes passando, arquivos quebrados, frame time, bugs críticos).**  
Sem métricas, a percepção de progresso é subjetiva e frequentemente otimista demais.

### Lei 95

**Nunca prometa datas públicas sem buffer de 40%.**  
Estimativas de software são otimistas por natureza. Buffer protege sua credibilidade e reduz pressão destrutiva.

---

## 8. Leis de Documentação, Visibilidade e Legado (96–100)

### Lei 96

**O README principal deve ser excelente em português e ter uma versão forte em inglês.**  
O README é a porta de entrada. Em inglês ele alcança um público muito maior de potenciais interessados e contribuidores.

### Lei 97

**Toda feature importante deve ter um parágrafo de documentação + um exemplo mínimo.**  
Documentação sem exemplo é abstrata. Exemplo sem documentação é frágil. Os dois juntos ensinam de verdade.

### Lei 98

**Crie um vídeo curto (60–90 segundos) a cada milestone mostrando o que melhorou.**  
Vídeo é a forma mais eficiente de comunicar progresso visual de uma engine. Um vídeo curto vale mais que páginas de texto.

### Lei 99

**Mantenha o BOOK.md e o CHANGELOG atualizados.**  
Eles são a memória institucional do projeto. Meses depois você não se lembrará por que certas decisões foram tomadas.

### Lei 100

**Trate a ToolEngine como um produto de engenharia, não apenas como um experimento pessoal.**  
Isso significa: estabilidade > novidade, clareza > cleverness, manutenibilidade > velocidade de features. A mentalidade de produto muda as prioridades de forma saudável.

---

## 9. Leis de Concorrência, Threads e Determinismo (101–110)

### Lei 101

**Todo acesso a dados compartilhados entre threads deve ser explicitamente documentado e protegido.**  
Acesso concorrente não documentado é bomba-relógio. Documente quem lê, quem escreve e qual o mecanismo de sincronização.

### Lei 102

**Nenhum sistema pode assumir que está rodando na main thread sem declarar isso.**  
Assunções implícitas de thread quebram quando o sistema é chamado de um job paralelo. Declare o requisito de thread explicitamente.

### Lei 103

**Operações de física e de culling GPU devem ter modo determinístico (mesma seed = mesmo resultado).**  
Determinismo é essencial para replay, networking lockstep e debugging de problemas raros.

### Lei 104

**Race conditions descobertas devem gerar teste de regressão que force a condição.**  
Race conditions são notoriamente difíceis de reproduzir. Um teste que força a condição (mesmo que artificialmente) protege contra regressão.

### Lei 105

**O pool de threads persistente deve ter métricas de utilização e tempo de fila.**  
Sem métricas você não sabe se o pool está subutilizado, saturado ou com contenção excessiva.

### Lei 106

**Nunca faça `join` ou `wait` em hot path sem medição prévia.**  
Esperar threads no meio do frame serializa o trabalho e pode introduzir stuttering. Meça o custo real.

### Lei 107

**Jobs longos devem ser canceláveis e reportar progresso.**  
Jobs que não podem ser cancelados travam o editor quando o usuário quer mudar de cena ou fechar o projeto.

### Lei 108

**Dados que atravessam fronteiras de thread devem ser copiados ou usar handles thread-safe.**  
Compartilhar ponteiros crus entre threads sem sincronização é undefined behavior. Prefira cópia ou handles seguros.

### Lei 109

**O EventBus deve declarar claramente se é thread-safe ou single-threaded.**  
Ambiguidade aqui gera bugs sutis. Escolha um modelo e documente-o. Se for single-threaded, enforce isso.

### Lei 110

**Toda feature que usa paralelismo deve ter um modo “single-thread only” para debug.**  
Quando um bug só aparece em builds paralelos, a capacidade de forçar single-thread é essencial para isolar a causa.

---

## 10. Leis de Asset Pipeline e Conteúdo (111–118)

### Lei 111

**Todo formato de asset deve ter versão e caminho de migração documentado.**  
Formatos evoluem. Sem versionamento e migração, abrir projetos antigos vira loteria.

### Lei 112

**Importadores (glTF, OBJ, etc.) devem falhar de forma clara e recuperável, nunca crashar o editor.**  
Arquivo de asset corrompido ou incompleto é entrada normal. O editor deve reportar o erro e continuar funcionando.

### Lei 113

**Assets corrompidos ou incompletos não podem derrubar o editor.**  
Isso inclui meshes sem índices, texturas com header inválido, materiais com referências quebradas, etc.

### Lei 114

**O pipeline de assets deve ser idempotente (rodar duas vezes produz o mesmo resultado).**  
Reimportar o mesmo asset não deve gerar diferenças binárias ou side-effects. Isso facilita cache e builds reproduzíveis.

### Lei 115

**Texturas e meshes devem ter validação de tamanho e formato na importação.**  
Aceitar texturas de 16k×16k ou meshes com 50 milhões de triângulos sem aviso gera problemas de memória e performance depois.

### Lei 116

**Hot-reload de assets deve ser seguro e não vazar memória.**  
Recarregar textura ou mesh não pode deixar o recurso antigo vivo para sempre. Ownership deve ser transferido corretamente.

### Lei 117

**Todo asset de exemplo nos samples deve continuar funcionando após mudanças de API.**  
Samples quebrados ensinam o uso errado e geram frustração. Atualize-os como parte da mudança de API.

### Lei 118

**O sistema de pacotes (.tpak) deve ter verificação de integridade (hash).**  
Pacotes corrompidos ou parcialmente baixados devem ser detectados antes de causar crashes misteriosos.

---

## 11. Leis de Experiência do Desenvolvedor (DX) e Produtividade (119–128)

### Lei 119

**O tempo desde “abrir o projeto” até “ver uma cena rodando” deve ser medido e reduzido continuamente.**  
Esse é o tempo de “time-to-first-frame” do desenvolvedor. Ele impacta diretamente a vontade de testar mudanças.

### Lei 120

**Mensagens de erro do editor devem ser acionáveis (dizer o que fazer, não só o que falhou).**  
“Falha ao compilar shader” é insuficiente. “Falha ao compilar shader ‘pbr.hlsl’ linha 42: identificador ‘Metallic’ não declarado. Verifique se o material define a propriedade.” é útil.

### Lei 121

**Compile incremental do editor e dos scripts `.tool.cpp` deve ser prioridade alta.**  
Ciclos de compile longos matam a produtividade. Invista em modularização e em reduzir o que precisa ser recompilado.

### Lei 122

**O Profiler deve mostrar não só tempo, mas também contadores de alocação e draw calls.**  
Tempo sozinho não conta a história completa. Alocações e draw calls são indicadores líderes de problemas futuros.

### Lei 123

**Todo comando do console deve ter ajuda integrada (`help comando`).**  
Console sem ajuda se torna uma interface secreta. Ajuda integrada reduz a curva de aprendizado e erros de uso.

### Lei 124

**O selftest deve poder rodar em modo “rápido” (subset) e “completo”.**  
O modo rápido permite feedback em segundos durante o desenvolvimento diário. O completo roda antes de merges importantes.

### Lei 125

**Mudanças que aumentam o tempo de compile do núcleo em mais de 15% precisam de justificativa.**  
Crescimento descontrolado do tempo de compile é uma forma de dívida técnica que afeta todos os dias de trabalho.

### Lei 126

**O editor deve ter um modo “safe mode” que desliga features experimentais.**  
Quando algo quebra de forma misteriosa, safe mode permite isolar se o problema vem de features novas ou do núcleo estável.

### Lei 127

**Documentação de API deve ser gerada ou verificada automaticamente sempre que possível.**  
Documentação manual apodrece. Extração de comentários ou verificação de que símbolos públicos têm docs reduz o drift.

### Lei 128

**O fluxo “criar projeto → salvar → reabrir → continuar” deve ser testado em todo release.**  
Esse é o fluxo mais básico do usuário. Se ele quebrar, a confiança no editor desaba imediatamente.

---

## 12. Leis de Robustez, Segurança e Recuperação (129–136)

### Lei 129

**Nenhum input externo (arquivo, rede, script, MCP) pode ser confiado sem validação.**  
Arquivos de projeto, scripts e comandos MCP são entradas não confiáveis. Valide tamanho, tipo, range e estrutura antes de usar.

### Lei 130

**O canal MCP e o pipe nomeado devem ter limites estritos de tamanho e timeout.**  
Sem limites, um cliente mal-behaved (ou bugado) pode travar ou esgotar memória do editor.

### Lei 131

**O editor deve sobreviver a scripts `.tool.cpp` que crasham ou entram em loop infinito (com watchdog).**  
Script nativo tem poder total. Watchdog de tempo e captura de crashes são necessários para não perder trabalho não salvo.

### Lei 132

**Alocações que falham devem ser tratadas; nunca assuma que `new` sempre funciona.**  
Em situações de memória baixa (cenas enormes, vazamentos), alocação pode falhar. O código deve degradar ou reportar erro, não crashar.

### Lei 133

**Estados inválidos detectados em runtime devem ser reportados com `TOOL-Exxx` e, se possível, recuperados.**  
Detectar estado inválido e continuar como se nada tivesse acontecido esconde bugs. Reporte e tente recuperar.

### Lei 134

**Serialização deve ser resiliente a campos novos e campos removidos (forward/backward compatibility básica).**  
Projetos salvos em versões diferentes da engine devem abrir com o máximo possível de dados preservados.

### Lei 135

**O sistema de device lost deve ser testado sob condições reais (TDR, remoção de GPU, etc.).**  
Testes artificiais são úteis, mas condições reais (Timeout Detection and Recovery do Windows, por exemplo) exercitam caminhos diferentes.

### Lei 136

**Nunca engula exceções silenciosamente em código de produção.**  
`catch (...) {}` sem log é uma forma de esconder falhas. Se capturar, logue e decida conscientemente como continuar.

---

## 13. Leis de Sustentabilidade Solo e Longo Prazo (137–140)

### Lei 137

**Você deve ter um “Definition of Done” pessoal escrito e revisado trimestralmente.**  
Sem definição clara de “pronto”, features nunca terminam de verdade. Escreva e revise periodicamente.

### Lei 138

**Reserve tempo explícito (ex: 20% do ciclo) apenas para redução de dívida técnica.**  
Se a dívida não tiver tempo alocado, ela nunca será paga. Trate-a como trabalho de primeira classe.

### Lei 139

**Se uma decisão técnica só faz sentido se você continuar sozinho para sempre, documente o risco de bus factor = 1.**  
Decisões que dependem de conhecimento exclusivo na sua cabeça são um risco existencial para o projeto. Documente e, quando possível, simplifique.

### Lei 140

**Meça não só o progresso da engine, mas também sua própria energia e ritmo. Burnout é a maior ameaça a projetos solo ambiciosos.**  
Uma engine brilhante abandonada por esgotamento vale menos que uma engine boa mantida com constância. Proteja o recurso mais crítico: você.

---

## Como usar este documento

1. **Coloque este arquivo em** `docs/140_LEIS_DE_ENGENHARIA.md`.
2. **Revise as leis a cada 3 meses.** Remova as que se tornaram irrelevantes e adicione novas quando necessário.
3. **Use como checklist** antes de grandes merges e no início de cada ciclo de feature.
4. **As leis 1–100 são o núcleo obrigatório.** As leis 101–140 são o nível avançado para robustez e longevidade.
5. **Quando estiver tentado a adicionar “só mais uma feature legal”**, volte às Leis 1–12.

---

**Meta final**

Ao seguir consistentemente estas 140 leis, a ToolEngine deve alcançar:

* Nota ≥ 9 em **Qualidade de Engenharia**
* Nota ≥ 9 em **Manutenibilidade**
* Nota ≥ 9 em **Completude** (nas features prioritárias)
* Nota ≥ 9 em **Honestidade / Documentação**
* Nota ≥ 8–9 em **Visibilidade** (com esforço contínuo de comunicação)
* Nota ≥ 9 em **Potencial** (porque o potencial se realiza com disciplina)

---

*Documento gerado para o projeto ToolEngine / TOOLGAMEENGINE.*  
*Autor da análise: Grok (xAI) — 22 de dezembro de 2026.*

