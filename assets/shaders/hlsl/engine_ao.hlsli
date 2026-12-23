// Oclusao ambiente do pixel (1 = sem oclusao), lida de `AoMap` (gtao.hlsl ou ssao.hlsl), que o arquivo que inclui declara antes.
#ifndef TOOL_ENGINE_AO_HLSLI
#define TOOL_ENGINE_AO_HLSLI

// Sem AO neste quadro (efeito desligado, ou outra camera, como a do espelho) a engine liga uma textura branca 1x1. Load fora
// da textura devolve 0, que seria "tudo ocluido": a coordenada e presa ao tamanho real.
float EngineAo(int2 pixel) {
  uint w, h;
  AoMap.GetDimensions(w, h);
  return AoMap.Load(int3(min(pixel, int2(w, h) - 1), 0));
}

#endif
