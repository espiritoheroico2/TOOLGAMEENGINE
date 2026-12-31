// Som durante o Play: quem ouve, as fontes da cena e os pedidos de script e do Narrative.
#pragma once
#include "editor_state.hpp"

#include <string>

namespace editor {

// Toca ou para um som pelo nome: objeto com Audio Source, ou arquivo do projeto ("Assets/tiro.wav", sem posicao na cena).
void soundCommand(Editor& ed, const std::string& what, bool play);

// Por que esta fonte nao seria ouvida agora ("" = seria ouvida, ou nao ha fonte): fonte 3D alem da distancia maxima do ouvido.
std::string silentReason(Editor& ed, tool::Entity e, const AudioSource* a);

}  // namespace editor
