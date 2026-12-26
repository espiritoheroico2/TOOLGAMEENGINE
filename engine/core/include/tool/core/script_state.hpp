// Variaveis de cada objeto em um script C++:
//   struct Vida { float hp = 30.0f; };
//   Vida& v = tool::state<Vida>(ctx);   // a deste objeto: nasce com os valores do struct e some com ele
// `static` no script e uma so para todos os objetos que usam o arquivo (a DLL e a mesma): serve para constante, nao para vida.
#pragma once
#include "tool/core/native_script_api.hpp"

#include <memory>
#include <unordered_map>

namespace tool {

template <class T> T& state(const ToolScriptCtx* ctx) {
  struct Slot { unsigned gen = 0; std::unique_ptr<T> value; };
  static std::unordered_map<unsigned, Slot> all;
  Slot& s = all[ctx->entityIndex];
  if (!s.value || s.gen != ctx->entityGen) {   // objeto novo no lugar de um apagado (ou um novo Play): estado novo
    s.value = std::make_unique<T>();
    s.gen = ctx->entityGen;
  }
  return *s.value;
}

}  // namespace tool
