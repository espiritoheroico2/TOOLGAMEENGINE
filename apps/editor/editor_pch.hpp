// PCH estavel do editor: apenas headers pesados e estaveis (STL, SDL3 e nucleo da engine).
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <SDL3/SDL.h>

#include "tool/ecs/world.hpp"
#include "tool/math/math.hpp"
#include "tool/core/json.hpp"
#include "tool/render/gpu_renderer.hpp"
