// ToolEngine - ECS embutido (documento, secao ECS).
// Armazenamento esparso/denso por componente; entidades sao handles com geracao.
// Otimizado para iteracao densa contigua e execucao paralela sem alocacoes por quadro.
#pragma once
#include "tool/core/handle.hpp"
#include "tool/core/parallel.hpp"
#include "tool/core/tags.hpp"
#include "tool/debug/debug.hpp"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <deque>
#include <memory>
#include <stdexcept>
#include <tuple>
#include <typeinfo>
#include <utility>
#include <vector>

namespace tool {

using Entity = Handle;
using ComponentId = u32;

namespace detail {
inline ComponentId nextComponentId() {
  static std::atomic<ComponentId> n{0};
  const ComponentId id = n.fetch_add(1, std::memory_order_relaxed);
  if (id == static_cast<ComponentId>(-1)) std::abort();
  return id;
}

// RASTREADOR DE MUDANCAS POR ENTIDADE (uma instancia por componente + uma para eventos de entidade: criar/destruir/dormencia).
// Objetivo: um consumidor (cache de matrizes, Entity Manager...) saber QUAIS entidades mudaram desde que olhou, em O(mudadas) e nao O(N).
//   - modAt[i]  : carimbo (epoch global de mudanca, ver World::changeMark) da ultima escrita na entidade i.
//   - log       : indices que mudaram, sem repeticao dentro de uma janela (logGen[i]==gen => ja esta no log da janela atual).
//   - DUAS janelas (cur e prev): ao girar, cur vira prev e prev e descartada. Todo indice com modAt >= prevBase esta em prev ou cur.
//     Um consumidor com cursor `since` so consegue enumerar se since+1 >= prevBase; senao (ficou para tras, ou houve escrita em massa)
//     o chamador faz a varredura completa de sempre. Varios consumidores independentes: cada um guarda o proprio cursor.
//   - Escrita em massa (each/parallelEach/forEachDense...) so grava bulkAt: o consumidor ve "nao enumeravel" e varre tudo.
// Threads: modAt/logGen sao por indice (escritores concorrentes em indices distintos nao colidem); o log usa um spinlock curto e so e
// tomado na PRIMEIRA mudanca da entidade na janela. Corridas com o consumidor seguem a regra das versoes: conservador, nunca resultado velho.
struct ChangeTracker {
  struct SpinGuard {
    explicit SpinGuard(std::atomic_flag& f) : flag(f) { while (flag.test_and_set(std::memory_order_acquire)) cpuRelax(); }
    ~SpinGuard() { flag.clear(std::memory_order_release); }
    SpinGuard(const SpinGuard&) = delete;
    SpinGuard& operator=(const SpinGuard&) = delete;
    std::atomic_flag& flag;
  };
  std::vector<u64> modAt;
  std::vector<u32> logGen;
  std::vector<u32> cur, prev;
  u64 curBase = 0, prevBase = 0;          // modAt >= curBase garante presenca em cur; modAt >= prevBase, em prev ou cur
  std::atomic<u32> gen{1};
  std::atomic<u64> bulkAt{0};
  std::atomic<bool> saturated{false};     // janela encheu: ate o proximo changeMark nao registra mais nada (vale como escrita em massa)
  std::atomic<u64> satCount{0};           // B3: contador de saturacoes para telemetria
  std::atomic_flag lock = ATOMIC_FLAG_INIT;
  size_t limit = 4096;                    // janela cheia SATURA (ver saturated): limita memoria, custo de enumerar e custo de escrita

  // Garante espaco para os indices [0, n) (chamado so em operacoes estruturais: add/create, nunca em escrita paralela).
  void ensureSize(size_t n) {
    if (modAt.size() < n) { modAt.resize(n, 0); logGen.resize(n, 0); }
  }
  void reserve(size_t n) { modAt.reserve(n); logGen.reserve(n); }
  // Gira as janelas: prev <- cur, cur vazia. `e` e o carimbo atual: o que for marcado DEPOIS tem carimbo >= e e o marcado ANTES tem
  // carimbo <= e; a base nova e e+1 (a garantia "modAt >= base esta no log" vale para cur).
  void rotate(u64 e) {
    prev.swap(cur); cur.clear();
    prevBase = curBase; curBase = e + 1;
    gen.fetch_add(1, std::memory_order_relaxed);
  }
  void mark(u32 i, u64 e) {
    // Muitas entidades distintas ja mudaram desde o ultimo carimbo (ex.: fisica movendo tudo): o consumidor vai varrer tudo de qualquer
    // jeito, entao nao paga nem o log nem o spinlock (sem isto cada escrita de 20 mil corpos por passo custava ~2x no solver).
    if (saturated.load(std::memory_order_relaxed)) return;
    if (modAt[i] != e) modAt[i] = e;      // so escreve se mudou (nao suja a linha de cache a toa)
    if (logGen[i] == gen.load(std::memory_order_relaxed)) return;   // ja esta no log desta janela
    const SpinGuard guard(lock);          // solta tambem se push_back lancar
    const u32 g = gen.load(std::memory_order_relaxed);
    if (logGen[i] != g) {
      cur.push_back(i); logGen[i] = g;
      if (cur.size() >= limit) {
        bulkAt.store(e, std::memory_order_relaxed);
        saturated.store(true, std::memory_order_relaxed);
        satCount.fetch_add(1, std::memory_order_relaxed);
      }
    }
  }
  void markBulk(u64 e) { bulkAt.store(e, std::memory_order_relaxed); }
  // Chamado a cada World::changeMark: janela com 8 ou mais marcas gira, entao o log fica proporcional ao que mudou nos ultimos quadros.
  void maybeRotate(u64 markEpoch) {
    if (saturated.load(std::memory_order_relaxed)) { rotate(markEpoch); saturated.store(false, std::memory_order_relaxed); return; }   // bulkAt cobre o buraco
    if (markEpoch + 1 - curBase >= 8) rotate(markEpoch);
  }
  // Visita as entidades com modAt > since. false = nao da para enumerar (escrita em massa depois de since, ou cursor velho demais).
  template <class F> bool visit(u64 since, F&& fn) const {
    if (bulkAt.load(std::memory_order_relaxed) > since) return false;
    if (since + 1 < prevBase) return false;
    const u32 g = gen.load(std::memory_order_relaxed);
    for (u32 i : prev) if (logGen[i] != g && modAt[i] > since) fn(i);   // logGen == g: tambem esta em cur, visita la
    for (u32 i : cur) if (modAt[i] > since) fn(i);
    return true;
  }
};
} // namespace detail

template <class T> ComponentId componentId() {
  static const ComponentId id = detail::nextComponentId();
  return id;
}

class World {
public:
  // each/parallelEach sobre no maximo este numero de entidades marcam so as visitadas (rastreio por entidade); acima disso, escrita em massa.
  static constexpr size_t kMarkPerEntityMax = 2048;

  Entity create() {
    touchStructure();
    Entity e = ids_.create();
    ensure(e.index);
    markEntity(e.index);
    tags_[e.index] = {};
    dormant_[e.index] = 0;
    sim_[e.index] = 1;
    return e;
  }

  bool alive(Entity e) const { return ids_.alive(e); }

  // Pre-reserva tabelas de entidades e componentes para evitar realocacoes em cascata durante spawnBatch.
  void reserve(size_t totalEntities) {
    tags_.reserve(totalEntities);
    dormant_.reserve(totalEntities);
    sim_.reserve(totalEntities);
    ids_.reserve(totalEntities);
    entTrack_.reserve(totalEntities);
  }
  template <class T> void reserveAdditional(size_t extra) {
    if (extra == 0) return;
    auto& st = storage<T>();
    st.data.reserve(st.data.size() + extra);
    st.denseIdx.reserve(st.denseIdx.size() + extra);
  }

  bool destroy(Entity e) {
    if (!ids_.alive(e)) {
      debug().report(diag::kStaleHandle, Severity::Warning, "destroy() com handle obsoleto");
      return false;
    }
    for (auto& s : storages_)
      if (s) s->remove(e.index);
    tags_[e.index] = {};
    dormant_[e.index] = 0;
    sim_[e.index] = 1;
    touchStructure();
    markEntity(e.index);
    return ids_.destroy(e);
  }

  // --- componentes ------------------------------------------------------------
  template <class T, class... Args> T& add(Entity e, Args&&... args) {
    if (!alive(e)) throw std::invalid_argument("World::add: entidade invalida ou obsoleta");
    return storage<T>().set(e.index, T{std::forward<Args>(args)...});
  }

  template <class T, class... Args> T* tryAdd(Entity e, Args&&... args) {
    if (!alive(e)) return nullptr;
    return &storage<T>().set(e.index, T{std::forward<Args>(args)...});
  }

  template <class T> bool has(Entity e) const {
    const auto* st = findStorage<T>();
    return alive(e) && st && st->has(e.index);
  }

  // VERSAO DE COMPONENTE: todo acesso MUTAVEL (get/getByIndex nao-const, each/parallelEach/forEachDense/parallelEachDense, add, remove)
  // incrementa a versao (epoch) do armazenamento de T. Quem so le deve usar o get const, eachRead ou denseView: nao incrementam.
  // `epochOf<T>()` e O(1) e permite saber "algum T pode ter mudado desde que eu olhei" sem varrer a cena. A versao e conservadora
  // (acesso mutavel que so leu tambem conta: custa uma revalidacao, nunca um resultado velho). Ponteiros mutaveis guardados e
  // escritos depois NAO sao vistos: o verificador por valor do editor (verifyVersionsByValue) pega isso.
  template <class T> u64 epochOf() const {
    const auto* st = findStorage<T>();
    return st ? st->epoch.load(std::memory_order_relaxed) : 0;
  }

  template <class T> T* get(Entity e) {
    auto* st = findStorage<T>();
    if (!(alive(e) && st)) return nullptr;
    T* p = st->get(e.index);
    if (p) st->touchAt(e.index);
    return p;
  }

  template <class T> const T* get(Entity e) const {
    const auto* st = findStorage<T>();
    return (alive(e) && st) ? st->get(e.index) : nullptr;
  }

  template <class T> void remove(Entity e) {
    if (auto* st = findStorage<T>(); st && alive(e)) st->remove(e.index);
  }

  // Acesso direto por indice interno (para hot-loops validados previamente)
  template <class T> T* getByIndex(u32 index) {
    auto* st = findStorage<T>();
    T* p = st ? st->get(index) : nullptr;
    if (p) st->touchAt(index);
    return p;
  }
  template <class T> const T* getByIndex(u32 index) const {
    const auto* st = findStorage<T>();
    return st ? st->get(index) : nullptr;
  }
  template <class T> bool hasByIndex(u32 index) const {
    const auto* st = findStorage<T>();
    return st && st->has(index);
  }

  // --- tags -------------------------------------------------------------------
  void addTag(Entity e, TagId t) {
    if (!alive(e)) return;
    if (t == kInvalidIndex) {
      debug().report(diag::kTagOverflow, Severity::Error, "limite de 128 tags excedido");
      return;
    }
    tags_[e.index].set(t);
  }

  void removeTag(Entity e, TagId t) {
    if (alive(e) && t != kInvalidIndex) tags_[e.index].clear(t);
  }

  bool hasTag(Entity e, TagId t) const { return alive(e) && t != kInvalidIndex && tags_[e.index].test(t); }
  TagMask tagMask(Entity e) const { return alive(e) ? tags_[e.index] : TagMask{}; }

  // --- iteracao -----------------------------------------------------------------
  template <class... Ts, class F> void each(F&& fn) {
    static_assert(sizeof...(Ts) > 0);
    const auto storages = std::tuple{findStorage<Ts>()...};
    if (std::apply([](auto*... s) { return ((s == nullptr) || ...); }, storages)) return;
    std::apply([&](Storage<Ts>*... st) {
      ScratchLease L = lease();
      L.v = smallestIndices(st...);
      // Acesso mutavel: sobe a versao de cada componente varrido. Subconjunto pequeno (ex.: each<Camera, Transform> com 1 camera) marca SO as
      // entidades visitadas (consumidores por entidade nao veem a cena inteira como mudada); subconjunto grande vale como escrita em massa.
      const bool perEntity = L.v.size() <= kMarkPerEntityMax;
      if (perEntity) (st->touch(), ...); else (st->touchBulk(), ...);
      for (u32 i : L.v) {
        if (dormant_[i] || !ids_.aliveIndex(i) || !(st->has(i) && ...)) continue;
        if (perEntity) (st->markAt(i), ...);
        fn(Entity{i, ids_.generationOf(i)}, st->data[st->sparse[i]]...);
      }
    }, storages);
  }

  // Igual a each, mas entrega referencias CONST e NAO sobe a versao (uso: render, assinaturas, qualquer leitura por quadro).
  template <class... Ts, class F> void eachRead(F&& fn) const {
    static_assert(sizeof...(Ts) > 0);
    const auto storages = std::tuple{findStorage<Ts>()...};
    if (std::apply([](auto*... s) { return ((s == nullptr) || ...); }, storages)) return;
    std::apply([&](const Storage<Ts>*... st) {
      const auto& idx = smallestIndices(st...);
      const size_t n = idx.size();
      for (size_t k = 0; k < n && k < idx.size(); ++k) {
        const u32 i = idx[k];
        if (dormant_[i] || !ids_.aliveIndex(i) || !(st->has(i) && ...)) continue;
        fn(Entity{i, ids_.generationOf(i)}, static_cast<const Ts&>(st->data[st->sparse[i]])...);
      }
    }, storages);
  }

  // Varre um componente T direto no vetor denso (memoria contigua, sem copia de indices e sem busca esparsa).
  template <class T, class F> void forEachDense(F&& fn) {
    auto* st = findStorage<T>();
    if (!st) return;
    st->touchBulk();
    const size_t n = st->data.size();
    for (size_t p = 0; p < n && p < st->data.size(); ++p) {
      const u32 i = st->denseIdx[p];
      if (dormant_[i] || !ids_.aliveIndex(i)) continue;
      fn(Entity{i, ids_.generationOf(i)}, st->data[p]);
    }
  }

  // Varre um componente T em paralelo diretamente sobre o array denso contiguo (zero alocacao, cache-friendly).
  template <class T, class F> void parallelEachDense(F&& fn, size_t grain = 512) {
    auto* st = findStorage<T>();
    if (!st || st->data.empty()) return;
    st->touchBulk();
    const size_t n = st->data.size();
    tool::parallelFor(n, grain, [&](size_t b, size_t e) {
      for (size_t p = b; p < e && p < st->data.size(); ++p) {
        const u32 i = st->denseIdx[p];
        if (dormant_[i] || !ids_.aliveIndex(i)) continue;
        fn(Entity{i, ids_.generationOf(i)}, st->data[p]);
      }
    });
  }

  // Igual a each, mas dividido em blocos entre os nucleos (pool persistente).
  template <class... Ts, class F> void parallelEach(F&& fn, size_t grain = 512) {
    static_assert(sizeof...(Ts) > 0);
    const auto storages = std::tuple{findStorage<Ts>()...};
    if (std::apply([](auto*... s) { return ((s == nullptr) || ...); }, storages)) return;
    std::apply([&](Storage<Ts>*... st) {
      const auto& idx = smallestIndices(st...);
      if (idx.empty()) return;
      const bool perEntity = idx.size() <= kMarkPerEntityMax;   // ver each: subconjunto pequeno marca so quem foi visitado
      if (perEntity) (st->touch(), ...); else (st->touchBulk(), ...);
      // Copia local apenas se houver risco de mutacao estrutural; para hot-loops paralelos, le direto de idx.
      tool::parallelFor(idx.size(), grain, [&](size_t b, size_t e) {
        for (size_t k = b; k < e && k < idx.size(); ++k) {
          const u32 i = idx[k];
          if (dormant_[i] || !ids_.aliveIndex(i) || !(st->has(i) && ...)) continue;
          if (perEntity) (st->markAt(i), ...);
          fn(Entity{i, ids_.generationOf(i)}, st->data[st->sparse[i]]...);
        }
      });
    }, storages);
  }

  // Visao SOMENTE LEITURA do vetor denso de um componente (dados contiguos + indice da entidade de cada posicao).
  // Serve para assinaturas/hash e para calculos em lote sem busca esparsa e sem marcar acesso mutavel. Invalida se o mundo mudar.
  template <class T> struct DenseView { const T* data = nullptr; const u32* idx = nullptr; size_t n = 0; };
  template <class T> DenseView<T> denseView() const {
    const auto* st = findStorage<T>();
    if (!st || st->data.empty()) return {};
    return {st->data.data(), st->denseIdx.data(), st->data.size()};
  }
  // Objetos criados daqui em diante nascem na ordem dos indices (a cena recriada pelo Stop fica na ordem em que estava).
  void reuseInOrder() { ids_.reuseInOrder(); }
  // Consulta por indice interno (para laços densos): vivo, geracao atual e adormecido.
  bool aliveIndex(u32 i) const { return ids_.aliveIndex(i); }
  u32 generationAt(u32 i) const { return ids_.generationOf(i); }
  bool dormantAt(u32 i) const { return i < dormant_.size() && dormant_[i] != 0; }

  template <class T> size_t storageCount() const {
    auto* st = findStorage<T>();
    return st ? st->size() : 0;
  }

  template <class T> size_t activeCount() const {
    auto* st = findStorage<T>();
    if (!st) return 0;
    size_t n = 0;
    for (u32 i : st->indices()) if (ids_.aliveIndex(i) && !dormant_[i]) ++n;
    return n;
  }

  template <class T> size_t count() const { return activeCount<T>(); }

  void setSimulating(Entity e, bool v) {
    if (alive(e)) sim_[e.index] = v ? 1 : 0;
  }
  bool isSimulating(Entity e) const { return alive(e) && sim_[e.index] != 0; }

  template <class F> void eachTagged(const TagMask& mask, F&& fn) {
    for (u32 i = 0; i < tags_.size(); ++i) {
      if (!ids_.aliveIndex(i) || dormant_[i] || !tags_[i].containsAll(mask)) continue;
      fn(Entity{i, ids_.generationOf(i)});
    }
  }

  template <class F> void eachEntity(F&& fn) const {
    for (u32 i = 0; i < tags_.size(); ++i)
      if (ids_.aliveIndex(i) && !dormant_[i]) fn(Entity{i, ids_.generationOf(i)});
  }

  // Como eachEntity, mas inclui as dormentes: quem guarda ou apaga a cena inteira (Play/Stop) nao pode perde-las.
  template <class F> void eachAlive(F&& fn) const {
    for (u32 i = 0; i < tags_.size(); ++i)
      if (ids_.aliveIndex(i)) fn(Entity{i, ids_.generationOf(i)});
  }

  // --- suporte ao DeleteAndReuse ----------------------------------------------------
  void setDormant(Entity e, bool v) {
    if (alive(e)) { dormant_[e.index] = v ? 1 : 0; touchStructure(); markEntity(e.index); }
  }
  bool isDormant(Entity e) const { return alive(e) && dormant_[e.index] != 0; }
  Entity renew(Entity e) {
    if (!ids_.alive(e)) return kNullHandle;
    const Entity r = ids_.renew(e);
    if (r.isNull()) return kNullHandle;
    touchStructure();
    markEntity(e.index);
    return r;
  }

  void resetTo(Entity e, const std::vector<ComponentId>& keep, const TagMask& mask) {
    if (!alive(e)) return;
    keepScratch_.assign(storages_.size(), 0);
    for (ComponentId k : keep) if (k < keepScratch_.size()) keepScratch_[k] = 1;
    for (ComponentId id = 0; id < storages_.size(); ++id)
      if (storages_[id] && !keepScratch_[id]) storages_[id]->remove(e.index);
    tags_[e.index] = mask;
    touchStructure();
    markEntity(e.index);
  }

  // Versao ESTRUTURAL: sobe em create, destroy, dormencia, renew e resetTo (muda quais entidades existem/participam).
  u64 structuralEpoch() const { return structEpoch_.load(std::memory_order_relaxed); }

  size_t liveCount() const { return ids_.liveCount(); }

  // --- MUDANCAS POR ENTIDADE (ver detail::ChangeTracker) --------------------------------------------------------------------
  // Uso tipico de um consumidor (cada um guarda o PROPRIO cursor `last`; varios consumidores nao se atrapalham):
  //   const u64 mark = world.changeMark();                       // 1) carimbo ANTES de olhar
  //   if (!world.changedSince<T>(last, [&](u32 idx) { ... }))    // 2) visita so quem mudou; false = varra tudo como antes
  //     fullScan();
  //   last = mark;                                               // 3) proxima vez, so o que mudar depois deste carimbo
  // O callback recebe o INDICE da entidade; a entidade pode ter perdido o componente (remocao tambem conta) ou ter morrido: confira.
  // Conta como mudanca: get/getByIndex NAO-const (mesmo que so tenha lido), add, remove e destroy. each/parallelEach/forEachDense
  // (acesso mutavel em massa) valem como "tudo mudou" (changedSince devolve false). eachRead/denseView/get const nao contam.
  u64 changeEpoch() const { return changeEpoch_.load(std::memory_order_relaxed); }
  u64 changeMark() {
    const u64 r = changeEpoch_.load(std::memory_order_relaxed);
    changeEpoch_.store(r + 1, std::memory_order_relaxed);   // escritas depois desta chamada tem carimbo > r
    entTrack_.maybeRotate(r);
    for (auto& s : storages_) if (s) s->rotateWindows(r);
    return r;
  }
  template <class T, class F> bool changedSince(u64 since, F&& fn) const {
    const auto* st = findStorage<T>();
    if (!st) return true;   // sem armazenamento nunca houve mudanca
    return st->track.visit(since, std::forward<F>(fn));
  }
  // Eventos de entidade: criar, destruir, dormencia, renew, resetTo.
  template <class F> bool entitiesChangedSince(u64 since, F&& fn) const { return entTrack_.visit(since, std::forward<F>(fn)); }
  // B3: ajusta o limite da janela de rastreio por componente (default 4096, faixa 64..65536).
  template <class T> void setChangeLimit(size_t maxEntries) {
    storage<T>().track.limit = std::clamp<size_t>(maxEntries, 64u, 65536u);
  }
  template <class T> u64 saturationCount() const {
    const auto* st = findStorage<T>();
    return st ? st->track.satCount.load(std::memory_order_relaxed) : 0u;
  }
  void setEntityChangeLimit(size_t maxEntries) { entTrack_.limit = std::clamp<size_t>(maxEntries, 64u, 65536u); }
  u64 entitySaturationCount() const noexcept { return entTrack_.satCount.load(std::memory_order_relaxed); }

private:
  struct IStorage {
    virtual ~IStorage() = default;
    virtual void remove(u32 index) = 0;
    virtual void rotateWindows(u64 markEpoch) = 0;   // chamado por World::changeMark
  };

  template <class T> struct Storage final : IStorage {
    std::vector<u32> sparse; // indice da entidade -> posicao densa
    std::vector<u32> denseIdx;
    std::vector<T> data;
    // Versao do componente (ver World::epochOf). Escrita sem RMW atomico: threads concorrentes podem perder um incremento, mas o
    // valor sempre sobe em relacao ao que um leitor viu antes da escrita, que e o que importa.
    std::atomic<u64> epoch{1};
    void touch() { epoch.store(epoch.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed); }
    // Mudanca por entidade (ver detail::ChangeTracker). `clock` e o contador global de mudancas do World dono.
    detail::ChangeTracker track;
    const std::atomic<u64>* clock = nullptr;
    u64 now() const { return clock ? clock->load(std::memory_order_relaxed) : 1; }
    void touchAt(u32 i) { touch(); track.mark(i, now()); }          // escrita em UMA entidade
    void markAt(u32 i) { track.mark(i, now()); }                    // so o rastreio por entidade (a versao do componente ja subiu)
    void touchBulk() { touch(); track.markBulk(now()); }            // escrita em massa: consumidores varrem tudo
    void rotateWindows(u64 markEpoch) override { track.maybeRotate(markEpoch); }

    bool has(u32 i) const { return i < sparse.size() && sparse[i] != kInvalidIndex; }
    T* get(u32 i) { return has(i) ? &data[sparse[i]] : nullptr; }
    const T* get(u32 i) const { return has(i) ? &data[sparse[i]] : nullptr; }
    size_t size() const { return data.size(); }
    const std::vector<u32>& indices() const { return denseIdx; }

    T& set(u32 i, T&& v) {
      if (i == kInvalidIndex) throw std::out_of_range("ECS Storage::set: invalid entity index");
      const size_t need = static_cast<size_t>(i) + 1;
      if (need > sparse.size()) { sparse.resize(need, kInvalidIndex); track.ensureSize(sparse.size()); }
      if (sparse[i] != kInvalidIndex) {
        touch();
        track.mark(i, now());
        return data[sparse[i]] = std::move(v);
      }
      if (data.size() >= static_cast<size_t>(kInvalidIndex)) throw std::length_error("ECS Storage::set: dense index overflow");
      const u32 densePos = static_cast<u32>(data.size());
      data.push_back(std::move(v));
      try {
        denseIdx.push_back(i);
      } catch (...) {
        data.pop_back();
        throw;
      }
      sparse[i] = densePos;
      touch();
      track.mark(i, now());
      return data.back();
    }

    void remove(u32 i) override {
      if (!has(i)) return;
      touch();
      track.mark(i, now());
      const u32 pos = sparse[i];
      const u32 last = denseIdx.back();
      if (pos != denseIdx.size() - 1) {
        data[pos] = std::move(data.back());
        denseIdx[pos] = last;
        sparse[last] = pos;
      }
      data.pop_back();
      denseIdx.pop_back();
      sparse[i] = kInvalidIndex;
    }
  };

  template <class... Ts> static const std::vector<u32>& smallestIndices(const Storage<Ts>*... st) {
    const std::vector<u32>* best = nullptr;
    size_t n = static_cast<size_t>(-1);
    ((st->size() < n ? (n = st->size(), best = &st->indices()) : nullptr), ...);
    return *best;
  }

  template <class T> Storage<T>& storage() {
    const ComponentId id = componentId<T>();
    if (id >= storages_.size()) storages_.resize(id + 1);
    if (!storages_[id]) { auto st = std::make_unique<Storage<T>>(); st->clock = &changeEpoch_; storages_[id] = std::move(st); }
    return static_cast<Storage<T>&>(*storages_[id]);
  }

  template <class T> Storage<T>* findStorage() const {
    const ComponentId id = componentId<T>();
    return id < storages_.size() ? static_cast<Storage<T>*>(storages_[id].get()) : nullptr;
  }

  void ensure(u32 index) {
    if (index >= tags_.size()) {
      tags_.resize(index + 1);
      dormant_.resize(index + 1, 0); // uint8_t em vez de std::vector<bool> (bit-packed lento e nao thread-safe)
      sim_.resize(index + 1, 1);
    }
  }

  // Copia proibida: cada copia devolveria o mesmo vetor duas vezes.
  struct ScratchLease {
    World& w;
    std::vector<u32>& v;
    ScratchLease(World& world, std::vector<u32>& vec) : w(world), v(vec) {}
    ScratchLease(const ScratchLease&) = delete;
    ScratchLease& operator=(const ScratchLease&) = delete;
    ~ScratchLease() { --w.scratchDepth_; }
  };

  ScratchLease lease() {
    if (scratchDepth_ == scratch_.size()) scratch_.emplace_back();
    std::vector<u32>& v = scratch_[scratchDepth_++];
    v.clear();
    return ScratchLease{*this, v};
  }

  // Evento de entidade (criar/destruir/dormencia/renew/resetTo) para o rastreador de entidades.
  void markEntity(u32 i) { entTrack_.ensureSize(static_cast<size_t>(i) + 1); entTrack_.mark(i, changeEpoch_.load(std::memory_order_relaxed)); }
  std::atomic<u64> changeEpoch_{1};   // carimbo global de mudanca (sobe em changeMark)
  detail::ChangeTracker entTrack_;
  void touchStructure() { structEpoch_.store(structEpoch_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed); }
  std::atomic<u64> structEpoch_{1};
  HandleAllocator ids_;
  std::vector<std::unique_ptr<IStorage>> storages_;
  std::vector<TagMask> tags_;
  std::vector<uint8_t> dormant_;                // 1 byte por entidade (thread-safe; std::vector<bool> era bit-packed)
  std::vector<char> sim_;                       // 1 = simulando (padrao), 0 = fora da simulacao
  std::vector<char> keepScratch_;               // reserva de resetTo (evita alocar a cada reuso)
  mutable std::deque<std::vector<u32>> scratch_; // reserva de vetores de indices (ver lease)
  size_t scratchDepth_ = 0;
};

} // namespace tool
