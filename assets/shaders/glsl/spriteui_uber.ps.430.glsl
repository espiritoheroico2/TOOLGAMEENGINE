#version 430

struct ClipVolumeGPU {
    vec4 rect;
    vec4 cornerRadii;
};

struct UIMaterialGPU {
    uvec4 textureIndicesAndFlags;
    vec4 emissiveColorIntensity;
    vec4 lightingParams;
};

layout(binding = 0, std140) uniform UberParams {
    vec4 viewportAndSrgb;
    vec4 scaleAndMsdf;
    vec4 cursorAndCounts;
} u_params;

layout(std430, binding = 1) readonly buffer ClipVolumes {
    ClipVolumeGPU items[];
} b_clips;

layout(std430, binding = 2) readonly buffer UIMaterials {
    UIMaterialGPU items[];
} b_mats;

uniform sampler2D uiTex;
uniform sampler2D uiBackdropTex;

layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec2 v_localUV;
layout(location = 2) flat in vec4 v_fill0;
layout(location = 3) flat in vec4 v_fill1;
layout(location = 4) flat in vec4 v_borderCol;
layout(location = 5) flat in vec4 v_cornerRadii;
layout(location = 6) flat in vec4 v_boxParams;
layout(location = 7) flat in uvec4 v_meta;

layout(location = 0) out vec4 o_color;

float sdRoundedBox4(vec2 p, vec2 b, vec4 r) {
    vec2 rr = (p.x >= 0.0) ? vec2(r.y, r.z) : vec2(r.x, r.w);
    float rad = (p.y >= 0.0) ? rr.y : rr.x;
    rad = clamp(rad, 0.0, max(0.0, min(b.x, b.y)));
    vec2 q = abs(p) - (b - rad);
    return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - rad;
}

float Median(float r, float g, float b) {
    return max(min(r, g), min(max(r, g), b));
}

vec3 LinearToSrgb(vec3 c) {
    vec3 cl = clamp(c, 0.0, 1.0);
    vec3 lo = cl * 12.92;
    vec3 hi = 1.055 * pow(max(cl, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;
    return mix(lo, hi, greaterThan(cl, vec3(0.0031308)));
}

vec3 SrgbToLinear(vec3 c) {
    vec3 cl = clamp(c, 0.0, 1.0);
    vec3 lo = cl / 12.92;
    vec3 hi = pow((cl + 0.055) / 1.055, vec3(2.4));
    return mix(lo, hi, greaterThan(cl, vec3(0.04045)));
}

float ErfApprox(float x) {
    float s = sign(x);
    float a = abs(x);
    float t = 1.0 + 0.278393 * a + 0.230389 * a * a + 0.000972 * a * a * a + 0.078108 * a * a * a * a;
    float t2 = t * t;
    return s * (1.0 - 1.0 / (t2 * t2));
}

float Hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    uint flags = v_meta.w;
    vec2 halfSize = v_boxParams.xy;
    vec2 samplePos = (v_localUV - 0.5) * (halfSize * 2.0);

    float clipCov = 1.0;
    uint clipId = v_meta.y;
    if (clipId != 0xFFFFFFFFu && clipId < uint(u_params.cursorAndCounts.w)) {
        ClipVolumeGPU cv = b_clips.items[clipId];
        vec2 cvHalf = max((cv.rect.zw - cv.rect.xy) * 0.5, vec2(0.0));
        vec2 cvCenter = (cv.rect.xy + cv.rect.zw) * 0.5;
        vec2 fbCoord = vec2(gl_FragCoord.x, u_params.viewportAndSrgb.y - gl_FragCoord.y);
        float dClip = sdRoundedBox4(fbCoord - cvCenter, cvHalf, cv.cornerRadii);
        float clipAa = max(fwidth(dClip), 0.0001);
        clipCov = clamp(0.5 - dClip / clipAa, 0.0, 1.0);
        if (clipCov <= 0.0001) discard;
    }

    if ((flags & 0x10u) != 0u) {
        vec2 offset = v_fill1.xy * v_boxParams.w;
        float blur = max(0.5, v_fill1.z * v_boxParams.w);
        float spread = v_fill1.w * v_boxParams.w;
        vec2 shHalf = max(halfSize + spread - blur, vec2(1.0));
        float dSh = sdRoundedBox4(samplePos - offset, shHalf, v_cornerRadii + spread);
        float alpha = 0.5 * (1.0 - ErfApprox(dSh / max(blur * 0.70710678, 0.5)));
        vec4 shCol = v_fill0 * clamp(alpha, 0.0, 1.0);
        shCol *= clipCov;
        if (u_params.viewportAndSrgb.w > 0.5 && shCol.a > 1e-5) {
            shCol.rgb = LinearToSrgb(shCol.rgb / shCol.a) * shCol.a;
        }
        o_color = shCol;
        return;
    }

    float outerCov = 1.0;
    float innerCov = 1.0;
    float borderW = v_boxParams.z;
    float dOuter = sdRoundedBox4(samplePos, halfSize, v_cornerRadii);
    if ((flags & 0x4u) != 0u || borderW > 0.0) {
        float aa = max(fwidth(dOuter), 0.0001);
        outerCov = clamp(0.5 - dOuter / aa, 0.0, 1.0);
        innerCov = (borderW > 0.0) ? clamp(0.5 - (dOuter + borderW) / aa, 0.0, 1.0) : outerCov;
    }

    vec4 baseFill = v_fill0;
    if ((flags & 0x40u) != 0u) {
        baseFill = mix(v_fill0, v_fill1, clamp(v_localUV.y, 0.0, 1.0));
    }

    if ((flags & 0x20u) != 0u && u_params.scaleAndMsdf.w > 0.5) {
        vec2 screenUv = gl_FragCoord.xy / max(u_params.viewportAndSrgb.xy, vec2(1.0));
        vec4 blurSample = texture(uiBackdropTex, screenUv);
        baseFill = baseFill + blurSample * clamp(1.0 - baseFill.a, 0.0, 1.0);
    }

    vec4 borderCol = v_borderCol;
    bool srgbTexPath = false;
    if ((flags & 0x2u) != 0u) {
        vec3 msd = texture(uiTex, v_uv).rgb;
        float sd = Median(msd.r, msd.g, msd.b) - 0.5;
        vec2 texSz = vec2(textureSize(uiTex, 0));
        vec2 unitRange = vec2(u_params.scaleAndMsdf.y) / max(texSz, vec2(1.0));
        vec2 screenTexSize = 1.0 / max(fwidth(v_uv), vec2(1e-5));
        float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
        float opticalBias = (screenPxRange < 2.2) ? 0.06 * clamp((2.2 - screenPxRange) / 1.2, 0.0, 1.0) : 0.0;
        float textCov = clamp((sd + opticalBias) * screenPxRange + 0.5, 0.0, 1.0);
        baseFill *= textCov;
    } else if ((flags & 0x8u) != 0u) {
        baseFill *= texture(uiTex, v_uv).r;
    } else {
        vec4 texel = texture(uiTex, v_uv);
        if (u_params.viewportAndSrgb.w > 0.5 && (flags & 0x100u) != 0u) {
            srgbTexPath = true;
            if (baseFill.a > 1e-5) {
                baseFill.rgb = LinearToSrgb(baseFill.rgb / baseFill.a) * baseFill.a;
            }
            if (borderCol.a > 1e-5) {
                borderCol.rgb = LinearToSrgb(borderCol.rgb / borderCol.a) * borderCol.a;
            }
        } else if ((flags & 0x100u) != 0u) {
            texel.rgb = SrgbToLinear(texel.rgb);
        }
        texel.rgb *= texel.a;
        baseFill *= texel;
    }

    uint matId = v_meta.z;
    if (matId > 0u) {
        UIMaterialGPU mat = b_mats.items[matId - 1u];
        uint fxBits = mat.textureIndicesAndFlags.x;
        float fxIntensity = mat.emissiveColorIntensity.w;
        if ((fxBits & 1u) != 0u) {
            float distCursor = length((v_localUV - mat.lightingParams.xy) * (halfSize * 2.0));
            float spot = exp(-distCursor / max(24.0, mat.lightingParams.w * v_boxParams.w));
            baseFill.rgb += mat.emissiveColorIntensity.rgb * (spot * fxIntensity * baseFill.a);
        }
        if ((fxBits & 2u) != 0u) {
            float distRip = length((v_localUV - mat.lightingParams.xy) * (halfSize * 2.0));
            float rRadius = mat.lightingParams.z * v_boxParams.w;
            float ring = clamp(1.0 - abs(distRip - rRadius) / max(8.0, mat.lightingParams.w), 0.0, 1.0);
            baseFill.rgb += mat.emissiveColorIntensity.rgb * (ring * fxIntensity * baseFill.a);
        }
        if ((fxBits & 4u) != 0u) {
            float diag = (v_localUV.x * 0.75 + v_localUV.y * 0.25) - fract(u_params.scaleAndMsdf.z * 0.65) * 1.4 + 0.2;
            float band = exp(-diag * diag * 42.0);
            baseFill.rgb += mat.emissiveColorIntensity.rgb * (band * fxIntensity * baseFill.a);
        }
    }

    vec4 outCol = baseFill * innerCov + borderCol * clamp(outerCov - innerCov, 0.0, 1.0);
    outCol *= clipCov;
    if (u_params.viewportAndSrgb.w > 0.5) {
        if (!srgbTexPath && outCol.a > 1e-5) {
            outCol.rgb = LinearToSrgb(outCol.rgb / outCol.a) * outCol.a;
        }
        if ((flags & 0x40u) != 0u) {
            float triNoise = (Hash12(gl_FragCoord.xy) - 0.5) / 255.0;
            outCol.rgb = max(vec3(0.0), outCol.rgb + triNoise * outCol.a);
        }
    }
    o_color = outCol;
}
