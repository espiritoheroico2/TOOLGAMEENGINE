// Tira a thread principal de dentro de um script que nao volta, sem fechar o editor (BUG-018).
//
// A thread e pausada so para olhar onde ela esta. Se estiver no codigo da DLL do script, liga-se o passo unico do
// processador: a proxima instrucao gera EXCEPTION_SINGLE_STEP, que o SEH em volta da chamada (script_host.hpp) ja contem,
// como qualquer falha do script. Fora da DLL (engine, Windows, alocador) nada e feito: ali pode haver trava tomada.
// Entre pausar e soltar nao se aloca nem se trava nada: a thread pausada pode ser a dona da trava.
#pragma once
namespace editor {
// Fora do bloco do Windows: script_host.hpp compara com ele em toda plataforma.
inline constexpr unsigned long kScriptInterruptCode = 0x80000004UL;   // EXCEPTION_SINGLE_STEP
}
#if defined(_WIN32) && defined(_M_X64)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>

namespace editor {

static_assert(kScriptInterruptCode == EXCEPTION_SINGLE_STEP);

class ScriptInterrupt {
public:
  ScriptInterrupt() = default;
  ~ScriptInterrupt() { if (thread_) CloseHandle(thread_); }
  ScriptInterrupt(const ScriptInterrupt&) = delete;
  ScriptInterrupt& operator=(const ScriptInterrupt&) = delete;

  // Na thread que roda os scripts.
  void bindCurrentThread() {
    if (thread_) CloseHandle(thread_);
    thread_ = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, GetCurrentThreadId());
  }

  struct Range { std::uintptr_t begin = 0, end = 0; };
  static Range moduleOf(const void* fn) {
    HMODULE m = nullptr;
    if (!fn || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(fn), &m)) return {};
    const auto base = reinterpret_cast<std::uintptr_t>(m);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + static_cast<std::uintptr_t>(dos->e_lfanew));
    return {base, base + nt->OptionalHeader.SizeOfImage};
  }

  // Uma tentativa. true = a thread estava no script e vai parar na proxima instrucao.
  bool tryOnce(const Range& script) const {
    if (!thread_ || SuspendThread(thread_) == static_cast<DWORD>(-1)) return false;
    CONTEXT c;
    c.ContextFlags = CONTEXT_CONTROL;
    bool hit = GetThreadContext(thread_, &c) && c.Rip >= script.begin && c.Rip < script.end;
    if (hit) {
      c.EFlags |= 0x100;   // TF
      hit = SetThreadContext(thread_, &c) != 0;
    }
    ResumeThread(thread_);
    return hit;
  }

private:
  HANDLE thread_ = nullptr;
};

}  // namespace editor
#else
namespace editor {
class ScriptInterrupt {   // sem suporte nesta plataforma: o vigia so avisa
public:
  struct Range {};
  void bindCurrentThread() {}
  static Range moduleOf(const void*) { return {}; }
  bool tryOnce(const Range&) const { return false; }
};
}  // namespace editor
#endif
