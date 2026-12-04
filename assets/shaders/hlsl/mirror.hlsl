// Espelho planar (docs/planos/54): desenha a imagem refletida por cima de uma superficie plana marcada como espelho.
// A imagem refletida (ReflTex) foi renderizada antes pela camera espelhada (gpu_renderer.hpp, passe de espelho).
//
// Como funciona, por pixel:
//  1) O vertice do plano e projetado pela camera espelhada (reflVp). A coordenada de tela resultante e onde a
//     reflexo desse ponto esta na imagem ReflTex. Assim a imagem cai exatamente sobre o plano, do ponto de vista da camera.
//  2) A cor refletida e somada com alfa = forca do espelho, vezes um desvanecimento pela distancia (perto do limite
//     maxDist some) e vezes um desvanecimento nas bordas da imagem refletida (evita costura no limite do render target).
//  3) O plano e desenhado com teste de profundidade e sem escrita, com um pequeno deslocamento em direcao a camera
//     (depthBias) para o plano nao brigar com a propria cor que ja esta no alvo (mesma profundidade).
// Limite: so faz sentido para superficies planas (um quad ou plano). Num cubo, a face que nao e espelho tambem seria pintada.
// Layout de vertice igual ao do pbr (posicao, normal, uv): o mesmo VBO serve aos dois.

cbuffer MirrorCB : register(b4) {
  float4x4 world;    // matriz de mundo do plano
  float4x4 vp;       // view-projection da camera do jogo (ou do editor)
  float4x4 reflVp;   // view-projection da camera espelhada
  float4   params;   // x = forca (0..1); y = sinal do deslocamento de profundidade (+1 reversed-Z, -1 normal); z,w = tamanho de ReflTex
  float4   eyeFade;  // xyz = posicao da camera; w = distancia maxima em que o reflexo ainda aparece
};
Texture2D<float4> ReflTex : register(t0);

struct VSIn { float3 pos : ATTRIB0; float3 normal : ATTRIB1; float2 uv : ATTRIB2; };
struct VSOut {
  float4 clip : SV_Position;
  float4 refl : TEXCOORD0;     // coordenada homogenea na camera espelhada
  float3 wpos : TEXCOORD1;     // posicao de mundo (para o desvanecimento pela distancia)
};

VSOut VSMain(VSIn i) {
  VSOut o;
  float4 wp = mul(world, float4(i.pos, 1.0));
  o.clip = mul(vp, wp);
  // Deslocamento pequeno em direcao a camera (fracao de w): evita brigar em profundidade com o plano ja desenhado.
  o.clip.z += params.y * 2e-5 * o.clip.w;
  o.refl = mul(reflVp, wp);
  o.wpos = wp.xyz;
  return o;
}

float4 MirrorMain(VSOut i) : SV_Target {
  // Coordenadas da imagem refletida: x para a direita, y para baixo (mesma convencao do SSR).
  float2 ndc = i.refl.xy / i.refl.w;
  float2 uv = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
  // Fora da imagem refletida nao ha o que mostrar.
  if (any(uv < 0.0) || any(uv > 1.0) || i.refl.w <= 0.0) return float4(0.0, 0.0, 0.0, 0.0);
  // Pixel dentro da imagem (uv = 1 cairia na coluna/linha de fora sem o clamp).
  int2 px = clamp(int2(uv * params.zw), int2(0, 0), int2(params.zw) - 1);
  float4 refl = ReflTex.Load(int3(px, 0));
  // Some perto do limite de distancia (80% a 100% do maxDist).
  float dist = length(i.wpos - eyeFade.xyz);
  float fade = 1.0 - smoothstep(0.8 * eyeFade.w, eyeFade.w, dist);
  // Some nas bordas da imagem refletida (10% finais de cada borda).
  float edge = saturate(min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y)) * 10.0);
  // refl.a mascara o fundo vazio quando nao ha skybox, evitando escurecer o plano onde nao ha geometria refletida.
  float a = saturate(params.x) * saturate(refl.a) * fade * edge;
  return float4(refl.rgb, a);
}
