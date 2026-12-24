#pragma once

// Modelo da janela Hierarchy: a arvore de objetos da cena, a selecao e a expansao, sem janela e sem SDL.
// A janela (hierarchy_panel.hpp) so traduz clique, tecla e arraste em chamadas daqui.
//
// A arvore e a TreeControl da SpriteUI. A selecao e guardada pelo id do objeto (nao pela posicao na lista), entao
// um objeto criado ou apagado no meio da lista nao faz a selecao pular para outro.
//
// Exemplo: o Player com a Arma como filho. Recolher o Player esconde a Arma. Se a Arma estava selecionada, a
// selecao sobe para o Player, e o resultado diz que a selecao mudou.
//
// Roda no ctest como Editor.HierarchyModel.

#include "SpriteUi/Widgets/TreeView.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace editor::hierarchy_model {

namespace Wd = ToolEngine::SpriteUi::Widgets;

// Id estavel do objeto (o editor usa indice e geracao). 0 = nenhum.
using Id = std::uint64_t;
inline constexpr Id NoId = 0;
// Id de um objeto da cena. O indice entra somado de 1: o primeiro objeto (indice 0, geracao 0) valia 0 = "nenhum" e nao
// podia ser selecionado.
[[nodiscard]] inline constexpr Id MakeId(std::uint32_t index, std::uint32_t generation) noexcept {
    return (static_cast<Id>(generation) << 32) | static_cast<Id>(index + 1u);
}
// Volta do id; NoId vira o indice invalido (0xFFFFFFFF).
[[nodiscard]] inline constexpr std::uint32_t IndexOf(Id id) noexcept { return static_cast<std::uint32_t>(id) - 1u; }
[[nodiscard]] inline constexpr std::uint32_t GenerationOf(Id id) noexcept { return static_cast<std::uint32_t>(id >> 32); }

// Tipo do objeto: so muda o icone e a cor. Object e o objeto vazio.
// Element = linha de acesso a um elemento de UI dentro de um Canvas (nao e objeto da cena).
enum class Kind : std::uint8_t { Object, Camera, Light, Audio, Particles, Canvas, Element };

// Id de linha de elemento de UI: bit 63 ligado. Os ids de objeto reais nunca usam esse bit.
inline constexpr Id kElemBit = Id{1} << 63;
// A linha e um elemento de UI (acesso), e nao um objeto da cena?
[[nodiscard]] inline constexpr bool IsElemId(Id id) noexcept { return (id & kElemBit) != 0; }

// Nomes dos tipos de elemento de UI, na ordem de UiKind (usados nos menus e nas linhas).
inline constexpr const char* kElemKindNames[] = {"Text", "Panel", "Button", "Bar", "Image",
                                                 "Window", "Menu", "List", "Inventory", "List container"};
// Quantidade de tipos de elemento de UI.
inline constexpr int kElemKindCount = static_cast<int>(sizeof(kElemKindNames) / sizeof(kElemKindNames[0]));

struct Item {
    Id id = NoId;
    Id parent = NoId;   // NoId = raiz. Pai fora da lista vira raiz.
    std::string label;
    Kind kind = Kind::Object;
    bool hidden = false;
    bool locked = false;
    std::string editText;   // texto inicial do campo de renomear (vazio = usa label)
    bool startCollapsed = false;   // nasce recolhido ate o usuario abrir (grupos do World Builder, R72)
};

// Resultado de uma acao sobre a arvore. activate = objeto a focar (duplo clique ou Enter numa folha).
struct Outcome {
    bool selectionChanged = false;
    Id activate = NoId;
};

// Faixa de linhas desenhadas: primeira linha e quantidade. So essas linhas entram no quadro.
struct RowRange {
    std::size_t first = 0;
    std::size_t count = 0;
};

// Linhas que cabem na faixa de rolagem: scrollY em pixels, linhas de rowHeight px, janela de viewHeight px.
[[nodiscard]] inline RowRange VisibleRange(std::size_t rowCount, float scrollY, float rowHeight, float viewHeight) noexcept {
    if (rowCount == 0 || rowHeight <= 0.f || viewHeight <= 0.f) return {};
    const float top = scrollY < 0.f ? 0.f : scrollY;
    const std::size_t first = static_cast<std::size_t>(top / rowHeight);
    if (first >= rowCount) return {};
    const std::size_t lines = static_cast<std::size_t>(viewHeight / rowHeight) + 2;   // uma linha parcial de cada lado
    return {first, std::min(lines, rowCount - first)};
}

class HierarchyModel {
 public:
    // Recebe a lista de objetos do quadro. Refaz a arvore so se a estrutura ou um rotulo mudou; senao so guarda os
    // dados (icone, ocultar, travar). Retorna true se refez a arvore.
    bool Sync(std::vector<Item> items) {
        const std::size_t signature = structureSignature(items);
        const bool changed = !built_ || signature != signature_;
        // O indice (id -> posicao) so muda se a sequencia de ids mudar. Comparar os ids e barato e nao aloca;
        // refazer o indice a cada quadro (clear + N insercoes) custava N alocacoes por quadro com o painel aberto.
        bool sameIds = !changed && items.size() == items_.size();
        for (std::size_t i = 0; sameIds && i < items.size(); ++i) sameIds = items[i].id == items_[i].id;
        items_ = std::move(items);
        if (!sameIds) {
            index_.clear();
            for (std::size_t i = 0; i < items_.size(); ++i) index_[items_[i].id] = i;
        }
        if (changed) {
            signature_ = signature;
            built_ = true;
            rebuild();
        }
        return changed;
    }

    [[nodiscard]] const std::vector<Wd::TreeRow>& Rows() const noexcept { return tree_.VisibleRows(); }
    [[nodiscard]] std::size_t RowCount() const noexcept { return tree_.VisibleRows().size(); }
    [[nodiscard]] Id IdOfRow(std::size_t row) const noexcept { return idOfNode(tree_.VisibleRows()[row].node); }
    [[nodiscard]] std::size_t DepthOfRow(std::size_t row) const noexcept { return tree_.VisibleRows()[row].depth; }
    [[nodiscard]] bool RowHasChildren(std::size_t row) const noexcept { return tree_.HasChildren(tree_.VisibleRows()[row].node); }
    [[nodiscard]] bool RowExpanded(std::size_t row) const noexcept { return tree_.IsExpanded(tree_.VisibleRows()[row].node); }

    // Objeto da lista pelo id (nullptr se nao existe). Os dados vem da ultima chamada de Sync.
    [[nodiscard]] const Item* Find(Id id) const {
        const auto it = index_.find(id);
        return it == index_.end() ? nullptr : &items_[it->second];
    }

    // Id do objeto selecionado, ou NoId. Selecao escondida (dentro de um no recolhido) nao aparece.
    [[nodiscard]] Id Selected() const noexcept { return idOfNode(tree_.Selected()); }

    // Seleciona um objeto visivel. Id escondido ou inexistente nao muda a arvore, mas guarda o id desejado.
    // NoId limpa a selecao da arvore e o id desejado.
    Outcome Select(Id id) {
        desiredSelectedId_ = id;
        const Id before = Selected();
        if (id == NoId) {
            selectedId_ = NoId;
            if (tree_.Selected() != Wd::NoControlIndex) rebuild();
            return afterTreeChange(before);
        }
        const auto it = nodeOf_.find(id);
        if (it != nodeOf_.end()) (void)tree_.Select(it->second);
        return afterTreeChange(before);
    }

    // Expande todos os ancestrais de `id` (protegendo contra ciclos) para que o no fique visivel na arvore.
    bool ExpandAncestorsOf(Id id) {
        if (id == NoId || !index_.count(id)) return false;
        std::vector<Id> ancestors;
        std::unordered_set<Id> seen{id};
        const Item* cur = Find(id);
        while (cur && cur->parent != NoId) {
            const Id pid = cur->parent;
            if (!seen.insert(pid).second) break;   // ciclo
            const Item* pitem = Find(pid);
            if (!pitem) break;
            ancestors.push_back(pid);
            cur = pitem;
        }
        bool expandedAny = false;
        // Expande de cima para baixo (raiz ate o pai direto) para que cada ancestral ja tenha linha ao inserir filhos.
        for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it) {
            const Id aid = *it;
            const Item* aitem = Find(aid);
            if (aitem && aitem->startCollapsed) opened_.insert(aid);
            else collapsed_.erase(aid);
            const auto nit = nodeOf_.find(aid);
            if (nit != nodeOf_.end() && tree_.SetExpanded(nit->second, true)) {
                expandedAny = true;
            }
        }
        return expandedAny;
    }

    // Expande ancestrais necessarios e seleciona o objeto.
    Outcome SelectAndReveal(Id id) {
        (void)ExpandAncestorsOf(id);
        return Select(id);
    }

    // Alternador de um no (clique na seta). Recolher pode mover a selecao para o no recolhido;
    // reabrir restaura a selecao desejada se ela voltar a ficar visivel.
    Outcome Toggle(Id id) {
        const auto it = nodeOf_.find(id);
        if (it == nodeOf_.end()) return {};
        const Id before = Selected();
        if (!tree_.Toggle(it->second)) return {};
        if (desiredSelectedId_ != NoId) {
            const auto dit = nodeOf_.find(desiredSelectedId_);
            if (dit != nodeOf_.end() && dit->second != tree_.Selected() && isNodeVisible(dit->second)) {
                (void)tree_.Select(dit->second);
            }
        }
        return afterTreeChange(before);
    }

    // Teclas de seta e Enter. Enter numa folha pede para focar o objeto (activate). Enter num no com filhos alterna.
    Outcome Key(Wd::TreeKey key) {
        if (key == Wd::TreeKey::Enter && isLeafSelected()) return Outcome{false, Selected()};
        const Id before = Selected();
        if (!tree_.Key(key)) return {};
        const Outcome out = afterTreeChange(before);
        if (out.selectionChanged) desiredSelectedId_ = selectedId_;
        return out;
    }

    // Reparentar: child vira filho de parent. Recusa o proprio objeto e qualquer ancestral da arvore (ciclo).
    [[nodiscard]] bool CanReparent(Id child, Id parent) const {
        if (child == NoId || parent == NoId || child == parent) return false;
        if (IsElemId(child) || IsElemId(parent)) return false;   // linhas de elemento nao entram na hierarquia de objetos
        if (!index_.count(child) || !index_.count(parent)) return false;
        for (Id up = parent; up != NoId;) {
            if (up == child) return false;
            const Item* item = Find(up);
            up = item ? item->parent : NoId;
        }
        return true;
    }

 private:
    // Assinatura da estrutura: ids, pais e rotulos. Muda quando a arvore precisa ser refeita.
    static std::size_t structureSignature(const std::vector<Item>& items) {
        std::size_t h = items.size();
        std::hash<std::string> strHash;
        for (const Item& item : items) {
            h = h * 1000003u ^ std::hash<Id>{}(item.id);
            h = h * 1000003u ^ std::hash<Id>{}(item.parent);
            h = h * 1000003u ^ strHash(item.label);
        }
        return h;
    }

    [[nodiscard]] Id idOfNode(std::size_t node) const noexcept {
        return node < idOfNode_.size() ? idOfNode_[node] : NoId;
    }

    [[nodiscard]] bool isNodeVisible(std::size_t node) const noexcept {
        for (const Wd::TreeRow& r : tree_.VisibleRows()) {
            if (r.node == node) return true;
        }
        return false;
    }

    [[nodiscard]] bool isLeafSelected() const {
        const auto it = nodeOf_.find(Selected());
        return it != nodeOf_.end() && !tree_.HasChildren(it->second);
    }

    // Monta a arvore na ordem dos pais antes dos filhos (pilha, sem recursao: uma cadeia de 10 mil nos nao estoura).
    // Itens presos num ciclo viram raiz, para nenhum objeto sumir da janela.
    void rebuild() {
        tree_ = Wd::TreeControl{};
        nodeOf_.clear();
        idOfNode_.clear();
        std::unordered_map<Id, std::vector<std::size_t>> kids;
        std::vector<std::size_t> roots;
        for (std::size_t i = 0; i < items_.size(); ++i) {
            const Id parent = items_[i].parent;
            if (parent != NoId && index_.count(parent) && parent != items_[i].id) kids[parent].push_back(i);
            else roots.push_back(i);
        }
        std::vector<bool> placed(items_.size(), false);
        for (std::size_t pass = 0; pass < 2; ++pass) {
            const std::vector<std::size_t> starts = pass == 0 ? roots : unplacedIndices(placed);
            for (std::size_t start : starts) {
                if (placed[start]) continue;
                placed[start] = true;
                std::vector<std::pair<std::size_t, std::size_t>> stack{{start, Wd::NoControlIndex}};
                while (!stack.empty()) {
                    const auto [item, parentNode] = stack.back();
                    stack.pop_back();
                    const std::size_t node = tree_.AddNode(items_[item].label, parentNode);
                    nodeOf_[items_[item].id] = node;
                    idOfNode_.push_back(items_[item].id);
                    const auto it = kids.find(items_[item].id);
                    if (it == kids.end()) continue;
                    for (auto c = it->second.rbegin(); c != it->second.rend(); ++c) {
                        if (placed[*c]) continue;
                        placed[*c] = true;
                        stack.push_back({*c, node});
                    }
                }
            }
        }
        for (std::size_t node = 0; node < tree_.NodeCount(); ++node) {
            if (!tree_.HasChildren(node)) continue;
            const Id id = idOfNode(node);
            const Item* item = Find(id);
            // startCollapsed: so abre se o usuario abriu (opened_); os demais so fecham se o usuario fechou
            tree_.SetExpanded(node, item && item->startCollapsed ? opened_.count(id) != 0 : !collapsed_.count(id));
        }
        if (desiredSelectedId_ != NoId) {
            if (nodeOf_.count(desiredSelectedId_)) {
                const std::size_t dnode = nodeOf_[desiredSelectedId_];
                if (isNodeVisible(dnode)) {
                    if (tree_.Selected() != dnode) (void)tree_.Select(dnode);
                } else if (selectedId_ != NoId && nodeOf_.count(selectedId_)) {
                    (void)tree_.Select(nodeOf_[selectedId_]);
                }
            } else if (selectedId_ != NoId && nodeOf_.count(selectedId_)) {
                (void)tree_.Select(nodeOf_[selectedId_]);
            }
        }
        selectedId_ = Selected();
    }

    [[nodiscard]] std::vector<std::size_t> unplacedIndices(const std::vector<bool>& placed) const {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < placed.size(); ++i) if (!placed[i]) out.push_back(i);
        return out;
    }

    // Depois de uma acao na arvore: guarda a expansao (para a proxima reconstrucao) e diz o que mudou.
    Outcome afterTreeChange(Id before) {
        for (std::size_t node = 0; node < tree_.NodeCount(); ++node) {
            if (!tree_.HasChildren(node)) continue;
            const Id id = idOfNode(node);
            const Item* item = Find(id);
            if (item && item->startCollapsed) {
                if (tree_.IsExpanded(node)) opened_.insert(id);
                else opened_.erase(id);
            } else if (tree_.IsExpanded(node)) collapsed_.erase(id);
            else collapsed_.insert(id);
        }
        Outcome out;
        selectedId_ = Selected();
        out.selectionChanged = selectedId_ != before;
        return out;
    }

    std::vector<Item> items_;
    std::unordered_map<Id, std::size_t> index_;   // id -> posicao em items_
    std::size_t signature_ = 0;
    bool built_ = false;
    Wd::TreeControl tree_;
    std::unordered_map<Id, std::size_t> nodeOf_;  // id -> no da arvore
    std::vector<Id> idOfNode_;                    // no da arvore -> id
    std::unordered_set<Id> collapsed_;            // nos recolhidos (os demais ficam abertos)
    std::unordered_set<Id> opened_;               // nos startCollapsed que o usuario abriu
    Id selectedId_ = NoId;
    Id desiredSelectedId_ = NoId;
};

}  // namespace editor::hierarchy_model
