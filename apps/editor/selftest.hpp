// ToolEngine Editor - autoteste sem janela: tool_editor --selftest
// Exercita o que o editor faz com cenas, assets, cameras, audio e luz global, numa pasta de projeto TEMPORARIA
// (nunca toca no seu Project/). Rodado pelo ctest como "editor_selftest". As partes ficam em selftest_*.cpp.
#pragma once
#include <functional>
#include <string>

namespace editor {

struct Editor;

// Verificacoes extras que dependem de codigo do main.cpp (linhas da janela Settings). O main.cpp registra aqui antes
// de rodar o selftest; runSelfTest chama no fim, com o mesmo Editor e o mesmo contador de checks.
using SelfTestCheck = std::function<void(bool, const char*)>;
std::function<void(Editor&, const SelfTestCheck&)>& selfTestExtra();

// Retorna 0 se tudo passou. `filter`: so as verificacoes cujo texto contem esse trecho (--selftest-filter).
int runSelfTest(const std::string& samplesDir, const std::string& filter = {});

} // namespace editor
