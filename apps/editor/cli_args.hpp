// Leitura basica da linha de comando do editor: flags de presenca e flags com valor.
// Separado de main.cpp para que cada grupo de opcoes (bench_cli.hpp e outros) use as mesmas regras.
#pragma once

#include <cstring>

// Verdadeiro se a flag aparece na linha de comando (com ou sem valor depois).
inline bool hasFlag(int argc, char** argv, const char* flag) {
  for (int i = 1; i < argc; ++i) if (std::strcmp(argv[i], flag) == 0) return true;
  return false;
}

// Valor do ultimo "flag valor" da linha de comando (nullptr se a flag nao existir ou nao tiver valor).
inline const char* argValue(int argc, char** argv, const char* flag) {
  const char* value = nullptr;
  for (int i = 1; i + 1 < argc; ++i) if (std::strcmp(argv[i], flag) == 0) value = argv[i + 1];
  return value;
}
