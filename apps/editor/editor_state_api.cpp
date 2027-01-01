// Corpos de editor_state.hpp: troca da API grafica em execucao.
#include "editor_state.hpp"
#include "device_recovery.hpp"
#ifdef TOOL_EDITOR_GPU
#include "tool/rhi/diligent_device.hpp"
#endif

namespace editor {

void Editor::applyApi(int choice) {
  // Diagnostico: se a troca travar, a ultima linha do console mostra ate onde chegou.
  tool::logInfo(std::string("Graphics API: switching to ") + apiName(choice) + "...");
  shutdownGpu();
  apiRequested = requestedAfterSwitch(apiRequested, choice, !fallbackReason_.empty());
  apiChoice = choice;
  if (choice == 0) {
    apiStatus = fallbackReason_.empty() ? "Software (CPU)" : std::move(fallbackReason_);
    fallbackReason_.clear();
    if (!renderScaleSet) renderScale = 0.5f;
    if (uiHook && uiGpuWanted) uiHook(UiPhase::UseSdl);   // a janela volta ao SDL_Renderer (o modo CPU nao tem dispositivo)
    return;
  }
  fallbackReason_.clear();
#ifdef TOOL_EDITOR_GPU
  // UI no Diligent (Windows e Android): o dispositivo nasce na janela principal, sem a janela oculta.
#if defined(_WIN32) || defined(__ANDROID__)
  const bool uiOnDevice = uiGpuWanted && uiHook && mainWindow != nullptr;
#else
  const bool uiOnDevice = false;
#endif
  // Falha do dispositivo: a janela precisa de um SDL_Renderer de novo (no modo UI GPU ela foi entregue ao Diligent).
  const auto failToSdl = [&] { if (uiHook && uiGpuWanted) uiHook(UiPhase::UseSdl); };
  tool::rhi::DeviceInfo info; info.width = 640; info.height = 360;
  info.validation = devFlags().gpuValidation; // depuracao: TOOL_GPU_VALIDATION liga as camadas de validacao (mais lento)
  info.backend = choice == 1 ? tool::rhi::Backend::Vulkan
                : choice == 2 ? tool::rhi::Backend::GLES
                : choice == 3 ? tool::rhi::Backend::D3D12
                              : tool::rhi::Backend::D3D11;
  if (uiOnDevice) {
    // O SDL_Renderer da janela principal sai antes, e o dispositivo ganha uma janela filha so dele (ver present_window.hpp).
    uiHook(UiPhase::ReleaseWindow);
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(mainWindow, &pw, &ph);
    info.width = static_cast<tool::u32>(std::max(pw, 1)); info.height = static_cast<tool::u32>(std::max(ph, 1));
    info.srgbSwapchain = false;      // UNORM: a UI mistura em sRGB como o SDL_Renderer
    info.presentToWindow = true;     // a swapchain aparece (o OpenGL tambem troca os buffers)
    info.nativeWindow = presentHandle;
    if (!info.nativeWindow) { apiStatus = "UI on GPU: could not create the presentation window"; apiChoice = 0; failToSdl(); return; }
  } else if (info.backend == tool::rhi::Backend::GLES) {
#if defined(_WIN32)
    // Windows: o Diligent cria o contexto OpenGL sozinho a partir do HWND. A janela NAO pode ter sido
    // preparada para OpenGL pelo SDL (o formato de pixel so pode ser definido uma vez por janela).
    gpuWin = SDL_CreateWindow("gpu", 64, 64, SDL_WINDOW_HIDDEN);
#else
    // Linux: o Diligent usa o contexto GL que ESTIVER ativo; por isso o criamos aqui (4.3 core) via SDL.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    gpuWin = SDL_CreateWindow("gpu", 64, 64, SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL);
    if (gpuWin) { glCtx = SDL_GL_CreateContext(gpuWin); if (!glCtx) std::fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError()); }
#endif
    if (!gpuWin) { apiStatus = std::string("OpenGL: could not create the context window: ") + SDL_GetError(); apiChoice = 0; return; }
  }
  if (uiOnDevice) { /* sem janela oculta: usa a principal (HWND acima) */ }
  else
  // D3D12 e D3D11: janela oculta com swapchain. O Present dela custa ~1,2 ms por quadro no D3D12 sem ninguem ver (a cena
  // e lida por textura), mas SEM ela o D3D12 vaza o heap de descritores dinamicos e trava (medido: ~300 quadros com o heap
  // padrao, ~8000 com 64k). Investigacao e o que ja foi descartado: docs/planos/38_PIPELINE_GRAFICA.md (item aberto).
  if (info.backend == tool::rhi::Backend::D3D12 || info.backend == tool::rhi::Backend::D3D11) {
#if defined(_WIN32)
    gpuWin = SDL_CreateWindow("gpu", 64, 64, SDL_WINDOW_HIDDEN);
#endif
  }
  if (gpuWin) {
    const SDL_PropertiesID p = SDL_GetWindowProperties(gpuWin);
#if defined(_WIN32)
    info.nativeWindow = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#else
    info.nativeWindow = reinterpret_cast<void*>(static_cast<uintptr_t>(SDL_GetNumberProperty(p, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)));
    info.nativeDisplay = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
#endif
  }
  std::string err;
  info.gpuTimers = devFlags().gpuTimers; // tempo de GPU por passe (docs/planos/33_TEMPO_GPU.md)
  const auto tDev0 = std::chrono::steady_clock::now();
  auto devMs = [&] { return std::to_string(static_cast<long long>(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tDev0).count())); };
  gpuDev = tool::rhi::createDiligentDevice(info, &err);
  tool::logInfo("Startup: dispositivo grafico criado em " + devMs() + " ms");
  gpu.setRtGiDirectLight(!devFlags().rtGiDirectOff);
  gpu.setLazyRt(true);   // pipelines de RT (DXC SM 6.5) so quando um efeito de RT ligar (Q-023)
  if (!gpuDev || !gpu.init(*gpuDev, tool::rhi::createLightPrismDevice(*gpuDev), "assets/shaders", 640, 360)) {
    apiStatus = "FAILED (" + (err.empty() ? std::string("shaders/pipeline") : err) + "): using CPU";
    tool::logError("Graphics API " + std::string(apiName(choice)) + " failed: " + apiStatus);
    shutdownGpu(); apiChoice = 0; failToSdl(); return;
  }
  tool::logInfo("Startup: renderizador (shaders/pipelines) pronto em " + devMs() + " ms (acumulado)");
  if (uiOnDevice) {
    // Backend de UI sobre o dispositivo novo (shaders, pipelines, atlas). Falhou: volta para a CPU com a UI no SDL.
    if (!uiHook(UiPhase::GpuReady)) {
      apiStatus = "FAILED (UI renderer on the GPU device): using CPU";
      tool::logError("Graphics API " + std::string(apiName(choice)) + " failed: " + apiStatus);
      shutdownGpu(); apiChoice = 0; failToSdl(); return;
    }
    uiGpuActive = true;
  }
  if (glCtx) SDL_GL_MakeCurrent(gpuWin, nullptr); // solta o contexto: ele so e usado dentro de renderView
  gpuDev->saveShaderCache();   // pipelines novos (1a execucao ou shader mudado) vao para o disco: a proxima abertura sai do cache
  tool::logInfo("Startup: UI e cache de shaders em " + devMs() + " ms (acumulado)");
  probeFsr4();   // consulta real de suporte ao FSR 4 (so Vulkan); o toggle de Settings le o resultado
  apiActive = choice; if (!renderScaleSet) renderScale = 1.f;
  apiStatus = std::string(tool::rhi::toString(gpuDev->backend())) + " - " + gpuDev->deviceName();
  tool::logInfo("Graphics API ready: " + apiStatus);
  tool::logInfo("Startup: FSR4 e estado final em " + devMs() + " ms (acumulado)");
  lib.clear(); // as malhas importadas sobem para a GPU de novo (os ponteiros mudam)
#else
  apiStatus = "This build has no GPU backends (use the editor-gpu preset)"; apiChoice = 0;
#endif
}

} // namespace editor
