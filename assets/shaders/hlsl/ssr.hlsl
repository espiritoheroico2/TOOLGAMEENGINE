// SSR (reflexo por tela) em pixel shader, no mesmo formato dos outros passes de tela cheia (ssao.hlsl, bloom.hlsl).
// Entrada: GBuf (prepasso: xyz = normal de view, w = distancia linear de view, 0 = sem geometria) e Src (a cor ja
// desenhada: opaco, transparente, skybox e particulas). Saida: a cor da cena com o reflexo somado por cima.
//
// Como funciona, por pixel (segundo McGuire, "Efficient GPU Screen-Space Ray Tracing", JCGT 2014):
//  1) O raio de reflexo sai do ponto da superficie e e projetado na tela como um segmento de linha reta.
//  2) Caminhamos ao longo desse segmento em pixels, com passos de tamanho uniforme na tela (nao no mundo). Assim o
//     custo nao depende da distancia da camera e nenhum pixel da tela e pulado.
//  3) A profundidade do raio e interpolada em 1/z (correcao de perspectiva). Um acerto e quando o raio passa por
//     tras da superficie guardada no GBuf, dentro de uma espessura que cresce com a distancia (2% da profundidade).
//  4) No primeiro acerto refinamos por bisseccao, para achar o ponto exato da borda do objeto.
//  5) Descartamos acertos em superficies de costas para o raio (a face de tras de um objeto nao e um reflexo valido).
//  6) O passo tem um deslocamento pseudoaleatorio por pixel (ruido de gradiente interleaved), que troca faixas
//     regulares por um grao fino.
// A intensidade vem do Fresnel (Schlick; F0 = 0.04 dieletrico, 1.0 metal) vezes `Strength` e vezes um fator de brilho que
// some com a rugosidade. A direcao do raio e sorteada num cone de abertura rough^2 (raio estocastico). Some nas bordas da
// tela e no fim do alcance.
//
// Selecao de camadas (GBuf.z bits 6..7): so pixels de camadas com "recebe reflexo" calculam o raio; so acertos em camadas com
// "aparece em reflexos" contam (os outros sao atravessados). Os bits vem do RenderLayerDef, resolvidos na CPU (em_sync.hpp).
// Limite: a intensidade nao depende da rugosidade nem do metalico de cada superficie (o GBuf nao guarda isso ainda).
cbuffer SsrCB : register(b4) {
  float  Proj00, Proj11;   // P00 e P11 da projecao (sem o bloco de deslocamento)
  float2 InvSize;          // 1 / (largura, altura)
  uint2  Size;             // largura e altura em pixels
  uint   Steps;            // amostras ao longo do raio na tela (no maximo 64)
  float  MaxDist;          // distancia maxima do raio, em metros de view
  float  Thickness;        // espessura fixa aceita para um acerto, em metros (somada a 1.5% da profundidade)
  float  Strength;         // intensidade maxima do reflexo (0..1)
  float  RoughCutoff;      // rugosidade maxima do SSR (0.15..1.0)
  float  Blur;             // suavizacao 5-tap do reflexo (0..1)
};
Texture2D<float4> GBuf : register(t0);
Texture2D<float4> Src  : register(t1);
Texture2D<float4> Refl : register(t2);

struct VSOut { float4 clip : SV_Position; };
VSOut VSMain(float3 pos : ATTRIB0) { VSOut o; o.clip = float4(pos, 1.0); return o; } // triangulo de tela cheia

float SmoothStep01(float t) { t = saturate(t); return t * t * (3.0 - 2.0 * t); }

// Normal de view gravada no GBuf em octaedro (xy em [0,1] -> [-1,1]); ver prepass.hlsl.
float3 OctDecode(float2 e) {
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
  return normalize(n);
}
float3 GBufNormal(int2 p) { return OctDecode(GBuf.Load(int3(p, 0)).xy * 2.0 - 1.0); }

// Ruido de gradiente interleaved (Jimenez 2014): ruido barato e estavel por pixel, em [0, 1).
float Ign(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }

// Ponto de view (camera na origem, olhando para -z) de um pixel com distancia linear d.
float3 ViewPosAt(int2 p, float d) {
  float2 ndc = (float2(p) + 0.5) * InvSize * 2.0 - 1.0;
  ndc.y = -ndc.y;
  return float3(ndc.x * d / Proj00, ndc.y * d / Proj11, -d);
}

// Projeta um ponto de view em pixels da tela. Devolve tambem 1/z (a profundidade interpola linear em 1/z na tela).
float2 ScreenOf(float3 q, out float invZ) {
  invZ = 1.0 / -q.z;
  float2 ndc = float2(q.x * Proj00, q.y * Proj11) * invZ;
  return float2((ndc.x * 0.5 + 0.5) * float(Size.x), (0.5 - ndc.y * 0.5) * float(Size.y));
}

// Amostra o raio no parametro t da reta na tela: devolve o pixel, a profundidade do raio e a do GBuf nesse pixel.
// Retorna false se o pixel cair fora da tela.
bool Probe(float2 s0, float2 s1, float iz0, float iz1, float t, out int2 hp, out float rayD, out float sd) {
  hp = int2(0, 0); rayD = 0.0; sd = 0.0;
  float2 sp = lerp(s0, s1, t);
  if (any(sp < 0.0) || any(sp >= float2(Size))) return false;
  rayD = 1.0 / lerp(iz0, iz1, t);
  hp = int2(sp);
  sd = GBuf.Load(int3(hp, 0)).w;
  return true;
}

// Bits de reflexo do material (GBuf.z, ver prepass.hlsl): bit 6 = recebe reflexo, bit 7 = aparece em reflexos.
uint ReflBits(int2 p) { return (uint(GBuf.Load(int3(p, 0)).z + 0.5) >> 6u) & 3u; }

// Passe 1 (meia resolucao): retorna rgb = cor do reflexo * peso, a = peso do reflexo (0 = sem reflexo).
float4 SsrMain(VSOut i) : SV_Target {
  int2 hp = int2(i.clip.xy);
  int2 p = min(hp * 2, int2(Size) - 1);
  float d = GBuf.Load(int3(p, 0)).w;
  if (d <= 0.0) return float4(0.0, 0.0, 0.0, 0.0);   // sem geometria (ceu): nada a refletir
  if ((ReflBits(p) & 1u) == 0u) return float4(0.0, 0.0, 0.0, 0.0);   // camada que nao recebe reflexo

  float3 pv = ViewPosAt(p, d);
  float3 N = GBufNormal(p);
  float3 V = normalize(-pv);                 // do ponto ate a camera
  float NdotV = saturate(dot(N, V));

  // Material do pixel (GBuf.z): rugosidade (bits 0..3) e metalico (bits 4..5). Sem rugosidade o SSR fica igual a um espelho.
  uint zb = uint(GBuf.Load(int3(p, 0)).z + 0.5);
  float rough = float(zb & 15u) / 15.0;
  float metal = float((zb >> 4u) & 3u) / 3.0;
  // Fresnel de Schlick com F0 de dieletrico (0.04) ou de metal (1.0). Sem albedo no GBuf, o metal reflete tudo.
  float F0 = lerp(0.04, 1.0, metal);
  float fresnel = F0 + (1.0 - F0) * pow(saturate(1.0 - NdotV), 5.0);
  // Superficie rugosa espalha a luz: o reflexo some suavemente acima de RoughCutoff para evitar ruido em paredes foscas.
  float span = max(0.05, RoughCutoff - 0.15);
  float glossy = 1.0 - SmoothStep01((rough - 0.15) / span);
  float weight = fresnel * glossy * Strength;
  if (weight <= 0.0001) return float4(0.0, 0.0, 0.0, 0.0);

  float3 R0 = reflect(-V, N);
  float3 R = R0;
  if (rough > 0.02) {
    // Raio estocastico (Stachowiak 2015): sorteia a direcao num cone de abertura rough^2 por pixel. O ruido fino
    // (IGN) substitui a imagem espelhada nitida por um borrao granulado; a rugosidade controla a abertura.
    float u1 = Ign(float2(hp) + 0.5), u2 = Ign(float2(hp).yx + 31.7);
    float3 tu = normalize(cross(abs(N.y) < 0.99 ? float3(0, 1, 0) : float3(1, 0, 0), N));
    float3 tv = cross(N, tu);
    float rr = sqrt(u1), aa = 6.2831853 * u2;
    float3 cone = R0 + (tu * cos(aa) + tv * sin(aa)) * rr * (rough * rough * 0.45);
    cone = normalize(cone);
    if (dot(cone, N) > 0.05) R = cone;   // abaixo da superficie: fica com o espelho
  }
  // Empurra a origem um pouco para fora da superficie (proporcional a profundidade), para o raio nao acertar a si mesmo.
  float3 start = pv + N * (0.015 + 0.004 * d);

  // Alcance do raio: MaxDist, mas sem passar do plano proximo da camera (la a projecao nao existe).
  float tMax = MaxDist;
  if (R.z > 0.0) tMax = min(tMax, (-0.15 - start.z) / R.z);
  if (tMax <= 0.0) return float4(0.0, 0.0, 0.0, 0.0);
  float3 end = start + R * tMax;

  float iz0, iz1;
  float2 s0 = ScreenOf(start, iz0);
  float2 s1 = ScreenOf(end, iz1);
  float2 delta = s1 - s0;
  float screenLen = max(abs(delta.x), abs(delta.y));   // comprimento do raio em pixels
  if (screenLen < 1.0) return float4(0.0, 0.0, 0.0, 0.0);

  // Uma amostra por pixel do raio, limitado pelo orcamento de passos (Steps, no maximo 64).
  uint maxSteps = clamp(Steps, 1u, 64u);
  uint n = (uint)min((float)maxSteps, ceil(screenLen));
  float jitter = Ign(float2(hp));

  float prevT = 0.0;
  bool hit = false;
  float hitT = 0.0;
  int2 hitP = int2(0, 0);
  [loop] for (uint k = 1; k <= n; ++k) {
    float t = saturate((float(k) - 1.0 + jitter) / float(n));
    int2 hp; float rayD, sd;
    if (!Probe(s0, s1, iz0, iz1, t, hp, rayD, sd)) break;   // saiu da tela
    if (sd <= 0.0) { prevT = t; continue; }                  // sem geometria nesse pixel
    if (rayD > sd && rayD < sd + Thickness + 0.015 * sd) {
      // Primeiro acerto: bisseccao entre o ultimo passo sem acerto e este, para achar a borda do objeto.
      float lo = prevT, hi = t;
      [unroll] for (uint b = 0; b < 6; ++b) {
        float mid = 0.5 * (lo + hi);
        int2 mp; float mRay, mSd;
        if (Probe(s0, s1, iz0, iz1, mid, mp, mRay, mSd) && mSd > 0.0 && mRay > mSd) hi = mid; else lo = mid;
      }
      int2 fp; float fRay, fSd;
      if (Probe(s0, s1, iz0, iz1, hi, fp, fRay, fSd) && fSd > 0.0) {
        // Descarta acertos na face de tras: a superficie achada precisa olhar para o raio (normal contra R).
        // Acertos em camada que nao aparece em reflexos sao atravessados: o raio segue como se nao houvesse objeto.
        float3 Nh = GBufNormal(fp);
        if (dot(Nh, R) < 0.0 && (ReflBits(fp) & 2u) != 0u) { hit = true; hitT = hi; hitP = fp; break; }
      }
    }
    prevT = t;
  }
  if (!hit) return float4(0.0, 0.0, 0.0, 0.0);

  // Some na borda da tela e no fim do alcance (t perto de 1 = raio longo demais).
  float2 uv = (float2(hitP) + 0.5) * InvSize;
  float edge = SmoothStep01(min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y)) * 10.0);
  float reach = 1.0 - SmoothStep01((hitT - 0.6) / 0.4);
  float3 hitCol = Src.Load(int3(hitP, 0)).rgb;
  if (rough > 0.08 && Blur > 0.01) {
    int2 maxP = int2(Size) - 1;
    float3 cL = Src.Load(int3(clamp(hitP + int2(-1, 0), int2(0, 0), maxP), 0)).rgb;
    float3 cR = Src.Load(int3(clamp(hitP + int2( 1, 0), int2(0, 0), maxP), 0)).rgb;
    float3 cU = Src.Load(int3(clamp(hitP + int2( 0,-1), int2(0, 0), maxP), 0)).rgb;
    float3 cD = Src.Load(int3(clamp(hitP + int2( 0, 1), int2(0, 0), maxP), 0)).rgb;
    float blurW = saturate((rough - 0.08) * 2.5) * saturate(Blur);
    hitCol = lerp(hitCol, (hitCol + cL + cR + cU + cD) * 0.2, blurW);
  }
  float reflW = weight * edge * reach;
  return float4(hitCol * reflW, reflW);
}

// Passe 2 (resolucao cheia): ampliacao 2x2 guiada pela profundidade do GBuf e composicao sobre Src.
float4 SsrCompMain(VSOut i) : SV_Target {
  int2 pix = int2(i.clip.xy);
  float3 base = Src.Load(int3(pix, 0)).rgb;
  float d = GBuf.Load(int3(pix, 0)).w;
  if (d <= 0.0 || (ReflBits(pix) & 1u) == 0u) return float4(base, 1.0);

  int2 halfMax = max(int2(Size) / 2, int2(1, 1)) - 1;
  int2 baseH = min(pix / 2, halfMax);
  float2 f = float2(pix & 1) * 0.5;

  float4 sum = float4(0.0, 0.0, 0.0, 0.0);
  float wsum = 0.0;
  float4 nearestR = float4(0.0, 0.0, 0.0, 0.0);
  float nearestDz = 1e30;

  [unroll] for (int oy = 0; oy < 2; ++oy)
    [unroll] for (int ox = 0; ox < 2; ++ox) {
      int2 q = min(baseH + int2(ox, oy), halfMax);
      int2 qp = min(q * 2, int2(Size) - 1);
      float dq = GBuf.Load(int3(qp, 0)).w;
      if (dq <= 0.0 || (ReflBits(qp) & 1u) == 0u) continue;
      float4 rq = Refl.Load(int3(q, 0));
      float dz = abs(dq - d);
      if (dz < nearestDz) { nearestDz = dz; nearestR = rq; }
      if (dz > 0.15 * d) continue;
      float wb = (ox == 0 ? 1.0 - f.x : f.x) * (oy == 0 ? 1.0 - f.y : f.y) + 1e-4;
      sum += rq * wb;
      wsum += wb;
    }
  float4 r = wsum > 0.0 ? (sum / wsum) : nearestR;
  return float4(base * (1.0 - r.a) + r.rgb, 1.0);
}
