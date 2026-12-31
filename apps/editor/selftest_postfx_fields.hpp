// Autoteste do editor: os campos da lista unica do pos-processamento vao e voltam do arquivo.
#pragma once
#include "postfx_fields.hpp"
#include "scene_json.hpp"
#include "selftest_context.hpp"

#include <cmath>
#include <string>

namespace editor {

inline void checkPostFxFieldsSaved(const SelfTestCheck& check) {
  tool::PostFx all;
  for (const PostFxField& f : kPostFxFields) f.at(all) = f.lo + (f.hi - f.lo) * 0.3f;
  const tool::PostFx back = ser::readPostFx(ser::postFx(all));
  bool same = true;
  for (const PostFxField& f : kPostFxFields) same = same && std::abs(postFxValue(f, back) - postFxValue(f, all)) < 1e-5f;
  check(same, "every colour grading field survives saving");
  check(ser::postFx(tool::PostFx{}).dump().find("gain") == std::string::npos, "a scene without colour grading keeps the old file format");
  tool::Json old = ser::postFx(tool::PostFx{}), tint = tool::Json::array();
  for (int k = 0; k < 3; ++k) tint.push(1.0);
  old.set("tint", tint);
  check(ser::readPostFx(old).tint[3] == 1.f, "old post-process tint without alpha loads with alpha 1");
}

}  // namespace editor
