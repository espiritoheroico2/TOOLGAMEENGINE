# Erros de script (ToolObject, C++ nativo)

Como o editor verifica e mostra erros dos scripts, e o que cada codigo quer dizer. Conferido no codigo em 23/12/2026.

## Onde aparece

| Quando | Onde | O que mostra |
|---|---|---|
| Enquanto voce digita (0,4 s depois da ultima tecla) | Inspector > ToolObject Script > lista abaixo do codigo | Erros e avisos com a linha e o trecho da linha |
| Ao salvar o script | Inspector e Console | Cada problema com o nome do objeto e a linha |
| Ao dar Play | Console | Problemas de todos os scripts da cena, antes de rodar |
| Durante o Play | Console e Inspector (Script status) | Erro de execucao |
| Console > "Check scripts" ou comando `scripts` | Console | Todos os objetos com script |

No Console, clique numa linha que comeca com `[Nome]` para selecionar o objeto. O filtro aceita texto
(ex.: `Cubo` ou `TOOL-S001`). Os botoes Info, Warnings e Errors escondem cada nivel.

## Codigos para scripts C++ (.tool.cpp)

| Codigo | Significado |
|---|---|
| TOOL-S001 | O script nao compila. A linha e a coluna vem do compilador MSVC (`script_check.hpp`). |
| TOOL-S004 | `keyDown` ou `keyPressed` com um nome de tecla que nao existe. O aviso traz a lista inteira (`script_keys.hpp`). |
| TOOL-S005 | Comando para um objeto que nao existe na cena (`script_host.hpp`). |
| TOOL-S006 | Valor invalido (NaN, infinito, fora da faixa). A mudanca e ignorada (`script_host.hpp`). |
| TOOL-S009 | Erro interno do sistema de scripts (`editor_state.hpp`). |
| TOOL-S010 | `setVelocity` ou `addImpulse` num objeto sem corpo dinamico (`editor_scripts.cpp`), ou leitura de `body` num objeto sem corpo (`script_host.hpp`). |
| TOOL-S011 | `setMotor`, `drive`, `fly` ou `setRagdoll` (e as formas `joint.motor`, `vehicle.drive`, `vehicle.fly` e `ragdoll.enable`) num objeto sem a junta, o veiculo ou o ragdoll funcionando no Play (`editor_scripts.cpp`). |
| TOOL-S012 | `self.input` com uma acao que nao existe no Mapa de botoes. Vale zero. Sai uma vez por script e por nome, com a lista das que existem (`script_host.hpp`). |
| TOOL-S014 | Troca de cena no Play que nao pode ser feita: a cena nao existe, o arquivo nao abre, ou a imagem ou a musica de espera nao foi achada. O jogo continua na cena atual (`scene_flow.cpp`). |
| TOOL-S015 | Evento com nome de mais de 64 caracteres. Nao e enviado (`scene_logic.cpp`). |
| TOOL-S016 | Texto maior do que o elemento do Canvas aceita (63 bytes). O começo aparece, o resto é cortado (`scene_flow.cpp`). |
| TOOL-S017 | Eventos e cópias em cadeia demais num quadro: um responde ao outro sem parar. O resto é descartado, com a quantidade no aviso (`editor_scripts.cpp`). |
| TOOL-S018 | `addComponent` ou `removeComponent` com um componente que script não pode trocar durante o Play. |
| TOOL-S019 | `lockMouse()`: o sistema não deixou prender o mouse na janela. O jogo segue com o cursor solto. |
| TOOL-S020 | `layer("nome")`: o projeto não tem uma camada de renderização com esse nome. Crie a camada no Inspector. |
| TOOL-S021 | Componente Actions: ações demais no mesmo quadro; o resto foi descartado. Veja se um evento chama a si mesmo. |
| TOOL-S022 | Actions ou botão: a ação não foi preenchida, o objeto não existe, ou o script dele não tem `ACTION(nome)`. |
| TOOL-S050 | `Projectile`: a direção do molde é zero ou não é número. O tiro não saiu. |
| TOOL-S051 | `Projectile`: já existem tantos tiros vivos quanto `Max alive`, e `Recycle oldest` está desligado. O tiro novo foi recusado. |
| TOOL-S052 | `Projectile`: o molde tem script, que não roda nos tiros. Use o evento do acerto no objeto atingido. |
| TOOL-W171 | O texto `{nome}` do Canvas usa uma variavel que nao existe. Na tela aparece 0. Sai uma vez por texto e por Play (`fx.hpp`). |
| TOOL-E012 | Arquivo `.toolsprite` recusado: JSON invalido, indice de folha ou recorte que nao existe, ou limite estourado. O aviso traz o caminho e o motivo (`sprite_library.hpp`). |
| TOOL-E013 | `sprite.play` ou "Clipe de animacao" com um nome que o arquivo nao tem. Sai uma vez por nome, com a lista dos que existem; o objeto continua como estava (`sprite_play.cpp`). |
| TOOL-E019 | O `project.json` não pôde ser gravado ao mudar a tela do jogo. A escolha vale só até fechar o editor (`game_screen_save.hpp`). |
| TOOL-E014 | O sistema recusou a tela cheia. O jogo continua na janela (`game_view_panel.hpp`). |

## Codigos que so valem para trechos antigos

O verificador antigo, por texto, so roda em codigo que nao e C++ (sem `#include`, `TOOL_SCRIPT_EXPORT`
ou `ToolScript_`): S001 (sintaxe), S004 (nome, argumento ou tecla), S007 (propriedade inexistente em
`obj`) e S008 (`class`, `import`, `this`). Os codigos S002 e S003 aparecem na lista do cabecalho de
`script_check.hpp`, mas nenhum ponto que os emita foi encontrado nesta revisao.

## Funcoes de log para o script

A API nativa (`engine/core/include/tool/core/native_script_api.hpp`) oferece `logInfo`, `logWarn` e
`logError`. O script continua rodando depois delas.

## Funcoes de entrada

O editor procura na DLL `ToolScript_Start`, `ToolScript_Update`, `ToolScript_OnEvent` e
`ToolScript_Cleanup` (`apps/editor/script_host.hpp`). Todas sao opcionais.

`ToolScript_Cleanup(ToolScriptCtx* ctx)` roda uma vez por instancia que chegou a iniciar, quando o Play
para, os scripts sao recarregados (salvar um script durante o Play ou "Reload scripts"), o objeto e
apagado ou o componente de script e removido. Ao apagar o objeto ou remover o componente, os comandos
enviados pela limpeza sao aplicados no quadro seguinte; no Stop e na recarga sao descartados.

Limites atuais: uma instancia que ja falhou (TOOL-C005) nao executa a limpeza; `ctx->pos`, `rot` e
`scale` trazem os valores da ultima chamada do script, e o que a limpeza escrever neles e ignorado; ao
fechar o editor sem passar pelo Stop, `lookupPos` devolve falso.
