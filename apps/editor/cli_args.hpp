// Leitura basica da linha de comando do editor: flags de presenca e flags com valor.
// Separado de main.cpp para que cada grupo de opcoes (bench_cli.hpp e outros) use as mesmas regras.
#pragma once

#include <cstring>

// Verdadeiro se a flag aparece na linha de comando (com ou sem valor depois).
inline bool hasFlag(int argc, char** argv, const char* flag) {
  for (int i = 1; i < argc; ++i) if (std::strcmp(argv[i], flag) == 0) return true;
  return false;
}

// Valor do ultimo "flag valor" ou "flag=valor" da linha de comando (nullptr se a flag nao existir ou nao tiver valor).
inline const char* argValue(int argc, char** argv, const char* flag) {
  const char* value = nullptr;
  const std::size_t n = std::strlen(flag);
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], flag) == 0 && i + 1 < argc) value = argv[i + 1];
    else if (std::strncmp(argv[i], flag, n) == 0 && argv[i][n] == '=') value = argv[i] + n + 1;
  }
  return value;
}
