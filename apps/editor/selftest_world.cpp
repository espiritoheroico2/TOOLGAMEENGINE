// Autoteste do editor (selftest.hpp), parte: chunks, configuracoes do projeto, ray tracing basico e Entity Manager.
#include "selftest_context.hpp"
#include "selftest_rhi.hpp"
#include "dev_flags.hpp"
#include "color_popup.hpp"
#include "settings_model.hpp"
#include "canvas_elems_model.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "tool/rhi/null_device.hpp"
#include "spriteui_diagnostics.hpp"
#include "selftest_p1.hpp"
#include <algorithm>

namespace editor {

void selfTestWorld(SelfTestContext& t) {
  const SelfTestCheck& check = t.check;
  Editor& ed = t.ed;
  const fs::path& tmp = t.tmp;

  { // chunks de blocos: Greedy Meshing 2D, editar sobe a revisao, cache refeito, EntityManager + LOD, ida e volta na cena
    VoxelChunk full; for (auto& b : full.blocks) b = 1;
    ChunkMeshes cmFull; buildChunkMeshes(full, cmFull);
    check(cmFull.faces == 6 && cmFull.byType[1].idx.size() == 36, "voxel: Greedy Meshing merges a solid 16^3 chunk into 6 outer quads (256x reduction)");
    VoxelChunk one; one.blocks[VoxelChunk::index(5, 5, 5)] = 2;
    ChunkMeshes cmOne; buildChunkMeshes(one, cmOne);
    check(cmOne.faces == 6 && cmOne.byType[2].pos.size() == 24, "voxel: a single block has 6 faces");
    VoxelChunk two; two.blocks[VoxelChunk::index(5, 5, 5)] = 2; two.blocks[VoxelChunk::index(6, 5, 5)] = 2;
    ChunkMeshes cmTwo; buildChunkMeshes(two, cmTwo);
    check(cmTwo.faces == 6, "voxel: Greedy Meshing merges two touching same-type blocks into 6 quads");
    VoxelChunk diff; diff.blocks[VoxelChunk::index(5, 5, 5)] = 2; diff.blocks[VoxelChunk::index(6, 5, 5)] = 3;
    ChunkMeshes cmDiff; buildChunkMeshes(diff, cmDiff);
    check(cmDiff.faces == 10, "voxel: two touching blocks of different types hide internal face and stay separate (10 faces)");
    VoxelChunk rt; fillTerrain(rt, 2, -1);
    const unsigned r0 = rt.revision;
    check(setBlock(rt, 0, 15, 0, 4) && rt.revision == r0 + 1 && !setBlock(rt, 0, 15, 0, 4), "voxel: an edit bumps the revision once; the same value changes nothing");
    check(!setBlock(rt, 16, 0, 0, 1) && !setBlock(rt, 0, 0, 0, kBlockTypes), "voxel: out-of-range edits are refused");
    const tool::Entity ve = ed.scene.world().create();
    ed.scene.world().add<Transform>(ve, Transform{});
    ed.scene.world().add<VoxelChunk>(ve, rt);
    check(ed.chunkMeshesOf(ve, rt).revision == rt.revision, "voxel: the mesh cache follows the chunk revision");
    ed.emSyncScene();
    check(ed.emStore_ && ed.emChunks_.find(ve.index) != ed.emChunks_.end(), "voxel: VoxelChunk registers proxies into EntityManager (GPU-driven + LOD)");
    VoxelChunk* live = ed.scene.world().get<VoxelChunk>(ve);
    setBlock(*live, 1, 15, 1, 6);
    check(ed.chunkMeshesOf(ve, *live).revision == live->revision, "voxel: the cache is rebuilt after an edit");
    live->palette[6][3] = 0.5f;   // alfa da cor do tipo 6 (color picker padrao): tem que sobreviver ao salvar
    const VoxelChunk expect = *live;   // copia por valor: carregar a cena pode realocar os componentes
    const tool::Entity back = loadEntity(ed.scene, saveEntity(ed.scene, ve));
    const VoxelChunk* bv = ed.scene.world().alive(back) ? ed.scene.world().get<VoxelChunk>(back) : nullptr;
    check(bv && std::memcmp(bv->blocks, expect.blocks, sizeof expect.blocks) == 0, "voxel: blocks survive a scene save/load (RLE round trip)");
    check(bv && bv->palette[6][0] == expect.palette[6][0] && bv->cell == expect.cell, "voxel: palette and block size survive a save/load");
    check(bv && std::abs(bv->palette[6][3] - 0.5f) < 1e-4f && bv->palette[1][3] == 1.f, "voxel: palette alpha survives a save/load (new blocks are opaque)");
    { // cena antiga: paleta so com RGB (8 tipos x 3) carrega cada cor no tipo certo, com alfa 1
      tool::Json oldV = saveEntity(ed.scene, ve);
      tool::Json vo = oldV["voxels"];
      tool::Json pal = tool::Json::array();
      for (int t = 0; t < kBlockTypes; ++t) for (int c = 0; c < 3; ++c) pal.push(static_cast<double>(expect.palette[t][c]));
      vo.set("palette", pal); oldV.set("voxels", vo);
      const tool::Entity ob = loadEntity(ed.scene, oldV);
      const VoxelChunk* ov = ed.scene.world().alive(ob) ? ed.scene.world().get<VoxelChunk>(ob) : nullptr;
      check(ov && std::abs(ov->palette[6][0] - expect.palette[6][0]) < 1e-5f && std::abs(ov->palette[6][2] - expect.palette[6][2]) < 1e-5f &&
                ov->palette[6][3] == 1.f && std::abs(ov->palette[2][1] - expect.palette[2][1]) < 1e-5f,
            "voxel: old RGB-only palette loads each color in its block type, with alpha 1");
    }
    clearChunk(rt);
    check(solidCount(rt) == 0, "voxel: clear empties the chunk");
    tool::Entity mv = ed.makeVoxel("Chunk", 1, 0, false);
    check(ed.scene.world().get<Transform>(mv)->pos[0] == 16.f * ed.scene.world().get<VoxelChunk>(mv)->cell, "voxel: chunk (1,0) sits one chunk span to the right");
    // Imagem de conferencia (so com TOOL_VOXEL_SHOT=<arquivo.ppm>): 3x3 chunks de terreno vistos pela camera.
    if (!devFlags().voxelShot.empty()) { const char* shotPath = devFlags().voxelShot.c_str();
      std::vector<tool::Entity> grid;
      for (int cz = 0; cz < 3; ++cz) for (int cx = 0; cx < 3; ++cx) grid.push_back(ed.makeVoxel("Chunk", cx, cz, true));
      tool::Camera cam; cam.eye = {16, 16, 40}; cam.target = {16, 4, 16}; cam.up = {0, 1, 0}; cam.fovY = 0.9f; cam.nearZ = 0.1f; cam.farZ = 300.f;
      const int W = 640, H = 360;
      const tool::u8* px = ed.renderView(cam, W, H);
      if (px) if (std::FILE* f = std::fopen(shotPath, "wb")) {
        std::fprintf(f, "P6\n%d %d\n255\n", W, H);
        for (int i = 0; i < W * H; ++i) std::fwrite(px + i * 4, 1, 3, f);
        std::fclose(f);
      }
      for (tool::Entity g : grid) ed.scene.world().destroy(g);
    }
    ed.scene.world().destroy(mv); ed.scene.world().destroy(ve); if (ed.scene.world().alive(back)) ed.scene.world().destroy(back);
  }

  { // mapa de teste: side x side chunks, centrados na origem, sem costura (cada chunk na sua celula da grade)
    const int made = ed.generateChunkMap(3);
    int count = 0; float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
    ed.scene.world().each<VoxelChunk>([&](tool::Entity e, VoxelChunk&) {
      ++count; const Transform* t = ed.scene.world().get<Transform>(e);
      minX = std::min(minX, t->pos[0]); maxX = std::max(maxX, t->pos[0]); minZ = std::min(minZ, t->pos[2]); maxZ = std::max(maxZ, t->pos[2]);
    });
    const float span = VoxelChunk{}.cell * kChunkSize;
    check(made == 9 && count == 9, "chunk map: 3 x 3 chunks are created (old chunks are replaced)");
    check(std::fabs((maxX - minX) - 2 * span) < 1e-3f && std::fabs((maxZ - minZ) - 2 * span) < 1e-3f, "chunk map: the chunks are spaced one span apart, with no gaps");
    check(std::fabs(minX + span) < 1e-3f && std::fabs(maxX - span) < 1e-3f, "chunk map: the map is centered on the origin");
    ed.generateChunkMap(1);
  }
  { // configuracoes de oclusao e ray tracing: ida e volta pelo project.json (render.occlusionCull, render.lighting.rtAo*)
    RenderSettings r; r.occlusionCull = false; r.lighting.rayTracing = false; r.lighting.rtAo = true; r.lighting.rtAoRays = 24; r.lighting.rtAoRadius = 1.25f;
    const RenderSettings back = loadRenderSettings(saveRenderSettings(r));
    check(!back.occlusionCull, "render settings: occlusion culling survives save and load");
    check(!back.lighting.rayTracing && back.lighting.rtAo && back.lighting.rtAoRays == 24 && std::fabs(back.lighting.rtAoRadius - 1.25f) < 1e-4f, "render settings: ray tracing master and RT AO survive save and load");
    const RenderSettings def = loadRenderSettings(saveRenderSettings(RenderSettings{}));
    check(def.occlusionCull && def.lighting.rayTracing && !def.lighting.rtAo, "render settings: occlusion on, ray tracing master on and RT AO off by default");
    { // modo de oclusao (gpu/cpu/off): padrao gpu, ida e volta, valor desconhecido volta ao padrao
      RenderSettings m; m.occlusionMode = "cpu";
      tool::Json bad = saveRenderSettings(RenderSettings{}); bad.set("occlusionMode", std::string("xyz"));
      check(def.occlusionMode == "gpu" && loadRenderSettings(saveRenderSettings(m)).occlusionMode == "cpu" && loadRenderSettings(bad).occlusionMode == "gpu",
            "render settings: occlusion mode defaults to gpu, survives save and load, unknown value falls back to gpu");
    }
    check(::editor::settings_model::ClampSimplifyAmount(2.f) == ::editor::settings_model::kSimplifyAmountMax &&
          ::editor::settings_model::ClampSimplifyAmount(-1.f) == 0.f && ::editor::settings_model::ClampSimplifyDistance(1.f) == ::editor::settings_model::kSimplifyDistanceMin,
          "simplify settings: amount and distance are clamped to their ranges");
    // F0 do ray tracing: o dispositivo nulo nao tem RT por GPU e o texto de status escolhido e o de "indisponivel".
    {
      tool::rhi::NullDevice nullDev;
      check(!nullDev.supportsRayTracing(), "ray tracing: NullDevice reports no GPU ray tracing");
      check(std::strstr(::editor::settings_model::RayTracingGpuStatusKey(nullDev.supportsRayTracing()), "unavailable") != nullptr &&
            std::strstr(::editor::settings_model::RayTracingGpuStatusKey(true), "available") != nullptr &&
            std::strstr(::editor::settings_model::RayTracingGpuStatusKey(true), "unavailable") == nullptr,
            "ray tracing: status text is 'unavailable' when the device has no RT");
    }
    // F1 do ray tracing: um BLAS (cubo unitario) e um TLAS com ele, num dispositivo D3D12 real. Sem dispositivo ou sem RT, o teste
    // e pulado (com aviso), para o selftest continuar valendo em maquinas sem a GPU adequada.
    {
      tool::rhi::DeviceInfo di;
      di.backend = tool::rhi::Backend::D3D12;
      di.width = 64; di.height = 64;
      auto gpu = editor::createSelftestGpuDevice(di);
      if (!gpu || !gpu->supportsRayTracing()) {
        std::printf("  skip: ray tracing BLAS/TLAS (dispositivo D3D12 com RT indisponivel)\n");
      } else {
        // Cubo de lado 1: 8 vertices float3 (stride 12) e 12 triangulos com indices u32.
        const float verts[24] = {-.5f, -.5f, -.5f, .5f, -.5f, -.5f, .5f, .5f, -.5f, -.5f, .5f, -.5f,
                                 -.5f, -.5f, .5f,  .5f, -.5f, .5f,  .5f, .5f, .5f,  -.5f, .5f, .5f};
        const std::uint32_t idx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                       2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 0, 4, 7, 0, 7, 3};
        tool::rhi::BufferDesc vd; vd.size = sizeof(verts); vd.usage = tool::rhi::BufferUsage::Vertex; vd.rayTracing = true;
        tool::rhi::BufferDesc id; id.size = sizeof(idx); id.usage = tool::rhi::BufferUsage::Index; id.rayTracing = true;
        const tool::rhi::BufferId vb = gpu->createBuffer(vd, verts);
        const tool::rhi::BufferId ib = gpu->createBuffer(id, idx);
        tool::rhi::AccelGeometry geo;
        geo.vertices = vb; geo.vertexStride = 12; geo.vertexCount = 8; geo.indices = ib; geo.indexCount = 36;
        const tool::rhi::AccelId blas = gpu->buildBlas(geo);
        tool::rhi::AccelInstance inst;
        inst.blas = blas; inst.userId = 7;
        const tool::rhi::AccelId tlas = gpu->buildTlas(&inst, 1);
        check(!blas.isNull() && !tlas.isNull(), "ray tracing F1: BLAS e TLAS do cubo sao criados na GPU");
        // Reconstruir o mesmo TLAS (cena com transformacao mutavel) devolve o mesmo handle.
        inst.transform[3] = 2.f;
        const tool::rhi::AccelId again = gpu->buildTlas(&inst, 1, tlas);
        check(!again.isNull() && again.index == tlas.index, "ray tracing F1: reconstruir o TLAS reaproveita o handle");
        // Ray query no compute: o raio em x=0 atinge o cubo (instancia com id 7, t ~ 4,5); o raio em x=5 passa ao lado.
        inst.transform[3] = 0.f;
        gpu->buildTlas(&inst, 1, tlas);
        const char* rq = R"(
RaytracingAccelerationStructure Scene;
RWStructuredBuffer<float> Out;
[numthreads(1, 1, 1)]
void main() {
  RayDesc r; r.Origin = float3(0, 0, -5); r.Direction = float3(0, 0, 1); r.TMin = 0.001; r.TMax = 100.0;
  RayQuery<RAY_FLAG_NONE> q;
  q.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, r);
  while (q.Proceed()) { }
  Out[0] = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
  Out[1] = q.CommittedRayT();
  Out[2] = (float)q.CommittedInstanceID();
  RayDesc m; m.Origin = float3(5, 0, -5); m.Direction = float3(0, 0, 1); m.TMin = 0.001; m.TMax = 100.0;
  RayQuery<RAY_FLAG_NONE> q2;
  q2.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, m);
  while (q2.Proceed()) { }
  Out[3] = q2.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
}
)";
        tool::rhi::ShaderDesc rsd; rsd.stage = tool::rhi::ShaderStage::Compute; rsd.entry = "main"; rsd.name = "ray_query_test";
        rsd.source = rq; rsd.rayQuery = true;
        const tool::rhi::ShaderId rcs = gpu->createShader(rsd);
        tool::rhi::PipelineDesc rpd; rpd.cs = rcs; rpd.name = "ray_query_test"; rpd.accelNames = {"Scene"}; rpd.storageRWNames = {"Out"};
        const tool::rhi::PipelineId rpso = rcs.isNull() ? tool::rhi::PipelineId{} : gpu->createPipeline(rpd);
        tool::rhi::BufferDesc od; od.size = 16; od.usage = tool::rhi::BufferUsage::StorageRW; od.elementStride = 4;
        const tool::rhi::BufferId outBuf = gpu->createBuffer(od, nullptr);
        if (!rpso.isNull() && !outBuf.isNull()) {
          auto cl = gpu->beginCommands();
          cl->setPipeline(rpso);
          cl->setAccel(0, tlas);
          cl->setStorageRW(0, outBuf);
          cl->dispatch(1, 1, 1);
          gpu->submit(*cl);
        }
        std::vector<std::uint8_t> raw;
        const bool rqOk = !rpso.isNull() && gpu->readBuffer(outBuf, raw) && raw.size() >= 16;
        float res[4] = {0.f, 0.f, 0.f, 0.f};
        if (rqOk) std::memcpy(res, raw.data(), sizeof res);
        check(rqOk && res[0] == 1.f && res[1] > 4.4f && res[1] < 4.6f && res[2] == 7.f && res[3] == 0.f,
              "ray tracing F1: ray query acerta o cubo (t ~ 4,5, instancia 7) e erra o raio ao lado");
        gpu->destroyAccel(tlas);
        gpu->destroyAccel(blas);
        gpu->destroy(ib);
        gpu->destroy(vb);
      }
    }
  }

  // F1b do ray tracing: os passos que a sombra do sol do renderer usa (vertices de 32 bytes com posicao no inicio, TLAS com
  // capacidade maior que o numero de instancias, reconstrucao com menos instancias e ray query com ACCEPT_FIRST_HIT).
  {
    tool::rhi::DeviceInfo di;
    di.backend = tool::rhi::Backend::D3D12;
    di.width = 64; di.height = 64;
    auto gpu = editor::createSelftestGpuDevice(di, "ray tracing (RTInst)");
    if (gpu && gpu->supportsRayTracing()) {
      const float corners[24] = {-.5f, -.5f, -.5f, .5f, -.5f, -.5f, .5f, .5f, -.5f, -.5f, .5f, -.5f,
                                 -.5f, -.5f, .5f,  .5f, -.5f, .5f,  .5f, .5f, .5f,  -.5f, .5f, .5f};
      float verts[64] = {};   // 8 vertices x 8 floats: posicao, normal (zero), uv (zero)
      for (int i = 0; i < 8; ++i) for (int k = 0; k < 3; ++k) verts[i * 8 + k] = corners[i * 3 + k];
      const std::uint32_t idx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                     2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 0, 4, 7, 0, 7, 3};
      tool::rhi::BufferDesc vd; vd.size = sizeof(verts); vd.usage = tool::rhi::BufferUsage::Vertex; vd.rayTracing = true;
      tool::rhi::BufferDesc id; id.size = sizeof(idx); id.usage = tool::rhi::BufferUsage::Index; id.rayTracing = true;
      const tool::rhi::BufferId vb = gpu->createBuffer(vd, verts);
      const tool::rhi::BufferId ib = gpu->createBuffer(id, idx);
      tool::rhi::AccelGeometry geo;
      geo.vertices = vb; geo.vertexStride = 32; geo.vertexCount = 8; geo.indices = ib; geo.indexCount = 36;
      const tool::rhi::AccelId blas = gpu->buildBlas(geo);
      // Instancia com translacao em x (matriz 3x4 linha-maior: translacao nos indices 3, 7 e 11).
      auto place = [](tool::rhi::AccelInstance& in, tool::rhi::AccelId b, float x, std::uint32_t id2) {
        in = tool::rhi::AccelInstance{};
        in.blas = b; in.userId = id2;
        in.transform[0] = in.transform[5] = in.transform[10] = 1.f;
        in.transform[3] = x;
      };
      tool::rhi::AccelInstance four[4];
      place(four[0], blas, 100.f, 0); place(four[1], blas, 0.f, 1); place(four[2], blas, 110.f, 2); place(four[3], blas, 120.f, 3);
      const tool::rhi::AccelId tlas = gpu->buildTlas(four, 4);
      tool::rhi::AccelInstance two[2];
      place(two[0], blas, 100.f, 0); place(two[1], blas, 0.f, 1);
      const tool::rhi::AccelId again = gpu->buildTlas(two, 2, tlas);   // menos instancias que a capacidade
      const char* rq = R"(
RaytracingAccelerationStructure Scene;
RWStructuredBuffer<float> Out;
[numthreads(1, 1, 1)]
void main() {
  RayDesc r; r.Origin = float3(0, 0, -5); r.Direction = float3(0, 0, 1); r.TMin = 0.001; r.TMax = 100.0;
  RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
  q.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, r);
  while (q.Proceed()) { }
  Out[0] = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
  Out[1] = q.CommittedRayT();
  Out[2] = (float)q.CommittedInstanceID();
}
)";
      tool::rhi::ShaderDesc rsd; rsd.stage = tool::rhi::ShaderStage::Compute; rsd.entry = "main"; rsd.name = "ray_query_test_f1b";
      rsd.source = rq; rsd.rayQuery = true;
      const tool::rhi::ShaderId rcs = gpu->createShader(rsd);
      tool::rhi::PipelineDesc rpd; rpd.cs = rcs; rpd.name = "ray_query_test_f1b"; rpd.accelNames = {"Scene"}; rpd.storageRWNames = {"Out"};
      const tool::rhi::PipelineId rpso = rcs.isNull() ? tool::rhi::PipelineId{} : gpu->createPipeline(rpd);
      tool::rhi::BufferDesc od; od.size = 16; od.usage = tool::rhi::BufferUsage::StorageRW; od.elementStride = 4;
      const tool::rhi::BufferId outBuf = gpu->createBuffer(od, nullptr);
      if (!rpso.isNull() && !outBuf.isNull() && !tlas.isNull()) {
        auto cl = gpu->beginCommands();
        cl->setPipeline(rpso);
        cl->setAccel(0, tlas);
        cl->setStorageRW(0, outBuf);
        cl->dispatch(1, 1, 1);
        gpu->submit(*cl);
      }
      std::vector<std::uint8_t> raw;
      const bool rqOk = !rpso.isNull() && gpu->readBuffer(outBuf, raw) && raw.size() >= 12;
      float res[3] = {0.f, 0.f, 0.f};
      if (rqOk) std::memcpy(res, raw.data(), sizeof res);
      check(!again.isNull() && rqOk && res[0] == 1.f && res[2] == 1.f && res[1] > 4.4f && res[1] < 4.6f,
            "ray tracing F1b: vertices de 32 bytes e TLAS reconstruido com menos instancias acertam a instancia 1 (t ~ 4,5)");
      gpu->destroyAccel(tlas);
      gpu->destroyAccel(blas);
      gpu->destroy(ib);
      gpu->destroy(vb);
    }
  }

  // Cache de bytecode: criar o MESMO shader duas vezes deve trazer a 2a do bytecode salvo em disco (sem recompilar), nos 2 backends.
  // Fonte unica por execucao (timestamp no comentario entra no hash) para nunca colidir com um .bin de uma run anterior.
  for (auto be : { tool::rhi::Backend::D3D12, tool::rhi::Backend::Vulkan }) {
    tool::rhi::DeviceInfo di; di.backend = be; di.width = 64; di.height = 64;
    auto gpu = editor::createSelftestGpuDevice(di, "cache de bytecode RHI");
    if (!gpu) continue;
    const long long stamp = static_cast<long long>(std::chrono::system_clock::now().time_since_epoch().count());
    const std::string src = "// bytecache-test " + std::to_string(stamp) + "\n"
                            "RWStructuredBuffer<float> Out;\n[numthreads(1,1,1)]\nvoid main(){ Out[0] = 1.0; }\n";
    tool::rhi::ShaderDesc sd; sd.stage = tool::rhi::ShaderStage::Compute; sd.entry = "main"; sd.name = "bytecache_test"; sd.source = src;
    const unsigned loads0 = gpu->byteCacheLoads();
    const tool::rhi::ShaderId s1 = gpu->createShader(sd);   // frio: compila e grava o .bin
    const unsigned loads1 = gpu->byteCacheLoads();
    const tool::rhi::ShaderId s2 = gpu->createShader(sd);   // quente: carrega do bytecode, sem recompilar
    const unsigned loads2 = gpu->byteCacheLoads();
    check(!s1.isNull() && !s2.isNull() && loads1 == loads0 && loads2 == loads1 + 1,
          be == tool::rhi::Backend::D3D12
            ? "cache de bytecode (d3d12): 2a criacao do mesmo shader vem do bytecode salvo, sem recompilar"
            : "cache de bytecode (vulkan): 2a criacao do mesmo shader vem do bytecode salvo, sem recompilar");
  }

  // F1c do ray tracing: isola os dois fatores do F1b. Cada variante e um TLAS novo (sem reconstrucao) ou reconstruido com menos
  // instancias, com vertices de 12 ou 32 bytes. Mostra qual combinacao acerta.
  {
    tool::rhi::DeviceInfo di;
    di.backend = tool::rhi::Backend::D3D12;
    di.width = 64; di.height = 64;
    auto gpu = editor::createSelftestGpuDevice(di, "ray tracing (refitting BLAS/TLAS)");
    if (gpu && gpu->supportsRayTracing()) {
      const float corners[24] = {-.5f, -.5f, -.5f, .5f, -.5f, -.5f, .5f, .5f, -.5f, -.5f, .5f, -.5f,
                                 -.5f, -.5f, .5f,  .5f, -.5f, .5f,  .5f, .5f, .5f,  -.5f, .5f, .5f};
      const std::uint32_t idx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                     2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 0, 4, 7, 0, 7, 3};
      const char* rq = R"(
RaytracingAccelerationStructure Scene;
RWStructuredBuffer<float> Out;
[numthreads(1, 1, 1)]
void main() {
  RayDesc r; r.Origin = float3(0, 0, -5); r.Direction = float3(0, 0, 1); r.TMin = 0.001; r.TMax = 100.0;
  RayQuery<RAY_FLAG_NONE> q;
  q.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, r);
  while (q.Proceed()) { }
  Out[0] = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
  Out[1] = q.CommittedRayT();
  Out[2] = (float)q.CommittedInstanceID();
}
)";
      tool::rhi::ShaderDesc rsd; rsd.stage = tool::rhi::ShaderStage::Compute; rsd.entry = "main"; rsd.name = "ray_query_test_f1c";
      rsd.source = rq; rsd.rayQuery = true;
      const tool::rhi::ShaderId rcs = gpu->createShader(rsd);
      tool::rhi::PipelineDesc rpd; rpd.cs = rcs; rpd.name = "ray_query_test_f1c"; rpd.accelNames = {"Scene"}; rpd.storageRWNames = {"Out"};
      const tool::rhi::PipelineId rpso = rcs.isNull() ? tool::rhi::PipelineId{} : gpu->createPipeline(rpd);
      auto place = [](tool::rhi::AccelInstance& in, tool::rhi::AccelId b, float x, std::uint32_t id2) {
        in = tool::rhi::AccelInstance{};
        in.blas = b; in.userId = id2;
        in.transform[0] = in.transform[5] = in.transform[10] = 1.f;
        in.transform[3] = x;
      };
      // Roda uma variante: stride dos vertices, e se o TLAS e reconstruido (reuse) ou novo. Devolve {acertou, t, instancia}.
      auto variant = [&](std::uint32_t stride, bool reuse, const char* label) -> std::array<float, 3> {
        const size_t floatsPerVertex = stride / 4;
        std::vector<float> verts(8 * floatsPerVertex, 0.f);
        for (int i = 0; i < 8; ++i) for (int k = 0; k < 3; ++k) verts[i * floatsPerVertex + k] = corners[i * 3 + k];
        tool::rhi::BufferDesc vd; vd.size = verts.size() * sizeof(float); vd.usage = tool::rhi::BufferUsage::Vertex; vd.rayTracing = true;
        tool::rhi::BufferDesc id; id.size = sizeof(idx); id.usage = tool::rhi::BufferUsage::Index; id.rayTracing = true;
        const tool::rhi::BufferId vb = gpu->createBuffer(vd, verts.data());
        const tool::rhi::BufferId ib = gpu->createBuffer(id, idx);
        tool::rhi::AccelGeometry geo;
        geo.vertices = vb; geo.vertexStride = stride; geo.vertexCount = 8; geo.indices = ib; geo.indexCount = 36;
        const tool::rhi::AccelId blas = gpu->buildBlas(geo);
        tool::rhi::AccelInstance four[4];
        place(four[0], blas, 100.f, 0); tool::rhi::AccelId blasB = gpu->buildBlas(geo); place(four[1], blasB, 0.f, 1); place(four[2], blas, 110.f, 2); place(four[3], blas, 120.f, 3);
        tool::rhi::AccelId tlas = gpu->buildTlas(four, 4);
        tool::rhi::AccelInstance two[2];
        place(two[0], blas, 100.f, 0); place(two[1], blasB, 0.f, 1);
        if (reuse) tlas = gpu->buildTlas(two, 2, tlas);
        else tlas = gpu->buildTlas(two, 2);
        tool::rhi::BufferDesc od; od.size = 16; od.usage = tool::rhi::BufferUsage::StorageRW; od.elementStride = 4;
        const tool::rhi::BufferId outBuf = gpu->createBuffer(od, nullptr);
        if (!rpso.isNull() && !outBuf.isNull() && !tlas.isNull()) {
          auto cl = gpu->beginCommands();
          cl->setPipeline(rpso); cl->setAccel(0, tlas); cl->setStorageRW(0, outBuf);
          cl->dispatch(1, 1, 1);
          gpu->submit(*cl);
        }
        std::vector<std::uint8_t> raw;
        std::array<float, 3> res{0.f, 0.f, 0.f};
        if (!rpso.isNull() && gpu->readBuffer(outBuf, raw) && raw.size() >= 12) std::memcpy(res.data(), raw.data(), sizeof res);
        std::printf("  info: F1c %s stride=%u reuse=%d -> hit=%.0f t=%.3f inst=%.0f\n", label, stride, reuse ? 1 : 0, res[0], res[1], res[2]);
        gpu->destroyAccel(tlas); gpu->destroyAccel(blas); gpu->destroy(ib); gpu->destroy(vb);
        return res;
      };
      const auto a = variant(12, false, "novo");
      const auto b = variant(12, true, "reconstruido");
      const auto c = variant(32, false, "novo");
      const auto d = variant(32, true, "reconstruido");
      check(a[0] == 1.f && a[2] == 1.f, "ray tracing F1c: stride 12, TLAS novo acerta a instancia 1");
      check(b[0] == 1.f && b[2] == 1.f, "ray tracing F1c: stride 12, TLAS reconstruido com menos instancias acerta a instancia 1");
      check(c[0] == 1.f && c[2] == 1.f, "ray tracing F1c: stride 32, TLAS novo acerta a instancia 1");
      check(d[0] == 1.f && d[2] == 1.f, "ray tracing F1c: stride 32, TLAS reconstruido acerta a instancia 1");
    }
  }

  // F1d do ray tracing (diagnostico): mesmo cubo do F1, em sequencia no mesmo dispositivo. P1 = uma instancia, primeiro
  // dispatch; P2 = o mesmo TLAS, segundo dispatch; P3 = TLAS novo com duas instancias do mesmo BLAS. Mostra se o estado
  // acumulado (dispatches anteriores ou TLAS anteriores) faz o ray query errar.
  {
    tool::rhi::DeviceInfo di;
    di.backend = tool::rhi::Backend::D3D12;
    di.width = 64; di.height = 64;
    auto gpu = editor::createSelftestGpuDevice(di, "ray tracing (instancias/materiais)");
    if (gpu && gpu->supportsRayTracing()) {
      const float corners[24] = {-.5f, -.5f, -.5f, .5f, -.5f, -.5f, .5f, .5f, -.5f, -.5f, .5f, -.5f,
                                 -.5f, -.5f, .5f,  .5f, -.5f, .5f,  .5f, .5f, .5f,  -.5f, .5f, .5f};
      const std::uint32_t idx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                     2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 0, 4, 7, 0, 7, 3};
      tool::rhi::BufferDesc vd; vd.size = sizeof(corners); vd.usage = tool::rhi::BufferUsage::Vertex; vd.rayTracing = true;
      tool::rhi::BufferDesc id; id.size = sizeof(idx); id.usage = tool::rhi::BufferUsage::Index; id.rayTracing = true;
      const tool::rhi::BufferId vb = gpu->createBuffer(vd, corners);
      const tool::rhi::BufferId ib = gpu->createBuffer(id, idx);
      tool::rhi::AccelGeometry geo;
      geo.vertices = vb; geo.vertexStride = 12; geo.vertexCount = 8; geo.indices = ib; geo.indexCount = 36;
      const tool::rhi::AccelId blas = gpu->buildBlas(geo);
      const char* rq = R"(
RaytracingAccelerationStructure Scene;
RWStructuredBuffer<float> Out;
[numthreads(1, 1, 1)]
void main() {
  RayDesc r; r.Origin = float3(0, 0, -5); r.Direction = float3(0, 0, 1); r.TMin = 0.001; r.TMax = 100.0;
  RayQuery<RAY_FLAG_NONE> q;
  q.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, r);
  while (q.Proceed()) { }
  Out[0] = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 1.0 : 0.0;
  Out[1] = q.CommittedRayT();
  Out[2] = (float)q.CommittedInstanceID();
}
)";
      tool::rhi::ShaderDesc rsd; rsd.stage = tool::rhi::ShaderStage::Compute; rsd.entry = "main"; rsd.name = "ray_query_test_f1d";
      rsd.source = rq; rsd.rayQuery = true;
      const tool::rhi::ShaderId rcs = gpu->createShader(rsd);
      tool::rhi::PipelineDesc rpd; rpd.cs = rcs; rpd.name = "ray_query_test_f1d"; rpd.accelNames = {"Scene"}; rpd.storageRWNames = {"Out"};
      const tool::rhi::PipelineId rpso = rcs.isNull() ? tool::rhi::PipelineId{} : gpu->createPipeline(rpd);
      auto probe = [&](tool::rhi::AccelId tl, const char* label) -> std::array<float, 3> {
        tool::rhi::BufferDesc od; od.size = 16; od.usage = tool::rhi::BufferUsage::StorageRW; od.elementStride = 4;
        const tool::rhi::BufferId outBuf = gpu->createBuffer(od, nullptr);
        if (!rpso.isNull() && !outBuf.isNull() && !tl.isNull()) {
          auto cl = gpu->beginCommands();
          cl->setPipeline(rpso); cl->setAccel(0, tl); cl->setStorageRW(0, outBuf);
          cl->dispatch(1, 1, 1);
          gpu->submit(*cl);
        }
        std::vector<std::uint8_t> raw;
        std::array<float, 3> res{0.f, 0.f, 0.f};
        if (!rpso.isNull() && gpu->readBuffer(outBuf, raw) && raw.size() >= 12) std::memcpy(res.data(), raw.data(), sizeof res);
        std::printf("  info: F1d %s -> hit=%.0f t=%.3f inst=%.0f (tlas nulo=%d, saida lida=%d)\n", label, res[0], res[1], res[2], tl.isNull() ? 1 : 0, raw.size() >= 12 ? 1 : 0);
        gpu->destroy(outBuf);
        return res;
      };
      tool::rhi::AccelInstance one{};
      one.blas = blas; one.userId = 1; one.transform[0] = one.transform[5] = one.transform[10] = 1.f;
      const tool::rhi::AccelId tlas1 = gpu->buildTlas(&one, 1);
      const auto p1 = probe(tlas1, "P1 uma instancia, primeiro dispatch");
      const auto p2 = probe(tlas1, "P2 mesmo TLAS, segundo dispatch");
      tool::rhi::AccelInstance two[2]{};
      two[0].blas = blas; two[0].userId = 0; two[0].transform[0] = two[0].transform[5] = two[0].transform[10] = 1.f; two[0].transform[3] = 100.f;
      two[1].blas = blas; two[1].userId = 1; two[1].transform[0] = two[1].transform[5] = two[1].transform[10] = 1.f;
      const tool::rhi::AccelId tlas2 = gpu->buildTlas(two, 2);
      const auto p3 = probe(tlas2, "P3 TLAS novo, duas instancias do mesmo BLAS");
      // P4: mesma cena com a instancia da origem na posicao 0 (a longe fica na 1). Se acertar, so a instancia 1 falha.
      tool::rhi::AccelInstance swapped[2]{};
      swapped[0].blas = blas; swapped[0].userId = 1; swapped[0].transform[0] = swapped[0].transform[5] = swapped[0].transform[10] = 1.f;
      swapped[1].blas = blas; swapped[1].userId = 0; swapped[1].transform[0] = swapped[1].transform[5] = swapped[1].transform[10] = 1.f; swapped[1].transform[3] = 100.f;
      const tool::rhi::AccelId tlas3 = gpu->buildTlas(swapped, 2);
      const auto p4 = probe(tlas3, "P4 origem na posicao 0, longe na 1");
      std::printf("  info: F1d P4 resultado: %s\n", p4[0] == 1.f ? "acertou" : "errou");
      check(p1[0] == 1.f, "ray tracing F1d: P1 (uma instancia) acerta");
      check(p2[0] == 1.f, "ray tracing F1d: P2 (segundo dispatch, mesmo TLAS) acerta");
      check(p3[0] == 1.f && p3[2] == 1.f, "ray tracing F1d: P3 (duas instancias, mesmo BLAS) acerta a instancia 1");
    }
  }

  { // escala de render efetiva: com FSR vale 1/fator do modo de qualidade; sem FSR vale o slider
    RenderSettings r; r.fsrQuality = 1;   // Quality = 1.5x
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 0.8f) < 1e-6f, "effective render scale: no FSR uses the slider");
    r.fsr1 = true;
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 1.f / 1.5f) < 1e-6f, "effective render scale: FSR 1 on = 1 / quality factor");
    r.fsrQuality = 3;   // Performance = 2.0x
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 0.5f) < 1e-6f, "effective render scale: Performance mode = 0.5");
    r.fsrQuality = ::editor::kFsrQualityCustom; r.fsrCustomScale = 0.6f;
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 0.6f) < 1e-6f, "effective render scale: Custom mode uses its own factor");
    r.fsr1 = false; r.fsr4 = true; r.fsrQuality = 1;
    check(std::fabs(effectiveRenderScale(r, 0.8f) - 1.f / 1.5f) < 1e-6f, "effective render scale: FSR 4 on also takes over the scale");
    // persistencia: ida e volta, padroes e migracao da chave antiga "fsr1Sharpness"
    RenderSettings s; s.fsr4 = true; s.frameGen = true; s.fsrQuality = 4; s.fsrSharpness = 0.55f;
    const RenderSettings back = loadRenderSettings(saveRenderSettings(s));
    check(back.fsr4 && back.frameGen && back.fsrQuality == 4 && std::fabs(back.fsrSharpness - 0.55f) < 1e-4f, "FSR settings survive save and load");
    const RenderSettings none = loadRenderSettings(tool::Json::object());
    check(!none.fsr4 && !none.frameGen && none.fsrQuality == 1 && std::fabs(none.fsrSharpness - 0.2f) < 1e-6f, "FSR settings: missing keys give the defaults");
    tool::Json old = tool::Json::object(); old.set("fsr1Sharpness", 0.7);
    check(std::fabs(loadRenderSettings(old).fsrSharpness - 0.7f) < 1e-4f, "FSR settings: old fsr1Sharpness key is still read");
    // RCAS (nitidez do FSR 1): sharpness 0 desliga o passo; qualquer valor acima de 0 mantem o passo.
    check(tool::render::fsr1RcasOff(0.f) && tool::render::fsr1RcasOff(-0.5f) && !tool::render::fsr1RcasOff(0.01f) && !tool::render::fsr1RcasOff(1.f),
          "FSR 1: sharpness 0 turns the RCAS pass off");
  }

  { // seletor de cor: a faixa de alfa do seletor chega ao float do dono (antes era desenhada e nao tinha arraste)
    namespace SUw = ToolEngine::SpriteUi;
    namespace Ew = SUw::Elements;
    sui::TextAtlasSet atlas; atlas.load("", 1.f);
    sui::Canvas canvas{atlas}, overlay{atlas};
    color_popup::ColorPopup popup{canvas, overlay};
    float rgb[3] = {1.f, 0.f, 0.f}, alpha = 1.f;
    int changes = 0;
    popup.onChange([&](const float*) { ++changes; });
    const SUw::Rect box{{10.f, 10.f}, {232.f, 210.f}};
    popup.open(1u, rgb, box, &alpha);
    // mesma conta do popup: area interna = caixa menos 8 px de margem (a altura extra e so das cores comuns)
    const SUw::Rect inner{{box.position.x + 8.f, box.position.y + 8.f}, {box.size.x - 16.f, box.size.y - 16.f}};
    const SUw::Widgets::ColorPickerLayout lay = SUw::Widgets::LayoutColorPicker(inner);
    const float ay = lay.alpha.position.y + lay.alpha.size.y * 0.5f, ax = lay.alpha.position.x, aw = lay.alpha.size.x;
    popup.pointer(Ew::PointerPhase::Down, SUw::Vec2{ax + aw * 0.25f, ay}, nullptr);
    check(std::fabs(alpha - 0.25f) < 0.01f && changes == 1 && popup.dragging(), "color picker: pressing the alpha bar writes the alpha to the owner's float");
    popup.pointer(Ew::PointerPhase::Move, SUw::Vec2{ax + aw * 0.75f, ay + 40.f}, nullptr);
    check(std::fabs(alpha - 0.75f) < 0.01f && changes == 2, "color picker: dragging the alpha bar follows the mouse (even off the bar vertically)");
    popup.pointer(Ew::PointerPhase::Up, SUw::Vec2{ax + aw * 0.75f, ay}, nullptr);
    popup.pointer(Ew::PointerPhase::Move, SUw::Vec2{ax + aw * 0.10f, ay}, nullptr);
    check(std::fabs(alpha - 0.75f) < 0.01f && !popup.dragging(), "color picker: after the button is released the alpha stops following the mouse");
    check(rgb[0] == 1.f && rgb[1] == 0.f && rgb[2] == 0.f, "color picker: changing the alpha keeps the RGB");
    popup.pointer(Ew::PointerPhase::Down, SUw::Vec2{ax - 1000.f, ay}, nullptr);   // fora da faixa: nao mexe no alfa
    check(std::fabs(alpha - 0.75f) < 0.01f, "color picker: a press outside the bar leaves the alpha alone");
    popup.pointer(Ew::PointerPhase::Up, SUw::Vec2{0.f, 0.f}, nullptr);
    popup.close();
    float opaque = 1.f; changes = 0;
    popup.open(2u, rgb, box);   // cor sem alfa: a faixa nao existe e nada muda ao clicar nela
    popup.pointer(Ew::PointerPhase::Down, SUw::Vec2{ax + aw * 0.5f, ay}, nullptr);
    check(changes == 0 && opaque == 1.f && popup.alphaValue() == 1.f, "color picker: a color without alpha ignores the alpha bar");
    popup.close();
  }

  { // Entity Manager (EM2): a sincronizacao por versao registra, move, atualiza e remove proxies (so CPU, sem GPU)
    ed.selected = {};
    ed.emSyncScene();
    const std::size_t base = ed.emStore_ ? ed.emStore_->size() : 0;
    const tool::Entity ea = ed.make("emA"), eb = ed.make("emB"), ec2 = ed.make("emC");
    MeshRenderer emMr; emMr.castShadow = false;
    for (tool::Entity e : {ea, eb, ec2}) ed.scene.world().add<MeshRenderer>(e, emMr);
    ed.emSyncScene();
    check(ed.emStore_ && ed.emStore_->size() == base + 3, "entity manager: new MeshRenderer objects become proxies");
    tool::render::EmUpdates up; ed.emStore_->takeUpdates(up);
    const auto syncs0 = ed.emSync_.syncs;
    ed.emSyncScene();
    check(ed.emSync_.syncs == syncs0, "entity manager: a still scene does no work (same versions)");
    ed.scene.world().get<Transform>(ea)->pos[0] += 5.f;
    ed.emSyncScene(); ed.emStore_->takeUpdates(up);
    check(up.xform.size() == 1 && up.full.empty(), "entity manager: moving one object dirties only its matrix");
    ed.scene.world().get<MeshRenderer>(eb)->color[0] = 0.1f;
    ed.emSyncScene(); ed.emStore_->takeUpdates(up);
    check(up.full.size() == 1 && up.xform.empty(), "entity manager: editing a MeshRenderer dirties only that proxy");
    ed.scene.world().get<MeshRenderer>(ec2)->opacity = 0.5f;
    ed.emSyncScene();
    check(ed.emStore_->size() == base + 2 && std::find(ed.emCpuList_.begin(), ed.emCpuList_.end(), ec2) != ed.emCpuList_.end(), "entity manager: a translucent object leaves the manager for the CPU list");
    ed.selected = eb; ed.emSyncScene();
    check(ed.emStore_->size() == base + 1 && std::find(ed.emCpuList_.begin(), ed.emCpuList_.end(), eb) != ed.emCpuList_.end(), "entity manager: the selected object is drawn by the CPU (mesh drag preview)");
    ed.selected = {}; ed.emSyncScene();
    check(ed.emStore_->size() == base + 2, "entity manager: deselecting returns the object to the manager");
    ed.scene.world().get<MeshRenderer>(ea)->castShadow = true;
    ed.emSyncScene();
    check(std::find(ed.emShadowList_.begin(), ed.emShadowList_.end(), ea) != ed.emShadowList_.end(), "entity manager: a shadow caster is listed for the CPU shadow pass");
    ed.destroy(ea); ed.emSyncScene();
    check(ed.emStore_->size() == base + 1 && std::find(ed.emShadowList_.begin(), ed.emShadowList_.end(), ea) == ed.emShadowList_.end(), "entity manager: a destroyed object loses its proxy");
    tool::Entity ep = ed.make("emParent");
    ed.setParent(eb, ep, false);
    ed.emSyncScene(); ed.emStore_->takeUpdates(up);   // consome o que a destruicao/reparentar deixou sujo
    ed.scene.world().get<Transform>(ep)->pos[1] += 3.f;
    ed.emSyncScene(); ed.emStore_->takeUpdates(up);
    check(up.xform.size() == 1 && up.full.empty(), "entity manager: moving a parent moves the child proxy (world matrix compared)");
    ed.destroy(eb); ed.destroy(ec2); ed.destroy(ep); ed.emSyncScene();
    check(ed.emStore_->size() == base, "entity manager: back to the starting proxies after cleanup");
  }

  { // Spatial Static Batching: 20 nos estaticos (shape=3, node>=0) de malhas distintas fundem em lotes e respeitam selecao
    ed.selected = {};
    ed.emSyncScene();
    const std::size_t base = ed.emStore_ ? ed.emStore_->size() : 0;
    auto activeGroups = [&]() -> std::size_t {
      std::size_t c = 0;
      if (ed.emStore_) for (const auto& g : ed.emStore_->groups()) if (g.count > 0) ++c;
      return c;
    };
    const std::size_t baseGroups = activeGroups();

    const fs::path binPath = tmp / "Assets" / "static_batch_test.bin";
    const fs::path gltfPath = tmp / "Assets" / "static_batch_test.gltf";
    {
      std::ofstream bf(binPath, std::ios::binary);
      for (int k = 0; k < 20; ++k) {
        const float z = static_cast<float>(k) * 0.05f;
        const float verts[9] = {0.f, 0.f, z, 1.f, 0.f, z, 0.f, 1.f, z};
        const std::uint16_t idx[4] = {0, 1, 2, 0};
        bf.write(reinterpret_cast<const char*>(verts), sizeof(verts));
        bf.write(reinterpret_cast<const char*>(idx), sizeof(idx));
      }
    }
    {
      std::string j = "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[";
      for (int k = 0; k < 20; ++k) { if (k) j += ","; j += std::to_string(k); }
      j += "]}],\"nodes\":[";
      for (int k = 0; k < 20; ++k) {
        if (k) j += ",";
        j += "{\"name\":\"sb_" + std::to_string(k) + "\",\"mesh\":" + std::to_string(k) + ",\"translation\":[" + std::to_string(k % 8) + ",0," + std::to_string(k / 8) + "]}";
      }
      j += "],\"meshes\":[";
      for (int k = 0; k < 20; ++k) {
        if (k) j += ",";
        j += "{\"primitives\":[{\"attributes\":{\"POSITION\":" + std::to_string(k * 2) + "},\"indices\":" + std::to_string(k * 2 + 1) + ",\"material\":0}]}";
      }
      j += "],\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.7,0.5,0.3,1]}}],\"accessors\":[";
      for (int k = 0; k < 20; ++k) {
        if (k) j += ",";
        j += "{\"bufferView\":" + std::to_string(k * 2) + ",\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
             "{\"bufferView\":" + std::to_string(k * 2 + 1) + ",\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}";
      }
      j += "],\"bufferViews\":[";
      for (int k = 0; k < 20; ++k) {
        if (k) j += ",";
        const int off = k * 44;
        j += "{\"buffer\":0,\"byteOffset\":" + std::to_string(off) + ",\"byteLength\":36},"
             "{\"buffer\":0,\"byteOffset\":" + std::to_string(off + 36) + ",\"byteLength\":6}";
      }
      j += "],\"buffers\":[{\"byteLength\":880,\"uri\":\"static_batch_test.bin\"}]}";
      std::ofstream gf(gltfPath, std::ios::binary);
      gf.write(j.data(), static_cast<std::streamsize>(j.size()));
    }

    const tool::Entity mroot = ed.makeModel("Assets/static_batch_test.gltf");
    tool::Entity firstChild{};
    ed.scene.world().each<MeshRenderer>([&](tool::Entity e, const MeshRenderer& mr) {
      if (!ed.scene.world().alive(firstChild) && mr.shape == 3 && mr.node == 0 && std::string(mr.modelPath()) == "Assets/static_batch_test.gltf") firstChild = e;
    });
    ed.emSyncScene();
    check(ed.emStaticBatchCount() >= 1 && ed.emStore_ && ed.emStore_->size() == base + 1 && activeGroups() == baseGroups + 1,
          "spatial static batching: 20 unique model nodes collapse into 1 GPU batch group");

    ed.selected = firstChild;
    ed.emSyncScene();
    check(ed.emStaticBatchCount() >= 1 && ed.emStore_->size() == base + 1 &&
              std::find(ed.emCpuList_.begin(), ed.emCpuList_.end(), firstChild) != ed.emCpuList_.end(),
          "spatial static batching: selecting 1 child excludes it from the batch without breaking the rest");

    ed.selected = {};
    ed.emSyncScene();
    check(ed.emStaticBatchCount() >= 1 && std::find(ed.emCpuList_.begin(), ed.emCpuList_.end(), firstChild) == ed.emCpuList_.end(),
          "spatial static batching: deselecting returns the child to the static batch");

    ed.destroy(mroot);
    ed.emSyncScene();
    check(ed.emStaticBatchCount() == 0 && ed.emStore_->size() == base, "spatial static batching: destroys cleanly back to baseline");
    ed.sceneInfo.assets.erase(std::remove(ed.sceneInfo.assets.begin(), ed.sceneInfo.assets.end(), "Assets/static_batch_test.gltf"), ed.sceneInfo.assets.end());
    ed.lib.invalidate("Assets/static_batch_test.gltf");
    std::error_code ec2; fs::remove(gltfPath, ec2); fs::remove(binPath, ec2);
  }

  { // Mudancas por entidade: cache de matrizes e Entity Manager incrementais batem com o calculo completo depois de operacoes aleatorias
    auto& w = ed.scene.world();
    for (const unsigned seed : {12345u, 777u, 424242u}) {   // varias sequencias aleatorias
    ed.selected = {};
    ed.emSyncScene();
    const std::size_t base = ed.emStore_ ? ed.emStore_->size() : 0;
    std::vector<tool::Entity> ents;
    MeshRenderer imr; imr.castShadow = false;
    for (int i = 0; i < 40; ++i) {
      const tool::Entity e = ed.make("incCube");
      w.add<MeshRenderer>(e, imr);
      if (w.get<Transform>(e)) w.get<Transform>(e)->pos[0] = static_cast<float>(i);
      if (i >= 8 && i % 3 != 0) ed.setParent(e, ents[static_cast<std::size_t>(i * 7) % 8], false);   // hierarquia de 2 a 3 niveis
      if (i >= 20 && i % 5 == 0) ed.setParent(e, ents[static_cast<std::size_t>(8 + (i % 12))], false);  // cadeias mais fundas
      ents.push_back(e);
    }
    ed.emSyncScene();
    unsigned rng = seed;
    const auto rnd = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
    const auto sameM = [](const tool::Mat4& a, const tool::Mat4& b) { for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) if (std::fabs(a.m[c][r] - b.m[c][r]) > 1e-4f) return false; return true; };
    bool matOk = true, emOk = true;
    const unsigned long long incBefore = ed.worldMatIncremental_, emIncBefore = ed.emSync_.incSyncs;
    for (int step = 0; step < 300 && matOk && emOk; ++step) {
      const tool::Entity e = ents[rnd(static_cast<unsigned>(ents.size()))];
      if (!w.alive(e)) continue;
      switch (rnd(7)) {
        case 0: case 1: if (Transform* t = w.get<Transform>(e)) t->pos[1] += 0.5f; break;                       // mover
        case 2: { const tool::Entity p = ents[rnd(static_cast<unsigned>(ents.size()))]; if (w.alive(p)) ed.setParent(e, p, false); break; }   // trocar de pai (ciclos recusados)
        case 3: ed.setParent(e, tool::Entity{}, false); break;                                                    // soltar do pai
        case 4: w.setDormant(e, !w.isDormant(e)); break;                                                          // dormencia
        case 5: if (w.has<Inactive>(e)) w.remove<Inactive>(e); else w.add<Inactive>(e, Inactive{}); break;        // inativo
        case 6: if (MeshRenderer* m = w.get<MeshRenderer>(e)) m->color[0] = static_cast<float>(rnd(100)) / 100.f; break;   // editar MeshRenderer
      }
      if (step % 37 == 36) { const tool::Entity d = ents[rnd(static_cast<unsigned>(ents.size()))]; if (w.alive(d)) ed.destroy(d); }   // destruir (e subarvore)
      if (rnd(3) != 0) continue;   // varias operacoes entre sincronizacoes (lotes de tamanhos diferentes)
      ed.emSyncScene();
      // cache de matrizes (incremental) x calculo completo sem cache
      ed.renderWorldMatCacheActive_ = true;
      std::size_t expected = 0;
      for (const tool::Entity x : ents) {
        if (!w.alive(x) || !w.has<Transform>(x) || w.isDormant(x)) continue;
        const tool::Mat4 cached = ed.worldMat(x);
        ed.renderWorldMatCacheActive_ = false; const tool::Mat4 plain = ed.worldMat(x); ed.renderWorldMatCacheActive_ = true;
        if (!sameM(cached, plain)) { if (matOk)  matOk = false; }
        if (w.has<MeshRenderer>(x) && !w.has<Inactive>(x)) {
          ++expected;
          const auto& en = ed.emEntry_[x.index];
          if (en.state != 1) { emOk = false; continue; }
          const std::uint32_t d = ed.emStore_->denseIndex(en.h);
          if (d == tool::render::kEmNone) { emOk = false; continue; }
          const tool::render::Mat34 pm = tool::render::toMat34(plain);
          const tool::render::Mat34& cur = ed.emStore_->worldAt(d);
          for (int c = 0; c < 4; ++c) for (int r = 0; r < 3; ++r) if (std::fabs(pm.c[c][r] - cur.c[c][r]) > 1e-4f) emOk = false;
        }
      }
      ed.renderWorldMatCacheActive_ = false;
      if (ed.emStore_->size() != base + expected) emOk = false;
    }
    check(matOk, "incremental world matrices: equal to the uncached result after 300 random move/reparent/dormant/destroy operations");
    check(emOk, "incremental entity manager: proxies and their matrices match the scene after random operations");
    check(ed.worldMatIncremental_ > incBefore && ed.emSync_.incSyncs > emIncBefore, "incremental update paths were exercised (not only the full rebuild)");
    for (const tool::Entity e : ents) if (w.alive(e)) ed.destroy(e);
    ed.emSyncScene();
    check(ed.emStore_->size() == base, "incremental entity manager: back to the starting proxies after destroying the random scene");
    }
  }
}

} // namespace editor
