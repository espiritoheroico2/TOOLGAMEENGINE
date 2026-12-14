// Testes unitarios da Fundacao Core (Plano 01): Result<T,E>, CommandHistory, TransformDeltaCmd, CompositeCmd e ActionRegistry.
#include "action_registry.hpp"
#include "command_history.hpp"
#include "tests/test_summary.hpp"
#include "tool/core/result.hpp"

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    ++gFailures;
    std::printf("FALHOU: %s\n", what);
  }
}

class SetIntCmd final : public editor::ICommand {
 public:
  SetIntCmd(int& target,
            int nextValue,
            std::string desc,
            std::uint64_t key = 0,
            std::size_t bytes = 64,
            bool failExecute = false,
            std::vector<int>* log = nullptr)
      : target_(target),
        prevValue_(target),
        nextValue_(nextValue),
        desc_(std::move(desc)),
        key_(key),
        bytes_(bytes),
        failExecute_(failExecute),
        log_(log) {}

  const char* id() const override { return "test.set_int"; }
  std::string description() const override { return desc_; }
  std::uint64_t mergeKey() const override { return key_; }
  bool canMergeWith(const ICommand& other) const override {
    if (key_ == 0 || other.mergeKey() != key_) return false;
    const auto* rhs = dynamic_cast<const SetIntCmd*>(&other);
    return rhs != nullptr && &rhs->target_ == &target_;
  }
  void mergeWith(const ICommand& other) override {
    const auto& rhs = static_cast<const SetIntCmd&>(other);
    nextValue_ = rhs.nextValue_;
    desc_ = rhs.desc_;
  }
  std::size_t memoryBytes() const override { return bytes_; }

  tool::Result<void> execute() override {
    if (failExecute_) {
      return tool::Result<void>::Err(
          {tool::Subsystem::Editor, tool::ErrorCode::ValidationFailure, "forced execute failure"});
    }
    prevValue_ = target_;
    target_ = nextValue_;
    if (log_) log_->push_back(nextValue_);
    return tool::Result<void>::Ok();
  }

  tool::Result<void> undo() override {
    target_ = prevValue_;
    if (log_) log_->push_back(-prevValue_);
    return tool::Result<void>::Ok();
  }

 private:
  int& target_;
  int prevValue_ = 0;
  int nextValue_ = 0;
  std::string desc_;
  std::uint64_t key_ = 0;
  std::size_t bytes_ = 64;
  bool failExecute_ = false;
  std::vector<int>* log_ = nullptr;
};

bool nearEq(float a, float b) {
  return std::fabs(a - b) < 1e-5f;
}

}  // namespace

int main() {
  // 1) tool::Result<T, E> e tool::Result<void, E>.
  {
    const auto okInt = tool::Result<int>::Ok(42);
    Check(okInt.isOk() && !okInt.isErr() && static_cast<bool>(okInt), "Result<int>::Ok flags");
    Check(okInt.value() == 42 && okInt.valueOr(7) == 42, "Result<int>::Ok value and valueOr");

    const auto errInt = tool::Result<int>::Err(
        {tool::Subsystem::Assets, tool::ErrorCode::NotFound, "mesh not found"});
    Check(!errInt.isOk() && errInt.isErr() && !static_cast<bool>(errInt), "Result<int>::Err flags");
    Check(errInt.error().subsystem == tool::Subsystem::Assets &&
              errInt.error().code == tool::ErrorCode::NotFound &&
              errInt.error().message == "mesh not found",
          "Result<int>::Err payload");
    Check(errInt.valueOr(99) == 99, "Result<int>::Err valueOr fallback");

    const auto okVoid = tool::Result<void>::Ok();
    Check(okVoid.isOk() && !okVoid.isErr(), "Result<void>::Ok");
    okVoid.value();

    const auto errVoid = tool::Result<void>::Err(
        {tool::Subsystem::Editor, tool::ErrorCode::IoFailure, "write failed"});
    Check(errVoid.isErr() && errVoid.error().code == tool::ErrorCode::IoFailure, "Result<void>::Err");

    const auto sameTypeOk = tool::Result<std::string, std::string>::Ok("good");
    const auto sameTypeErr = tool::Result<std::string, std::string>::Err("bad");
    Check(sameTypeOk.isOk() && sameTypeOk.value() == "good" &&
              sameTypeErr.isErr() && sameTypeErr.error() == "bad",
          "Result<T, T> with identical value and error types");
  }

  // 2) CommandHistory: pushAndExecute, pushExecuted, undo, redo, branch clear, failure guard.
  {
    editor::CommandHistory hist;
    Check(!hist.canUndo() && !hist.canRedo() && hist.count() == 0 && hist.totalBytes() == 0,
          "CommandHistory starts empty");
    Check(hist.undo().isErr() && hist.redo().isErr(), "undo/redo on empty history returns Err");

    int val = 10;
    auto failRes = hist.pushAndExecute(std::make_unique<SetIntCmd>(val, 20, "Fail", 0, 64, true));
    Check(failRes.isErr() && val == 10 && hist.count() == 0,
          "failed pushAndExecute does not mutate history");

    Check(hist.pushAndExecute(std::make_unique<SetIntCmd>(val, 20, "Set 20")).isOk(), "pushAndExecute 20");
    Check(val == 20 && hist.count() == 1 && hist.canUndo() && !hist.canRedo(), "state after first push");
    Check(hist.undoDescription() == "Set 20" && hist.redoDescription().empty(), "undoDescription matches");

    // Simula comando ja executado antes do registro.
    val = 35;
    auto preCmd = std::make_unique<SetIntCmd>(val, 35, "Already 35");
    // Ajuste manual: como val ja e 35, criamos um comando com estado anterior conhecido via execute normal.
    val = 20;
    auto cmd2 = std::make_unique<SetIntCmd>(val, 35, "Pre-executed 35");
    Check(cmd2->execute().isOk() && val == 35, "manual execute sets 35");
    Check(hist.pushExecuted(std::move(cmd2)).isOk() && hist.count() == 2, "pushExecuted records step");

    Check(hist.undo().isOk() && val == 20 && hist.count() == 1 && hist.canRedo(), "undo #1 reverts to 20");
    Check(hist.redoDescription() == "Pre-executed 35", "redoDescription matches");
    Check(hist.undo().isOk() && val == 10 && hist.count() == 0 && !hist.canUndo(), "undo #2 reverts to 10");
    Check(hist.redo().isOk() && val == 20 && hist.count() == 1, "redo #1 restores 20");

    // Novo push limpa a pilha de redo.
    Check(hist.pushAndExecute(std::make_unique<SetIntCmd>(val, 99, "Set 99")).isOk(), "branch push 99");
    Check(!hist.canRedo() && val == 99 && hist.count() == 2, "new push clears redo branch");

    hist.clear();
    Check(hist.count() == 0 && hist.totalBytes() == 0 && !hist.canUndo() && !hist.canRedo(), "clear resets history");
  }

  // 3) Limites maxSteps e maxBytes.
  {
    Check(editor::CommandHistory::kDefaultMaxSteps == 100 &&
              editor::CommandHistory::kDefaultMaxBytes == (16u << 20),
          "default CommandHistory limits match spec");

    editor::CommandHistory stepCap(3, 1024);
    int v = 0;
    for (int i = 1; i <= 5; ++i) {
      Check(stepCap.pushAndExecute(std::make_unique<SetIntCmd>(v, i, "step", 0, 32)).isOk(), "stepCap push");
    }
    Check(stepCap.count() == 3 && stepCap.totalBytes() == 96, "maxSteps=3 trims oldest entries");

    editor::CommandHistory byteCap(100, 150);
    for (int i = 1; i <= 4; ++i) {
      Check(byteCap.pushAndExecute(std::make_unique<SetIntCmd>(v, i, "bytes", 0, 64)).isOk(), "byteCap push");
    }
    Check(byteCap.count() == 2 && byteCap.totalBytes() == 128, "maxBytes=150 keeps at most 2x64B entries");
  }

  // 4) Coalescencia por mergeKey (slider continuo e TransformDeltaCmd + gesture epoch).
  {
    editor::CommandHistory hist;
    tool::Handle entity{7u, 1u};
    editor::TransformValue current{};
    auto applyTransform = [&](tool::Handle h, const editor::TransformValue& tv) -> tool::Result<void> {
      if (h != entity) {
        return tool::Result<void>::Err({tool::Subsystem::Scene, tool::ErrorCode::NotFound, "unknown entity"});
      }
      current = tv;
      return tool::Result<void>::Ok();
    };

    // Slider continuo sem beginGesture explicito: coalesce direto em 1 passo de Undo.
    constexpr std::uint64_t kSliderPosX = 0x1001ull;
    for (int step = 1; step <= 5; ++step) {
      editor::TransformValue before = current;
      editor::TransformValue after = current;
      after.pos[0] = static_cast<float>(step) * 2.0f;
      Check(hist.pushAndExecute(std::make_unique<editor::TransformDeltaCmd>(
                    entity, before, after, applyTransform, kSliderPosX, "Move X"))
                .isOk(),
            "continuous slider TransformDeltaCmd");
    }
    Check(hist.count() == 1 && nearEq(current.pos[0], 10.0f),
          "5 consecutive slider updates coalesce into 1 Undo step");

    // Novo gesto com o MESMO mergeKey apos endGesture() cria um segundo passo de Undo.
    hist.endGesture();
    {
      editor::TransformValue before = current;
      editor::TransformValue after = current;
      after.pos[0] = 25.0f;
      Check(hist.pushAndExecute(std::make_unique<editor::TransformDeltaCmd>(
                    entity, before, after, applyTransform, kSliderPosX, "Move X 2"))
                .isOk(),
            "post-gesture TransformDeltaCmd");
    }
    Check(hist.count() == 2 && nearEq(current.pos[0], 25.0f),
          "endGesture separates consecutive edits with same mergeKey");

    Check(hist.undo().isOk() && nearEq(current.pos[0], 10.0f), "undo second gesture -> 10");
    Check(hist.undo().isOk() && nearEq(current.pos[0], 0.0f), "undo coalesced slider -> original 0");
    Check(hist.redo().isOk() && nearEq(current.pos[0], 10.0f), "redo coalesced slider -> 10");
  }

  // 5) Transacoes: BeginTransaction / CommitTransaction / CancelTransaction + ordem reversa.
  {
    editor::CommandHistory hist;
    int a = 1, b = 2;
    std::vector<int> trace;

    hist.BeginTransaction("Batch Move");
    Check(hist.inTransaction() && !hist.canUndo(), "inTransaction active and blocks undo");
    Check(hist.pushAndExecute(std::make_unique<SetIntCmd>(a, 10, "A", 0, 64, false, &trace)).isOk(), "tx A");
    Check(hist.pushAndExecute(std::make_unique<SetIntCmd>(b, 20, "B", 0, 64, false, &trace)).isOk(), "tx B");
    Check(hist.CommitTransaction().isOk(), "CommitTransaction");
    Check(!hist.inTransaction() && hist.count() == 1 && hist.undoDescription() == "Batch Move",
          "CommitTransaction produces 1 CompositeCmd step");
    trace.clear();
    Check(hist.undo().isOk() && a == 1 && b == 2, "undo committed transaction reverts both");
    Check(trace.size() == 2 && trace[0] == -2 && trace[1] == -1, "transaction undo runs in reverse order");
    Check(hist.redo().isOk() && a == 10 && b == 20, "redo committed transaction restores both");

    // CancelTransaction desfaz tudo que foi feito na transacao e nao suja o historico.
    const std::size_t countBeforeCancel = hist.count();
    trace.clear();
    hist.BeginTransaction("Cancelled Edit");
    Check(hist.pushAndExecute(std::make_unique<SetIntCmd>(a, 100, "A2", 0, 64, false, &trace)).isOk(), "cancel tx A");
    Check(hist.pushAndExecute(std::make_unique<SetIntCmd>(b, 200, "B2", 0, 64, false, &trace)).isOk(), "cancel tx B");
    Check(a == 100 && b == 200, "values mutated before CancelTransaction");
    trace.clear();
    Check(hist.CancelTransaction().isOk(), "CancelTransaction succeeds");
    Check(!hist.inTransaction() && a == 10 && b == 20 && hist.count() == countBeforeCancel,
          "CancelTransaction rolls back values and preserves history count");
    Check(trace.size() == 2 && trace[0] == -20 && trace[1] == -10, "CancelTransaction rolls back in reverse order");

    // Transacao vazia nao cria passo.
    hist.BeginTransaction("Empty");
    Check(hist.CommitTransaction().isOk() && hist.count() == countBeforeCancel,
          "empty transaction commit adds no step");
  }

  // 6) ActionRegistry: registro, busca, atalho, categoria, trigger com isEnabled.
  {
    editor::ActionRegistry reg;
    bool canSave = false;
    int saveCalls = 0;
    int undoCalls = 0;

    Check(!reg.registerAction(editor::EditorAction{"", "empty", "", "File", {}, {}}),
          "empty action id is rejected");
    Check(reg.registerAction(editor::EditorAction{
              "file.save",
              "menu.save",
              "Ctrl+S",
              "File",
              [&]() { return canSave; },
              [&]() { ++saveCalls; }}),
          "register file.save");
    Check(reg.registerAction(editor::EditorAction{
              "edit.undo",
              "menu.undo",
              "Ctrl+Z",
              "Edit",
              {},
              [&]() { ++undoCalls; }}),
          "register edit.undo");

    Check(reg.find("file.save") != nullptr && reg.find("missing") == nullptr, "find works");
    Check(reg.shortcutFor("file.save") == "Ctrl+S" && reg.shortcutFor("missing").empty(), "shortcutFor works");
    Check(reg.byCategory("Edit").size() == 1 && reg.byCategory("Edit")[0]->id == "edit.undo", "byCategory works");
    Check(reg.all().size() == 2, "all returns registered actions");

    Check(!reg.trigger("file.save") && saveCalls == 0, "disabled action does not execute");
    canSave = true;
    Check(reg.trigger("file.save") && saveCalls == 1, "enabled action executes");
    Check(reg.trigger("edit.undo") && undoCalls == 1, "action without isEnabled executes");
    Check(!reg.trigger("unknown.id"), "unknown action returns false");
  }

  std::printf("[command-history] resultados\n");
  return editor::tests::finish(gFailures);
}
