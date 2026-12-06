// Cache LRU pequeno de alvos por tamanho (docs/planos/62, Q-006). Scene e Game renderizam em tamanhos diferentes no mesmo
// quadro; um alvo de slot unico era destruido e recriado a cada troca de vista. Aqui cada (largura, altura, tag) guarda o seu,
// e so o menos usado e liberado quando as N entradas se esgotam. Logica pura: quem cria/libera a textura entra por lambda.
#pragma once

#include <cstdint>

namespace tool::render {

template <class H, unsigned N = 3>
class SizeLru {
 public:
  // Devolve o alvo de (w, h, tag); cria com make() se nao houver. Se make() devolver nulo, nada e guardado.
  // drop(H) recebe o alvo expulso (o menos recente) quando as N entradas estao cheias.
  template <class Make, class Drop>
  H get(std::uint32_t w, std::uint32_t h, std::uint32_t tag, Make&& make, Drop&& drop) {
    ++tick_;
    E* victim = &e_[0];
    for (E& e : e_) {
      if (e.used && e.w == w && e.h == h && e.tag == tag) { e.tick = tick_; return e.v; }
      if (!e.used) victim = &e;                                        // vaga livre vence
      else if (victim->used && e.tick < victim->tick) victim = &e;     // senao o menos recente
    }
    H t = make();
    if (t.isNull()) return t;
    ++creates_;
    if (victim->used) drop(victim->v);
    *victim = E{true, w, h, tag, tick_, t};
    return t;
  }
  // Libera todas as entradas (release do renderer).
  template <class Drop>
  void clear(Drop&& drop) { for (E& e : e_) { if (e.used) drop(e.v); e = E{}; } }
  std::uint64_t creates() const { return creates_; }   // total de alvos criados (estavel = 0 novos por quadro)

 private:
  struct E { bool used = false; std::uint32_t w = 0, h = 0, tag = 0; std::uint64_t tick = 0; H v{}; };
  E e_[N];
  std::uint64_t tick_ = 0, creates_ = 0;
};

}  // namespace tool::render
