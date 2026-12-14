// ToolEngine Editor - Historico granular de comandos (Undo/Redo, coalescencia por mergeKey e transacoes).
#pragma once

#include "tool/core/handle.hpp"
#include "tool/core/result.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace editor {

struct ICommand {
  virtual ~ICommand() = default;
  virtual const char* id() const = 0;
  virtual std::string description() const = 0;
  virtual std::uint64_t mergeKey() const { return 0; }
  virtual bool canMergeWith(const ICommand&) const { return false; }
  virtual void mergeWith(const ICommand&) {}
  virtual std::size_t memoryBytes() const = 0;
  virtual tool::Result<void> execute() = 0;
  virtual tool::Result<void> undo() = 0;
};

struct TransformValue {
  std::array<float, 3> pos{0.f, 0.f, 0.f};
  std::array<float, 3> rot{0.f, 0.f, 0.f};
  std::array<float, 3> scale{1.f, 1.f, 1.f};
};

// Comando delta de Transform para adocao pelo Inspector e Gizmos (coalesce por entidade + mergeKey).
class TransformDeltaCmd final : public ICommand {
 public:
  using ApplyFn = std::function<tool::Result<void>(tool::Handle, const TransformValue&)>;

  TransformDeltaCmd(tool::Handle entity,
                    TransformValue before,
                    TransformValue after,
                    ApplyFn applyFn,
                    std::uint64_t mergeKey = 0,
                    std::string description = "Transform")
      : entity_(entity),
        before_(before),
        after_(after),
        apply_(std::move(applyFn)),
        mergeKey_(mergeKey),
        description_(std::move(description)) {}

  tool::Handle entity() const noexcept { return entity_; }
  const TransformValue& before() const noexcept { return before_; }
  const TransformValue& after() const noexcept { return after_; }

  const char* id() const override { return "editor.transform_delta"; }
  std::string description() const override { return description_; }
  std::uint64_t mergeKey() const override { return mergeKey_; }

  bool canMergeWith(const ICommand& other) const override {
    if (mergeKey_ == 0 || other.mergeKey() != mergeKey_) return false;
    const auto* rhs = dynamic_cast<const TransformDeltaCmd*>(&other);
    return rhs != nullptr && rhs->entity_ == entity_;
  }

  void mergeWith(const ICommand& other) override {
    const auto& rhs = static_cast<const TransformDeltaCmd&>(other);
    after_ = rhs.after_;
    if (!rhs.description_.empty()) description_ = rhs.description_;
  }

  std::size_t memoryBytes() const override {
    return sizeof(*this) + description_.capacity();
  }

  tool::Result<void> execute() override {
    if (!apply_) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::InvalidArgument, "TransformDeltaCmd missing apply callback"});
    }
    return apply_(entity_, after_);
  }

  tool::Result<void> undo() override {
    if (!apply_) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::InvalidArgument, "TransformDeltaCmd missing apply callback"});
    }
    return apply_(entity_, before_);
  }

 private:
  tool::Handle entity_{};
  TransformValue before_{};
  TransformValue after_{};
  ApplyFn apply_;
  std::uint64_t mergeKey_ = 0;
  std::string description_;
};

// Comando composto para agrupar multiplas operacoes (ou transacoes) em um unico passo de Undo/Redo.
class CompositeCmd final : public ICommand {
 public:
  explicit CompositeCmd(std::string description,
                        std::vector<std::unique_ptr<ICommand>> commands = {})
      : description_(std::move(description)), commands_(std::move(commands)) {}

  void add(std::unique_ptr<ICommand> cmd) {
    if (cmd) commands_.push_back(std::move(cmd));
  }

  bool empty() const noexcept { return commands_.empty(); }
  std::size_t size() const noexcept { return commands_.size(); }

  const char* id() const override { return "editor.composite"; }
  std::string description() const override { return description_; }

  std::size_t memoryBytes() const override {
    std::size_t bytes = sizeof(*this) + description_.capacity() +
                        commands_.capacity() * sizeof(std::unique_ptr<ICommand>);
    for (const auto& c : commands_) {
      if (c) bytes += c->memoryBytes();
    }
    return bytes;
  }

  tool::Result<void> execute() override {
    for (std::size_t i = 0; i < commands_.size(); ++i) {
      auto r = commands_[i]->execute();
      if (r.isErr()) {
        for (std::size_t j = i; j > 0; --j) {
          (void)commands_[j - 1]->undo();
        }
        return r;
      }
    }
    return tool::Result<void>::Ok();
  }

  tool::Result<void> undo() override {
    tool::Result<void> firstErr = tool::Result<void>::Ok();
    for (std::size_t i = commands_.size(); i > 0; --i) {
      auto r = commands_[i - 1]->undo();
      if (r.isErr() && firstErr.isOk()) firstErr = std::move(r);
    }
    return firstErr;
  }

 private:
  std::string description_;
  std::vector<std::unique_ptr<ICommand>> commands_;
};

class CommandHistory {
 public:
  static constexpr std::size_t kDefaultMaxSteps = 100;
  static constexpr std::size_t kDefaultMaxBytes = 16u << 20;

  explicit CommandHistory(std::size_t maxSteps = kDefaultMaxSteps,
                          std::size_t maxBytes = kDefaultMaxBytes) noexcept
      : maxSteps_(maxSteps), maxBytes_(maxBytes) {}

  tool::Result<void> pushAndExecute(std::unique_ptr<ICommand> cmd) {
    if (!cmd) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::InvalidArgument, "CommandHistory::pushAndExecute null command"});
    }
    auto res = cmd->execute();
    if (res.isErr()) return res;
    return recordExecuted(std::move(cmd));
  }

  tool::Result<void> pushExecuted(std::unique_ptr<ICommand> cmd) {
    if (!cmd) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::InvalidArgument, "CommandHistory::pushExecuted null command"});
    }
    return recordExecuted(std::move(cmd));
  }

  tool::Result<void> undo() {
    if (!txStack_.empty()) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::ValidationFailure, "Cannot undo during active transaction"});
    }
    if (undo_.empty()) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::NotFound, "Nothing to undo"});
    }
    Entry entry = std::move(undo_.back());
    const std::size_t oldBytes = entry.cmd->memoryBytes();
    auto res = entry.cmd->undo();
    const std::size_t newBytes = entry.cmd->memoryBytes();
    totalBytes_ = (totalBytes_ >= oldBytes ? totalBytes_ - oldBytes : 0) + newBytes;
    if (res.isErr()) {
      undo_.back() = std::move(entry);
      return res;
    }
    undo_.pop_back();
    redo_.push_back(std::move(entry));
    ++currentEpoch_;
    return tool::Result<void>::Ok();
  }

  tool::Result<void> redo() {
    if (!txStack_.empty()) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::ValidationFailure, "Cannot redo during active transaction"});
    }
    if (redo_.empty()) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::NotFound, "Nothing to redo"});
    }
    Entry entry = std::move(redo_.back());
    const std::size_t oldBytes = entry.cmd->memoryBytes();
    auto res = entry.cmd->execute();
    const std::size_t newBytes = entry.cmd->memoryBytes();
    totalBytes_ = (totalBytes_ >= oldBytes ? totalBytes_ - oldBytes : 0) + newBytes;
    if (res.isErr()) {
      redo_.back() = std::move(entry);
      return res;
    }
    redo_.pop_back();
    undo_.push_back(std::move(entry));
    ++currentEpoch_;
    trim();
    return tool::Result<void>::Ok();
  }

  void beginGesture() noexcept { ++currentEpoch_; }
  void endGesture() noexcept { ++currentEpoch_; }

  void BeginTransaction(std::string desc) {
    txStack_.push_back(PendingTx{std::move(desc), {}});
  }

  tool::Result<void> CommitTransaction() {
    if (txStack_.empty()) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::InvalidArgument, "No active transaction to commit"});
    }
    PendingTx tx = std::move(txStack_.back());
    txStack_.pop_back();
    if (tx.commands.empty()) return tool::Result<void>::Ok();

    std::size_t subBytes = 0;
    std::vector<std::unique_ptr<ICommand>> wrapped;
    wrapped.reserve(tx.commands.size());
    for (auto& entry : tx.commands) {
      subBytes += entry.cmd->memoryBytes();
      wrapped.push_back(std::move(entry.cmd));
    }
    totalBytes_ -= std::min(totalBytes_, subBytes);

    std::unique_ptr<ICommand> committed;
    if (wrapped.size() == 1 && tx.description.empty()) {
      committed = std::move(wrapped.front());
    } else {
      std::string desc = std::move(tx.description);
      if (desc.empty()) desc = wrapped.front()->description();
      committed = std::make_unique<CompositeCmd>(std::move(desc), std::move(wrapped));
    }
    ++currentEpoch_;
    return recordExecuted(std::move(committed));
  }

  tool::Result<void> CancelTransaction() {
    if (txStack_.empty()) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::InvalidArgument, "No active transaction to cancel"});
    }
    PendingTx tx = std::move(txStack_.back());
    txStack_.pop_back();

    tool::Result<void> firstErr = tool::Result<void>::Ok();
    for (std::size_t i = tx.commands.size(); i > 0; --i) {
      auto& cmd = tx.commands[i - 1].cmd;
      totalBytes_ -= std::min(totalBytes_, cmd->memoryBytes());
      auto r = cmd->undo();
      if (r.isErr() && firstErr.isOk()) firstErr = std::move(r);
    }
    ++currentEpoch_;
    return firstErr;
  }

  bool inTransaction() const noexcept { return !txStack_.empty(); }
  bool canUndo() const noexcept { return txStack_.empty() && !undo_.empty(); }
  bool canRedo() const noexcept { return txStack_.empty() && !redo_.empty(); }

  std::string undoDescription() const {
    return undo_.empty() ? std::string{} : undo_.back().cmd->description();
  }

  std::string redoDescription() const {
    return redo_.empty() ? std::string{} : redo_.back().cmd->description();
  }

  std::size_t count() const noexcept { return undo_.size(); }
  std::size_t redoCount() const noexcept { return redo_.size(); }
  std::size_t totalBytes() const noexcept { return totalBytes_; }

  void clear() noexcept {
    undo_.clear();
    redo_.clear();
    txStack_.clear();
    totalBytes_ = 0;
    ++currentEpoch_;
  }

 private:
  struct Entry {
    std::unique_ptr<ICommand> cmd;
    std::uint64_t epoch = 0;
  };

  struct PendingTx {
    std::string description;
    std::vector<Entry> commands;
  };

  void clearRedo() noexcept {
    for (const auto& entry : redo_) {
      totalBytes_ -= std::min(totalBytes_, entry.cmd->memoryBytes());
    }
    redo_.clear();
  }

  template <typename Container>
  bool tryCoalesce(Container& target, const std::unique_ptr<ICommand>& cmd) {
    if (target.empty() || cmd->mergeKey() == 0) return false;
    Entry& prev = target.back();
    if (prev.epoch != currentEpoch_ ||
        prev.cmd->mergeKey() != cmd->mergeKey() ||
        !prev.cmd->canMergeWith(*cmd)) {
      return false;
    }
    const std::size_t oldBytes = prev.cmd->memoryBytes();
    prev.cmd->mergeWith(*cmd);
    const std::size_t newBytes = prev.cmd->memoryBytes();
    totalBytes_ = (totalBytes_ >= oldBytes ? totalBytes_ - oldBytes : 0) + newBytes;
    return true;
  }

  tool::Result<void> recordExecuted(std::unique_ptr<ICommand> cmd) {
    if (!txStack_.empty()) {
      auto& txCmds = txStack_.back().commands;
      if (!tryCoalesce(txCmds, cmd)) {
        totalBytes_ += cmd->memoryBytes();
        txCmds.push_back(Entry{std::move(cmd), currentEpoch_});
      }
      return tool::Result<void>::Ok();
    }

    clearRedo();
    if (!tryCoalesce(undo_, cmd)) {
      totalBytes_ += cmd->memoryBytes();
      undo_.push_back(Entry{std::move(cmd), currentEpoch_});
    }
    trim();
    return tool::Result<void>::Ok();
  }

  void trim() {
    while (undo_.size() > maxSteps_ || (totalBytes_ > maxBytes_ && !undo_.empty())) {
      const std::size_t frontBytes = undo_.front().cmd->memoryBytes();
      totalBytes_ -= std::min(totalBytes_, frontBytes);
      undo_.pop_front();
    }
  }

  std::size_t maxSteps_ = kDefaultMaxSteps;
  std::size_t maxBytes_ = kDefaultMaxBytes;
  std::deque<Entry> undo_;
  std::vector<Entry> redo_;
  std::vector<PendingTx> txStack_;
  std::size_t totalBytes_ = 0;
  std::uint64_t currentEpoch_ = 1;
};

}  // namespace editor
