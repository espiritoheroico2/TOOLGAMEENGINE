// Resumo final padrao dos testes do editor: uma unica mensagem e um unico codigo de saida.
// Cada teste conta as falhas (gFailures) e termina com: return editor::tests::finish(gFailures);
// Antes cada arquivo imprimia a propria frase ("HA FALHAS", "HOUVE FALHAS", "COM FALHAS"...).
#pragma once

#include <cstdio>

namespace editor::tests {

// Imprime o resultado e devolve o codigo de saida do processo (0 = todas as verificacoes passaram).
inline int finish(int failures) {
  std::printf("%s (%d falha(s))\n", failures == 0 ? "TODOS OS TESTES PASSARAM" : "HA FALHAS", failures);
  return failures == 0 ? 0 : 1;
}

} // namespace editor::tests
