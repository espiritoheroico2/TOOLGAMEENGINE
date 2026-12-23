// Memoria de GPU por recurso, contada so na criacao e na destruicao: nao custa nada por quadro.
// Soma o tamanho logico (o que o recurso pede). Paginas do alocador, driver, swapchain e contextos externos ficam fora:
// a diferenca entre este total e o do sistema operacional e justamente esse custo.
#pragma once
#include "tool/core/types.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tool::rhi {

// Trecho de CPU em curso nesta thread (CpuPassScope grava): diz quem pediu o recurso.
inline const char*& memoryOwner() { thread_local const char* owner = ""; return owner; }

class MemoryLedger {
public:
  struct Group { std::string what, owner; size_t count = 0; u64 bytes = 0; };

  // `what` descreve o recurso ("alvo RGBA16F 1920x1080"); recursos iguais do mesmo dono somam na mesma linha.
  void add(u32 index, std::string what, u64 bytes) {
    remove(index);   // indice reciclado sem destruir: nao conta duas vezes
    auto it = groups_.try_emplace({std::move(what), memoryOwner()}).first;
    ++it->second.count; it->second.bytes += bytes;
    items_[index] = {it, bytes};
    total_ += bytes; peak_ = std::max(peak_, total_);
  }
  void remove(u32 index) {
    const auto it = items_.find(index);
    if (it == items_.end()) return;
    const auto g = it->second.group;
    total_ -= it->second.bytes; g->second.bytes -= it->second.bytes;
    if (--g->second.count == 0) groups_.erase(g);
    items_.erase(it);
  }
  u64 total() const { return total_; }
  u64 peak() const { return peak_; }
  size_t count() const { return items_.size(); }
  // Do maior para o menor; empate em ordem alfabetica, para a saida ser estavel.
  std::vector<Group> groups() const {
    std::vector<Group> out;
    for (const auto& [k, s] : groups_) out.push_back({k.first, k.second, s.count, s.bytes});
    std::stable_sort(out.begin(), out.end(), [](const Group& a, const Group& b) { return a.bytes > b.bytes; });
    return out;
  }

private:
  struct Sum { size_t count = 0; u64 bytes = 0; };
  using Groups = std::map<std::pair<std::string, std::string>, Sum>;
  struct Item { Groups::iterator group; u64 bytes = 0; };
  Groups groups_;
  std::unordered_map<u32, Item> items_;
  u64 total_ = 0, peak_ = 0;
};

} // namespace tool::rhi
