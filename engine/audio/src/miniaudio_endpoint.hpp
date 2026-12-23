// Saida de som fora do Windows, onde a Principia Sound System nao tem backend proprio.
#pragma once
#include "pss/device/output.hpp"

#include <memory>

namespace tool {

// So existe com TOOL_AUDIO_MINIAUDIO.
std::unique_ptr<pss::IAudioEndpoint> makeMiniaudioEndpoint();

} // namespace tool
