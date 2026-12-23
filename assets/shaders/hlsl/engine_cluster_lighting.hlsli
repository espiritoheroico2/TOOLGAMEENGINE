// Versao da ENGINE da ClusterLighting.hlsli da Light Prism: soma a sombra das luzes locais e a do sol por raio.
// Lado do pixel: lê a lista compacta do cluster e avalia só as luzes que importam.
// Substitui o laço global de ForwardLighting.hlsli. Funciona igual com a lista vinda da GPU ou do CPU fallback.
//
// Índice de luz na lista: [0, numPointLights) = ponto; senão spot (índice - numPointLights).
#ifndef LP_CLUSTER_LIGHTING_HLSLI
#define LP_CLUSTER_LIGHTING_HLSLI

#include "../lightprism/Common/PBR.hlsli"
#include "../lightprism/Common/LightBindings.hlsli"
#include "../lightprism/Common/Cluster.hlsli"

// Defina LP_ENABLE_CSM antes de incluir para aplicar as sombras em cascata ao sol (veja engine_sun_shadow.hlsli).
#ifdef LP_ENABLE_CSM
#include "engine_sun_shadow.hlsli"
#endif

// Defina LP_ENABLE_POINT_SHADOWS para sombras de pontuais/spot feitas pela engine (engine_point_shadow.hlsli).
#ifdef LP_ENABLE_POINT_SHADOWS
#include "engine_point_shadow.hlsli"
#endif

cbuffer ClusterGridCB : register(b5) { ClusterGrid ClusterGridData; };
StructuredBuffer<ClusterCell> LightGrid      : register(t8);
StructuredBuffer<uint>        LightIndexList : register(t9);

// pixelPos = SV_Position.xy; viewDepth = -viewPos.z (distância positiva ao longo do eixo da câmera).
// receiveShadow: 1 = a superficie recebe sombra das luzes pontuais/spot (ObjectBuffer.receiveShadow).
// sunFromRt: 1 = sombra do sol pelo mapa por raio, 0 = cascatas (SunShadowVisibility).
float3 EvaluateClusteredLights(SurfaceData s, float3 worldPos, float2 pixelPos, float viewDepth, float receiveShadow, float sunFromRt) {
    float3 total = 0.0f;
    if (Globals.hasSun != 0u) {
        float3 sun = EvaluateDirectionalLight(SunLight, s);
#ifdef LP_ENABLE_CSM
        // Q-047: de costas para a luz (NoL <= 0) o BRDF ja e zero; sem leitura de sombra o resultado e o mesmo.
        if (receiveShadow > 0.5 && any(sun > 0.0f)) sun *= SunShadowVisibility(worldPos, s.N, viewDepth, pixelPos, sunFromRt);
#endif
        total += sun;
    }

    ClusterCell cell = LightGrid[ClusterIndexForPixel(ClusterGridData, pixelPos, viewDepth)];
    uint np = ClusterGridData.numPointLights;
    for (uint i = 0; i < cell.count; ++i) {
        uint li = LightIndexList[cell.offset + i];
        if (li < np) {
            float3 c = EvaluatePointLight(PointLightsBuffer[li], s, worldPos);
#ifdef LP_ENABLE_POINT_SHADOWS
            if (any(c > 0.0f)) c *= LightShadowVisibility(PointLightsBuffer[li].flags, PointLightsBuffer[li].shadowIndex, worldPos, s.N, receiveShadow);
#endif
            total += c;
        } else {
            float3 c = EvaluateSpotLight(SpotLightsBuffer[li - np], s, worldPos);
#ifdef LP_ENABLE_POINT_SHADOWS
            if (any(c > 0.0f)) c *= LightShadowVisibility(SpotLightsBuffer[li - np].flags, SpotLightsBuffer[li - np].shadowIndex, worldPos, s.N, receiveShadow);
#endif
            total += c;
        }
    }
    return total;
}

#endif
