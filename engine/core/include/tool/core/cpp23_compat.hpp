// ToolEngine - Primitivas C++23 com guardas de feature-test e fallback C++20 identico (Plano 32 v2, Etapa 2).
#pragma once
#include "tool/core/types.hpp"

#include <bit>
#include <cassert>
#include <cstring>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>

#if defined(__has_include) && __has_include(<flat_map>)
#include <flat_map>
#endif
#if defined(__has_include) && __has_include(<flat_set>)
#include <flat_set>
#endif
#if defined(__has_include) && __has_include(<expected>)
#include <expected>
#endif
#if !defined(__ANDROID__) && defined(__has_include) && __has_include(<stacktrace>)
#include <stacktrace>
#endif

namespace tool {

// ---- std::byteswap (<bit>) ----
inline u32 loadBE32(const u8* p) noexcept {
#if defined(__cpp_lib_byteswap) && __cpp_lib_byteswap >= 202110L
  u32 v = 0;
  std::memcpy(&v, p, sizeof(v));
  if constexpr (std::endian::native == std::endian::little) v = std::byteswap(v);
  return v;
#else
  return (static_cast<u32>(p[0]) << 24) | (static_cast<u32>(p[1]) << 16) |
         (static_cast<u32>(p[2]) << 8) | static_cast<u32>(p[3]);
#endif
}

inline void storeBE32(u8* p, u32 v) noexcept {
#if defined(__cpp_lib_byteswap) && __cpp_lib_byteswap >= 202110L
  if constexpr (std::endian::native == std::endian::little) v = std::byteswap(v);
  std::memcpy(p, &v, sizeof(v));
#else
  p[0] = static_cast<u8>(v >> 24);
  p[1] = static_cast<u8>(v >> 16);
  p[2] = static_cast<u8>(v >> 8);
  p[3] = static_cast<u8>(v);
#endif
}

// ---- std::to_underlying (<utility>) ----
template <class E>
constexpr auto toUnderlying(E e) noexcept {
#if defined(__cpp_lib_to_underlying) && __cpp_lib_to_underlying >= 202102L
  return std::to_underlying(e);
#else
  return static_cast<std::underlying_type_t<E>>(e);
#endif
}

// ---- std::unreachable() (<utility>) ----
[[noreturn]] inline void unreachable() noexcept {
#if defined(__cpp_lib_unreachable) && __cpp_lib_unreachable >= 202202L
  std::unreachable();
#elif defined(_MSC_VER)
  __assume(0);
#else
  __builtin_unreachable();
#endif
}

// ---- [[assume(expr)]] ----
// Em debug (TOOL_DEBUG_LEVEL >= 2), assert valida a invariante antes de informar o otimizador.
#if defined(TOOL_DEBUG_LEVEL) && TOOL_DEBUG_LEVEL >= 2
#define TOOL_ASSUME_CHECK(expr) assert(expr)
#else
#define TOOL_ASSUME_CHECK(expr) ((void)0)
#endif

#if defined(__has_cpp_attribute) && __has_cpp_attribute(assume) >= 202207L
#define TOOL_ASSUME(expr) do { TOOL_ASSUME_CHECK(expr); [[assume(expr)]]; } while (false)
#else
#define TOOL_ASSUME(expr) do { TOOL_ASSUME_CHECK(expr); } while (false)
#endif

// ---- std::move_only_function (<functional>) ----
#if defined(__cpp_lib_move_only_function) && __cpp_lib_move_only_function >= 202110L
template <class Sig>
using MoveOnlyFn = std::move_only_function<Sig>;
#else
template <class Sig>
using MoveOnlyFn = std::function<Sig>;
#endif

// ---- std::flat_map / std::flat_set (<flat_map>, <flat_set>) ----
#if defined(__cpp_lib_flat_map) && __cpp_lib_flat_map >= 202207L
template <class K, class V>
using FlatMap = std::flat_map<K, V>;
#else
template <class K, class V>
using FlatMap = std::unordered_map<K, V>;
#endif

#if defined(__cpp_lib_flat_set) && __cpp_lib_flat_set >= 202207L
template <class K>
using FlatSet = std::flat_set<K>;
#else
template <class K>
using FlatSet = std::unordered_set<K>;
#endif

// ---- std::expected<T, E> (<expected>) ----
#if defined(__cpp_lib_expected) && __cpp_lib_expected >= 202211L
template <class T, class E>
using Expected = std::expected<T, E>;
template <class E>
using Unexpected = std::unexpected<E>;
template <class E>
constexpr Unexpected<std::decay_t<E>> makeUnexpected(E&& e) { return std::unexpected(std::forward<E>(e)); }
#else
template <class E>
struct Unexpected {
  E value;
  explicit Unexpected(E v) : value(std::move(v)) {}
};
template <class E>
constexpr Unexpected<std::decay_t<E>> makeUnexpected(E&& e) { return Unexpected<std::decay_t<E>>(std::forward<E>(e)); }
template <class T, class E>
class Expected {
public:
  Expected(T v) : data_(std::in_place_index<0>, std::move(v)) {}
  Expected(Unexpected<E> u) : data_(std::in_place_index<1>, std::move(u.value)) {}
  bool has_value() const noexcept { return data_.index() == 0; }
  explicit operator bool() const noexcept { return has_value(); }
  T& value() & { return std::get<0>(data_); }
  const T& value() const& { return std::get<0>(data_); }
  T&& value() && { return std::get<0>(std::move(data_)); }
  E& error() & { return std::get<1>(data_); }
  const E& error() const& { return std::get<1>(data_); }
  T& operator*() & { return std::get<0>(data_); }
  const T& operator*() const& { return std::get<0>(data_); }
private:
  std::variant<T, E> data_;
};
#endif

// ---- std::stacktrace (<stacktrace>) ----
// Desligado no Android/NDK onde libc++ pode nao expor std::stacktrace completo.
inline std::string captureStacktrace() {
#if !defined(__ANDROID__) && defined(__cpp_lib_stacktrace) && __cpp_lib_stacktrace >= 202011L
  try {
    return std::to_string(std::stacktrace::current());
  } catch (const std::exception& e) {
    return std::string("<stacktrace indisponivel: ") + e.what() + ">";
  }
#else
  return {};
#endif
}

} // namespace tool
