// play_body_sync.hpp - Quem mexe num objeto durante o Play avisa o corpo de fisica dele por aqui.
//
// O Transform de um corpo dinamico e so a pose desenhada (interpolada entre dois passos): a pose de verdade fica em
// PlayRuntime::tf e a fisica a copia por cima do Transform todo quadro. Escrever so no Transform nao move o corpo.
#pragma once
#include "play_runtime.hpp"

namespace editor {

// O objeto foi de (posA, rotA) para (posB, rotB), em metros e graus. Corpo dinamico anda a mesma diferenca, entao
// continua onde o script o colocou sem perder o movimento da fisica nos outros eixos; os demais vao para a pose nova.
// Objeto sem corpo: nada acontece.
void moveBody(PlayRuntime& play, tool::Entity e, const float posA[3], const float rotA[3], const float posB[3], const float rotB[3]);

// Pose exata de um corpo 3D (Tools). `pos` ou `rot` nulo = nao muda. Corpo cinematico segue o Transform sozinho.
void placeBody(PlayRuntime& play, int body, const float* pos, const float* rot);

// Velocidade (m/s) ou impulso (kg*m/s) num corpo dinamico, 3D ou 2D. false = o objeto nao tem corpo dinamico.
bool setBodyVelocity(PlayRuntime& play, tool::Entity e, const float v[3]);
bool addBodyImpulse(PlayRuntime& play, tool::Entity e, const float j[3]);

// Massa (kg) do corpo dinamico, 3D ou 2D. 0 = o objeto nao tem corpo dinamico.
float bodyMass(const PlayRuntime& play, tool::Entity e);

// Velocidade (m/s), apoio no chao e tipo do corpo (1 = 3D, 2 = 2D). false = o objeto nao tem corpo neste Play.
bool readBody(const PlayRuntime& play, tool::Entity e, float velocity[3], bool& grounded, int& kind);

// O objeto sai da cena: todos os corpos dele (3D, 2D e colunas de voxel) saem dos mundos fisicos.
void removeBodies(PlayRuntime& play, tool::Entity e);

// Depois de Simulate e da interpolacao: soma em `render` o que moveBody fez desde o ultimo passo fixo. Sem isto, um
// quadro sem passo desenharia o objeto entre a pose de antes e a de depois do movimento.
void applyBodyShift(BodyShift& shift, int steps, float alpha, const std::vector<Newtoon::Transform>& tf, std::vector<Newtoon::Transform>& render);
void applyBodyShift(BodyShift& shift, int steps, float alpha, std::vector<Newtoon::Transform2D>& render);

}  // namespace editor
