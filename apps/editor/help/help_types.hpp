// Tipos da janela Help: um topico e a juncao de texto com exemplos.
// Marcacao simples: "# titulo", "- item", bloco ``` ... ``` = codigo (com botao Copiar), o resto = paragrafo.
// Os textos sao UTF-8 e o fonte NAO tem BOM: o MSVC copia os bytes (test_help_model.cpp confere).
#pragma once
#include <initializer_list>
#include <list>
#include <string>
#include <utility>
#include <vector>

namespace editor {

struct HelpTopic {
  const char* id;
  const char* group;
  const char* titleEn;
  const char* titlePt;
  const char* bodyEn;
  const char* bodyPt;
  const char* titleEs = nullptr;
  const char* bodyEs = nullptr;
};

// Junta pedacos de texto (prosa + exemplos) num unico corpo de topico, na ordem dada e sem separador extra.
// O resultado fica numa lista estavel: HelpTopic guarda const char*, que continua valido.
inline const char* joinHelp(std::initializer_list<const char*> parts) {
  static std::list<std::string> pool;
  std::string joined;
  for (const char* p : parts) joined += p;
  pool.push_back(std::move(joined));
  return pool.back().c_str();
}

}  // namespace editor
