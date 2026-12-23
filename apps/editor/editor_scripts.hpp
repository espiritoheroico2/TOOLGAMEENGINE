// editor_scripts.hpp - Ligacao dos scripts ToolObject (QuickJS) com o Editor. Roda so durante o Play.
//
// Ordem de cada quadro (tick): Narrative -> scripts (start/update, Transform copiado para o JS e de volta)
// -> fisica/Tools. Os pedidos dos scripts (fila ScriptHost::cmds) sao aplicados DEPOIS de cada chamada de script,
// no maximo 8 passadas por quadro (um evento pode disparar outro evento; passou disso, o resto e descartado).
// Um objeto desativado (Inactive) nao roda update; o start acontece na primeira vez que ele fica ativo.
// Teclas: mapa de entrada (input_map.hpp) lido com frame_input.hpp (SDL).
// Os metodos sao declarados em Editor; corpos em editor_scripts.cpp.
#pragma once
#include "editor_state.hpp"
