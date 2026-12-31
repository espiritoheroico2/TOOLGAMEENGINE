// ToolEngine - iluminacao, agora baseada na biblioteca Light Prism (third_party/LightPrism).
//
// O modelo antigo (Forward+ proprio, atenuacao, cascatas e espaco de clusters) foi REMOVIDO: quem calcula luzes,
// clusters, cascatas de sombra e a BRDF e a LightPrism. Este arquivo so faz a ponte:
//   - Light / LightingSettings: o que a engine guarda na cena e nas configuracoes (Settings > Light e Shadows);
//   - LightRig: converte a cena para as descricoes da LightPrism, monta o quadro (BuildFrame) e as cascatas (ComputeCsm)
//     e calcula a luz ambiente (SH9 da LightPrism).
// Os renderizadores (SoftRenderer na CPU e GpuRenderer no Diligent) recebem um LightFrame e so consomem o resultado.
#pragma once
#include "tool/math/math.hpp"
#include "tool/render/volumetric.hpp"

#include "LightPrism/Ibl/Ibl.hpp"
#include "LightPrism/LightingSystem.hpp"
#include "LightPrism/Quality.hpp"
#include "LightPrism/Post/Gtao.hpp"
#include "LightPrism/Post/Ssao.hpp"
#include "LightPrism/Shadow/Csm.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

namespace tool {

// Tipo de luz da cena (componente LightComp e Global Light). Mesmos valores de antes, para a serializacao continuar lendo.
enum class LightType : u32 { Directional = 0, Point = 1, Spot = 2 };

// Pipeline de renderizacao da GPU (Settings > Quality > Renderer).
enum class RenderPath : u8 { Forward = 0, ForwardPlus = 1, Deferred = 2, PrismPlus = 3 };

inline const char* renderPathName(RenderPath p) noexcept {
  switch (p) {
    case RenderPath::Forward: return "Forward";
    case RenderPath::ForwardPlus: return "Forward+";
    case RenderPath::Deferred: return "Deferred";
    case RenderPath::PrismPlus: return "Prism+";
  }
  return "Forward+";
}

// Luz da cena (componente Light ou Global Light). direction e normalizada ao montar o quadro.
struct Light {
  LightType type = LightType::Point;
  Vec3 position{}, direction{0, -1, 0}, color{1, 1, 1};
  f32 intensity = 1.f, range = 10.f;   // range = raio em metros (LightPrism: PointLightDesc::radius)
  f32 innerAngle = 0.4f, outerAngle = 0.6f; // radianos (spot)
  bool castShadow = false;             // o sol projeta sombras em cascatas; pontual/spot projetam (ate pointShadowLights, as mais proximas)
  VolumetricMode volMode = VolumetricMode::Global;   // feixe no ar: desligado, ajustes globais ou `vol`
  VolumetricParams vol{1.f, 0.05f, 0.3f, 0.f};
  Vec3 volTint{1, 1, 1};               // multiplica a cor da luz no feixe
};

// LUT da BRDF (split-sum) da LightPrism, 32x32, calculada uma vez. Compartilhada pelo renderizador CPU e pela GPU
// (na GPU vira textura RGBA8: A em R, B em G).
inline const LightPrism::Ibl::BrdfLut& sharedBrdfLut() {
  static const LightPrism::Ibl::BrdfLut lut = LightPrism::Ibl::BuildBrdfLut(32, 512);
  return lut;
}

// Configuracao de iluminacao da CENA (Settings > Light, Shadows e Advanced Light, salva no project.json em render.lighting).
// Presets: tier 0 Mobile, 1 Baixo, 2 Medio, 3 Alto (MakeQualitySettings da LightPrism). Com custom = true, os campos
// abaixo valem no lugar do preset (cada um e um parametro direto da LightPrism).
inline constexpr u32 kMaxRtAoRays = 32;   // limite do shader; a janela, o console e o arquivo usam o mesmo

struct LightingSettings {
  RenderPath renderPath = RenderPath::ForwardPlus;
  int tier = 2;
  bool custom = false;
  bool shadows = true;                  // liga as cascatas de sombra do sol
  // Orcamento e culling (LightingConfig / QualitySettings)
  u32 maxPointLights = 4096, maxSpotLights = 1024;
  f32 autoRadiusCutoff = 0.02f;         // 0 = desligado: encolhe o raio onde I/d^2 cai abaixo deste limiar
  u32 maxLightsPerCluster = 64;
  u32 indicesPerCluster = 8;
  // Sombras em cascata (CsmConfig)
  u32 csmCascades = 3;                  // 1..4
  u32 shadowMapResolution = 2048;       // por cascata, potencia de 2
  u32 pcfTaps = 4;                      // 1, 4 ou 9
  f32 splitLambda = 0.7f;               // 0 = divisao uniforme, 1 = logaritmica
  f32 shadowDistance = 100.f;           // metros; 0 = ate o far da camera (0 deixava as sombras de projeto novo ruins)
  f32 blendFraction = 0.1f;             // fade entre cascatas (fracao da cascata)
  f32 casterExtension = 60.f;           // metros alem da esfera, na direcao da luz, para incluir quem projeta sombra
  f32 depthBias = 0.05f;                // metros
  f32 normalBias = 1.5f;                // texels da cascata
  bool snapToTexels = true;             // so desligue para depurar (causa tremor nas sombras)
  // Sombras de luzes pontuais e spot (a LightPrism so tem CSM do sol; estas sombras sao da engine).
  // Cada luz com castShadow ganha um mapa de profundidade por face: 6 faces (cubo) para pontual, 1 para spot.
  u32 pointShadowLights = 2;            // 0..kMaxPointShadowLights: quantas luzes projetam sombra (as mais proximas da camera)
  u32 pointShadowResolution = 512;      // por face, potencia de 2 entre 64 e 1024 (GPU: 6 faces x R x R por luz)
  bool useShadowAtlas = false;          // A5: atlas virtual de sombras (opt-in; false usa os 4 slots atuais)
  // Oclusao ambiente: GTAO em meia resolucao na GPU (Light Prism Post/Gtao), SSAO no OpenGL e na CPU. Escurece so a luz ambiente.
  // Os nomes ssao* ficam pelos projetos ja salvos.
  bool ssao = true;
  int aoMethod = 0;                     // 0 = GTAO, 1 = SSAO
  u32 ssaoKernel = 16;                  // 1..LightPrism::Ssao::kMaxKernel
  f32 ssaoRadius = 0.5f;                // metros
  f32 ssaoBias = 0.025f;                // metros (mais o biasPerMeter da Light Prism)
  f32 aoDenoise = 0.f;                  // 0..20: suavizacao extra do GTAO e do SSAO (0 = so o filtro 4x4 de sempre)
  f32 giDenoise = 0.f;                  // 0..20: suavizacao extra da GI por sondas (mais quadros na media)
  f32 ssaoPower = 1.f;                  // contraste: ao = ao^power
  // Iluminacao global por sondas (ddgi_pass.hpp): luz rebatida e ceu tapado por paredes, sem ray tracing de GPU.
  bool probeGi = false;
  f32 probeGiIntensity = 1.f;           // 0..4
  f32 probeGiMinAmbient = 0.2f;         // 0..1: parte da luz ambiente que chega a qualquer lugar; 0 = fisico (sala sem janela fica preta)
  f32 probeGiSpacing = 2.f;             // 1..4 m entre sondas: a grade cobre 16 x 8 x 16 sondas ao redor da camera
  bool probeGiDebug = false;            // debug visual das sondas de GI; nao persistido em cena
  int probeGiPreset = 4;                // 0=Low, 1=Medium, 2=High, 3=Ultra, 4=Custom
  int probeGiGridPreset = 0;            // 0=16x8x16, 1=24x12x24, 2=32x12x32
  u32 probeGiRaysPerProbe = 64;         // 32..256
  u32 probeGiBudget = 32;               // 16..512 sondas por passo
  u32 probeGiFrameRays = 8192;          // 1024..32768: teto de raios por quadro, o limite real do custo
  f32 probeGiHysteresis = 0.90f;        // 0.80..0.98 (mapeado para smoothTau)
  f32 probeGiNormalBiasScale = 1.0f;    // 0.25..2.5
  f32 probeGiViewBiasScale = 0.65f;     // 0.25..2.5
  f32 probeGiVisSharpness = 50.0f;      // 1.0..64.0 (DDGI 2.0 cosine power sharpness)
  f32 probeGiFarSpacing = 4.5f;         // 2.5..24.0 m (Far cascade spacing)
  bool probeGiDualCascade = true;       // Near + Far clipmap cascades (smooth zero-popping range)
  bool probeGiMultiBounce = true;       // GPU multi-bounce irradiance feedback
  f32 probeGiContactGi = 0.0f;          // 0..1 screen-space short-range contact GI boost (Ultra)
  int probeGiDebugMode = 0;             // 0=Off, 1=Irradiance, 2=Probe State; nao persistido em cena
  // SSR = reflexo por tela (ssr.hlsl): so superficies visiveis na tela, com a cor ja desenhada. Liga com o prepasso.
  bool ssr = false;
  f32 ssrStrength = 1.f;                // 0..1: intensidade maxima do reflexo (o Fresnel escala por angulo; 0.6 deixava fraco)
  u32 ssrSteps = 64;                    // passos do raio (1..64): 32 pulava paredes finas em angulos rasos
  f32 ssrMaxDist = 40.f;                // metros: alcance do raio
  f32 ssrThickness = 0.14f;              // metros: espessura aceita para um acerto (evita vazamento em paredes finas)
  f32 ssrRoughCutoff = 0.55f;           // rugosidade maxima onde o SSR aparece (0.15..1.0)
  f32 ssrBlur = 1.f;                    // suavizacao 5-tap do reflexo (0 = nitido/granulado, 1 = suave)
  f32 ssrIgnoreCullDist = 0.f;          // metros: objetos ate esta distancia ignoram frustum culling (reflexos completos perto da camera; 0 = off)
  // Luz volumetrica (volumetric.hlsl): vale para as luzes em VolumetricMode::Global. vol.distance e so do sol.
  bool volumetric = false;
  VolumetricParams vol;
  f32 volViewDist = 80.f;               // metros: a partir daqui o feixe de ponto e spot nao aparece (0 = sem limite)
  f32 volDust = 0.f;                    // 0..1: irregularidade da poeira no ar
  f32 volDustScale = 0.25f;             // 0.05..2 (1/m): maior = graos menores
  f32 volDustSpeed = 1.f;               // 0..10: 1 = velocidade padrao, 0 = parada
  u32 volSteps = 8;                    // 8..32: passos do sol por pixel (ponto, spot e janela usam metade, no minimo 8)
  bool volMotes = false;                // particulas finas flutuando dentro dos feixes de luz
  f32 volMotesDensity = 0.55f;          // 0..2: quantidade de particulas no ar
  f32 volMotesSize = 0.035f;            // 0.005..0.15 m: tamanho medio de cada particula
  f32 volMotesSpeed = 0.35f;            // 0..3: velocidade de flutuacao
  f32 volMotesBrightness = 1.6f;        // 0..5: brilho das particulas iluminadas pelo feixe
  // Ray tracing (CPU): oclusao ambiente por raios reais (BVH da LightPrism) no lugar do SSAO. So o renderizador de software;
  // sombras do sol e objetos de voxel ainda nao sao ray traced.
  bool rayTracing = true;                // mestre global: false desativa a construcao e o uso de efeitos RT
  int rtBackend = 0;                     // 0 = Auto (DXR -> Light Prism GPU), 1 = Light Prism (GPU BVH), 2 = GPU DXR / RayQuery, 3 = Hybrid (DXR + Light Prism)
  int rtScale = 1;                       // 0 = Full (100%), 1 = Half (50% - 4x faster, padrao: junto com rtTemporal), 2 = Quarter (25% - 16x faster)
  bool rtDenoise = true;                 // filtro matematico bilateral (depth + normal edge-aware)
  f32 rtDenoiseStrength = 0.85f;         // 0..20: ate 1 mistura o filtro 9 taps; acima disso abre o raio
  bool rtTemporal = true;                // acumulacao temporal do GI/AO do RT (rt_accum.hlsl); liga a semente por quadro e o passe de velocidade
  bool rtAo = false;
  u32 rtAoRays = 3;                     // raios por pixel (1..kMaxRtAoRays); padrao baixo porque a acumulacao temporal refina ao longo dos quadros
  // Efeitos por raios: sombra do sol, sombras locais, reflexos e iluminacao indireta (GI).
  bool rtShadows = false;               // sombra do sol por raio (no lugar da sombra por cascata)
  bool rtLocalShadows = false;          // sombras locais (Point/Spot) por ray tracing (Light Prism BVH)
  f32 rtShadowDistance = 60.f;          // metros: oclusores alem disso nao projetam sombra
  f32 rtShadowSoftness = 0.02f;         // radianos: cone de penumbra para sombra suave do sol (0 = dura)
  u32 rtShadowSamples = 1;              // amostras por pixel para sombra suave do sol (1..8)
  u64 rtLayerMask = ~0ull;              // mascara de RenderLayers que participam do ray tracing
  bool rtReflections = false;           // reflexo especular por raio (superficies lisas e metalicas)
  f32 rtReflectionDistance = 50.f;      // metros: alcance do raio de reflexo
  bool rtGi = false;                    // luz indireta por raios (rebatimento difuso do sol, emissivos e ceu)
  u32 rtGiRays = 1;                     // raios de GI por pixel (1..16); 1 com acumulacao temporal (o ruido some em ~16 quadros)
  f32 rtGiDistance = 8.f;               // metros: alcance dos raios de GI
  // Bloom (halo): o brilho acima do limiar (objetos emissivos e superficies muito claras) vira um halo ao redor.
  bool bloom = false;
  f32 bloomStrength = 0.8f;             // quanto do halo soma na imagem
  f32 rtAoRadius = 0.6f;                // metros: objetos mais longe que isso nao escurecem o pixel
  // Luz ambiente (irradiancia uniforme em SH9, pela LightPrism)
  f32 ambientIntensity = 1.f;
  f32 preExposure = 1.f;
  int tonemapMode = 0;                  // 0 = ACES Film, 1 = AgX, 2 = Khronos PBR Neutral
};

// Aplica um preset de qualidade de GI por sondas LP-GI 2.0 (0=Low, 1=Medium, 2=High, 3=Ultra, 4=Custom).
inline void applyProbeGiPreset(int preset, LightingSettings& s) {
  const int p = std::clamp(preset, 0, 4);
  s.probeGiPreset = p;
  if (p == 4) return;
  static constexpr int kGrid[4]         = {0, 0, 1, 2};
  static constexpr f32 kSpacing[4]      = {2.0f, 1.5f, 1.5f, 1.25f};
  static constexpr f32 kFarSpacing[4]   = {5.0f, 4.5f, 4.5f, 4.0f};
  static constexpr bool kDualCascade[4] = {false, false, true, true};
  static constexpr u32 kRays[4]         = {64u, 96u, 96u, 128u};
  static constexpr u32 kBudget[4]       = {64u, 96u, 128u, 160u};
  static constexpr u32 kFrameRays[4]    = {4096u, 8192u, 8192u, 8192u};
  static constexpr f32 kHyst[4]         = {0.94f, 0.95f, 0.95f, 0.96f};
  static constexpr f32 kVisSharp[4]     = {40.0f, 50.0f, 50.0f, 55.0f};
  static constexpr bool kMultiBounce[4] = {true, true, true, true};
  static constexpr f32 kContactGi[4]    = {0.0f, 0.0f, 0.0f, 0.5f};
  s.probeGiGridPreset = kGrid[p];
  s.probeGiSpacing = kSpacing[p];
  s.probeGiFarSpacing = kFarSpacing[p];
  s.probeGiDualCascade = kDualCascade[p];
  s.probeGiRaysPerProbe = kRays[p];
  s.probeGiBudget = kBudget[p];
  s.probeGiFrameRays = kFrameRays[p];
  s.probeGiHysteresis = kHyst[p];
  s.probeGiNormalBiasScale = 1.0f;
  s.probeGiViewBiasScale = 0.65f;
  s.probeGiVisSharpness = kVisSharp[p];
  s.probeGiMultiBounce = kMultiBounce[p];
  s.probeGiContactGi = kContactGi[p];
}

// Converte as configuracoes da engine nas da LightPrism.
inline LightPrism::QualitySettings makeQuality(const LightingSettings& s) {
  const auto tier = static_cast<LightPrism::QualityTier>(s.tier < 0 ? 0 : (s.tier > 3 ? 3 : s.tier));
  LightPrism::QualitySettings q = LightPrism::MakeQualitySettings(tier);
  if (s.custom) {
    q.csmCascades = std::clamp<u32>(s.csmCascades, 1u, LightPrism::kMaxCsmCascades);
    q.shadowMapResolution = s.shadowMapResolution;
    q.pcfTaps = s.pcfTaps;
    q.maxLightsPerCluster = s.maxLightsPerCluster;
    q.indicesPerCluster = s.indicesPerCluster;
    q.autoRadiusCutoff = s.autoRadiusCutoff;
  }
  return q;
}

// Monta a configuracao do LightingSystem: orcamento de luzes e qualidade.
inline LightPrism::LightingConfig makeLightingConfig(const LightingSettings& s) {
  LightPrism::LightingConfig c;
  c.maxPointLights = s.maxPointLights;
  c.maxSpotLights = s.maxSpotLights;
  c.quality = makeQuality(s);
  c.autoRadiusCutoff = c.quality.autoRadiusCutoff;
  return c;
}

// Configuracao do SSAO com os valores limitados (kernel, raio, bias e potencia minimos).
inline LightPrism::Ssao::SsaoConfig makeSsaoConfig(const LightingSettings& s) {
  LightPrism::Ssao::SsaoConfig c;
  c.kernelSize = std::clamp<u32>(s.ssaoKernel, 1u, LightPrism::Ssao::kMaxKernel);
  c.radius = std::max(0.01f, s.ssaoRadius);
  c.bias = std::max(0.f, s.ssaoBias);
  c.power = std::max(0.1f, s.ssaoPower);
  c.denoise = std::clamp(s.aoDenoise, 0.f, 20.f);
  return c;
}

// GTAO com os mesmos controles do SSAO. A folga contra autossombra da Light Prism e bem menor: 0,2 do valor do projeto.
inline LightPrism::Gtao::GtaoConfig makeGtaoConfig(const LightingSettings& s) {
  LightPrism::Gtao::GtaoConfig c;
  LightPrism::Gtao::SetSamples(c, s.ssaoKernel);
  c.radius = std::max(0.01f, s.ssaoRadius);
  c.bias = std::max(0.f, s.ssaoBias) * 0.2f;
  c.power = std::max(0.1f, s.ssaoPower);
  c.denoise = std::clamp(s.aoDenoise, 0.f, 20.f);
  return c;
}

// Histerese da GI com a suavizacao extra: denoise d junta (1 + d) vezes mais quadros na media.
inline f32 giHysteresisWith(f32 hysteresis, f32 denoise) {
  return 1.f - (1.f - std::clamp(hysteresis, 0.f, 0.999f)) / (1.f + std::clamp(denoise, 0.f, 20.f));
}

// Configuracao das cascatas: base da qualidade mais os parametros de LightingSettings.
inline LightPrism::CsmConfig makeCsmConfig(const LightingSettings& s) {
  const LightPrism::QualitySettings q = makeQuality(s);
  LightPrism::CsmConfig c = LightPrism::MakeCsmConfig(q);
  c.splitLambda = s.splitLambda;
  c.shadowDistance = s.shadowDistance;
  c.blendFraction = s.blendFraction;
  c.casterExtension = s.casterExtension;
  c.depthBias = s.depthBias;
  c.normalBias = s.normalBias;
  c.snapToTexels = s.snapToTexels;
  return c;
}

// Quantidade maxima de luzes pontuais/spot com sombra por quadro.
constexpr u32 kMaxPointShadowLights = 4;
// Faces por luz com sombra (cubo = 6; spot usa 1).
constexpr u32 kMaxPointShadowFaces = 6;

// Luz pontual ou spot com sombra neste quadro. vp[f] = projecao * view da face f (cubo: 6 faces, eixos +X,-X,+Y,-Y,+Z,-Z;
// spot: so a face 0). Convencao de profundidade: perspectiva de Mat4::perspective, z/w em 0..1.
struct ShadowLight {
  LightType type = LightType::Point;
  Vec3 position{};
  f32 range = 1.f;
  f32 nearZ = 0.05f;
  u32 faces = 6;
  Mat4 vp[kMaxPointShadowFaces];
  u32 source = 0;                       // indice da luz na lista entregue a LightRig::build
};

// Feixe de ponto ou spot neste quadro.
constexpr u32 kMaxVolumetricLocals = 4;
constexpr u32 kMaxLightWindows = 4;
struct VolumetricLocal {
  bool spot = false;
  Vec3 position{}, direction{0, -1, 0}, color{};   // color = cor * intensidade da luz * tom * intensidade do feixe
  f32 range = 1.f, cosOuter = 0.f, coneScale = 1.f, coneOffset = 0.f;
  VolumetricParams params;
  int shadowSlot = -1;                  // indice em shadowLights; -1 = atravessa paredes
  f32 score = 0.f;
};

// Quadro pronto para os renderizadores: copias dos dados da LightPrism (independentes do LightRig).
struct LightFrame {
  std::vector<LightPrism::PointLightGPU> points;
  std::vector<LightPrism::SpotLightGPU> spots;
  LightPrism::DirectionalLightGPU sun{};
  bool hasSun = false;
  LightPrism::GlobalLightingGPU globals{};
  LightPrism::CsmResult csm{};          // csm.gpu.cascadeCount == 0: sem sombras neste quadro
  LightPrism::Ibl::Sh9 ambient{};       // irradiancia da luz ambiente (E/pi, convoluida): multiplicar por albedo
  u32 droppedLights = 0;                // luzes descartadas pelo orcamento
  std::vector<ShadowLight> shadowLights; // luzes pontuais/spot com sombra (engine, fora da LightPrism)
  // Ligacao por indice (falha 18 do doc 01): pointShadowOf[i] e o indice em shadowLights da luz points[i] (-1 = sem
  // sombra). Feita uma vez no build, com cada ShadowLight usada no maximo uma vez, para luzes na mesma posicao.
  std::vector<int> pointShadowOf;
  std::vector<int> spotShadowOf;
  bool ssaoOn = false;                   // SSAO ligado neste quadro (LightingSettings::ssao)
  int aoMethod = 0;                      // 0 = GTAO, 1 = SSAO
  LightPrism::Ssao::SsaoConfig ssao{};
  LightPrism::Gtao::GtaoConfig gtao{};
  bool ssrOn = false;                    // SSR ligado neste quadro (LightingSettings::ssr)
  bool rtShadows = false;                // sombra do sol por raio na GPU neste quadro (LightingSettings::rtShadows)
  bool rtLocalShadows = false;
  bool rtLocalShadowsGpu = false;        // sombras locais (Point/Spot) por raio na GPU
  bool rtReflections = false;            // reflexos por raio na GPU (D3D12 DXR / Vulkan RayQuery)
  f32 rtReflectionDistance = 50.f;       // metros: alcance do raio de reflexo na GPU
  bool rtAo = false;                     // oclusao ambiente por raio na GPU
  u32 rtAoRays = 3;
  f32 rtAoRadius = 0.6f;
  bool rtGi = false;                     // iluminacao global por raio na GPU
  u32 rtGiRays = 1;
  f32 rtGiDistance = 8.f;
  f32 rtShadowSoftness = 0.02f;          // radianos: penumbra suave do sol na GPU
  u32 rtShadowSamples = 1;               // amostras por pixel para sombra suave do sol (1..8)
  int rtBackend = 0;                     // 0 = Auto, 1 = Light Prism GPU BVH, 2 = GPU DXR, 3 = Hybrid (DXR + Light Prism)
  int rtScale = 1;                       // 0 = Full, 1 = Half (4x), 2 = Quarter (16x)
  bool rtDenoise = true;
  f32 rtDenoiseStrength = 0.85f;
  bool rtTemporal = false;
  u64 rtLayerMask = ~0ull;
  f32 rtShadowDistance = 60.f;           // metros: oclusores alem disso nao projetam sombra (raio da GPU)
  Vec3 sunToward{0.f, 1.f, 0.f};         // direcao unitaria da superficie ate o sol (oposta a direcao da luz); so vale com hasSun
  bool volSunOn = false;                 // feixe do sol neste quadro
  VolumetricParams volSun;
  Vec3 volSunColor{};                    // cor * intensidade * tom * intensidade do feixe
  std::vector<VolumetricLocal> volLocals;   // ate kMaxVolumetricLocals
  std::vector<LightWindow> volWindows;      // ate kMaxLightWindows; so com sol
  f32 volDust = 0.f, volDustScale = 0.25f, volDustSpeed = 1.f;
  u32 volSteps = 8;
  bool volMotes = false;
  f32 volMotesDensity = 0.55f, volMotesSize = 0.035f, volMotesSpeed = 0.35f, volMotesBrightness = 1.6f;
  RenderPath renderPath = RenderPath::ForwardPlus;
  f32 ssrStrength = 1.f, ssrMaxDist = 40.f, ssrThickness = 0.14f;
  f32 ssrRoughCutoff = 0.55f, ssrBlur = 1.f;
  u32 ssrSteps = 64;
  u32 pointShadowResolution = 512;
  int tonemapMode = 0;                  // 0 = ACES Film, 1 = AgX, 2 = Khronos PBR Neutral
  bool shadows() const { return csm.gpu.cascadeCount > 0; }
};

// Ponte entre a cena da engine e a LightPrism. Guarda o LightingSystem (orcamento, clusters, handles) entre quadros.
class LightRig {
public:
  // Cria o sistema com a configuracao padrao.
  LightRig() { rebuild(LightingSettings{}); }

  // Aplica as configuracoes. Recria o LightingSystem so quando o orcamento muda (ele fixa o tamanho na criacao).
  void configure(const LightingSettings& s) {
    const bool budgetChanged = !built_ || s.maxPointLights != cfg_.maxPointLights || s.maxSpotLights != cfg_.maxSpotLights;
    cfg_ = s;
    if (budgetChanged) rebuild(s);
    else sys_->SetQuality(makeQuality(s));
  }
  // Janelas de luz da cena (LightWindowComp), lidas no proximo build().
  void setLightWindows(std::vector<LightWindow> w) { windows_ = std::move(w); }
  // Configuracao atualmente aplicada.
  const LightingSettings& settings() const { return cfg_; }

  // Monta o quadro: luzes da cena + sol + cascatas + ambiente. Chamar uma vez por quadro.
  // `ambient` = cor da luz ambiente (cor * intensidade). `view` = mundo -> camera; `p00`/`p11` = P[0][0], P[1][1] da camera.
  const LightFrame& build(const std::vector<Light>& lights, const Vec3& ambient, const Vec3& cameraPos, const tool::Mat4& view,
                          f32 p00, f32 p11, f32 zNear, f32 zFar) {
    // Luzes pontuais/spot sao atualizadas nos handles existentes quando o tipo nao muda. Slots mudados ou removidos
    // sao os unicos que precisam de insercao/remocao, evitando recriar a lista inteira a cada alteracao pequena.
    const u64 lsig = lightsSignature(lights);
    const bool relist = !lightsValid_ || lsig != lightsSig_;
    std::vector<LightPrism::LightHandle> nextHandles;
    std::vector<LightType> nextTypes;
    if (relist) nextHandles.reserve(handles_.size());
    sys_->ClearDirectionalLight();
    bool haveSun = false; Vec3 sunDir{0, -1, 0};
    for (const Light& l : lights) {
      switch (l.type) {
      case LightType::Point: {
        LightPrism::PointLightDesc d;
        d.position = lp(l.position); d.radius = l.range; d.color = lp(l.color); d.intensity = l.intensity;
        d.flags = l.castShadow ? LightPrism::LightFlag_CastShadows : LightPrism::LightFlag_None;
        if (relist) {
          const size_t slot = nextHandles.size();
          if (slot < handles_.size() && handleTypes_[slot] == LightType::Point) {
            (void)sys_->UpdatePointLight(handles_[slot], d);
            nextHandles.push_back(handles_[slot]);
          } else {
            if (slot < handles_.size()) (void)sys_->RemoveLight(handles_[slot]);
            nextHandles.push_back(sys_->AddPointLight(d));
          }
          nextTypes.push_back(LightType::Point);
        }
        break;
      }
      case LightType::Spot: {
        LightPrism::SpotLightDesc d;
        d.position = lp(l.position); d.radius = l.range; d.direction = lp(normalize(l.direction));
        d.innerAngleRad = l.innerAngle; d.outerAngleRad = l.outerAngle; d.color = lp(l.color); d.intensity = l.intensity;
        d.flags = l.castShadow ? LightPrism::LightFlag_CastShadows : LightPrism::LightFlag_None;
        if (relist) {
          const size_t slot = nextHandles.size();
          if (slot < handles_.size() && handleTypes_[slot] == LightType::Spot) {
            (void)sys_->UpdateSpotLight(handles_[slot], d);
            nextHandles.push_back(handles_[slot]);
          } else {
            if (slot < handles_.size()) (void)sys_->RemoveLight(handles_[slot]);
            nextHandles.push_back(sys_->AddSpotLight(d));
          }
          nextTypes.push_back(LightType::Spot);
        }
        break;
      }
      case LightType::Directional:
        if (!haveSun) { // so o primeiro sol vale (a cena tem uma Global Light)
          haveSun = true; sunDir = normalize(l.direction);
          LightPrism::DirectionalLightDesc d;
          d.direction = lp(sunDir); d.color = lp(l.color); d.intensity = l.intensity;
          d.flags = l.castShadow ? LightPrism::LightFlag_CastShadows : LightPrism::LightFlag_None;
          sys_->SetDirectionalLight(d);
        }
        break;
      }
    }
    if (relist) {
      for (size_t i = nextHandles.size(); i < handles_.size(); ++i) (void)sys_->RemoveLight(handles_[i]);
      handles_.swap(nextHandles);
      handleTypes_.swap(nextTypes);
    }
    lightsSig_ = lsig; lightsValid_ = true;
    LightPrism::FrameParams fp;
    fp.cameraPosition = lp(cameraPos);
    fp.preExposure = cfg_.preExposure;
    const LightPrism::FrameLightView& v = sys_->BuildFrame(fp);

    out_.points.assign(v.points, v.points + v.pointCount);
    out_.spots.assign(v.spots, v.spots + v.spotCount);
    out_.sun = v.sun; out_.hasSun = haveSun && v.sun.intensity > 0.f;
    if (haveSun) out_.sunToward = Vec3{-sunDir.x, -sunDir.y, -sunDir.z};
    const u32 tonemap = static_cast<u32>(std::clamp(cfg_.tonemapMode, 0, 2));
    out_.tonemapMode = static_cast<int>(tonemap);
    out_.globals = v.globals;
    out_.globals.qualityFlags = (v.globals.qualityFlags & 0xFFu) | (tonemap << 8);
    out_.droppedLights = v.droppedLights;
    out_.renderPath = static_cast<RenderPath>(std::clamp(static_cast<int>(cfg_.renderPath), 0, 3));
    out_.ssaoOn = cfg_.ssao; out_.aoMethod = std::clamp(cfg_.aoMethod, 0, 1); out_.ssao = makeSsaoConfig(cfg_); out_.gtao = makeGtaoConfig(cfg_);
    const bool rtOn = cfg_.rayTracing;
    out_.rtBackend = std::clamp(cfg_.rtBackend, 0, 3);
    out_.rtScale = std::clamp(cfg_.rtScale, 0, 2);
    out_.rtDenoise = cfg_.rtDenoise;
    out_.rtDenoiseStrength = std::clamp(cfg_.rtDenoiseStrength, 0.f, 20.f);
    out_.rtTemporal = rtOn && cfg_.rtTemporal;
    out_.rtShadows = rtOn && cfg_.rtShadows; out_.rtLocalShadows = rtOn && cfg_.rtLocalShadows;
    out_.rtLocalShadowsGpu = rtOn && cfg_.rtLocalShadows;
    out_.rtReflections = rtOn && cfg_.rtReflections; out_.rtReflectionDistance = cfg_.rtReflectionDistance;
    out_.rtAo = rtOn && cfg_.rtAo; out_.rtAoRays = cfg_.rtAoRays; out_.rtAoRadius = cfg_.rtAoRadius;
    out_.rtGi = rtOn && cfg_.rtGi; out_.rtGiRays = cfg_.rtGiRays; out_.rtGiDistance = cfg_.rtGiDistance;
    out_.rtShadowSoftness = cfg_.rtShadowSoftness; out_.rtShadowSamples = cfg_.rtShadowSamples;
    out_.rtLayerMask = cfg_.rtLayerMask;
    out_.rtShadowDistance = cfg_.rtShadowDistance; out_.ssrOn = cfg_.ssr; out_.ssrStrength = cfg_.ssrStrength; out_.ssrMaxDist = cfg_.ssrMaxDist;
    out_.ssrThickness = cfg_.ssrThickness; out_.ssrSteps = cfg_.ssrSteps;
    out_.ssrRoughCutoff = cfg_.ssrRoughCutoff; out_.ssrBlur = cfg_.ssrBlur;
    lastView_ = v;
    lastView_.globals = out_.globals;

    // Sombras: so o sol que projeta, com a camera vinda da view e da projecao (a LightPrism so precisa de P00/P11).
    out_.csm = LightPrism::CsmResult{};
    if (cfg_.shadows && out_.hasSun && (v.sun.flags & LightPrism::LightFlag_CastShadows)) {
      LightPrism::CsmCameraInput ci;
      ci.view = toLp(view); ci.proj00 = p00; ci.proj11 = p11; ci.zNear = zNear; ci.zFar = zFar;
      out_.csm = LightPrism::ComputeCsm(makeCsmConfig(cfg_), ci, lp(sunDir));
    }

    // Sombras de luzes pontuais e spot (fora da LightPrism): as N luzes com castShadow mais proximas da camera.
    out_.shadowLights.clear();
    out_.pointShadowResolution = cfg_.pointShadowResolution;
    if (cfg_.pointShadowLights > 0) buildPointShadows(lights, cameraPos);
    mapShadowLights(out_.points, LightType::Point, out_.pointShadowOf);
    mapShadowLights(out_.spots, LightType::Spot, out_.spotShadowOf);
    // Aponta lastView_ para out_.points/out_.spots (que ja contem shadowIndex) para evitar segundo UploadToGPU por quadro.
    lastView_.points = out_.points.empty() ? nullptr : out_.points.data();
    lastView_.spots = out_.spots.empty() ? nullptr : out_.spots.data();

    buildVolumetric(lights, cameraPos, view);

    // Ambiente: luz uniforme de cor `ambient` vira SH9 de irradiancia (E/pi) pela propria LightPrism. Recalcula so
    // quando a cor muda (ProjectToSh integra o ceu inteiro).
    if (!ambValid_ || ambient.x != ambCache_.x || ambient.y != ambCache_.y || ambient.z != ambCache_.z || cfg_.ambientIntensity != ambIntensityCache_) {
      const LightPrism::Vec3 c = lp(ambient) * cfg_.ambientIntensity;
      out_.ambient = LightPrism::Ibl::ConvolveCosine(LightPrism::Ibl::ProjectToSh([c](const LightPrism::Vec3&) { return c; }, 16));
      ambCache_ = ambient; ambIntensityCache_ = cfg_.ambientIntensity; ambValid_ = true;
    }
    return out_;
  }

  // Ultimo quadro montado por build().
  const LightFrame& frame() const { return out_; }
  // Libera os buffers de GPU mantidos dentro do LightingSystem (necessario antes de destruir ou trocar o IDevice).
  void releaseGpu() { if (built_) rebuild(cfg_); }
  // Acesso ao LightingSystem da Light Prism (usado pelo renderizador para subir os buffers).
  LightPrism::LightingSystem& system() { return *sys_; }
  // FrameLightView do ultimo build(): ponteiros validos ate o proximo build (usado pelos clusters na GPU).
  const LightPrism::FrameLightView& lastView() const { return lastView_; }

  // Conversoes (tool <-> LightPrism). A engine guarda Mat4 por COLUNA (m[coluna][linha], translacao em m[3][0]);
  // a Light Prism guarda por LINHA (m[linha][coluna], translacao em m[0][3]). Por isso a conversao transpoe.
  static LightPrism::Vec3 lp(const Vec3& v) { return {v.x, v.y, v.z}; }
  static LightPrism::Mat4 toLp(const tool::Mat4& m) {
    LightPrism::Mat4 r;
    for (int c = 0; c < 4; ++c) for (int k = 0; k < 4; ++k) r.m[k][c] = m.m[c][k];
    return r;
  }

private:
  // Liga cada luz da LightPrism (points/spots, na ordem dela) a sua ShadowLight e grava o resultado na propria luz (indice +
  // LightFlag_HasShadowMap). Casa pela posicao e pelo tipo, so entre luzes que projetam sombra, e cada ShadowLight so e usada
  // uma vez: duas luzes na mesma posicao pegam cada uma o seu mapa de sombra.
  template <class GpuLight>
  void mapShadowLights(std::vector<GpuLight>& ls, LightType type, std::vector<int>& out) {
    out.assign(ls.size(), -1);
    std::vector<bool> used(out_.shadowLights.size(), false);
    for (size_t i = 0; i < ls.size(); ++i) {
      if (!(ls[i].flags & LightPrism::LightFlag_CastShadows)) continue;
      for (size_t j = 0; j < out_.shadowLights.size(); ++j) {
        const ShadowLight& sl = out_.shadowLights[j];
        if (used[j] || sl.type != type) continue;
        const f32 dx = sl.position.x - ls[i].position.x, dy = sl.position.y - ls[i].position.y, dz = sl.position.z - ls[i].position.z;
        if (dx * dx + dy * dy + dz * dz > 1e-8f) continue;
        out[i] = static_cast<int>(j); used[j] = true;
        ls[i].shadowIndex = static_cast<u32>(j);
        ls[i].flags |= LightPrism::LightFlag_HasShadowMap;
        break;
      }
    }
  }

  // Monta as faces de cada luz com sombra. Ordem das faces = a de SoftRenderer::shade() (eixo dominante).
  void buildPointShadows(const std::vector<Light>& lights, const Vec3& cameraPos) {
    std::vector<const Light*> cand;
    for (const Light& l : lights)
      if (l.castShadow && l.type != LightType::Directional) cand.push_back(&l);
    // Luz com feixe vem primeiro: sem sombra o feixe atravessaria paredes, o que aparece mais que a falta de sombra no chao.
    VolumetricParams vp;
    auto beam = [&](const Light* l) { return resolveVolumetric(l->volMode, l->vol, cfg_.volumetric, cfg_.vol, vp); };
    std::sort(cand.begin(), cand.end(), [&](const Light* a, const Light* b) {
      const bool ba = beam(a), bb = beam(b);
      if (ba != bb) return ba;
      const Vec3 da = a->position - cameraPos, db = b->position - cameraPos;
      return dot(da, da) < dot(db, db);
    });
    const u32 limit = std::min<u32>(std::min<u32>(cfg_.pointShadowLights, kMaxPointShadowLights), static_cast<u32>(cand.size()));
    static const Vec3 kDir[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    static const Vec3 kUp[6] = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}};
    const f32 fovCube = 1.5707964f; // 90 graus: cada face cobre um eixo
    for (u32 i = 0; i < limit; ++i) {
      const Light& l = *cand[i];
      ShadowLight sl;
      sl.source = static_cast<u32>(&l - lights.data());
      sl.type = l.type; sl.position = l.position; sl.range = std::max(0.05f, l.range);
      // BUG-067: nearZ proporcional ao alcance para nao recortar geometria proxima em luzes curtas.
      sl.nearZ = std::clamp(sl.range * 0.005f, 0.01f, 0.05f);
      if (l.type == LightType::Point) {
        sl.faces = 6;
        for (u32 f = 0; f < 6; ++f)
          sl.vp[f] = Mat4::perspective(fovCube, 1.f, sl.nearZ, sl.range) * Mat4::lookAt(l.position, l.position + kDir[f], kUp[f]);
      } else { // spot: uma face com o cone do spot (um pouco mais larga para a borda ficar dentro)
        sl.faces = 1;
        const Vec3 d = normalize(l.direction);
        const Vec3 up = std::abs(d.y) > 0.99f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
        const f32 fov = std::clamp(2.f * l.outerAngle * 1.05f, 0.1f, 2.9f);
        sl.vp[0] = Mat4::perspective(fov, 1.f, sl.nearZ, sl.range) * Mat4::lookAt(l.position, l.position + d, up);
      }
      out_.shadowLights.push_back(sl);
    }
  }

  // Feixes deste quadro: sol, janelas e as luzes locais mais fortes que nao estao inteiras atras da camera.
  void buildVolumetric(const std::vector<Light>& lights, const Vec3& cameraPos, const Mat4& view) {
    out_.volSunOn = false; out_.volLocals.clear(); out_.volWindows.clear();
    out_.volDust = std::clamp(cfg_.volDust, 0.f, 1.f);
    out_.volDustScale = std::clamp(cfg_.volDustScale, 0.05f, 2.f);
    out_.volDustSpeed = std::clamp(cfg_.volDustSpeed, 0.f, 10.f);
    out_.volSteps = std::clamp<u32>(cfg_.volSteps, 8u, 32u);
    out_.volMotes = cfg_.volMotes;
    out_.volMotesDensity = std::clamp(cfg_.volMotesDensity, 0.f, 2.f);
    out_.volMotesSize = std::clamp(cfg_.volMotesSize, 0.005f, 0.15f);
    out_.volMotesSpeed = std::clamp(cfg_.volMotesSpeed, 0.f, 3.f);
    out_.volMotesBrightness = std::clamp(cfg_.volMotesBrightness, 0.f, 5.f);
    auto mul = [](const Vec3& a, const Vec3& b) { return Vec3{a.x * b.x, a.y * b.y, a.z * b.z}; };
    const Vec3 fwd{-view.m[0][2], -view.m[1][2], -view.m[2][2]};
    bool sunSeen = false;
    for (size_t i = 0; i < lights.size(); ++i) {
      const Light& l = lights[i];
      VolumetricParams p;
      const bool on = resolveVolumetric(l.volMode, l.vol, cfg_.volumetric, cfg_.vol, p);
      if (l.type == LightType::Directional) {
        if (sunSeen || !out_.hasSun) continue;
        sunSeen = true;
        out_.volSunOn = on && p.distance > 0.f;
        out_.volSun = p;
        out_.volSunColor = mul(l.color, l.volTint) * (l.intensity * p.intensity);
        for (LightWindow w : windows_) {   // a janela vale mesmo com o feixe do sol desligado
          if (out_.volWindows.size() >= kMaxLightWindows) break;
          w.params = clampVolumetric(w.params);
          if (w.params.intensity <= 0.f) continue;
          w.tint = mul(l.color, w.tint) * (l.intensity * w.params.intensity);
          out_.volWindows.push_back(w);
        }
        continue;
      }
      if (!on || l.intensity <= 0.f || l.range <= 0.f) continue;
      VolumetricLocal v;
      v.range = localBeamRange(l.volMode, p.distance, l.range);
      const Vec3 toLight = l.position - cameraPos;
      if (dot(toLight, fwd) < -v.range) continue;
      const f32 seen = beamViewFade(std::sqrt(dot(toLight, toLight)), cfg_.volViewDist);
      if (seen <= 0.f) continue;
      v.spot = l.type == LightType::Spot;
      v.position = l.position; v.direction = normalize(l.direction);
      v.color = mul(l.color, l.volTint) * (l.intensity * p.intensity * seen);
      v.params = p;
      const f32 outer = std::clamp(l.outerAngle, 0.01f, 1.55f), inner = std::clamp(l.innerAngle, 0.f, outer - 0.005f);
      v.cosOuter = std::cos(outer);
      v.coneScale = 1.f / std::max(1e-4f, std::cos(inner) - v.cosOuter);
      v.coneOffset = -v.cosOuter * v.coneScale;
      for (size_t s = 0; s < out_.shadowLights.size(); ++s) if (out_.shadowLights[s].source == i) v.shadowSlot = static_cast<int>(s);
      v.score = l.intensity * p.intensity * p.density * seen / std::max(1.f, dot(toLight, toLight));
      out_.volLocals.push_back(v);
    }
    keepStrongestBeams(out_.volLocals);
  }

  // Fica com os feixes mais fortes; o que esta quase saindo da lista ja vai apagando.
  static void keepStrongestBeams(std::vector<VolumetricLocal>& beams) {
    std::stable_sort(beams.begin(), beams.end(), [](const VolumetricLocal& a, const VolumetricLocal& b) { return a.score > b.score; });
    if (beams.size() <= kMaxVolumetricLocals) return;
    const f32 firstOut = beams[kMaxVolumetricLocals].score;
    beams.resize(kMaxVolumetricLocals);
    for (VolumetricLocal& v : beams) v.color = v.color * beamBudgetFade(v.score, firstOut);
  }

  // Recria o LightingSystem com a nova configuracao e zera handles e caches.
  void rebuild(const LightingSettings& s) {
    cfg_ = s;
    sys_ = std::make_unique<LightPrism::LightingSystem>(makeLightingConfig(s));
    handles_.clear(); handleTypes_.clear(); built_ = true; ambValid_ = false; lightsValid_ = false;
  }

  // Assinatura da lista de luzes (tudo que entra na LightPrism por luz pontual/spot).
  static u64 lightsSignature(const std::vector<Light>& lights) {
    u64 h = 1469598103934665603ull;
    auto mixu = [&](u64 v) { h ^= v; h *= 1099511628211ull; };
    auto mixf = [&](f32 f) { u32 b; std::memcpy(&b, &f, 4); mixu(b); };
    for (const Light& l : lights) {
      if (l.type == LightType::Directional) continue;   // o sol nao entra na lista de handles
      mixu(static_cast<u64>(l.type) | (l.castShadow ? 256u : 0u));
      mixf(l.position.x); mixf(l.position.y); mixf(l.position.z);
      mixf(l.direction.x); mixf(l.direction.y); mixf(l.direction.z);
      mixf(l.color.x); mixf(l.color.y); mixf(l.color.z);
      mixf(l.intensity); mixf(l.range); mixf(l.innerAngle); mixf(l.outerAngle);
    }
    mixu(lights.size());
    return h;
  }

  // Configuracao aplicada na ultima chamada de configure() ou rebuild().
  LightingSettings cfg_;
  // LightingSystem da Light Prism: orcamento, luzes e clusters entre quadros.
  std::unique_ptr<LightPrism::LightingSystem> sys_;
  // Handles das luzes pontuais e spot registradas, na ordem da lista da cena.
  std::vector<LightPrism::LightHandle> handles_;
  // Tipo de cada handle, para saber se da para atualizar a luz no lugar.
  std::vector<LightType> handleTypes_;
  // Quadro montado por build(); os renderizadores leem esta copia.
  std::vector<LightWindow> windows_;
  LightFrame out_;
  // View da Light Prism do ultimo build(), usada pelos clusters na GPU.
  LightPrism::FrameLightView lastView_{};
  u64 lightsSig_ = 0; bool lightsValid_ = false;   // lista de luzes registrada na LightPrism (ver build)
  // Cor ambiente usada no ultimo SH9 calculado; so recalcula quando muda.
  Vec3 ambCache_{};
  f32 ambIntensityCache_ = 0.f;
  // ambValid_: o cache de ambiente vale. built_: o LightingSystem ja foi criado.
  bool ambValid_ = false, built_ = false;
};

} // namespace tool
