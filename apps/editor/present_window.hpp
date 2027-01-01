// Janela filha em que o Diligent apresenta a interface do editor (Windows).
// Por que existe: depois de uma swapchain "flip" (Direct3D 11 do SDL, Direct3D 12), a janela nao aceita mais outra API, nem
// com a swapchain destruida (https://learn.microsoft.com/windows/win32/direct3ddxgi/dxgi-flip-model). O OpenGL travava e o
// Vulkan falhava depois do D3D12. Cada dispositivo ganha uma filha nova; a janela do SDL nunca muda, e os paineis guardam o
// ponteiro dela. A filha nasce desabilitada: o Windows entrega o mouse a janela principal, e o teclado nunca sai dela.
#pragma once
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <SDL3/SDL.h>

namespace editor {

inline constexpr bool kUiOnGpuDevice = true;   // a interface e desenhada pelo mesmo dispositivo da cena
inline void* presentParent(SDL_Window* w) { return SDL_GetPointerProperty(SDL_GetWindowProperties(w), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr); }

class PresentWindow {
public:
  PresentWindow() = default;
  ~PresentWindow() { destroy(); }
  PresentWindow(const PresentWindow&) = delete;
  PresentWindow& operator=(const PresentWindow&) = delete;

  // Filha nova sobre toda a area do pai. O dispositivo que usava a anterior ja tem de ter morrido. Nulo se o Windows recusar.
  void* recreate(void* parent) {
    destroy();
    parent_ = static_cast<HWND>(parent);
    RECT r{};
    if (!GetClientRect(parent_, &r)) return nullptr;
    static const ATOM cls = [] {
      WNDCLASSW c{};
      c.style = CS_OWNDC;   // o OpenGL guarda o mesmo DC enquanto o contexto viver
      c.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
        return m == WM_ERASEBKGND ? 1 : DefWindowProcW(h, m, w, l);   // a GPU pinta tudo: apagar antes so piscaria
      };
      c.hInstance = GetModuleHandleW(nullptr);
      c.lpszClassName = L"ToolEnginePresent";
      return RegisterClassW(&c);
    }();
    if (!cls) return nullptr;
    child_ = CreateWindowExW(WS_EX_NOPARENTNOTIFY, L"ToolEnginePresent", L"", WS_CHILD | WS_VISIBLE | WS_DISABLED | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                             0, 0, r.right, r.bottom, parent_, nullptr, GetModuleHandleW(nullptr), nullptr);
    return child_;
  }

  // Acompanha o tamanho do pai. Chamar antes de redimensionar a swapchain: o Vulkan le o tamanho da propria filha.
  void fit() {
    RECT p{}, c{};
    if (!child_ || !GetClientRect(parent_, &p) || !GetClientRect(child_, &c)) return;
    if (p.right <= 0 || p.bottom <= 0 || (p.right == c.right && p.bottom == c.bottom)) return;   // minimizada: mantem o ultimo tamanho
    SetWindowPos(child_, nullptr, 0, 0, p.right, p.bottom, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
  }

  void destroy() {
    if (child_) DestroyWindow(child_);
    child_ = nullptr;
  }

private:
  HWND parent_ = nullptr;
  HWND child_ = nullptr;
};

}  // namespace editor
#elif defined(__ANDROID__)
#include <SDL3/SDL.h>

namespace editor {

inline constexpr bool kUiOnGpuDevice = true;
inline void* presentParent(SDL_Window* w) { return SDL_GetPointerProperty(SDL_GetWindowProperties(w), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr); }
// No Android nao ha janela filha: o dispositivo apresenta na propria ANativeWindow, que e da SDL.
struct PresentWindow {
  void* recreate(void* parent) { return parent; }
  void fit() {}
  void destroy() {}
};
}  // namespace editor
#else
#include <SDL3/SDL.h>

namespace editor {
inline constexpr bool kUiOnGpuDevice = false;
inline void* presentParent(SDL_Window*) { return nullptr; }
// No Linux a interface na GPU ainda nao existe: sem janela, o applyApi avisa e volta ao SDL.
struct PresentWindow {
  void* recreate(void*) { return nullptr; }
  void fit() {}
  void destroy() {}
};
}  // namespace editor
#endif
