// ToolEngine - Material e perfil SSS (CPU/GPU): compartilhado entre SoftRenderer e GpuRenderer.
#pragma once
#include "tool/render/texture.hpp"

#include <algorithm>

namespace tool {

struct SssProfileGPU {
  f32 p0[4] = {0.f, 0.012f, 0.35f, 0.5f};       // x=mode (0=Off,1=Physical Burley,2=Stylized SSP), y=radius(m), z=transmission(0..2), w=thickness(0.01..5)
  f32 p1[4] = {1.f, 0.35f, 0.20f, 0.25f};       // rgb=scatterColor (linear MFP tint), w=distortion(0..1)
  f32 p2[4] = {0.25f, 0.18f, 0.35f, 4.0f};      // rgb=sssShadow (linear, mode 2), w=power(1..16) for mode 1 OR wrap(0..1) for mode 2
  f32 p3[4] = {0.7f, 0.6f, 0.55f, 1.0f};        // rgb=sssNeutral (linear, mode 2), w=strength(0..1)
  f32 p4[4] = {1.f, 0.95f, 0.8f, 0.0f};         // rgb=sssHighlight (linear, mode 2), w=pad
};
static_assert(sizeof(SssProfileGPU) == 80, "SssProfileGPU deve ter 80 bytes (5xfloat4)");

// castShadow / receiveShadow: por objeto, independentes (ver lighting.hpp).
// emissive: radiancia linear emitida pelo objeto (cor x intensidade); nao e iluminada, so soma na cor (e o bloom usa o brilho).
struct Material { Vec3 albedo{0.8f, 0.8f, 0.8f}; f32 roughness = 0.5f; f32 metallic = 0.f; bool castShadow = true, receiveShadow = true;
  const Texture* albedoMap = nullptr; Vec3 emissive{0.f, 0.f, 0.f}; f32 opacity = 1.f; /* <1: passe transparente (mistura) */
  bool skipDepthPrepass = false;   // true: o objeto nao entra no prepasso de profundidade/normal (SSAO e soft); so o desenho opaco (usado por particulas em malha)
  Vec3 fogColor{0.6f, 0.65f, 0.7f}; f32 fogStart = 5.f, fogEnd = 50.f, fogAmount = 0.f; /* neblina por distancia; 0 = sem */
  // Campos de material avancado (so o GpuRenderer usa; o renderer por software ignora). Padroes = comportamento antigo.
  const Texture* normalMap = nullptr;      // mapa de normais em espaco tangente; nullptr = sem
  f32 normalStrength = 1.f;                // 0..2; lerp entre a normal da malha (0) e a do mapa (1)
  f32 uvTiling[2] = {1.f, 1.f};            // repeticoes da UV (> 0)
  f32 uvOffset[2] = {0.f, 0.f};            // deslocamento da UV
  f32 alphaCutoff = 0.f;                   // 0..1; > 0 descarta pixels com alfa menor (so passe Alpha)
  bool doubleSided = false;                // true: pipeline sem cull de faces
  bool textureNearest = false, clampToRect = false;   // Nearest forcado (pixel art); clampToRect: a leitura nao sai do recorte (sprites)
  u8 shaderMode = 0;                       // 0=pbr, 1=unlit, 2=glossy, 3=reflective, 4=hologram, 5=toon, 6=emissive
  f32 clearcoat = 0.f;                     // 0..1: verniz especular dieletrico estilo Blender Principled BSDF
  f32 transmission = 0.f;                  // 0..1: transmissao/vidro com reflexo Fresnel estilo Blender Principled BSDF
  bool sspEnabled = false;                 // true: aplica Subsurface Prismatic (curva de 3 tons) neste objeto
  struct LocalSss {
    bool enabled = false;
    int mode = 0;       // 0 = Off, 1 = Physical Burley SSS, 2 = Stylized SSP
    int preset = 0;     // 0 = Skin, 1 = Wax, 2 = Marble, 3 = Foliage, 4 = Custom
    u8 profileIdx = 0;  // 0 = none/world, 1..63 = slot in GpuRenderer SssProfiles GPU table
    Vec3 scatterColor{1.0f, 0.35f, 0.20f};
    f32 radius = 0.012f;
    f32 transmission = 0.35f;
    f32 thickness = 0.5f;
    f32 distortion = 0.25f;
    f32 power = 4.0f;
    Vec3 shadow{0.25f, 0.18f, 0.35f};
    Vec3 neutral{0.7f, 0.6f, 0.55f};
    Vec3 highlight{1.f, 0.95f, 0.8f};
    f32 wrap = 0.3f, strength = 1.f;
    static void applyPreset(LocalSss& s, int preset) {
      s.preset = std::clamp(preset, 0, 4);
      switch (s.preset) {
        case 0: // Skin
          s.scatterColor = {1.0f, 0.35f, 0.20f};
          s.radius = 0.012f; s.transmission = 0.35f; s.thickness = 0.5f; s.distortion = 0.25f; s.power = 4.0f;
          break;
        case 1: // Wax
          s.scatterColor = {1.0f, 0.82f, 0.45f};
          s.radius = 0.035f; s.transmission = 0.65f; s.thickness = 0.35f; s.distortion = 0.35f; s.power = 3.0f;
          break;
        case 2: // Marble
          s.scatterColor = {0.85f, 0.90f, 0.95f};
          s.radius = 0.025f; s.transmission = 0.25f; s.thickness = 0.8f; s.distortion = 0.20f; s.power = 5.0f;
          break;
        case 3: // Foliage
          s.scatterColor = {0.45f, 0.95f, 0.20f};
          s.radius = 0.018f; s.transmission = 1.10f; s.thickness = 0.15f; s.distortion = 0.50f; s.power = 2.5f;
          break;
        default:
          break;
      }
    }
    SssProfileGPU toGpu() const {
      const int effMode = (mode != 0) ? std::clamp(mode, 0, 2) : (enabled ? 2 : 0);
      SssProfileGPU g;
      g.p0[0] = static_cast<f32>(effMode);
      g.p0[1] = std::clamp(radius, 0.f, 2.f);
      g.p0[2] = std::clamp(transmission, 0.f, 2.f);
      g.p0[3] = std::clamp(thickness, 0.01f, 5.f);
      g.p1[0] = std::clamp(scatterColor.x, 0.f, 1.f);
      g.p1[1] = std::clamp(scatterColor.y, 0.f, 1.f);
      g.p1[2] = std::clamp(scatterColor.z, 0.f, 1.f);
      g.p1[3] = std::clamp(distortion, 0.f, 1.f);
      g.p2[0] = shadow.x; g.p2[1] = shadow.y; g.p2[2] = shadow.z;
      g.p2[3] = (effMode == 1) ? std::clamp(power, 1.f, 16.f) : std::clamp(wrap, 0.f, 1.f);
      g.p3[0] = neutral.x; g.p3[1] = neutral.y; g.p3[2] = neutral.z;
      g.p3[3] = std::clamp(strength, 0.f, 1.f);
      g.p4[0] = highlight.x; g.p4[1] = highlight.y; g.p4[2] = highlight.z;
      g.p4[3] = 0.f;
      return g;
    }
  } localSss;
  bool alphaBlend = false;                 // true: vai para o passe transparente e o alfa da textura multiplica a opacidade (sprites)
  i32 sortOrder = 0;                       // so com alphaBlend: ordem de desenho entre sprites (maior = na frente)
  bool transparent() const { return opacity < 1.f || alphaBlend; }
};

} // namespace tool
