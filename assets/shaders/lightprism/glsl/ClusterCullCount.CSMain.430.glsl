#version 430
layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

struct ClusterLight
{
    vec3 boundCenter;
    float boundRadius;
    vec3 apex;
    float range;
    vec3 dir;
    float cosOuter;
    float sinOuter;
    uint kind;
    int sliceMin;
    int sliceMax;
    ivec4 tileRange;
};

struct ClusterGrid
{
    uint gridX;
    uint gridY;
    uint gridZ;
    uint tileSizePx;
    float zNear;
    float zFar;
    float sliceScale;
    float sliceBias;
    vec2 projScale;
    vec2 screenSize;
    uint numPointLights;
    uint numSpotLights;
    uint maxLightsPerCluster;
    uint maxIndices;
};

layout(binding = 0, std140) uniform ClusterGridCB
{
    ClusterGrid Grid;
} _449;

layout(binding = 0, std430) readonly buffer Lights
{
    ClusterLight _data[];
} Lights_1;

layout(binding = 0, std430) buffer ClusterCounts
{
    uint _data[];
} ClusterCounts_1;

shared ClusterLight gs_Lights[64];

void main()
{
    bool _785 = gl_GlobalInvocationID.x < ((_449.Grid.gridX * _449.Grid.gridY) * _449.Grid.gridZ);
    uint _977 = _449.Grid.gridX * _449.Grid.gridY;
    uint _980 = gl_GlobalInvocationID.x / _977;
    uint _985 = gl_GlobalInvocationID.x - (_980 * _977);
    uint _989 = _985 / _449.Grid.gridX;
    uvec3 _998 = uvec3(_985 - (_989 * _449.Grid.gridX), _989, _980);
    bvec3 _819 = bvec3(_785);
    uvec3 _820 = uvec3(_819.x ? _998.x : uvec3(0u).x, _819.y ? _998.y : uvec3(0u).y, _819.z ? _998.z : uvec3(0u).z);
    vec4 _1446;
    vec4 _1451;
    if (_785)
    {
        uvec3 _737 = _820;
        vec2 _999 = vec2(2.0) / _449.Grid.screenSize;
        vec2 _1027 = vec2(1.0) / _449.Grid.projScale;
        vec2 _1001 = vec2(_820.xy * uvec2(_449.Grid.tileSizePx));
        vec2 _1002 = vec2((_820.xy + uvec2(1u)) * uvec2(_449.Grid.tileSizePx));
        vec2 _1058 = vec2((_1001.x * _999.x) - 1.0, 1.0 - (_1001.y * _999.y)) * _1027;
        vec2 _1073 = vec2((_1002.x * _999.x) - 1.0, 1.0 - (_1002.y * _999.y)) * _1027;
        float _1147 = exp2((float(_737.z) - _449.Grid.sliceBias) / _449.Grid.sliceScale);
        float _1158 = exp2((float(_737.z + 1u) - _449.Grid.sliceBias) / _449.Grid.sliceScale);
        vec2 _1085 = _1058 * _1147;
        vec2 _1088 = _1058 * _1158;
        vec2 _1091 = _1073 * _1147;
        vec2 _1094 = _1073 * _1158;
        vec2 _1101 = min(min(_1085, _1088), min(_1091, _1094));
        float _1103 = -_1158;
        float _1104 = _1101.x;
        vec2 _1113 = max(max(_1085, _1088), max(_1091, _1094));
        float _1115 = -_1147;
        float _1116 = _1113.x;
        _1451 = vec4(_1104, _1101.y, _1103, length(vec3(_1116, _1113.y, _1115) - vec3(_1104, _1101.y, _1103)) * 0.5);
        _1446 = vec4(_1116, _1113.y, _1115, 0.0);
    }
    else
    {
        _1451 = vec4(0.0);
        _1446 = vec4(0.0);
    }
    uint _860 = _449.Grid.numPointLights + _449.Grid.numSpotLights;
    uint _1436;
    _1436 = 0u;
    uint _1461;
    for (uint _1435 = 0u; _1435 < _860; _1436 = _1461, _1435 += 64u)
    {
        uint _870 = _1435 + gl_LocalInvocationID.x;
        if (_870 < _860)
        {
            gs_Lights[gl_LocalInvocationID.x].boundCenter = Lights_1._data[_870].boundCenter;
            gs_Lights[gl_LocalInvocationID.x].boundRadius = Lights_1._data[_870].boundRadius;
            gs_Lights[gl_LocalInvocationID.x].apex = Lights_1._data[_870].apex;
            gs_Lights[gl_LocalInvocationID.x].range = Lights_1._data[_870].range;
            gs_Lights[gl_LocalInvocationID.x].dir = Lights_1._data[_870].dir;
            gs_Lights[gl_LocalInvocationID.x].cosOuter = Lights_1._data[_870].cosOuter;
            gs_Lights[gl_LocalInvocationID.x].sinOuter = Lights_1._data[_870].sinOuter;
            gs_Lights[gl_LocalInvocationID.x].kind = Lights_1._data[_870].kind;
            gs_Lights[gl_LocalInvocationID.x].sliceMin = Lights_1._data[_870].sliceMin;
            gs_Lights[gl_LocalInvocationID.x].sliceMax = Lights_1._data[_870].sliceMax;
            gs_Lights[gl_LocalInvocationID.x].tileRange = Lights_1._data[_870].tileRange;
        }
        barrier();
        if (_785 && (_1436 < _449.Grid.maxLightsPerCluster))
        {
            uint _914 = min(64u, (_860 - _1435));
            uint _1440;
            _1440 = _1436;
            uint _1462;
            for (uint _1439 = 0u; (_1439 < _914) && (_1440 < _449.Grid.maxLightsPerCluster); _1440 = _1462, _1439++)
            {
                ivec4 _1416 = gs_Lights[_1439].tileRange;
                ivec3 _1159 = ivec3(_820);
                if (!((((((_1159.z >= gs_Lights[_1439].sliceMin) && (_1159.z <= gs_Lights[_1439].sliceMax)) && (_1159.x >= _1416.x)) && (_1159.x <= _1416.z)) && (_1159.y >= _1416.y)) && (_1159.y <= _1416.w)))
                {
                    _1462 = _1440;
                    continue;
                }
                vec4 _1430 = _1451;
                bool _1454;
                do
                {
                    vec3 _1257 = max(_1451.xyz, min(gs_Lights[_1439].boundCenter, _1446.xyz)) - gs_Lights[_1439].boundCenter;
                    if (!(dot(_1257, _1257) <= (gs_Lights[_1439].boundRadius * gs_Lights[_1439].boundRadius)))
                    {
                        _1454 = false;
                        break;
                    }
                    if (gs_Lights[_1439].kind == 0u)
                    {
                        _1454 = true;
                        break;
                    }
                    bool _1453;
                    do
                    {
                        vec3 _1277 = ((_1451.xyz + _1446.xyz) * 0.5) - gs_Lights[_1439].apex;
                        float _1284 = dot(_1277, gs_Lights[_1439].dir);
                        if ((_1284 > (_1430.w + gs_Lights[_1439].range)) || (_1284 < (-_1430.w)))
                        {
                            _1453 = false;
                            break;
                        }
                        _1453 = ((gs_Lights[_1439].cosOuter * sqrt(max(dot(_1277, _1277) - (_1284 * _1284), 0.0))) - (_1284 * gs_Lights[_1439].sinOuter)) <= _1430.w;
                        break;
                    } while(false);
                    _1454 = _1453;
                    break;
                } while(false);
                uint _1463;
                if (_1454)
                {
                    _1463 = _1440 + uint(1);
                }
                else
                {
                    _1463 = _1440;
                }
                _1462 = _1463;
            }
            _1461 = _1440;
        }
        else
        {
            _1461 = _1436;
        }
        barrier();
    }
    if (_785)
    {
        ClusterCounts_1._data[gl_GlobalInvocationID.x] = _1436;
    }
}

