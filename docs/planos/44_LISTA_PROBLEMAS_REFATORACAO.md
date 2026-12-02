# 44 - Lista de problemas para a refatoração (untangle-codebase, etapa 2)

Data: 2026-12-02. Esta lista só registra problemas. Nenhuma correção foi feita além dos cortes
já listados no CHANGELOG (helpers `argValue`/`hasFlag`, remoção de `spawnEnemy`, `enemyBlueprint`
e `defaultScale`). Cada item diz onde está, qual vínculo é oculto ou desnecessário, e a
correção que eu proporia. Itens marcados com [medido] vêm de benchmark ou de contagem no código.

Pergunta que orienta a lista: estas peças deveriam mudar juntas? Três tipos de erro: vínculo oculto
(mudam juntas e o código não mostra), vínculo desnecessário (mudam por motivos diferentes), e excesso
(nada tem motivo próprio para mudar). Casos especiais também entram, porque apontam requisitos que o
desenho não previu.

## Vínculos ocultos

1. **Par BatchCB/draw repetido em 8 lugares.** `engine/render/include/tool/render/gpu_renderer.hpp`
   chama `uploadBatchCb` + `setUniform(1, batchCb_)` + `recordDraw` em 8 laços (CSM, pontual, prepasso,
   opaco, transparente, persistente, etc.). Quem cria um passe novo precisa lembrar os três passos juntos,
   e nada avisa. Proposta: uma função `drawBatches(cl, plan, batchCb, stats)` que faz o par.
   [medido] O custo do upload é pequeno (4 uploads por quadro na cena do usuário), então o ganho é de
   manutenção, não de FPS.

2. **Reuso de sombra com uma única assinatura.** `setLighting(..., reuse)` (`gpu_renderer.hpp:565`) e
   `sigGpu`/`shadowValid_` no editor (`editor_state.hpp:2063`) dependem um do outro: o editor calcula a
   assinatura, o renderer decide reusar. Com Game e Scene alternando, a assinatura nunca bate.
   [medido] O reuso funciona só com a view Game. Proposta: assinatura e mapa por view, ou guardar a
   assinatura dentro do renderer por view. Esta é uma decisão de memória (ver CHANGELOG).

3. **Três contadores de draw com nomes parecidos.** `prof.last.draws` ("objects drawn"),
   `backendDrawCalls` ("draw calls" do Profiler, soma das views) e `gpuDraws` (`profiler_model.hpp:159`).
   O usuário viu "25" num deles sem saber qual. Proposta: um nome por conceito, e o Profiler diz de
   onde vem cada número. [medido] Os 25 batem com uploads de buffer, não com draws.

4. **Texto em três idiomas copiado.** `help_content.hpp` (2301 linhas) tem cada texto em pt e en, e
   `assets/lang/pt-BR.json` e `es.json` repetem as mesmas chaves. Mudar um texto exige mudar em 3 lugares.
   Proposta: chave única com tradução; o conteúdo de ajuda guardado em arquivo de dados por idioma.

5. **Documentação repetida.** BOOK.md, CHANGELOG.md, `docs/planos/00_ROADMAP.md` e os planos 39 a 44
   descrevem o mesmo estado. Cada mudança precisa de atualização em 2 a 4 documentos. Proposta: um
   documento de estado curto e o CHANGELOG como fonte; os planos só guardam decisões.

6. **Build depende de cópia local do Diligent.** `third_party/DiligentCore` (427 MB) está no
   `.gitignore`. Quem clona o repositório não tem a dependência sem um passo extra que não está em lugar
   visível. Proposta: documentar o passo de obtenção no README e num script.

7. **Projeto do usuário e de teste na mesma pasta.** `Projeto Final/` aparece no `.gitignore` e no
   código (`enterProjectRoot`), e o exe de Release é gravado dentro dele pelo `tool_editor` (CMake).
   Mexer no build muda o projeto do usuário. Proposta: separar a saída do exe da pasta do projeto.

## Vínculos desnecessários

8. **`main.cpp` com 5014 linhas.** Juntaram-se flags, laço de quadro, benchmark, captura de tela e
   inicialização. O bloco de bench já saiu para `bench_report.hpp`; o resto não. Qualquer mudança no
   laço de quadro encosta no benchmark. Proposta: separar `frame_loop.hpp` (laço) e `startup.hpp`
   (flags e inicialização), mantendo `main.cpp` pequeno.

9. **`editor_state.hpp` com 119 métodos.** O estado do editor, a renderização, o Light Prism e os
   scripts estão na mesma classe. Quem muda a renderização recompila o editor inteiro.
   Proposta: extrair a parte de renderização para um objeto próprio com a referência necessária.

10. **Bench lê flags de ambiente (`TOOL_BENCH_*`) espalhadas.** `dev_flags.hpp` centraliza as leituras,
    mas o `main.cpp` ainda decide ações com base nelas (`sceneToo` só existe para o hash de imagem).
    Renderizar a view Scene só para contar draws é um efeito colateral de uma flag de hash.
    Proposta: flag própria para "renderizar a view Scene no benchmark".

## Excesso

11. **Métodos com uma referência.** Depois da remoção de três métodos, cerca de 23 métodos de `editor_state.hpp`
    têm 2 referências na contagem (definição e uma chamada). Não são código morto, mas alguns podem virar
    lambdas locais. Revisão caso a caso antes de qualquer mudança.

12. **Bloco `#if` de plataforma repetido.** `main.cpp` tem `#if !defined(_WIN32)` para desligar a UI
    Diligent (`uiGpuWanted = false`) e checagens de `SDL_GetCurrentVideoDriver` em volta. Há mais de um
    ponto de decisão para a mesma regra.

13. **Shaders HLSL e GLSL do PBR mantidos em paralelo** (`assets/shaders/hlsl/pbr.hlsl` e
    `assets/shaders/glsl/pbr.ps.430.glsl`). Suspeita, não verificada: se a lógica for a mesma, cada ajuste
    precisa ser feito nos dois. Próximo passo: comparar os dois arquivos antes de propor a fonte única.

## Casos especiais (requisitos que o desenho não previu)

- **Flags do benchmark que só valem com `--project` apontando para uma pasta de teste.** O erro de
  `--ecs` sem `--project` é uma regra escondida em `main.cpp`. Requisito: o benchmark nunca pode gravar o
  projeto do usuário.
- **Benchmark tem seu próprio modo de arme (`benchArmed`)** com quatro condições diferentes
  (spawner, voxel no quadro 10, instâncias, `--bench-scene` no quadro 1). Requisito: medir sempre a
  partir de um quadro de aquecimento, qualquer que seja a cena.
- **Pontual (`pointFaceCache_`) tem cache por face, CSM não.** Requisito: decidir se o CSM deve ter o
  mesmo cache, o que depende da decisão do item 2.

## Próximos passos (proposta, aguarda aprovação)

1. Item 1 (par BatchCB/draw): baixo risco, medido, melhora a manutenção do renderer.
2. Item 3 (nomes dos contadores): só nomes e textos no Profiler; testar com o selftest.
3. Item 8 (separar `main.cpp`): maior ganho de leitura; mudança grande, precisa de ctest e benchmark.
4. Itens 4 e 5 (idiomas e documentação): não mexem no motor, reduzem trabalho futuro.
5. Itens 2, 6, 7, 9 e 13: decisões de design ou de build; precisam de aprovação sua.
