// Agrupamento para instanciamento (P1): ordem estavel, lotes por malha e textura, limite por lote.
#include "test.hpp"
#include "tool/render/instance_batch.hpp"
#include "tool/render/render_queue.hpp"

#include <memory>

using namespace tool::render;

namespace {
std::uint32_t total(const BatchPlan& p) {
  std::uint32_t s = 0;
  for (const InstanceBatch& b : p.batches) s += b.count;
  return s;
}
}  // namespace

TEST(instance_batch_empty) {
  const BatchPlan p = planInstanceBatches({});
  CHECK(p.batches.empty());
  CHECK(p.order.empty());
}

TEST(instance_batch_same_mesh_one_draw) {
  std::vector<BatchItem> items(5, BatchItem{7, 3});
  const BatchPlan p = planInstanceBatches(items);
  CHECK(p.batches.size() == 1);
  CHECK(p.batches[0].count == 5);
  CHECK(p.batches[0].first == 0);
  CHECK(total(p) == items.size());
}

TEST(instance_batch_interleaved_meshes_grouped_stable) {
  // A B A B: dois lotes; dentro de cada malha a ordem original fica (0,2 e depois 1,3).
  const std::vector<BatchItem> items = {{1, 0}, {2, 0}, {1, 0}, {2, 0}};
  const BatchPlan p = planInstanceBatches(items);
  CHECK(p.batches.size() == 2);
  CHECK(p.batches[0].mesh == 1 && p.batches[0].count == 2 && p.batches[0].first == 0);
  CHECK(p.batches[1].mesh == 2 && p.batches[1].count == 2 && p.batches[1].first == 2);
  CHECK(p.order[0] == 0 && p.order[1] == 2 && p.order[2] == 1 && p.order[3] == 3);
}

TEST(instance_batch_texture_splits_same_mesh) {
  const std::vector<BatchItem> items = {{1, 10}, {1, 20}, {1, 10}};
  const BatchPlan p = planInstanceBatches(items);
  CHECK(p.batches.size() == 2);
  CHECK(p.batches[0].texture == 10 && p.batches[0].count == 2);
  CHECK(p.batches[1].texture == 20 && p.batches[1].count == 1);
}

TEST(instance_batch_max_per_batch_splits) {
  std::vector<BatchItem> items(7, BatchItem{4, 0});
  const BatchPlan p = planInstanceBatches(items, 3);
  CHECK(p.batches.size() == 3);
  CHECK(p.batches[0].count == 3 && p.batches[0].first == 0);
  CHECK(p.batches[1].count == 3 && p.batches[1].first == 3);
  CHECK(p.batches[2].count == 1 && p.batches[2].first == 6);
  CHECK(total(p) == 7);
}

TEST(instance_batch_reuses_output_plan) {
  const std::vector<BatchItem> items = {{2, 0}, {1, 0}, {2, 0}};
  BatchPlan reused;
  reused.order = {99, 99, 99, 99};
  reused.batches = {{99, 99, 0, 4}};
  planInstanceBatches(items, reused);
  CHECK(reused.order.size() == 3);
  CHECK(reused.order[0] == 1 && reused.order[1] == 0 && reused.order[2] == 2);
  CHECK(reused.batches.size() == 2);
  CHECK(total(reused) == items.size());
}

TEST(instance_batch_order_is_permutation) {
  std::vector<BatchItem> items;
  for (std::uint64_t i = 0; i < 50; ++i) items.push_back({i % 4, i % 3});
  const BatchPlan p = planInstanceBatches(items, 5);
  CHECK(p.order.size() == items.size());
  std::vector<int> seen(items.size(), 0);
  for (std::uint32_t idx : p.order) { CHECK(idx < items.size()); seen[idx]++; }
  for (int s : seen) CHECK(s == 1);
  CHECK(total(p) == items.size());
  // Dentro de cada lote, todos os itens tem a mesma chave.
  for (const InstanceBatch& b : p.batches)
    for (std::uint32_t k = b.first; k < b.first + b.count; ++k) {
      CHECK(items[p.order[k]].mesh == b.mesh);
      CHECK(items[p.order[k]].texture == b.texture);
    }
}

TEST(instance_batch_queue_plan_maps_order_to_queue_positions) {
  const std::vector<std::uint32_t> queue = {42, 13, 99};
  std::vector<BatchItem> items = {{77, 88}};
  BatchPlan plan;
  planQueuedBatches(queue, items, plan, [](std::uint32_t item) {
    return BatchItem{item == 13 ? 1u : 2u, 0u};
  }, 1);
  CHECK(plan.order.size() == queue.size());
  CHECK(queue[plan.order[0]] == 13);
  CHECK(queue[plan.order[1]] == 42);
  CHECK(queue[plan.order[2]] == 99);
  CHECK(plan.batches.size() == 3);
  CHECK(total(plan) == queue.size());
}

TEST(instance_batch_adjacent_preserves_order_and_splits_runs) {
  const std::vector<BatchItem> items = {{1, 0}, {1, 0}, {2, 0}, {1, 0}, {1, 0}, {1, 0}};
  BatchPlan plan;
  planAdjacentInstanceBatches(items, plan, 2);
  CHECK(plan.order.size() == items.size());
  for (std::uint32_t i = 0; i < plan.order.size(); ++i) CHECK(plan.order[i] == i);
  CHECK(plan.batches.size() == 4);
  CHECK(plan.batches[0].mesh == 1 && plan.batches[0].first == 0 && plan.batches[0].count == 2);
  CHECK(plan.batches[1].mesh == 2 && plan.batches[1].first == 2 && plan.batches[1].count == 1);
  CHECK(plan.batches[2].mesh == 1 && plan.batches[2].first == 3 && plan.batches[2].count == 2);
  CHECK(plan.batches[3].mesh == 1 && plan.batches[3].first == 5 && plan.batches[3].count == 1);
  CHECK(total(plan) == items.size());
}

// BUG-384: a chave de malha vem so do handle. Duas copias da mesma malha em enderecos diferentes dao a mesma chave.
TEST(instance_batch_mesh_key_ignores_address) {
  auto a = std::make_unique<tool::Handle>(tool::Handle{5, 2});
  auto b = std::make_unique<tool::Handle>(tool::Handle{5, 2});
  CHECK(a.get() != b.get());
  CHECK(meshBatchKey(*a) == meshBatchKey(*b));
  CHECK(meshBatchKey(*a) != meshBatchKey(tool::Handle{6, 2}));   // outro indice
  CHECK(meshBatchKey(*a) != meshBatchKey(tool::Handle{5, 3}));   // outra geracao
}

TEST(instance_gpu_layout_matches_object_cb) {
  CHECK(sizeof(InstanceGPU) == 160);
}

TEST(render_queues_select_pass_items_by_index) {
  const std::vector<RenderQueueItem> items = {
      {true, false, true, true, true},
      {false, true, true, false, true},
      {true, false, false, false, false},
      {false, false, true, true, true},
  };
  RenderQueues queues;
  queues.opaque = {99};
  queues.emissive = {99};
  buildRenderQueues(items, queues);
  CHECK(queues.opaque.size() == 2 && queues.opaque[0] == 0 && queues.opaque[1] == 2);
  CHECK(queues.transparent.size() == 1 && queues.transparent[0] == 1);
  CHECK(queues.emissive.size() == 1 && queues.emissive[0] == 0);
  CHECK(queues.prepass.size() == 1 && queues.prepass[0] == 0);
  CHECK(queues.shadowCasters.size() == 1 && queues.shadowCasters[0] == 0);
}

// Invariantes do plano de lotes (docs/planos/02_RENDER_DRAW_CALLS.md 7.2), com entradas pseudoaleatorias deterministicas:
// - order e uma permutacao completa; - lotes contiguos (first de cada um = fim do anterior); - soma de count = n;
// - nenhum lote acima de maxPerBatch; - malha e textura uniformes dentro de cada lote.
namespace {
void checkPlanInvariants(const std::vector<BatchItem>& items, const BatchPlan& plan, std::uint32_t maxPerBatch) {
  const std::size_t n = items.size();
  CHECK(plan.order.size() == n);
  std::vector<int> seen(n, 0);
  for (std::uint32_t idx : plan.order) {
    CHECK(idx < n);
    if (idx < n) ++seen[idx];
  }
  for (int c : seen) CHECK(c == 1);
  std::uint32_t expectFirst = 0;
  for (const InstanceBatch& b : plan.batches) {
    CHECK(b.first == expectFirst);
    CHECK(b.count > 0);
    if (maxPerBatch != 0) CHECK(b.count <= maxPerBatch);
    for (std::uint32_t k = b.first; k < b.first + b.count && k < plan.order.size(); ++k) {
      const BatchItem& it = items[plan.order[k]];
      CHECK(it.mesh == b.mesh);
      CHECK(it.texture == b.texture);
    }
    expectFirst += b.count;
  }
  CHECK(expectFirst == n);
  CHECK(total(plan) == n);
}

std::vector<BatchItem> pseudoRandomItems(std::uint32_t seed, std::size_t n) {
  std::vector<BatchItem> out;
  std::uint32_t s = seed * 2654435761u + 1u;
  for (std::size_t i = 0; i < n; ++i) {
    s = s * 1664525u + 1013904223u;
    const std::uint64_t mesh = (s >> 8) % 5u;
    s = s * 1664525u + 1013904223u;
    const std::uint64_t tex = (s >> 8) % 3u;
    out.push_back({mesh, tex});
  }
  return out;
}
}  // namespace

TEST(instance_plan_invariants_hold_for_random_inputs) {
  for (std::uint32_t seed = 1; seed <= 40; ++seed) {
    const std::size_t n = (seed * 37u) % 200u;
    const auto items = pseudoRandomItems(seed, n);
    for (std::uint32_t maxPer : {0u, 1u, 7u, 64u}) {
      BatchPlan plan;
      planInstanceBatches(items, plan, maxPer);
      checkPlanInvariants(items, plan, maxPer);
    }
  }
}

TEST(adjacent_plan_keeps_original_order_and_invariants) {
  for (std::uint32_t seed = 1; seed <= 40; ++seed) {
    const auto items = pseudoRandomItems(seed + 1000u, (seed * 53u) % 180u);
    BatchPlan plan;
    planAdjacentInstanceBatches(items, plan, 16);
    // Transparencia: a ordem de desenho nao pode mudar, so o agrupamento de vizinhos.
    for (std::size_t k = 0; k < plan.order.size(); ++k) CHECK(plan.order[k] == k);
    checkPlanInvariants(items, plan, 16);
  }
}

TEST(stable_sort_with_side_keeps_ties_and_moves_the_side_array) {
  struct Item { int key; int id; };
  std::vector<Item> items = {{2, 0}, {1, 1}, {2, 2}, {1, 3}, {0, 4}};
  std::vector<int> slots = {10, 11, 12, 13, 14};
  std::vector<std::uint32_t> scratch;
  stableSortWithSide(items, slots, scratch, [](const Item& a, const Item& b) { return a.key < b.key; });
  const int expected[] = {4, 1, 3, 0, 2};
  for (int i = 0; i < 5; ++i) CHECK(items[i].id == expected[i] && slots[i] == 10 + expected[i]);
}
