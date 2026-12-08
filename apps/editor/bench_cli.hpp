// Opcoes de linha de comando de benchmark, cena de teste, captura e projeto. Antes estavam no inicio de runEditorMain.
// So le as flags: nao cria objetos, nao abre projeto e nao grava nada. As regras de dependencia entre flags
// (ex.: --bench-render padrao quando ha cena de teste) continuam aqui, na mesma ordem de antes.
#pragma once

#include "cli_args.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace editor::bench_cli {

struct Options {
  int mapSide = 0;                       // --map N: mapa de N x N chunks de terreno
  int maxFrames = 0;                     // --frames N
  std::string screenshotPath;            // --screenshot <arquivo.ppm> (com --frames N)
  long long ecsCount = 0;                // --ecs N: N esferas (benchmark ECS)
  bool ecsMover = false;                 // --ecs-mover N: igual ao --ecs, mas sem fisica
  long long voxelCount = 0;              // --voxel N: chunks de terreno
  long long terrainPlanes = 0, terrainTris = 0;   // --terrain P:T
  long long cloudsCount = 0;             // --clouds N
  long long crowdCount = 0;              // --crowd N
  int forceAa = -1;                      // --aa off|fxaa
  int benchFrames = 300;                 // --bench-frames N
  int benchWarmup = 60;                  // --bench-warmup N
  bool benchNoOcclusion = false;         // --no-occlusion
  double benchDt = 0.0;                  // --bench-dt S
  long long instanceCount = 0;           // --instances N
  int instanceShape = 0;                 // --instance-mesh cube|sphere (0 cubo, 1 esfera)
  int benchRenderW = 0, benchRenderH = 0;   // --bench-render WxH
  bool benchOrbit = false;               // --bench-camera orbit
  int benchResizeN = 0;                  // --bench-resize N
  bool benchScene = false;               // --bench-scene
  std::string projectArg;                // --project <pasta>
  int startApi = -1;                     // --api vulkan|opengl|d3d12|d3d11 (-1: escolhe o editor)
  int graphicsPreset = -1;               // --preset 0..5: preset grafico aplicado a cena aberta (-1: o padrao do editor, Standard)
};

// Le as flags. A unica saida visivel e a mensagem de --bench-render com formato invalido.
inline Options parse(int argc, char** argv) {
  Options o;
  if (const char* v_ = argValue(argc, argv, "--map")) o.mapSide = std::atoi(v_);
  if (const char* v_ = argValue(argc, argv, "--frames")) o.maxFrames = std::atoi(v_);
  if (const char* v_ = argValue(argc, argv, "--screenshot")) o.screenshotPath = v_;
  if (const char* v_ = argValue(argc, argv, "--ecs")) o.ecsCount = std::atoll(v_);
  // --ecs-mover N: igual ao console "test ecs: N" (instancias SEM fisica que oscilam via MoverComp); mesma saida do --ecs.
  if (const char* v_ = argValue(argc, argv, "--ecs-mover")) { o.ecsCount = std::atoll(v_); o.ecsMover = true; }
  if (const char* v_ = argValue(argc, argv, "--voxel")) o.voxelCount = std::atoll(v_);
  if (const char* v_ = argValue(argc, argv, "--terrain")) {
    long long tp = 0, tt = 0;
    if (std::sscanf(v_, "%lld:%lld", &tp, &tt) == 2 && tp > 0 && tt > 0) { o.terrainPlanes = tp; o.terrainTris = tt; }
  }
  if (const char* v_ = argValue(argc, argv, "--clouds")) o.cloudsCount = std::clamp<long long>(std::atoll(v_), 0, 100000);
  if (const char* v_ = argValue(argc, argv, "--crowd")) o.crowdCount = std::clamp<long long>(std::atoll(v_), 0, 1000000);
  if (const char* v_ = argValue(argc, argv, "--aa")) o.forceAa = std::strcmp(v_, "fxaa") == 0 ? 1 : 0;
  if (const char* v_ = argValue(argc, argv, "--bench-frames")) o.benchFrames = std::clamp(std::atoi(v_), 1, 10000);
  if (const char* v_ = argValue(argc, argv, "--bench-warmup")) o.benchWarmup = std::clamp(std::atoi(v_), 0, 10000);
  if (hasFlag(argc, argv, "--no-occlusion")) o.benchNoOcclusion = true;
  if (const char* v_ = argValue(argc, argv, "--bench-dt")) o.benchDt = std::clamp(std::atof(v_), 0.0, 0.25);
  // --instances N: cena de escala so para o RENDER (N entidades planas, sem fisica); --instance-mesh cube|sphere.
  if (const char* v_ = argValue(argc, argv, "--instances")) o.instanceCount = std::clamp<long long>(std::atoll(v_), 0, 1000000);
  if (const char* v_ = argValue(argc, argv, "--instance-mesh")) o.instanceShape = std::strcmp(v_, "sphere") == 0 ? 1 : 0;
  // --bench-scene: mede a cena aberta como esta (sem criar objetos de teste); headless, so le o projeto e nao grava nada.
  if (hasFlag(argc, argv, "--bench-scene")) o.benchScene = true;
  // --bench-render WxH: o benchmark headless chama renderView (Game) a cada quadro; sem isso nada e desenhado (sem paineis).
  // Padrao 1280x720 com --instances/--bench-scene; opt-in com --ecs. --bench-camera orbit: o olho gira 0,5 grau por quadro.
  if (o.instanceCount > 0 || o.terrainPlanes > 0 || o.cloudsCount > 0 || o.crowdCount > 0 || o.benchScene) { o.benchRenderW = 1280; o.benchRenderH = 720; }
  if (const char* v_ = argValue(argc, argv, "--bench-render")) {
    int rw = 0, rh = 0;
    if (std::sscanf(v_, "%dx%d", &rw, &rh) == 2 && rw >= 32 && rh >= 18) { o.benchRenderW = std::min(rw, 7680); o.benchRenderH = std::min(rh, 4320); }
    else std::fprintf(stderr, "--bench-render: use WxH (ex.: 1280x720)\n");
  }
  // --bench-resize N: so de teste. Varia o tamanho renderizado a cada quadro (N tamanhos distintos, como arrastar a borda de um painel)
  // para medir o custo de recriar os alvos da GPU a cada resize.
  if (const char* v_ = argValue(argc, argv, "--bench-resize")) o.benchResizeN = std::clamp(std::atoi(v_), 0, 100000);
  if (const char* v_ = argValue(argc, argv, "--bench-camera")) o.benchOrbit = std::strcmp(v_, "orbit") == 0;
  if (const char* v_ = argValue(argc, argv, "--project")) o.projectArg = v_;   // --project <pasta>: abre esse projeto direto
  if (const char* v_ = argValue(argc, argv, "--preset")) o.graphicsPreset = std::atoi(v_);   // --preset N: teste visual com outro preset
  if (const char* v_ = argValue(argc, argv, "--api")) o.startApi = std::strcmp(v_, "vulkan") == 0 ? 1 : std::strcmp(v_, "opengl") == 0 ? 2 : std::strcmp(v_, "d3d12") == 0 ? 3 : std::strcmp(v_, "d3d11") == 0 ? 4 : 0;
  return o;
}

}  // namespace editor::bench_cli
