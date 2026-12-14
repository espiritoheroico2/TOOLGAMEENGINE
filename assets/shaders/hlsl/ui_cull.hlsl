// GPU compute culling for SpriteUI Uber-SDF primitives (Etapa 5).
// Tests each primitive's world AABB against the viewport [0, 0, viewport.x, viewport.y]
// and optional ClipVolumes[clipId].rect, compacting visible indices for DrawIndexedInstancedIndirect.
// CPU must zero-initialize DrawArgs.InstanceCount (byte offset 4) before dispatch.

struct UIPrimitiveGPU {
  float4 transformRow0; // m00, m01, tx, zDepth
  float4 transformRow1; // m10, m11, ty, borderWidth
  float4 uvRect;        // u, v, du, dv
  float4 cornerRadii;   // TL, TR, BR, BL (logical px)
  float4 fillColor0;    // linear premultiplied RGBA (start / solid)
  float4 fillColor1;    // linear premultiplied RGBA (end) OR shadow params (ox, oy, blur, spread)
  float4 borderColor;   // linear premultiplied RGBA
  uint4  meta;          // [0]=texSliceAndSampler, [1]=clipId, [2]=materialOrShadowId, [3]=flags
};

struct ClipVolumeGPU {
  float4 rect;          // minX, minY, maxX, maxY
  float4 cornerRadii;   // TL, TR, BR, BL
};

cbuffer UiCullCB : register(b0) {
  float4 viewport;      // xy = viewport width, height (fb px); zw = dpi scale (x, y)
  uint   primitiveCount;
  uint   clipCount;
  uint   firstPrimitive;
  uint   drawArgsByteOffset;
};

StructuredBuffer<UIPrimitiveGPU> SrcPrimitives  : register(t0);
StructuredBuffer<ClipVolumeGPU>  ClipVolumes    : register(t1);
RWStructuredBuffer<uint>         VisibleIndices : register(u0);
RWByteAddressBuffer              DrawArgs       : register(u1);

[numthreads(64, 1, 1)]
void CSMain(uint3 dtid : SV_DispatchThreadID) {
  if (dtid.x == 0u) {
    DrawArgs.Store(drawArgsByteOffset, 6u); // IndexCountPerInstance = 6 (2 triangles per UI quad)
    DrawArgs.Store(drawArgsByteOffset + 16u, firstPrimitive);
  }
  if (dtid.x >= primitiveCount) return;

  uint primIdx = firstPrimitive + dtid.x;
  UIPrimitiveGPU p = SrcPrimitives[primIdx];

  // Exact world AABB of the affine-transformed unit quad [0, 1]^2 in framebuffer px.
  float2 scale  = float2(viewport.z > 0.0 ? viewport.z : 1.0, viewport.w > 0.0 ? viewport.w : 1.0);
  float2 origin = float2(p.transformRow0.z, p.transformRow1.z);
  float2 axisX  = float2(p.transformRow0.x, p.transformRow1.x);
  float2 axisY  = float2(p.transformRow0.y, p.transformRow1.y);
  float2 aabbMin = (origin + min(axisX, 0.0) + min(axisY, 0.0)) * scale;
  float2 aabbMax = (origin + max(axisX, 0.0) + max(axisY, 0.0)) * scale;

  if (!all(isfinite(aabbMin)) || !all(isfinite(aabbMax))) return;
  if (aabbMax.x <= aabbMin.x || aabbMax.y <= aabbMin.y) return;
  if (viewport.x <= 0.0 || viewport.y <= 0.0) return;

  if (aabbMax.x <= 0.0 || aabbMin.x >= viewport.x ||
      aabbMax.y <= 0.0 || aabbMin.y >= viewport.y) {
    return;
  }

  uint clipId = p.meta.y;
  if (clipId != 0xFFFFFFFFu && clipId < clipCount) {
    float4 clipRect = ClipVolumes[clipId].rect;
    if (!all(isfinite(clipRect)) || clipRect.z <= clipRect.x || clipRect.w <= clipRect.y) {
      return;
    }
    if (aabbMax.x <= clipRect.x || aabbMin.x >= clipRect.z ||
        aabbMax.y <= clipRect.y || aabbMin.y >= clipRect.w) {
      return;
    }
  }

  uint slot = 0u;
  DrawArgs.InterlockedAdd(drawArgsByteOffset + 4u, 1u, slot);
  VisibleIndices[firstPrimitive + slot] = primIdx;
}
