// ToolEngine - Particulas: efeitos prontos (fumaca, fogo, fluido, sangue, faiscas, explosao + fuligem, nuvens)
// como texto JSON no formato de effect.hpp. Ficam embutidos para funcionar sem arquivos soltos; o editor grava uma
// copia em <projeto>/Effects na primeira vez.
#pragma once
#include <string_view>

namespace tool::particles {

// Nomes dos presets (sem extensao): o arquivo do projeto e Effects/<nome>.json.
// Mantem os indices 0=smoke, 1=fire, 2=fluid para compatibilidade com cenas e testes existentes.
inline constexpr const char* kPresetNames[] = {
    "smoke", "fire", "fluid", "fluid_blood", "sparks", "explosion_soot", "clouds"};
inline constexpr int kPresetCount = 7;

// Fumaca volumetrica: puffs macios iluminados, desaceleracao ascendente, swirl curl e erosao de ruido.
inline constexpr const char* kPresetSmoke = R"JSON({
  "name": "smoke", "shader": "alpha", "emissive": 0, "soft": 0.8,
  "shaderMode": 0, "noiseErosion": 0.45, "litStrength": 0.75,
  "emitter": { "rate": 140, "shape": "box", "box": [1.5, 0.15, 1.5], "seed": 11, "loop": true },
  "init": { "life": [4.0, 6.5], "speed": [0.4, 1.1], "direction": [0, 1, 0], "coneAngle": 25, "velocity": "cone",
            "size": [0.7, 1.1], "color": [0.62, 0.62, 0.65, 1], "temperature": 1, "rotation": [0, 360] },
  "modules": [
    { "type": "buoyancy", "value": 1.3, "cooling": 0.35 },
    { "type": "turbulence", "amplitude": 0.35, "frequency": 0.3, "scroll": 0.2, "seed": 5, "every": 1 },
    { "type": "curlTurbulence", "strength": 1.8, "frequency": 0.35, "speed": 0.28, "seed": 5, "every": 1 },
    { "type": "drag", "value": 0.55 },
    { "type": "sizeOverLife", "from": 1.0, "to": 3.4 },
    { "type": "colorOverLife", "from": [0.62, 0.62, 0.65, 1], "to": [0.28, 0.28, 0.31, 1] },
    { "type": "alphaOverLife", "from": 0.75, "to": 0.0 }
  ]
})JSON";

// Fogo fisico: rampa blackbody, empuxo ascendente, curl turbulence, erosao alta de ruido e brilho bloom.
inline constexpr const char* kPresetFire = R"JSON({
  "name": "fire", "shader": "bloom", "emissive": 3.2, "soft": 0.3,
  "shaderMode": 1, "noiseErosion": 0.65, "litStrength": 0.0, "blackbody": true,
  "emitter": { "rate": 240, "shape": "cone", "radius": 0.3, "seed": 21, "loop": true },
  "init": { "life": [0.6, 1.2], "speed": [1.4, 2.8], "direction": [0, 1, 0], "coneAngle": 12, "velocity": "cone",
            "size": [0.55, 0.85], "color": [1.0, 0.85, 0.35, 1], "temperature": 1.0, "rotation": [0, 360] },
  "modules": [
    { "type": "buoyancy", "value": 4.0, "cooling": 0.9 },
    { "type": "turbulence", "amplitude": 0.45, "frequency": 0.8, "scroll": 0.6, "seed": 3, "every": 1 },
    { "type": "curlTurbulence", "strength": 2.8, "frequency": 1.15, "speed": 1.0, "seed": 3, "every": 1 },
    { "type": "sizeOverLife", "from": 1.0, "to": 0.15 },
    { "type": "colorOverLife", "from": [1.0, 0.85, 0.35, 1], "to": [0.9, 0.1, 0.02, 1] },
    { "type": "alphaOverLife", "from": 1.0, "to": 0.0 }
  ]
})JSON";

// Fluido simples (fonte de agua): jato em cone, gravidade e arraste leve; gotas azuis translucidas.
inline constexpr const char* kPresetFluid = R"JSON({
  "name": "fluid", "shader": "alpha", "emissive": 0, "soft": 0.2,
  "shaderMode": 2, "velStretch": 0.35, "noiseErosion": 0.1, "litStrength": 0.85,
  "emitter": { "rate": 600, "shape": "disc", "radius": 0.1, "seed": 31, "loop": true },
  "init": { "life": [1.6, 2.2], "speed": [5.0, 7.0], "direction": [0, 1, 0], "coneAngle": 12, "velocity": "cone",
            "size": [0.12, 0.2], "color": [0.25, 0.55, 0.95, 1], "temperature": 0, "rotation": [0, 360] },
  "modules": [
    { "type": "gravity", "value": [0, -9.8, 0] },
    { "type": "drag", "value": 0.15 },
    { "type": "colorOverLife", "from": [0.25, 0.55, 0.95, 1], "to": [0.6, 0.8, 1.0, 1] },
    { "type": "alphaOverLife", "from": 0.9, "to": 0.25 }
  ]
})JSON";

// Fluido (sangue): gotas esticadas por gravidade com residuo persistente umido no impacto.
inline constexpr const char* kPresetFluidBlood = R"JSON({
  "name": "fluid_blood", "shader": "alpha", "emissive": 0, "soft": 0.15,
  "shaderMode": 2, "velStretch": 0.45, "noiseErosion": 0.15, "litStrength": 0.8,
  "emitter": { "rate": 180, "shape": "cone", "radius": 0.08, "seed": 51, "loop": true },
  "init": { "life": [1.0, 1.8], "speed": [3.5, 6.5], "direction": [0, 1, 0], "coneAngle": 28, "velocity": "cone",
            "size": [0.08, 0.16], "color": [0.36, 0.02, 0.03, 1], "temperature": 0, "rotation": [0, 360] },
  "modules": [
    { "type": "gravity", "value": [0, -9.8, 0] },
    { "type": "drag", "value": 0.1 },
    { "type": "floor", "y": 0, "bounce": 0.15, "friction": 0.65 },
    { "type": "colorOverLife", "from": [0.42, 0.025, 0.035, 1], "to": [0.18, 0.01, 0.015, 1] },
    { "type": "alphaOverLife", "from": 0.95, "to": 0.2 }
  ],
  "persistent": {
    "enabled": true, "trigger": "onCollision", "kind": "blood",
    "persistLifetime": 18.0, "fadeOutDuration": 4.0,
    "radiusMin": 0.18, "radiusMax": 0.48,
    "color": [0.22, 0.015, 0.02, 0.92], "wetness": 0.85, "roughness": 0.18, "maxResidueBudget": 256
  }
})JSON";

// Faiscas: alto estiramento por velocidade, gravidade + quique no chao, nucleo emissivo intenso.
inline constexpr const char* kPresetSparks = R"JSON({
  "name": "sparks", "shader": "bloom", "emissive": 4.5, "soft": 0.1,
  "shaderMode": 2, "velStretch": 0.85, "noiseErosion": 0.1, "litStrength": 0.0,
  "emitter": { "rate": 260, "shape": "point", "radius": 0.05, "seed": 61, "loop": true },
  "init": { "life": [0.7, 1.4], "speed": [4.0, 9.5], "direction": [0, 1, 0], "coneAngle": 50, "velocity": "cone",
            "size": [0.06, 0.11], "color": [1.0, 0.78, 0.28, 1], "temperature": 1.0, "rotation": [0, 0] },
  "modules": [
    { "type": "gravity", "value": [0, -12.0, 0] },
    { "type": "curlTurbulence", "strength": 1.6, "frequency": 1.4, "speed": 1.2, "seed": 13, "every": 1 },
    { "type": "drag", "value": 0.25 },
    { "type": "floor", "y": 0, "bounce": 0.55, "friction": 0.82 },
    { "type": "colorOverLife", "from": [1.0, 0.88, 0.45, 1], "to": [1.0, 0.25, 0.04, 1] },
    { "type": "alphaOverLife", "from": 1.0, "to": 0.0 }
  ]
})JSON";

// Explosao + fuligem: rajada rapida de fogo com sub-emissor de fumaca na morte e fuligem persistente no impacto.
inline constexpr const char* kPresetExplosionSoot = R"JSON({
  "name": "explosion_soot", "shader": "bloom", "emissive": 4.0, "soft": 0.4,
  "shaderMode": 1, "noiseErosion": 0.55, "litStrength": 0.2, "blackbody": true,
  "emitter": { "rate": 0, "shape": "sphere", "radius": 0.35, "seed": 71, "duration": 2.5, "loop": false,
               "bursts": [ { "time": 0, "count": 90 } ] },
  "init": { "life": [0.45, 0.95], "speed": [4.5, 11.0], "direction": [0, 1, 0], "coneAngle": 180, "velocity": "radial",
            "size": [0.55, 1.15], "color": [1.0, 0.72, 0.22, 1], "temperature": 1.0, "rotation": [0, 360] },
  "modules": [
    { "type": "gravity", "value": [0, -4.0, 0] },
    { "type": "drag", "value": 1.8 },
    { "type": "curlTurbulence", "strength": 3.2, "frequency": 0.9, "speed": 1.1, "seed": 19, "every": 1 },
    { "type": "floor", "y": 0, "bounce": 0.1, "friction": 0.6 },
    { "type": "sizeOverLife", "from": 0.8, "to": 1.9 },
    { "type": "colorOverLife", "from": [1.0, 0.85, 0.4, 1], "to": [0.35, 0.08, 0.02, 1] },
    { "type": "alphaOverLife", "from": 1.0, "to": 0.0 }
  ],
  "subEmitter": {
    "enabled": true, "trigger": "onDeath", "preset": "smoke", "count": 3, "probability": 0.85, "inheritVel": 0.25
  },
  "persistent": {
    "enabled": true, "trigger": "onCollision", "kind": "soot",
    "persistLifetime": 20.0, "fadeOutDuration": 4.0,
    "radiusMin": 0.35, "radiusMax": 0.85,
    "color": [0.05, 0.04, 0.04, 0.88], "wetness": 0.05, "roughness": 0.92, "maxResidueBudget": 256
  }
})JSON";

// Nuvens volumetricas suaves no ceu com iluminacao direcional e redemoinho suave.
inline constexpr const char* kPresetClouds = R"JSON({
  "name": "clouds", "shader": "alpha", "emissive": 0.12, "soft": 2.2,
  "shaderMode": 0, "noiseErosion": 0.4, "litStrength": 0.85,
  "emitter": { "rate": 2.6, "shape": "box", "box": [7.5, 1.8, 6.0], "seed": 41, "loop": true },
  "init": { "life": [10.0, 16.0], "speed": [0.25, 0.7], "direction": [1, 0.03, 0.2], "coneAngle": 18, "velocity": "cone",
            "size": [7.0, 14.0], "color": [0.98, 0.99, 1.0, 1], "temperature": 0, "rotation": [0, 360] },
  "modules": [
    { "type": "curlTurbulence", "strength": 0.35, "frequency": 0.1, "speed": 0.07, "seed": 7, "every": 4 },
    { "type": "drag", "value": 0.2 },
    { "type": "sizeOverLife", "from": 0.85, "to": 1.55 },
    { "type": "colorOverLife", "from": [1.0, 1.0, 1.0, 1], "to": [0.88, 0.91, 0.96, 1] },
    { "type": "alphaOverLife", "from": 0.72, "to": 0.0 }
  ]
})JSON";

// Texto JSON do preset pelo nome, ou nullptr se nao existir.
inline const char* presetJson(std::string_view name) {
  if (name == "smoke") return kPresetSmoke;
  if (name == "fire") return kPresetFire;
  if (name == "fluid") return kPresetFluid;
  if (name == "fluid_blood") return kPresetFluidBlood;
  if (name == "sparks") return kPresetSparks;
  if (name == "explosion_soot") return kPresetExplosionSoot;
  if (name == "clouds") return kPresetClouds;
  return nullptr;
}

} // namespace tool::particles
