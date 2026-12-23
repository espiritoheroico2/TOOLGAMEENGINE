// ecs_test.hpp - Teste de eficiencia do ECS pelo Console: "test ECS: N".
//
// O comando cria (ou reaproveita) o objeto "ECScall" e arma o SpawnerComp dele. Durante o Play, o sistema cria as
// esferas aos poucos (perFrame por quadro, ~4 s no total), no ceu, como FILHAS do ECScall. Cada esfera tem
// Transform, MeshRenderer, PhysicsComp (Newtoon, colisor de esfera) e Parent. O Stop desfaz tudo (snapshot).
// Use "test ECS: 100000" para mais; o limite e 1.000.000 de esferas (a memoria cresce ~1 KB por esfera).
#pragma once
#include "editor_state.hpp"

namespace editor {

// Leva um ponto do mundo para coordenadas locais de um pai com matriz afim `pm` (coluna-maior: pm.m[coluna][linha]).
// local = A^-1 * (mundo - t), onde A e a parte 3x3 e t a translacao. Devolve a escala de volume do pai (cbrt |det A|),
// para a escala da filha acompanhar o pai. Pai degenerado (det ~ 0): devolve o deslocamento sem rotacao e escala 1.
float worldToParentLocal(const tool::Mat4& pm, const float world[3], float out[3]);
// --instances N (benchmark de render, sem fisica): N entidades planas (sem Parent) com Name, Transform e MeshRenderer,
// numa grade com jitter (~4 m), centrada na origem, com semente fixa. `shape`: 0 = cubo, 1 = esfera. Cria tudo de uma vez
// e devolve quantas foram criadas (menos que N se faltar memoria).
long long createInstanceScene(Editor& ed, long long n, int shape);
// Camera fixa do benchmark de render. `k` escala a distancia com o lado da grade (1 = grade de ~100 mil, lado ~316).
// Com `orbit`, o olho gira em torno do centro 0,5 grau por QUADRO (reproduzivel, nao depende do relogio).
tool::Camera benchCamera(float k, int frameIndex, bool orbit);
// Comandos legados de teste (`test ...`, `preset: N`, `scripts`) usados pelos selftests e benchmark.
bool runLegacyConsoleCommand(Editor& ed, const std::string& raw);
// Comandos digitados no Console (registro interativo + fallback legado).
void runConsoleCommand(Editor& ed, const std::string& raw);

} // namespace editor
