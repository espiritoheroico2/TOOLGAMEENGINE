#pragma once

// Cadeado do editor: uma pergunta so para todas as janelas. O filho HERDA o cadeado do pai: ele esta trancado se ele
// ou qualquer pai tiver o componente Locked. Nada e copiado para os filhos, entao destrancar o pai devolve cada
// filho ao estado que ele ja tinha.
// Exemplo: Carro (trancado) > Porta > Macaneta. A Porta e a Macaneta nao se movem nem se apagam; ao destrancar o
// Carro, so continua trancado quem tinha o proprio cadeado.
// So leitura: nao sobe a versao de nenhum componente (os caches por versao continuam valendo).

#include "components.hpp"

#include <cstdint>

namespace editor {

// De onde vem o cadeado: do proprio objeto, de um pai, ou de lugar nenhum. O proprio tem prioridade.
enum class LockSource : std::uint8_t { None, Own, Parent };

inline constexpr int kLockMaxDepth = 256;   // corta ciclo de pais numa cena corrompida

inline LockSource lockSource(const tool::World& w, tool::Entity e) {
  if (!w.alive(e) || w.count<Locked>() == 0) return LockSource::None;   // cena sem cadeado: nao sobe a arvore
  if (w.has<Locked>(e)) return LockSource::Own;
  tool::Entity cur = e;
  for (int depth = 0; depth < kLockMaxDepth; ++depth) {
    const Parent* p = w.get<Parent>(cur);
    if (!p || !w.alive(p->e)) return LockSource::None;
    cur = p->e;
    if (w.has<Locked>(cur)) return LockSource::Parent;
  }
  return LockSource::None;
}

inline bool isLocked(const tool::World& w, tool::Entity e) { return lockSource(w, e) != LockSource::None; }

}  // namespace editor
