// ToolEngine - Result<T, E> e tipo padronizado de erro para fronteiras entre subsistemas.
#pragma once

#include <cassert>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace tool {

enum class Subsystem {
  Core,
  Scene,
  Assets,
  Rhi,
  Render,
  Physics,
  Audio,
  Script,
  Editor,
  Ui
};

enum class ErrorCode {
  Ok = 0,
  InvalidArgument,
  NotFound,
  IoFailure,
  ParseFailure,
  UnsupportedVersion,
  RhiFailure,
  ValidationFailure,
  OutOfMemory,
  Internal
};

struct Error {
  Subsystem subsystem = Subsystem::Core;
  ErrorCode code = ErrorCode::Internal;
  std::string message;
};

template <typename T, typename E = Error>
class Result {
  static_assert(!std::is_reference_v<T>, "Result<T, E> does not support reference types");
  static_assert(!std::is_reference_v<E>, "Result<T, E> does not support reference error types");

 public:
  static Result Ok(T value) {
    return Result(std::in_place_index<0>, std::move(value));
  }

  static Result Err(E error) {
    return Result(std::in_place_index<1>, std::move(error));
  }

  [[nodiscard]] bool isOk() const noexcept { return storage_.index() == 0; }
  [[nodiscard]] bool isErr() const noexcept { return storage_.index() == 1; }
  explicit operator bool() const noexcept { return isOk(); }

  T& value() & {
    assert(isOk());
    return std::get<0>(storage_);
  }

  const T& value() const & {
    assert(isOk());
    return std::get<0>(storage_);
  }

  T&& value() && {
    assert(isOk());
    return std::get<0>(std::move(storage_));
  }

  const T&& value() const && {
    assert(isOk());
    return std::get<0>(std::move(storage_));
  }

  E& error() & {
    assert(isErr());
    return std::get<1>(storage_);
  }

  const E& error() const & {
    assert(isErr());
    return std::get<1>(storage_);
  }

  E&& error() && {
    assert(isErr());
    return std::get<1>(std::move(storage_));
  }

  const E&& error() const && {
    assert(isErr());
    return std::get<1>(std::move(storage_));
  }

  template <typename U>
  T valueOr(U&& fallback) const & {
    return isOk() ? std::get<0>(storage_) : static_cast<T>(std::forward<U>(fallback));
  }

  template <typename U>
  T valueOr(U&& fallback) && {
    return isOk() ? std::get<0>(std::move(storage_)) : static_cast<T>(std::forward<U>(fallback));
  }

 private:
  template <std::size_t I, typename Arg>
  explicit Result(std::in_place_index_t<I> idx, Arg&& arg)
      : storage_(idx, std::forward<Arg>(arg)) {}

  std::variant<T, E> storage_;
};

template <typename E>
class Result<void, E> {
  static_assert(!std::is_reference_v<E>, "Result<void, E> does not support reference error types");

 public:
  static Result Ok() noexcept { return Result(); }
  static Result Err(E error) { return Result(std::move(error)); }

  [[nodiscard]] bool isOk() const noexcept { return !error_.has_value(); }
  [[nodiscard]] bool isErr() const noexcept { return error_.has_value(); }
  explicit operator bool() const noexcept { return isOk(); }

  void value() const noexcept { assert(isOk()); }

  E& error() & {
    assert(isErr());
    return *error_;
  }

  const E& error() const & {
    assert(isErr());
    return *error_;
  }

  E&& error() && {
    assert(isErr());
    return std::move(*error_);
  }

  const E&& error() const && {
    assert(isErr());
    return std::move(*error_);
  }

 private:
  Result() noexcept = default;
  explicit Result(E error) : error_(std::move(error)) {}

  std::optional<E> error_;
};

}  // namespace tool
