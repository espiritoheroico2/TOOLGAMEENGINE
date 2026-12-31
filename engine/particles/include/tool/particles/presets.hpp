// ToolEngine - Particulas: efeitos prontos (fumaca, fogo, fluido, sangue, faiscas, explosao + fuligem, nuvens)
// como texto JSON no formato de effect.hpp. Ficam embutidos para funcionar sem arquivos soltos; o editor grava uma
// copia em <projeto>/Effects na primeira vez.
#pragma once
#include <iterator>
#include <string_view>

namespace tool::particles {

// Nomes dos presets (sem extensao): o arquivo do projeto e Effects/<nome>.json.
// Mantem os indices 0=smoke, 1=fire, 2=fluid para compatibilidade com cenas e testes existentes.
inline constexpr const char* kPresetNames[] = {
    "smoke", "fire", "fluid", "fluid_blood", "sparks", "explosion_soot", "clouds",
    "muzzle_flash", "gun_smoke", "bullet_impact", "impact_dust",
    "blood_hit", "blood_mist", "trail_smoke", "trail_light", "trail_muzzle"};
inline constexpr int kPresetCount = static_cast<int>(std::size(kPresetNames));

// Fumaca volumetrica: puffs macios iluminados, desaceleracao ascendente, swirl curl e erosao de ruido.
inline constexpr const char* kPresetSmoke = R"JSON({
  "name": "smoke", "shader": "alpha", "emissive": 0, "soft": 0.8,
  "shaderMode": 0, "noiseErosion": 0.45, "litStrength": 0.75,
  "emitter": { "rate": 140, "shape": "box", "box": [1.5, 0.15, 1.5], "seed": 11, "loop": true },
  "init": { "life": [4.0, 6.5], "speed": [0.4, 1.1], "direction": [0, 1, 0], "coneAngle": 25, "velocity": "cone",
            "size": [0.7, 1.1], "color": [0.62, 0.62, 0.65, 1], "temperature": 1, "rotation": [0, 360] },
  "modules": [
    { "type": "buoyancy", "value": 1.3, "cooling": 0.35 },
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

// Armas: efeitos de um disparo so (sem loop). Cada particles("objeto") solta a rajada de novo.
// O cano aponta para -Z, a frente dos objetos.
inline constexpr const char* kPresetMuzzleFlash = R"JSON({
  "name": "muzzle_flash", "shader": "bloom", "emissive": 7, "soft": 0,
  "shaderMode": 2, "velStretch": 0.35, "noiseErosion": 0.35, "litStrength": 0,
  "emitter": { "rate": 0, "shape": "point", "seed": 101, "duration": 0.1, "loop": false, "bursts": [ { "time": 0, "count": 14 } ] },
  "init": { "life": [0.02, 0.055], "speed": [2, 7], "direction": [0, 0, -1], "coneAngle": 26, "velocity": "cone",
            "size": [0.035, 0.09], "color": [1, 0.8, 0.45, 1], "temperature": 1, "rotation": [0, 360] },
  "modules": [
    { "type": "drag", "value": 6 },
    { "type": "sizeOverLife", "from": 1, "to": 0.3 },
    { "type": "colorOverLife", "from": [1, 0.92, 0.7, 1], "to": [1, 0.35, 0.06, 1] },
    { "type": "alphaOverLife", "from": 1, "to": 0 }
  ]
})JSON";
inline constexpr const char* kPresetGunSmoke = R"JSON({
  "name": "gun_smoke", "shader": "alpha", "emissive": 0, "soft": 0.15,
  "shaderMode": 0, "noiseErosion": 0.55, "litStrength": 0.6,
  "emitter": { "rate": 0, "shape": "sphere", "radius": 0.01, "seed": 102, "duration": 0.1, "loop": false, "bursts": [ { "time": 0, "count": 5 } ] },
  "init": { "life": [0.35, 0.8], "speed": [0.3, 1.3], "direction": [0, 0, -1], "coneAngle": 22, "velocity": "cone",
            "size": [0.03, 0.06], "color": [0.6, 0.6, 0.62, 1], "temperature": 1, "rotation": [0, 360] },
  "modules": [
    { "type": "buoyancy", "value": 0.7, "cooling": 0.8 },
    { "type": "drag", "value": 2.5 },
    { "type": "sizeOverLife", "from": 1, "to": 5 },
    { "type": "alphaOverLife", "from": 0.22, "to": 0 }
  ]
})JSON";
inline constexpr const char* kPresetBulletImpact = R"JSON({
  "name": "bullet_impact", "shader": "bloom", "emissive": 6, "soft": 0,
  "shaderMode": 2, "velStretch": 0.6, "noiseErosion": 0, "litStrength": 0,
  "emitter": { "rate": 0, "shape": "point", "seed": 103, "duration": 0.1, "loop": false, "bursts": [ { "time": 0, "count": 16 } ] },
  "init": { "life": [0.12, 0.42], "speed": [1.5, 6.5], "direction": [0, 1, 0], "coneAngle": 180, "velocity": "radial",
            "size": [0.008, 0.02], "color": [1, 0.75, 0.35, 1], "temperature": 1, "rotation": [0, 0] },
  "modules": [
    { "type": "gravity", "value": [0, -9.8, 0] },
    { "type": "drag", "value": 1.2 },
    { "type": "colorOverLife", "from": [1, 0.9, 0.6, 1], "to": [1, 0.25, 0.04, 1] },
    { "type": "alphaOverLife", "from": 1, "to": 0 }
  ]
})JSON";
inline constexpr const char* kPresetImpactDust = R"JSON({
  "name": "impact_dust", "shader": "alpha", "emissive": 0, "soft": 0.1,
  "shaderMode": 0, "noiseErosion": 0.5, "litStrength": 0.7,
  "emitter": { "rate": 0, "shape": "sphere", "radius": 0.02, "seed": 104, "duration": 0.1, "loop": false, "bursts": [ { "time": 0, "count": 9 } ] },
  "init": { "life": [0.4, 1.1], "speed": [0.4, 1.8], "direction": [0, 1, 0], "coneAngle": 180, "velocity": "radial",
            "size": [0.05, 0.1], "color": [0.5, 0.47, 0.42, 1], "temperature": 1, "rotation": [0, 360] },
  "modules": [
    { "type": "gravity", "value": [0, -0.6, 0] },
    { "type": "drag", "value": 3.2 },
    { "type": "sizeOverLife", "from": 1, "to": 4 },
    { "type": "alphaOverLife", "from": 0.4, "to": 0 }
  ]
})JSON";

// Sangue de um tiro: gotas pequenas e esticadas que morrem ao bater e deixam a mancha; a nevoa sai do nascimento delas.
inline constexpr const char* kPresetBloodHit = R"JSON({
  "name": "blood_hit", "shader": "alpha", "emissive": 0, "soft": 0,
  "shaderMode": 2, "velStretch": 0.55, "noiseErosion": 0.1, "litStrength": 0.8,
  "emitter": { "rate": 0, "shape": "sphere", "radius": 0.02, "seed": 105, "duration": 0.1, "loop": false, "bursts": [ { "time": 0, "count": 30 } ] },
  "init": { "life": [1.2, 1.8], "speed": [0.8, 5.0], "direction": [0, 0, -1], "coneAngle": 38, "velocity": "cone",
            "size": [0.008, 0.032], "color": [0.32, 0.012, 0.016, 1], "temperature": 0, "rotation": [0, 0] },
  "modules": [
    { "type": "gravity", "value": [0, -9.8, 0] },
    { "type": "drag", "value": 0.5 },
    { "type": "alphaOverLife", "from": 1, "to": 0.85 }
  ],
  "subEmitter": { "enabled": true, "trigger": "onBirth", "preset": "blood_mist", "count": 1, "probability": 0.35, "inheritVel": 0.3 },
  "persistent": {
    "enabled": true, "trigger": "onCollision", "kind": "blood",
    "persistLifetime": 60.0, "fadeOutDuration": 8.0,
    "radiusMin": 0.05, "radiusMax": 0.2,
    "color": [0.2, 0.01, 0.014, 0.95], "wetness": 0.9, "roughness": 0.15, "maxResidueBudget": 96
  }
})JSON";
inline constexpr const char* kPresetBloodMist = R"JSON({
  "name": "blood_mist", "shader": "alpha", "emissive": 0, "soft": 0.1,
  "shaderMode": 0, "noiseErosion": 0.55, "litStrength": 0.7,
  "emitter": { "rate": 0, "shape": "point", "seed": 106, "duration": 0.1, "loop": false, "bursts": [ { "time": 0, "count": 8 } ] },
  "init": { "life": [0.2, 0.5], "speed": [0.1, 0.6], "direction": [0, 0, -1], "coneAngle": 60, "velocity": "cone",
            "size": [0.05, 0.1], "color": [0.3, 0.014, 0.018, 1], "temperature": 0, "rotation": [0, 360] },
  "modules": [
    { "type": "gravity", "value": [0, -1.5, 0] },
    { "type": "drag", "value": 4 },
    { "type": "sizeOverLife", "from": 1, "to": 3 },
    { "type": "alphaOverLife", "from": 0.35, "to": 0 }
  ]
})JSON";

// Rastros: nascem por metro andado (perMeter), entao a linha nao falha quando o objeto corre.
inline constexpr const char* kPresetTrailSmoke = R"JSON({
  "name": "trail_smoke", "shader": "alpha", "emissive": 0, "soft": 0.3,
  "shaderMode": 0, "noiseErosion": 0.5, "litStrength": 0.7,
  "emitter": { "rate": 0, "perMeter": 14, "shape": "point", "seed": 107, "loop": true },
  "init": { "life": [0.9, 1.7], "speed": [0.02, 0.15], "direction": [0, 1, 0], "coneAngle": 180, "velocity": "radial",
            "size": [0.12, 0.18], "color": [0.62, 0.62, 0.65, 1], "temperature": 1, "rotation": [0, 360] },
  "modules": [
    { "type": "buoyancy", "value": 0.4, "cooling": 0.8 },
    { "type": "drag", "value": 1.5 },
    { "type": "sizeOverLife", "from": 1, "to": 3.5 },
    { "type": "alphaOverLife", "from": 0.4, "to": 0 }
  ]
})JSON";
inline constexpr const char* kPresetTrailLight = R"JSON({
  "name": "trail_light", "shader": "bloom", "emissive": 3, "soft": 0,
  "shaderMode": 0, "noiseErosion": 0, "litStrength": 0,
  "emitter": { "rate": 0, "perMeter": 45, "shape": "point", "seed": 108, "loop": true },
  "init": { "life": [0.3, 0.3], "speed": [0, 0], "direction": [0, 1, 0], "coneAngle": 0, "velocity": "cone",
            "size": [0.09, 0.09], "color": [0.35, 0.75, 1, 1], "temperature": 1, "rotation": [0, 0] },
  "modules": [
    { "type": "sizeOverLife", "from": 1, "to": 0.1 },
    { "type": "alphaOverLife", "from": 0.8, "to": 0 }
  ]
})JSON";
inline constexpr const char* kPresetTrailMuzzle = R"JSON({
  "name": "trail_muzzle", "shader": "alpha", "emissive": 0, "soft": 0.05,
  "shaderMode": 0, "noiseErosion": 0.35, "litStrength": 0.6,
  "emitter": { "rate": 45, "perMeter": 60, "shape": "point", "seed": 109, "loop": true },
  "init": { "life": [0.8, 1.5], "speed": [0.02, 0.06], "direction": [0, 1, 0], "coneAngle": 20, "velocity": "cone",
            "size": [0.01, 0.016], "color": [0.7, 0.7, 0.74, 1], "temperature": 1, "rotation": [0, 360] },
  "modules": [
    { "type": "buoyancy", "value": 0.5, "cooling": 0.5 },
    { "type": "drag", "value": 1.2 },
    { "type": "sizeOverLife", "from": 1, "to": 5 },
    { "type": "alphaOverLife", "from": 0.22, "to": 0 }
  ]
})JSON";

// Texto JSON do preset pelo nome, ou nullptr se nao existir.
inline const char* presetJson(std::string_view name) {
  struct Entry { std::string_view name; const char* json; };
  static constexpr Entry kTable[] = {
      {"smoke", kPresetSmoke},
      {"fire", kPresetFire},
      {"fluid", kPresetFluid},
      {"fluid_blood", kPresetFluidBlood},
      {"sparks", kPresetSparks},
      {"explosion_soot", kPresetExplosionSoot},
      {"clouds", kPresetClouds},
      {"muzzle_flash", kPresetMuzzleFlash},
      {"gun_smoke", kPresetGunSmoke},
      {"bullet_impact", kPresetBulletImpact},
      {"impact_dust", kPresetImpactDust},
      {"blood_hit", kPresetBloodHit},
      {"blood_mist", kPresetBloodMist},
      {"trail_smoke", kPresetTrailSmoke},
      {"trail_light", kPresetTrailLight},
      {"trail_muzzle", kPresetTrailMuzzle},
  };
  for (const Entry& e : kTable) if (e.name == name) return e.json;
  return nullptr;
}

} // namespace tool::particles
