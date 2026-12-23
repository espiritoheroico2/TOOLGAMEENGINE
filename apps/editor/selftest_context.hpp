// O que as partes do autoteste compartilham. Na rodada completa elas usam o MESMO editor, em ordem; com --selftest-suite cada
// uma roda sozinha, num editor novo. Uma parte nao pode depender do que a anterior deixou.
#pragma once
#include "selftest.hpp"
#include "editor_state.hpp"
#include <string>
#include <system_error>

namespace editor {

struct SelfTestContext {
  Editor& ed;
  const fs::path tmp;              // projeto temporario; nunca o do usuario
  const std::string samplesDir;
  const SelfTestCheck check;
  std::error_code ec{};
};

void selfTestProject(SelfTestContext& t);
void selfTestPlay(SelfTestContext& t);
void selfTestWorld(SelfTestContext& t);
void selfTestRender(SelfTestContext& t);
void selfTestLight(SelfTestContext& t);
void selfTestRt(SelfTestContext& t);
void selfTestContent(SelfTestContext& t);

} // namespace editor
