// ToolEngine Editor - Registro centralizado de acoes, atalhos e categorias (Command Palette / Menus / Hotkeys).
#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace editor {

struct EditorAction {
  std::string id;
  std::string labelKey;
  std::string defaultShortcut;
  std::string category;
  std::function<bool()> isEnabled;
  std::function<void()> execute;
};

class ActionRegistry {
 public:
  bool registerAction(EditorAction action) {
    if (action.id.empty()) return false;
    if (auto it = indexById_.find(action.id); it != indexById_.end()) {
      actions_[it->second] = std::move(action);
      return true;
    }
    const std::size_t idx = actions_.size();
    indexById_.emplace(action.id, idx);
    actions_.push_back(std::move(action));
    return true;
  }

  const EditorAction* find(std::string_view id) const noexcept {
    const auto it = indexById_.find(id);
    return it == indexById_.end() ? nullptr : &actions_[it->second];
  }

  bool trigger(std::string_view id) const {
    const EditorAction* action = find(id);
    if (!action || !action->execute) return false;
    if (action->isEnabled && !action->isEnabled()) return false;
    action->execute();
    return true;
  }

  std::vector<const EditorAction*> byCategory(std::string_view cat) const {
    std::vector<const EditorAction*> out;
    for (const auto& action : actions_) {
      if (action.category == cat) out.push_back(&action);
    }
    return out;
  }

  const std::string& shortcutFor(std::string_view id) const noexcept {
    static const std::string kEmpty;
    const EditorAction* action = find(id);
    return action ? action->defaultShortcut : kEmpty;
  }

  const std::vector<EditorAction>& all() const noexcept { return actions_; }
  std::size_t size() const noexcept { return actions_.size(); }

  void clear() noexcept {
    actions_.clear();
    indexById_.clear();
  }

 private:
  struct StringHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view sv) const noexcept {
      return std::hash<std::string_view>{}(sv);
    }
  };

  std::vector<EditorAction> actions_;
  std::unordered_map<std::string, std::size_t, StringHash, std::equal_to<>> indexById_;
};

}  // namespace editor
