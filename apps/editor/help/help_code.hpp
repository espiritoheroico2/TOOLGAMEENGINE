// Ajuda, grupo Code: criar interface com SpriteUI (para quem mexe na engine).
#pragma once
#include "help_samples.hpp"

namespace editor {

inline std::vector<HelpTopic> helpCodeTopics() {
  return {
  {"spriteui", "Code", "Build a UI with SpriteUI", "Criar uma interface com SpriteUI",
joinHelp({R"H(# What SpriteUI is
This page is for people who program the engine in C++. For the buttons and bars of a game, use the Canvas instead: no code needed.
SpriteUI is the engine's library for interfaces: buttons, checkboxes, sliders, windows and text. Your code creates the elements, reads their events and sends the frame to be drawn. The editor itself is made with it: on Windows it is drawn with Diligent, like the 3D scene, and otherwise with the SDL renderer. A ready way to use SpriteUI inside your game is not available yet.
# Step 1 - Turn it on
Build with the option TOOL_WITH_SPRITEUI=ON (it is on by default in the editor build). Include the headers you use, as in the example below.
# Step 2 - Create elements and place them
Each element has a border (position and size in logical pixels). Set it once, or update it when the window changes size.
# Step 3 - Read events
In every frame, pass the mouse or key events to the element. It returns what happened: clicked, pressStarted, pressEnded. Then emit an event on the engine bus (a message board): code that subscribed to that number receives it.
# Step 4 - Draw every frame
Build the frame with the RenderExtractor and send it to the backend (the part that draws).
# Full example
)H",
  kHelpSample60,
  R"H(
# Advanced: rules that avoid bugs
- Event numbers must be unique. Use one constant per event, as in kEventStart.
- Do not draw inside the event handler: handle the event there and draw in build().
- A label needs a text layout. The example draws only the background.)H"}),
joinHelp({R"H(# O que é o SpriteUI
Esta página é para quem programa a engine em C++. Para os botões e barras de um jogo, use o Canvas: não precisa de código.
SpriteUI é a biblioteca de interface da engine: botões, caixas de seleção, deslizantes, janelas e texto. O seu código cria os elementos, lê os eventos deles e manda o quadro para ser desenhado. O próprio editor é feito com ela: no Windows é desenhado com o Diligent, como a cena 3D, e nos outros casos com o renderizador SDL. Um jeito pronto de usar o SpriteUI dentro do seu jogo ainda não existe.
# Passo 1 - Ative
Compile com a opção TOOL_WITH_SPRITEUI=ON (já vem ligada no build do editor). Inclua os cabeçalhos que usar, como no exemplo abaixo.
# Passo 2 - Crie os elementos e posicione
Cada elemento tem uma caixa (border): posição e tamanho em pixels lógicos. Defina uma vez, ou atualize quando a janela mudar de tamanho.
# Passo 3 - Leia os eventos
A cada quadro, passe os eventos do mouse ou das teclas para o elemento. Ele devolve o que aconteceu: clicked, pressStarted, pressEnded. Depois emita um evento no barramento da engine (um quadro de recados): o código que assinou aquele número recebe.
# Passo 4 - Desenhe a cada quadro
Monte o quadro com o RenderExtractor e envie ao backend (a parte que desenha).
# Exemplo completo
)H",
  kHelpSample60,
  R"H(
# Avançado: regras que evitam erros
- Números de evento devem ser únicos. Use uma constante por evento, como kEventStart.
- Não desenhe dentro do tratador de evento: trate o evento ali e desenhe em build().
- Um rótulo precisa de layout de texto. O exemplo desenha só o fundo.)H"})},
  };
}

}  // namespace editor
