// Troca de cena durante o Play (plano 019): carga em segundo plano, mini cena, imagem, musica e fade, tudo opcional.
// A cena editada fica guardada em `home`: o Stop e o Ctrl+S sao sempre dela, nunca da cena que esta rodando.
#pragma once
#include "editor_state.hpp"
#include "scene_request_text.hpp"
#include "sui_panel.hpp"
#include "view_shapes.hpp"

#include <string>

namespace editor::scene_flow {

struct Flow;

// Pedido de script ou do Narrative. So anota e comeca a carregar: a troca acontece em tick(), no fim do quadro.
bool request(Editor& ed, Request r);
// -1 = nada pedido; de 0 a 1 enquanto carrega; 1 = pronta.
float progress(const Editor& ed);
// Uma vez por quadro de jogo, depois da fisica.
void tick(Editor& ed, float dt);
// O jogador nao controla nada enquanto a tela esta coberta.
bool covering(const Editor& ed);
// Imagem e fade por cima do jogo, sem Canvas.
void draw(Editor& ed, sui::Box area, view::ShapeList& out);
// Stop: cancela tudo e devolve a cena editada a `sceneInfo`.
void stop(Editor& ed);
// Cena editada, quando outra esta rodando; nullptr = a cena que roda e a propria.
const SceneFile* home(const Editor& ed);
// Texto de um elemento do Canvas (pelo nome dele). Falso = nao achou.
bool setCanvasText(Editor& ed, const std::string& canvas, const std::string& element, const std::string& text);

}  // namespace editor::scene_flow
