// Dual Kawase Blur pass for SpriteUI Backdrop Blur (1/4-res downsample + 2 passes).
cbuffer KawaseParams : register(b0) { float4 texelSizeAndOffset; }; // xy = 1/w, 1/h, z = offset, w = downPass (1=down,0=up)
Texture2D srcTex : register(t0);
SamplerState srcTex_sampler : register(s0);

struct VSIn { float2 pos : ATTRIB0; float2 uv : ATTRIB1; };
struct VSOut { float4 clip : SV_Position; float2 uv : TEXCOORD0; };

VSOut VSMain(VSIn i) {
  VSOut o;
  o.clip = float4(i.pos.x * 2.0 - 1.0, 1.0 - i.pos.y * 2.0, 0.0, 1.0);
  o.uv = i.uv;
  return o;
}

float4 PSMain(VSOut i) : SV_Target {
  float2 hp = texelSizeAndOffset.xy * texelSizeAndOffset.z;
  if (texelSizeAndOffset.w > 0.5) {
    float4 sum = srcTex.Sample(srcTex_sampler, i.uv) * 4.0;
    sum += srcTex.Sample(srcTex_sampler, i.uv - hp);
    sum += srcTex.Sample(srcTex_sampler, i.uv + hp);
    sum += srcTex.Sample(srcTex_sampler, i.uv + float2(hp.x, -hp.y));
    sum += srcTex.Sample(srcTex_sampler, i.uv - float2(hp.x, -hp.y));
    return sum / 8.0;
  }
  float4 sum = srcTex.Sample(srcTex_sampler, i.uv + float2(-hp.x * 2.0, 0.0));
  sum += srcTex.Sample(srcTex_sampler, i.uv + float2(-hp.x, hp.y)) * 2.0;
  sum += srcTex.Sample(srcTex_sampler, i.uv + float2(0.0, hp.y * 2.0));
  sum += srcTex.Sample(srcTex_sampler, i.uv + float2(hp.x, hp.y)) * 2.0;
  sum += srcTex.Sample(srcTex_sampler, i.uv + float2(hp.x * 2.0, 0.0));
  sum += srcTex.Sample(srcTex_sampler, i.uv + float2(hp.x, -hp.y)) * 2.0;
  sum += srcTex.Sample(srcTex_sampler, i.uv + float2(0.0, -hp.y * 2.0));
  sum += srcTex.Sample(srcTex_sampler, i.uv + float2(-hp.x, -hp.y)) * 2.0;
  return sum / 12.0;
}
