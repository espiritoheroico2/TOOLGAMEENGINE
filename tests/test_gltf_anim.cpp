// Testes CPU-only da Etapa 1 de skins/animacoes glTF (Processo 079 / C1).
#include "test.hpp"
#include "tool/assets/gltf.hpp"
#include "tool/assets/gltf_anim_adapter.hpp"

#include <cmath>
#include <cstring>

using namespace tool;
using namespace tool::assets;

TEST(gltf_anim_skin_ibm_layout_and_weights) {
  const f32 raw[16] = {
    1.f, 0.f, 0.f, 0.f,
    0.f, 1.f, 0.f, 0.f,
    0.f, 0.f, 1.f, 0.f,
    2.f, 3.f, 4.f, 1.f,
  };
  const Mat4 m = gltfMat4ToTool(raw);
  CHECK(std::fabs(m.m[3][0] - 2.f) < 1e-6f);
  CHECK(std::fabs(m.m[3][1] - 3.f) < 1e-6f);
  CHECK(std::fabs(m.m[3][2] - 4.f) < 1e-6f);

  f32 w[4] = {1.f, 1.f, 2.f, 0.f};
  normalizeSkinWeights(w);
  CHECK(std::fabs((w[0] + w[1] + w[2] + w[3]) - 1.f) < 1e-6f);

  ImportedSkin skin;
  skin.joints = {0, 1};
  skin.inverseBindMatrices = {Mat4::identity(), m};
  CHECK(validateSkin(skin, 2u));
  CHECK(!validateSkin(skin, 1u));
}

TEST(gltf_anim_channel_validation_and_duration) {
  ImportedAnimClip clip;
  clip.name = "Walk";
  ImportedAnimChannel tr;
  tr.targetNode = 1;
  tr.path = ImportedAnimChannel::Path::Translation;
  tr.times = {0.f, 1.f};
  tr.values = {0.f, 0.f, 0.f, 1.f, 0.f, 0.f};
  CHECK(validateAnimChannel(tr));
  clip.channels.push_back(tr);
  CHECK(std::fabs(computeClipDuration(clip) - 1.f) < 1e-6f);

  // Timestamps decrescentes ou contagem errada devem falhar.
  ImportedAnimChannel bad = tr;
  bad.times = {1.f, 0.f};
  CHECK(!validateAnimChannel(bad));
  bad = tr;
  bad.values.pop_back();
  CHECK(!validateAnimChannel(bad));
}

TEST(gltf_model_mr_occlusion_and_embedded_fields) {
  ModelData md;
  ModelPart p;
  p.metallicRoughnessTex = "tex_mr.png";
  p.occlusionTex = "tex_ao.png";
  md.parts.push_back(p);
  md.embeddedImages.push_back({"image/png", {0x89, 0x50, 0x4E, 0x47}});
  CHECK(md.parts[0].metallicRoughnessTex == "tex_mr.png");
  CHECK(md.parts[0].occlusionTex == "tex_ao.png");
  CHECK(md.embeddedImages.size() == 1u && md.embeddedImages[0].bytes.size() == 4u);
}

TEST(gltf_end_to_end_parses_skin_anim_and_mr_ao) {
  // 3 vertices float3 (36 bytes) + 2 timestamps (8 bytes) + 2 translations float3 (24 bytes) = 68 bytes.
  static const char* kGltf = R"({
    "asset":{"version":"2.0"},
    "buffers":[{"byteLength":68,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAAAAAAAgD8AAAAAAAAAAAAAAAAAAIA/AAAAQAAAQEA="}],
    "bufferViews":[
      {"buffer":0,"byteOffset":0,"byteLength":36},
      {"buffer":0,"byteOffset":36,"byteLength":8},
      {"buffer":0,"byteOffset":44,"byteLength":24}
    ],
    "accessors":[
      {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
      {"bufferView":1,"componentType":5126,"count":2,"type":"SCALAR"},
      {"bufferView":2,"componentType":5126,"count":2,"type":"VEC3"}
    ],
    "images":[{"uri":"albedo.png"},{"uri":"mr.png"},{"uri":"ao.png"}],
    "textures":[{"source":0},{"source":1},{"source":2}],
    "materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0},"metallicRoughnessTexture":{"index":1}},"occlusionTexture":{"index":2}}],
    "meshes":[{"primitives":[{"attributes":{"POSITION":0},"material":0}]}],
    "nodes":[{"name":"Root","mesh":0,"children":[1]},{"name":"Bone1"}],
    "skins":[{"name":"Arm","joints":[0,1]}],
    "animations":[{"name":"Bob","samplers":[{"input":1,"output":2,"interpolation":"LINEAR"}],"channels":[{"sampler":0,"target":{"node":1,"path":"translation"}}]}],
    "scenes":[{"nodes":[0]}],
    "scene":0
  })";
  const std::vector<u8> bytes(kGltf, kGltf + std::strlen(kGltf));
  const ImportResult r = importGltf(bytes, {}, {});
  CHECK(r.ok);
  CHECK(r.model.parts.size() == 1u);
  CHECK(r.model.parts[0].metallicRoughnessTex == "mr.png");
  CHECK(r.model.parts[0].occlusionTex == "ao.png");
  CHECK(r.model.skins.size() == 1u && r.model.skins[0].joints.size() == 2u);
  CHECK(r.model.animations.size() == 1u && r.model.animations[0].channels.size() == 1u);
}
