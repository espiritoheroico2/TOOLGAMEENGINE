// ToolEngine - Teste unitario das primitivas C++23 com fallback C++20 (Processo 070, Plano 32 v2).
#include "test.hpp"
#include "tool/core/cpp23_compat.hpp"
#include "tool/core/sha256.hpp"
#include "tool/render/render_stats.hpp"

#include <memory>

using namespace tool;

TEST(cpp23_language_standard_macro) {
#if defined(TOOL_CXX23_ENABLED)
#if defined(_MSVC_LANG)
  CHECK(_MSVC_LANG > 202002L);
#else
  CHECK(__cplusplus >= 202302L);
#endif
#else
#if defined(_MSVC_LANG)
  CHECK(_MSVC_LANG >= 202002L);
#else
  CHECK(__cplusplus >= 202002L);
#endif
#endif
}

TEST(cpp23_byteswap_be32_roundtrip_and_sha256) {
  u8 buf[4] = {};
  storeBE32(buf, 0x01020304u);
  CHECK(buf[0] == 0x01 && buf[1] == 0x02 && buf[2] == 0x03 && buf[3] == 0x04);
  CHECK(loadBE32(buf) == 0x01020304u);
  const auto d = sha256(reinterpret_cast<const u8*>("abc"), 3);
  CHECK(toHex(d) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST(cpp23_to_underlying_enums) {
  enum class ByteEnum : u8 { A = 0, B = 7 };
  enum class WideEnum : u32 { X = 42u };
  CHECK(toUnderlying(ByteEnum::B) == 7);
  CHECK(toUnderlying(WideEnum::X) == 42u);
  CHECK(static_cast<std::size_t>(toUnderlying(render::RenderPassId::Count)) == render::kRenderPassCount);
}

TEST(cpp23_assume_and_unreachable_compile) {
  auto positiveDouble = [](int x) {
    TOOL_ASSUME(x > 0);
    return x * 2;
  };
  CHECK(positiveDouble(5) == 10);
  auto pick = [](int k) -> int {
    switch (k) {
      case 0: return 11;
      case 1: return 22;
      default: unreachable();
    }
  };
  CHECK(pick(0) == 11 && pick(1) == 22);
}

TEST(cpp23_move_only_fn) {
#if defined(__cpp_lib_move_only_function) && __cpp_lib_move_only_function >= 202110L
  auto ptr = std::make_unique<int>(30);
  MoveOnlyFn<int(int)> fn = [p = std::move(ptr)](int x) { return *p + x; };
  CHECK(fn(12) == 42);
#else
  MoveOnlyFn<int(int)> fn = [](int x) { return 30 + x; };
  CHECK(fn(12) == 42);
#endif
}

TEST(cpp23_flat_map_and_set) {
  FlatMap<u32, int> m;
  m[3] = 30;
  m[1] = 10;
  CHECK(m.size() == 2 && m.find(1)->second == 10 && m.find(3)->second == 30);
  FlatSet<u32> s;
  s.insert(7);
  s.insert(2);
  s.insert(7);
  CHECK(s.size() == 2 && s.contains(2) && s.contains(7));
}

TEST(cpp23_expected_and_stacktrace) {
  auto okVal = Expected<int, std::string>(42);
  auto errVal = Expected<int, std::string>(makeUnexpected(std::string("bad")));
  CHECK(okVal.has_value() && okVal.value() == 42);
  CHECK(!errVal.has_value() && errVal.error() == "bad");
  const std::string st = captureStacktrace();
#if !defined(__ANDROID__) && defined(__cpp_lib_stacktrace) && __cpp_lib_stacktrace >= 202011L
  CHECK(!st.empty());
#else
  CHECK(st.empty());
#endif
}
