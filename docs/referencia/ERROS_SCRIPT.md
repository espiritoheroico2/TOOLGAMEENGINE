# Erros de script (ToolObject, C++ nativo)

Como o editor verifica e mostra erros dos scripts, e o que cada codigo quer dizer. Conferido no codigo em 22/12/2026.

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
| TOOL-S005 | Comando para um objeto que nao existe na cena (`script_host.hpp`). |
| TOOL-S006 | Valor invalido (NaN, infinito, fora da faixa). A mudanca e ignorada (`script_host.hpp`). |
| TOOL-S009 | Erro interno do sistema de scripts (`editor_state.hpp`). |

## Codigos que so valem para trechos antigos

O verificador antigo, por texto, so roda em codigo que nao e C++ (sem `#include`, `TOOL_SCRIPT_EXPORT`
ou `ToolScript_`): S001 (sintaxe), S004 (nome, argumento ou tecla), S007 (propriedade inexistente em
`obj`) e S008 (`class`, `import`, `this`). Os codigos S002 e S003 aparecem na lista do cabecalho de
`script_check.hpp`, mas nenhum ponto que os emita foi encontrado nesta revisao.

## Funcoes de log para o script

A API nativa (`engine/core/include/tool/core/native_script_api.hpp`) oferece `logInfo`, `logWarn` e
`logError`. O script continua rodando depois delas.

## Funcoes de entrada

O editor procura na DLL `ToolScript_Start`, `ToolScript_Update` e `ToolScript_OnEvent`
(`apps/editor/script_host.hpp`).
