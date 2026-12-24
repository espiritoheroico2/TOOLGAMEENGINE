#pragma once

// Objetos "presos" da Hierarchy (clique no icone): ficam recolhidos ate o usuario soltar. O id do objeto muda a cada
// abertura da cena, no desfazer e no Stop; por isso cada preso guarda tambem o caminho dele na arvore, e o conjunto se
// refaz pelo caminho quando o id some.
// Caminho: um pedaco por nivel, da raiz ao objeto, "ordem:nome". A ordem conta os irmaos com o MESMO nome, na ordem
// da cena: dois objetos "Poste" no mesmo pai sao "0:Poste" e "1:Poste". Mudar o nome de um irmao diferente nao afeta.

#include "hierarchy_item.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace editor::hierarchy_model {

using PinPath = std::vector<std::string>;

namespace pins_detail {
// Pai valido do item (fora da lista ou ele mesmo = raiz), igual a regra da arvore.
inline Id ParentOf(const Item& item, const ItemIndex& index) {
    return item.parent != item.id && index.count(item.parent) ? item.parent : NoId;
}
}  // namespace pins_detail

inline PinPath PathOf(Id id, const std::vector<Item>& items, const ItemIndex& index) {
    PinPath path;
    for (auto it = index.find(id); it != index.end() && path.size() < items.size();) {
        const Item& item = items[it->second];
        const Id parent = pins_detail::ParentOf(item, index);
        std::size_t order = 0;
        for (std::size_t i = 0; i < it->second; ++i) {
            if (items[i].label == item.label && pins_detail::ParentOf(items[i], index) == parent) ++order;
        }
        path.push_back(std::to_string(order) + ":" + item.label);
        it = parent == NoId ? index.end() : index.find(parent);
    }
    std::reverse(path.begin(), path.end());
    return path;
}

// Objeto que esta nesse caminho, ou NoId.
inline Id FindPath(const PinPath& path, const std::vector<Item>& items, const ItemIndex& index) {
    Id parent = NoId;
    for (const std::string& part : path) {
        const std::size_t colon = part.find(':');
        if (colon == std::string::npos) return NoId;
        const std::string label = part.substr(colon + 1), order = part.substr(0, colon);
        std::size_t seen = 0;
        Id found = NoId;
        for (const Item& item : items) {
            if (item.label != label || pins_detail::ParentOf(item, index) != parent) continue;
            if (std::to_string(seen++) == order) { found = item.id; break; }
        }
        if (found == NoId) return NoId;
        parent = found;
    }
    return parent;
}

class PinSet {
 public:
    [[nodiscard]] bool Has(Id id) const {
        return id != NoId && std::any_of(pins_.begin(), pins_.end(), [&](const Pin& p) { return p.id == id; });
    }

    // Prende ou solta. false se o objeto nao existe na lista.
    bool Toggle(Id id, const std::vector<Item>& items, const ItemIndex& index) {
        const auto it = std::find_if(pins_.begin(), pins_.end(), [&](const Pin& p) { return p.id == id; });
        if (id != NoId && it != pins_.end()) pins_.erase(it);
        else if (index.count(id)) pins_.push_back({id, PathOf(id, items, index)});
        else return false;
        dirty_ = true;
        return true;
    }

    // Lista nova de objetos. Quem continua vivo tem o caminho atualizado (mudou de nome ou de pai); quem sumiu e
    // procurado pelo caminho. Sem achar, espera: o desfazer pode traze-lo de volta. follow = false (Play): o caminho fica
    // como estava, para achar o objeto de novo quando o Stop restaurar a cena.
    void Resync(const std::vector<Item>& items, const ItemIndex& index, bool follow = true) {
        for (Pin& p : pins_) {
            if (index.count(p.id)) {
                if (!follow) continue;
                PinPath now = PathOf(p.id, items, index);
                if (now == p.path) continue;
                p.path = std::move(now);
                dirty_ = true;
            } else {
                p.id = FindPath(p.path, items, index);
            }
        }
        if (!loaded_) return;
        loaded_ = false;   // recem lidos do projeto: o que nao existe mais na cena e descartado
        std::erase_if(pins_, [](const Pin& p) { return p.id == NoId; });
    }

    // Troca de cena: os presos dela, lidos do projeto. Resolvidos no proximo Resync.
    void Load(const std::vector<PinPath>& paths) {
        pins_.clear();
        for (const PinPath& path : paths) if (!path.empty()) pins_.push_back({NoId, path});
        loaded_ = true;
        dirty_ = false;
    }

    // Mudou desde a ultima gravacao? Le e zera.
    bool TakeDirty() { return std::exchange(dirty_, false); }
    [[nodiscard]] std::vector<PinPath> Paths() const {
        std::vector<PinPath> out;
        for (const Pin& p : pins_) out.push_back(p.path);
        return out;
    }

 private:
    struct Pin {
        Id id = NoId;
        PinPath path;
    };
    std::vector<Pin> pins_;
    bool dirty_ = false;
    bool loaded_ = false;
};

}  // namespace editor::hierarchy_model
