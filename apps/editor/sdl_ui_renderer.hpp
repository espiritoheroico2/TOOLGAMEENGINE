// Renderizador SDL da janela principal: tela inicial e interface sem GPU. Saiu do main.cpp sem mudanca de comportamento.
#pragma once
#include "dev_flags.hpp"
#include "tool/core/log.hpp"

#include <SDL3/SDL.h>

#include <cstring>
#include <string>

namespace editor {

// Renderer SDL da interface (SpriteUI). E independente da API da Cena e do Jogo (Diligent).
// No Windows, Direct3D vem antes de OpenGL para evitar que o contexto OpenGL oculto da cena
// substitua o contexto usado pelo SDL_Renderer da interface. Vulkan fica de fora porque a cena ja o usa.
// avoidGl: modo UI no Diligent. A janela principal vai receber a swapchain do Diligent (e, no OpenGL, o contexto dele): o SDL nao
// pode te-la preparado para OpenGL (o formato de pixel so se define uma vez por janela), entao os drivers GL ficam de fora.
inline SDL_Renderer* createEditorRenderer(SDL_Window* window, bool forceSoftware, bool avoidGl = false) {
  if (!window) return nullptr;
  // TOOL_UI_DRIVER tem prioridade ate sobre o modo headless (--frames usa software): serve para capturar a interface com o
  // driver real do SDL e compara-la com a UI desenhada pelo Diligent.
  if (forceSoftware && devFlags().uiDriver.empty()) return SDL_CreateRenderer(window, "software");
#if defined(_WIN32)
  static constexpr const char* kPreferred[] = {"direct3d11", "direct3d12", "opengl", "opengles2"};
#else
  static constexpr const char* kPreferred[] = {"opengl", "metal", "opengles2", "direct3d11", "direct3d12"};
#endif
  auto accept = [&](const char* driver) -> SDL_Renderer* {
    if (avoidGl && std::strncmp(driver, "opengl", 6) == 0) return nullptr;   // opengl e opengles2
    SDL_Renderer* renderer = SDL_CreateRenderer(window, driver);
    if (renderer) tool::logInfo(std::string("Interface SpriteUI: driver de render ") + SDL_GetRendererName(renderer));
    return renderer;
  };
  // TOOL_UI_DRIVER=<driver do SDL> (direct3d11, direct3d12, vulkan, opengl...): testa a interface em outro driver
  // (medicao da disputa entre a API da interface e a da cena, docs/planos/38). Se falhar, segue a lista normal.
  if (!devFlags().uiDriver.empty()) {
    if (SDL_Renderer* renderer = accept(devFlags().uiDriver.c_str())) return renderer;
  }
  for (const char* driver : kPreferred) {
    if (SDL_Renderer* renderer = accept(driver)) return renderer;
  }
  for (int i = 0; i < SDL_GetNumRenderDrivers(); ++i) {
    const char* driver = SDL_GetRenderDriver(i);
    if (!driver || std::strcmp(driver, "vulkan") == 0 || std::strcmp(driver, "software") == 0) continue;
    if (avoidGl && std::strncmp(driver, "opengl", 6) == 0) continue;
    if (SDL_Renderer* renderer = accept(driver)) return renderer;
  }
  tool::logWarn("Interface SpriteUI: nenhum driver de GPU abriu; usando software (CPU)");
  return SDL_CreateRenderer(window, "software");
}

}  // namespace editor
