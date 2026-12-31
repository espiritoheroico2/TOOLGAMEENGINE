// Categoria "Easy scripting" da Ajuda: toda a sintaxe de tool/core/easy.hpp, uma pagina por assunto.
// Comando novo na sintaxe entra aqui, na pagina dele e na cola (easy_all).
#pragma once
#include "help_easy_en.hpp"
#include "help_easy_pt.hpp"

namespace editor {

inline std::vector<HelpTopic> helpEasyTopics() {
  return {
    {"easy_start", "Easy scripting", "Write your first script", "Escreva seu primeiro script", helpEasyStartEn(), helpEasyStartPt()},
    {"easy_all", "Easy scripting", "Cheat sheet: every command", "Cola: todos os comandos", helpEasyAllEn(), helpEasyAllPt()},
    {"easy_move", "Easy scripting", "Move, rotate and jump", "Mover, girar e pular", helpEasyMoveEn(), helpEasyMovePt()},
    {"easy_input", "Easy scripting", "Keyboard, gamepad, mouse and touch", "Teclado, controle, mouse e toque", helpEasyInputEn(), helpEasyInputPt()},
    {"easy_objects", "Easy scripting", "Command other objects", "Mandar em outros objetos", helpEasyObjectsEn(), helpEasyObjectsPt()},
    {"easy_events", "Easy scripting", "Events: messages between objects", "Eventos: mensagens entre objetos", helpEasyEventsEn(), helpEasyEventsPt()},
    {"easy_vars", "Easy scripting", "Variables: game and object", "Variáveis: do jogo e do objeto", helpEasyVarsEn(), helpEasyVarsPt()},
    {"easy_see", "Easy scripting", "See the world: rays and collisions", "Enxergar o mundo: raios e colisões", helpEasySeeEn(), helpEasySeePt()},
    {"easy_time", "Easy scripting", "Time, cooldown and luck", "Tempo, recarga e sorteio", helpEasyTimeEn(), helpEasyTimePt()},
    {"easy_screen", "Easy scripting", "Screen, sound and particles", "Tela, som e partículas", helpEasyScreenEn(), helpEasyScreenPt()},
    {"easy_anim", "Easy scripting", "Sprites, cars and ragdolls", "Sprites, carros e ragdolls", helpEasyAnimEn(), helpEasyAnimPt()},
    {"easy_scenes", "Easy scripting", "Change scenes with one line", "Trocar de cena com uma linha", helpEasyScenesEn(), helpEasyScenesPt()},
    {"easy_recipes", "Easy scripting", "Ready recipes", "Receitas prontas", helpEasyRecipesEn(), helpEasyRecipesPt()},
    {"easy_errors", "Easy scripting", "Errors and how to fix them", "Erros e como resolver", helpEasyErrorsEn(), helpEasyErrorsPt()},
  };
}

}  // namespace editor
