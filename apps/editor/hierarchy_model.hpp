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
// Preso (clique no icone): o objeto fica recolhido e nada o abre, ate outro clique soltar. O que o usuario tinha aberto
// ou fechado fica guardado e volta ao soltar.
// Filtro (campo de busca): so aparecem os itens que combinam e os pais deles, todos abertos. Limpar devolve a arvore
// como estava. Com o filtro ligado a expansao nao muda.
//
// Roda no ctest como Editor.HierarchyModel.

#include "hierarchy_filter.hpp"
#include "hierarchy_item.hpp"
#include "hierarchy_pins.hpp"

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
    // playing: o jogo muda nomes e pais sozinho; o caminho guardado dos presos continua o da cena editada.
    bool Sync(std::vector<Item> items, bool playing = false) {
        const std::size_t signature = structureSignature(items);
        // Com o filtro ligado, tipo, malha e script tambem decidem as linhas: refaz com qualquer lista nova.
        const bool changed = !built_ || signature != signature_ || filter_.active();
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
            indexParents();
            pins_.Resync(items_, index_, !playing);
            rebuild();
        }
        return changed;
    }

    bool SetItems(std::vector<Item> items, bool playing = false) { return Sync(std::move(items), playing); }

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
    // Escondido por um preso ou pelo filtro: nenhuma linha fica marcada (a anterior nao e mais a selecao).
    // NoId limpa a selecao da arvore e o id desejado.
    Outcome Select(Id id) {
        desiredSelectedId_ = id;
        const Id before = Selected();
        if (id == NoId) {
            selectedId_ = NoId;
            if (tree_.Selected() != Wd::NoControlIndex) rebuild();
            return afterTreeChange(before);
        }
        (void)tree_.Select(nodeOf(id));   // sem no: a arvore ignora
        if (index_.count(id) && Selected() != id && (filter_.active() || PinHiding(id) != NoId)) {
            selectedId_ = NoId;
            rebuild();
        }
        return afterTreeChange(before);
    }

    // ---- Presos ----
    [[nodiscard]] bool Pinned(Id id) const { return pins_.Has(id); }
    // Prende (recolhe e impede de abrir) ou solta. A selecao da cena nao muda.
    void TogglePin(Id id) {
        if (!pins_.Toggle(id, items_, index_)) return;
        rebuild();
    }
    // O preso mais alto que esconde `id`, ou NoId.
    [[nodiscard]] Id PinHiding(Id id) const {
        Id top = NoId;
        const Item* cur = Find(id);
        for (std::size_t steps = 0; cur && cur->parent != NoId && steps < items_.size(); ++steps) {
            if (pins_.Has(cur->parent)) top = cur->parent;
            cur = Find(cur->parent);
        }
        return top;
    }
    // Troca de cena: presos lidos do projeto. A proxima lista os resolve.
    void LoadPins(const std::vector<PinPath>& paths) {
        pins_.Load(paths);
        built_ = false;
    }
    [[nodiscard]] PinSet& Pins() noexcept { return pins_; }

    // ---- Filtro ----
    // Troca o filtro. true se as linhas mudaram.
    bool SetFilter(hierarchy_filter::Filter filter) {
        if (filter == filter_) return false;
        filter_ = std::move(filter);
        rebuild();
        return true;
    }
    [[nodiscard]] bool Filtering() const noexcept { return filter_.active(); }
    // So a busca abre tudo e trava o +/-; na aba de uma camada a arvore recolhe como sempre.
    [[nodiscard]] bool Searching() const noexcept { return filter_.searching(); }
    // Linha que so aparece para mostrar onde o resultado esta (nao combina com o filtro).
    [[nodiscard]] bool OnlyPath(const Item& item) const { return filter_.active() && !filter_.matches(item); }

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
            if (pins_.Has(aid)) break;   // preso nao abre nem para mostrar o selecionado
            const Item* aitem = Find(aid);
            if (aitem && aitem->startCollapsed) opened_.insert(aid);
            else collapsed_.erase(aid);
            if (tree_.SetExpanded(nodeOf(aid), true)) {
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
        const std::size_t node = nodeOf(id);
        if (node == Wd::NoControlIndex || filter_.searching() || pins_.Has(id)) return {};
        const Id before = Selected();
        if (!tree_.Toggle(node)) return {};
        if (desiredSelectedId_ != NoId) (void)tree_.Select(nodeOf(desiredSelectedId_));   // so marca se voltou a ter linha
        return afterTreeChange(before);
    }

    // Teclas de seta e Enter. Enter numa folha pede para focar o objeto (activate). Enter num no com filhos alterna.
    Outcome Key(Wd::TreeKey key) {
        if (key == Wd::TreeKey::Enter && (isLeafSelected() || (filter_.searching() && Selected() != NoId))) return Outcome{false, Selected()};
        const bool expands = key == Wd::TreeKey::Right || key == Wd::TreeKey::Enter;
        if (filter_.searching() ? expands || key == Wd::TreeKey::Left : expands && pins_.Has(Selected())) return {};
        const Id before = Selected();
        if (!tree_.Key(key)) return {};
        const Outcome out = afterTreeChange(before);
        if (out.selectionChanged) desiredSelectedId_ = selectedId_;
        return out;
    }

    // Reparentar: child vira filho de parent. Recusa o proprio objeto e qualquer ancestral da arvore (ciclo).
    // Para elementos de UI: aceita apenas Element -> Window no mesmo Canvas.
    [[nodiscard]] bool CanReparent(Id child, Id parent) const {
        if (child == NoId || parent == NoId || child == parent) return false;
        if (IsElemId(child) != IsElemId(parent)) return false;
        if (!index_.count(child) || !index_.count(parent)) return false;
        if (IsElemId(child)) {
            const Item* p = Find(parent);
            if (!p || !p->isWindow) return false;
            if ((child & 0x0000FFFFFFFFFFFFull) != (parent & 0x0000FFFFFFFFFFFFull)) return false;
        }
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

    [[nodiscard]] bool isLeafSelected() const {
        return tree_.Selected() != Wd::NoControlIndex && !tree_.HasChildren(tree_.Selected());
    }

    // Monta a arvore na ordem dos pais antes dos filhos (pilha, sem recursao: uma cadeia de 10 mil nos nao estoura).
    // Itens presos num ciclo viram raiz, para nenhum objeto sumir da janela.
    void rebuild() {
        const std::vector<char> shown = shownItems();
        const std::vector<std::vector<std::size_t>> kids = childrenOf(shown);
        std::vector<Wd::TreeNodeSpec> nodes;
        nodes.reserve(items_.size());
        nodeOfItem_.assign(items_.size(), Wd::NoControlIndex);
        idOfNode_.clear();
        idOfNode_.reserve(items_.size());
        std::vector<char> placed(items_.size(), 0);
        std::vector<std::pair<std::size_t, std::size_t>> stack;   // item e o no do pai
        const auto place = [&](std::size_t start) {
            if (placed[start]) return;
            placed[start] = 1;
            stack.push_back({start, Wd::NoControlIndex});
            while (!stack.empty()) {
                const auto [item, parentNode] = stack.back();
                stack.pop_back();
                const std::size_t node = nodes.size();
                nodes.push_back({{}, parentNode, opensItem(items_[item])});   // o rotulo fica no Item: a janela o le de la
                nodeOfItem_[item] = node;
                idOfNode_.push_back(items_[item].id);
                for (auto c = kids[item].rbegin(); c != kids[item].rend(); ++c) {
                    if (placed[*c]) continue;
                    placed[*c] = 1;
                    stack.push_back({*c, node});
                }
            }
        };
        for (std::size_t i = 0; i < items_.size(); ++i) if (shown[i] && parentAt_[i] == kNoItem) place(i);
        for (std::size_t i = 0; i < items_.size(); ++i) if (shown[i]) place(i);   // sobra dos ciclos
        tree_.Assign(std::move(nodes));
        restoreSelection();
    }

    // Filhos visiveis de cada item, na ordem da lista.
    [[nodiscard]] std::vector<std::vector<std::size_t>> childrenOf(const std::vector<char>& shown) const {
        std::vector<std::vector<std::size_t>> kids(items_.size());
        for (std::size_t i = 0; i < items_.size(); ++i) {
            if (shown[i] && parentAt_[i] != kNoItem) kids[parentAt_[i]].push_back(i);
        }
        return kids;
    }

    // O no nasce aberto? Com o filtro, sempre. Preso, nunca. startCollapsed: so se o usuario abriu (opened_); os demais
    // so fecham se o usuario fechou (collapsed_).
    [[nodiscard]] bool opensItem(const Item& item) const {
        if (filter_.searching()) return true;
        if (pins_.Has(item.id)) return false;
        return item.startCollapsed ? opened_.count(item.id) != 0 : !collapsed_.count(item.id);
    }

    // Volta a marcar o desejado se ele tem linha; senao, o que estava marcado antes.
    void restoreSelection() {
        if (desiredSelectedId_ != NoId && !tree_.Select(nodeOf(desiredSelectedId_))) (void)tree_.Select(nodeOf(selectedId_));
        selectedId_ = Selected();
    }

    // Posicao do pai de cada item (kNoItem = raiz: sem pai, pai fora da lista ou ele mesmo).
    void indexParents() {
        parentAt_.assign(items_.size(), kNoItem);
        for (std::size_t i = 0; i < items_.size(); ++i) {
            if (items_[i].parent == NoId || items_[i].parent == items_[i].id) continue;
            const auto it = index_.find(items_[i].parent);
            if (it != index_.end()) parentAt_[i] = it->second;
        }
    }

    // No da arvore desse id, ou NoControlIndex (nao existe ou o filtro esconde).
    [[nodiscard]] std::size_t nodeOf(Id id) const {
        const auto it = index_.find(id);
        return it == index_.end() ? Wd::NoControlIndex : nodeOfItem_[it->second];
    }

    // Itens que viram linha: todos, ou os que combinam com o filtro e os pais deles.
    [[nodiscard]] std::vector<char> shownItems() const {
        if (!filter_.active()) return std::vector<char>(items_.size(), 1);
        std::vector<char> shown(items_.size(), 0);
        for (std::size_t i = 0; i < items_.size(); ++i) {
            if (!filter_.matches(items_[i])) continue;
            // Para no primeiro pai ja marcado: cada item e marcado uma vez (e um ciclo termina).
            for (std::size_t cur = i; cur != kNoItem && !shown[cur]; cur = parentAt_[cur]) shown[cur] = 1;
        }
        return shown;
    }

    // Depois de uma acao na arvore: guarda a expansao (para a proxima reconstrucao) e diz o que mudou.
    Outcome afterTreeChange(Id before) {
        for (std::size_t node = 0; !filter_.searching() && node < tree_.NodeCount(); ++node) {
            if (!tree_.HasChildren(node)) continue;
            const Id id = idOfNode(node);
            if (pins_.Has(id)) continue;   // fechado por estar preso, nao por escolha: volta como estava ao soltar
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
    ItemIndex index_;   // id -> posicao em items_
    PinSet pins_;
    hierarchy_filter::Filter filter_;
    std::size_t signature_ = 0;
    bool built_ = false;
    Wd::TreeControl tree_;
    static constexpr std::size_t kNoItem = static_cast<std::size_t>(-1);
    std::vector<std::size_t> parentAt_;           // item -> posicao do pai (indexParents)
    std::vector<std::size_t> nodeOfItem_;         // item -> no da arvore
    std::vector<Id> idOfNode_;                    // no da arvore -> id
    std::unordered_set<Id> collapsed_;            // nos recolhidos (os demais ficam abertos)
    std::unordered_set<Id> opened_;               // nos startCollapsed que o usuario abriu
    Id selectedId_ = NoId;
    Id desiredSelectedId_ = NoId;
};

}  // namespace editor::hierarchy_model
