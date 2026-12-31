// Flags de desenvolvimento do editor, lidas das variaveis de ambiente TOOL_* UMA vez (no primeiro uso) e guardadas num
// unico lugar. Antes cada ponto do codigo lia o ambiente com a propria regra; agora a regra fica aqui:
//   - "set":   a variavel existe (qualquer valor)            -> TOOL_DUMP, TOOL_SKY_CPU, TOOL_BENCH_SYNC...
//   - "=1":    o valor e exatamente '1'                        -> TOOL_GPU_TIMERS, TOOL_UI_GPU
//   - "=0":    o valor comeca com '0' desliga o caminho        -> TOOL_INC, TOOL_EM
//   - texto:   o valor e usado como caminho ou nome            -> TOOL_UI_DRIVER, TOOL_BENCH_CSV...
// Para acrescentar uma flag: crie o campo aqui e leia-o em devFlags(). Nao chame std::getenv("TOOL_...") em outro lugar.
#pragma once

#include <cstdlib>
#include <string>

namespace editor {

struct DevFlags {
  // Depuracao e comparacao A/B
  bool dump = false;           // TOOL_DUMP: imprime a media de brilho do quadro (compara APIs sem olhar a tela)
  bool gpuValidation = false;  // TOOL_GPU_VALIDATION: liga as camadas de validacao da API grafica (mais lento)
  bool gpuTimers = false;      // TOOL_GPU_TIMERS=1: tempo de GPU por passe (docs/planos/33_TEMPO_GPU.md)
  bool uiGpu = false;          // TOOL_UI_GPU=1: desenha a interface pelo Diligent (equivale a --ui-gpu)
  bool uiRetainOff = false;    // TOOL_UI_RETAIN=0: desliga o cache de vertices por pacote da UI GPU (Q-221)
  bool skyCpu = false;         // TOOL_SKY_CPU: forca o skybox antigo da CPU (comparacao com o da GPU)
  bool postFxCpu = false;      // TOOL_POSTFX_CPU: pos-processamento (exposicao, vinheta...) na CPU em vez da GPU (comparacao A/B)
  bool moverNoShadow = false;  // TOOL_MOVER_NOSHADOW: esferas sem sombra (A/B do --gpu-motion)
  bool shadowFull = false;     // TOOL_SHADOW_FULL=1: refaz todos os mapas de sombra todo quadro (comparacao com o cache)
  bool incOff = false;         // TOOL_INC=0: desliga a atualizacao incremental (cache de matrizes e sync do EM)
  bool dumpBug384 = false;     // TOOL_DUMP_BUG384: grava um pixel da vista Scene em build/diag (diagnostico do BUG-384)
  bool hierFast = true;        // TOOL_HIER_FAST=0 desliga a matriz local guardada (processo 114)
  bool emOff = false;          // TOOL_EM=0: desliga o caminho do Entity Manager
  bool fxMeshPrepass = false;   // TOOL_FX_MESH_PREPASS: particulas de malha tambem entram no prepasso de profundidade (diagnostico)
  bool inspectorCacheOff = false;   // TOOL_INSPECTOR_CACHE=0: refaz o Inspector todo quadro
  bool rtProf = false;         // TOOL_RT_PROF: imprime a media de cada etapa da zona RtBvh a cada 120 quadros
  bool rtFlat = false;         // TOOL_RT_FLAT=1: comeca na BVH achatada (o comando rt.flat troca em execucao)
  bool rtBvhRebuild = false;   // TOOL_RT_BVH_REBUILD: Build completo a cada mudanca, sem Refit
  bool motionVectors = false;  // TOOL_MOTION_VECTORS=1: grava os vetores de movimento (ainda sem consumidor)
  bool rtGiDirectOff = false;  // TOOL_RT_GI_DIRECT=0: GI por raio sem a amostragem direta de emissores (comparacao)
  std::string uiDriver;        // TOOL_UI_DRIVER=<driver do SDL>: testa a interface em outro driver
  std::string skyDump;         // TOOL_SKY_DUMP=<arquivo.ppm>: grava uma imagem do skybox para conferir
  std::string voxelShot;       // TOOL_VOXEL_SHOT=<arquivo.ppm>: imagem de conferencia dos chunks de voxel

  // Medicao (--bench-*)
  std::string benchCsv;        // TOOL_BENCH_CSV=<arquivo>: grava cada quadro medido (ms total e por zona)
  std::string benchImgDump;    // TOOL_BENCH_IMGDUMP=<prefixo>: grava o ultimo quadro medido em PPM
  bool benchSync = false;      // TOOL_BENCH_SYNC: espera a GPU terminar o quadro para o tempo incluir a GPU
  bool benchImgHash = false;   // TOOL_BENCH_IMGHASH: hash FNV-1a das imagens medidas (prova "mesma imagem")
  bool benchSceneView = false; // TOOL_BENCH_SCENEVIEW: o hash tambem cobre a vista Scene
  bool benchMoveOne = false;   // TOOL_BENCH_MOVE_ONE: move UM objeto por quadro (mede o custo de a cena mudar, ex.: BVH de RT)
};

namespace detail {

// Le a variavel; nullptr se nao existir. Ponto unico de acesso ao ambiente para as flags TOOL_*.
inline const char* envRaw(const char* name) { return std::getenv(name); }

inline bool envStarts(const char* name, char with) { const char* v = envRaw(name); return v && v[0] == with; }
inline void readText(const char* name, std::string& out) { if (const char* v = envRaw(name)) out = v; }

inline DevFlags readDevFlags() {
  DevFlags f;
  f.dump = envRaw("TOOL_DUMP") != nullptr;
  f.gpuValidation = envRaw("TOOL_GPU_VALIDATION") != nullptr;
  f.gpuTimers = envStarts("TOOL_GPU_TIMERS", '1');
  f.uiGpu = envStarts("TOOL_UI_GPU", '1');
  f.uiRetainOff = envStarts("TOOL_UI_RETAIN", '0');
  f.skyCpu = envRaw("TOOL_SKY_CPU") != nullptr;
  f.postFxCpu = envRaw("TOOL_POSTFX_CPU") != nullptr;
  f.moverNoShadow = envRaw("TOOL_MOVER_NOSHADOW") != nullptr;
  f.shadowFull = envStarts("TOOL_SHADOW_FULL", '1');
  f.incOff = envStarts("TOOL_INC", '0');
  f.dumpBug384 = envRaw("TOOL_DUMP_BUG384") != nullptr;
  f.hierFast = !envStarts("TOOL_HIER_FAST", '0');
  f.emOff = envStarts("TOOL_EM", '0');
  f.fxMeshPrepass = envRaw("TOOL_FX_MESH_PREPASS") != nullptr;   // "set": basta a variavel existir (mesma regra de antes)
  f.inspectorCacheOff = envStarts("TOOL_INSPECTOR_CACHE", '0');
  f.rtGiDirectOff = envStarts("TOOL_RT_GI_DIRECT", '0');
  f.rtProf = envRaw("TOOL_RT_PROF") != nullptr;
  f.rtFlat = envStarts("TOOL_RT_FLAT", '1');
  f.rtBvhRebuild = envRaw("TOOL_RT_BVH_REBUILD") != nullptr;
  f.motionVectors = envStarts("TOOL_MOTION_VECTORS", '1');
  readText("TOOL_UI_DRIVER", f.uiDriver);
  readText("TOOL_SKY_DUMP", f.skyDump);
  readText("TOOL_VOXEL_SHOT", f.voxelShot);
  readText("TOOL_BENCH_CSV", f.benchCsv);
  readText("TOOL_BENCH_IMGDUMP", f.benchImgDump);
  f.benchSync = envRaw("TOOL_BENCH_SYNC") != nullptr;
  f.benchImgHash = envRaw("TOOL_BENCH_IMGHASH") != nullptr;
  f.benchSceneView = envRaw("TOOL_BENCH_SCENEVIEW") != nullptr;
  f.benchMoveOne = envRaw("TOOL_BENCH_MOVE_ONE") != nullptr;
  return f;
}

} // namespace detail

// Flags do processo: lidas na primeira chamada e fixas depois (o ambiente nao muda durante a execucao).
inline const DevFlags& devFlags() {
  static const DevFlags flags = detail::readDevFlags();
  return flags;
}

} // namespace editor
