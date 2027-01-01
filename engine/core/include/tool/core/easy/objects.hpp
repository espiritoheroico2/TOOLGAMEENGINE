// ToolEngine - sintaxe facil: achar objetos. Entra por tool/core/easy.hpp.
#pragma once
#include "tool/core/easy/base.hpp"

namespace tool {
// Objeto ligado numero index com a tag; falso quando acaba: for (int i = 0; auto o = tagged("Inimigo", i); ++i)
// Para muitos objetos prefira for (Object o : tagged("Inimigo")), que nao recomeca a busca a cada volta.
namespace detail {
inline bool isOn(const char* ref) {
  float on = 0.0f;
  return now->apiVersion < 11u || (now->getParam(now->host, ref, "active", &on) && on > 0.0f);
}
struct Tagged {
  const char* tag;
  struct It {
    const char* tag;
    int raw;
    Object at;
    void seek() {
      for (;; ++raw) {
        const char* ref = now->findByTag(now->host, tag, raw);
        char copy[Object::kNameSize];   // o texto da busca so vale ate a proxima chamada
        snprintf(copy, sizeof copy, "%s", ref ? ref : "");
        if (copy[0] && !isOn(copy)) continue;
        at = Object(now, copy);
        return;
      }
    }
    Object operator*() const { return at; }
    It& operator++() { ++raw; seek(); return *this; }
    bool operator!=(int) const { return static_cast<bool>(at); }
  };
  It begin() const { It i{tag, 0, Object(now, "")}; i.seek(); return i; }
  int end() const { return 0; }
};
}  // namespace detail
// Copia de um objeto da cena, que pode ficar desligado servindo de molde. A copia ja aceita comandos.
inline Object spawn(const char* mold) {
  return Object(detail::now, detail::now->apiVersion >= 16u ? detail::now->spawn(detail::now->host, mold, nullptr) : "");
}
inline Object spawn(const char* mold, Point at) {
  const float p[3] = {at.x, at.y, at.z};
  return Object(detail::now, detail::now->apiVersion >= 16u ? detail::now->spawn(detail::now->host, mold, p) : "");
}
inline detail::Tagged tagged(const char* tag) { return {tag}; }
inline Object tagged(const char* tag, int index) {
  for (Object o : tagged(tag)) if (index-- == 0) return o;
  return Object(detail::now, "");
}
}  // namespace tool
