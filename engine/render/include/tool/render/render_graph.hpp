// Render graph (plano 03, passo 3): cada passe declara o que le e o que escreve; compile() diz quais precisam rodar e
// quando cada imagem comeca e termina de ser usada. Conta pura, sem GPU e sem alocar: da para testar sem dispositivo.
// Os passes rodam na ordem em que foram declarados.
#pragma once
#include <array>

#include "tool/core/types.hpp"

namespace tool::render {

using ImageBit = u32;   // uma imagem = um bit; um conjunto de imagens = a soma dos bits

struct GraphPass {
  const char* name = "";
  ImageBit reads = 0;
  ImageBit writes = 0;   // escrita que limpa: o conteudo anterior da imagem se perde
  ImageBit keeps = 0;    // escrita que mistura por cima: precisa do conteudo anterior
};

class RenderGraph {
public:
  static constexpr u32 kMaxPasses = 32, kMaxImages = 32, kNoPass = ~0u;
  enum class Error : u8 { None, TooManyPasses, ReadsItsOutput, ReadsUnwritten };

  struct Plan {
    Error error = Error::None;
    u32 errorPass = kNoPass;
    u32 alive = 0;                                 // bit k = o passe k roda
    std::array<u32, kMaxImages> first{}, last{};   // primeiro e ultimo passe vivo que usa a imagem (kNoPass = ninguem)
    bool ok() const { return error == Error::None; }
    bool runs(u32 pass) const { return pass < kMaxPasses && (alive >> pass & 1u) != 0; }
  };

  void add(const GraphPass& p) {
    if (count_ < kMaxPasses) passes_[count_] = p;
    ++count_;   // acima do limite: compile() acusa
  }
  u32 size() const { return count_; }
  const GraphPass& pass(u32 k) const { return passes_[k]; }

  // imports: imagens que ja chegam prontas. outputs: imagens usadas depois do grafo.
  Plan compile(ImageBit imports, ImageBit outputs) const {
    Plan plan; plan.first.fill(kNoPass); plan.last.fill(kNoPass);
    auto fail = [&](Error e, u32 pass) { plan.error = e; plan.errorPass = pass; return plan; };
    if (count_ > kMaxPasses) return fail(Error::TooManyPasses, kMaxPasses);
    ImageBit ready = imports;
    for (u32 k = 0; k < count_; ++k) {
      const GraphPass& p = passes_[k];
      if ((p.reads & (p.writes | p.keeps)) || (p.writes & p.keeps)) return fail(Error::ReadsItsOutput, k);
      if ((p.reads | p.keeps) & ~ready) return fail(Error::ReadsUnwritten, k);
      ready |= p.writes;
    }
    // De tras para frente: so vive quem escreve algo que alguem ainda vai ler.
    ImageBit needed = outputs;
    for (u32 k = count_; k-- > 0;) {
      const GraphPass& p = passes_[k];
      if (!((p.writes | p.keeps) & needed)) continue;
      plan.alive |= 1u << k;
      needed = (needed & ~p.writes) | p.reads | p.keeps;
      for (u32 i = 0; i < kMaxImages; ++i) {
        if (!((p.reads | p.writes | p.keeps) >> i & 1u)) continue;
        plan.first[i] = k;
        if (plan.last[i] == kNoPass) plan.last[i] = k;
      }
    }
    return plan;
  }

private:
  std::array<GraphPass, kMaxPasses> passes_{};
  u32 count_ = 0;
};

}  // namespace tool::render
