// ToolEngine Editor - registro declarativo dos itens do menu "+ Create" (ARQ-08).
#pragma once

namespace editor {

struct CreateItemSpec {
  const char* id;
  const char* label;
  const char* category;
};

// Ordem canonica alinhada com hierarchy_panel (kCreateCount) / createFromHierarchyMenu.
inline constexpr CreateItemSpec kCreateRegistry[] = {
    {"empty", "Empty object", "Basic"},
    {"cube", "Cube", "3D"},
    {"sphere", "Sphere", "3D"},
    {"plane", "Plane", "3D"},
    {"camera", "Camera", "Camera"},
    {"main_camera", "Main Camera (Principal)", "Camera"},
    {"global_light", "Global Light", "Lighting"},
    {"point_light", "Point Light", "Lighting"},
    {"audio_source", "Audio Source", "Audio"},
    {"canvas", "Canvas", "UI"},
    {"particle", "Particle", "Effects"},
    {"particle_fire", "Particle (fire)", "Effects"},
    {"indirect_light_probe", "Indirect Light Probe", "Lighting"},
    {"sprite", "Sprite", "2D"},
    {"camera_2d", "Camera 2D", "2D"},
    {"light_window", "Light Window (sun beam)", "Lighting"},
};

inline constexpr int kCreateRegistryCount = static_cast<int>(sizeof(kCreateRegistry) / sizeof(kCreateRegistry[0]));

}  // namespace editor
