#pragma once

// Uso exclusivo dos editor_view_*.cpp: includes, apelidos e o que passa de um tema para outro.

#include "editor_view_panels.hpp"

#include "canvas_division.hpp"
#include "canvas_regions.hpp"
#include "dock_host.hpp"
#include "editor_state.hpp"
#include "editor_hier.hpp"   // inverseAffine
#include "frame_input.hpp"
#include "game_view_panel.hpp"
#include "i18n.hpp"
#include "mesh_edit.hpp"
#include "mesh_editor_panel.hpp"
#include "mesh_visibility.hpp"
#include "scene_view_panel.hpp"
#include "sprite_editor_panel.hpp"
#include "view_overlays.hpp"
#include "viewport_tools.hpp"
#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "assets_panel.hpp"   // queueImport, ui()
#include "help_state.hpp"     // openHelp

using editor::Editor;
using editor::T;
using editor::F;
namespace ed_ = editor;

namespace scene_panel = editor::scene_view_panel;
namespace game_panel = editor::game_view_panel;
namespace vm = editor::scene_view_model;
namespace gm = editor::game_view_model;
namespace vo = editor::view_overlays;
using ImageFit = ToolEngine::SpriteUi::Elements::ImageFit;

// Definido em editor_workspace_panels (precisa de ligacao externa).
void createSpriteImage(Editor& ed, int w, int h);

// Estado usado por mais de um .cpp (definido em editor_view_panels.cpp).
extern bool gSceneFrame;
extern bool gMeshFrame;
extern bool gSpriteFrame;
extern scene_panel::Values gSceneValues;

// Scene -> passada
void applySceneRequests(Editor& ed, const scene_panel::Requests& r);
// "Editar malha na cena" (definidos junto do Mesh Editor, mais abaixo): a Scene so os chama.
void buildSceneMeshValues(Editor& ed, const tool::Camera& cam, editor::sui::Box img, scene_panel::Values& v);
void applySceneMeshMode(Editor& ed, int mode);
void applyMeshRequests(Editor& ed, const editor::mesh_editor_panel::Requests& r);
