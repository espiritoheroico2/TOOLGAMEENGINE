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

struct ClusterCell
{
    uint offset;
    uint count;
};

layout(binding = 0, std140) uniform ClusterGridCB
{
    ClusterGrid Grid;
} _449;

layout(binding = 2, std430) buffer ClusterCounts
{
    uint _data[];
} ClusterCounts_1;

layout(binding = 3, std430) buffer GroupSums
{
    uint _data[];
} GroupSums_1;

layout(binding = 0, std430) readonly buffer Lights
{
    ClusterLight _data[];
} Lights_1;

layout(binding = 0, std430) buffer LightIndexList
{
    uint _data[];
} LightIndexList_1;

layout(binding = 1, std430) buffer LightGrid
{
    ClusterCell _data[];
} LightGrid_1;

shared ClusterLight gs_Lights[64];

void main()
{
    bool _844 = gl_GlobalInvocationID.x < ((_449.Grid.gridX * _449.Grid.gridY) * _449.Grid.gridZ);
    uint _848 = ClusterCounts_1._data[gl_GlobalInvocationID.x];
    uint _852 = GroupSums_1._data[gl_GlobalInvocationID.x / 256u];
    uint _854 = _844 ? (_848 + _852) : 0u;
    uint _1078 = _449.Grid.gridX * _449.Grid.gridY;
    uint _1081 = gl_GlobalInvocationID.x / _1078;
    uint _1086 = gl_GlobalInvocationID.x - (_1081 * _1078);
    uint _1090 = _1086 / _449.Grid.gridX;
    uvec3 _1099 = uvec3(_1086 - (_1090 * _449.Grid.gridX), _1090, _1081);
    bvec3 _888 = bvec3(_844);
    uvec3 _889 = uvec3(_888.x ? _1099.x : uvec3(0u).x, _888.y ? _1099.y : uvec3(0u).y, _888.z ? _1099.z : uvec3(0u).z);
    vec4 _1552;
    vec4 _1557;
    if (_844)
    {
        uvec3 _794 = _889;
        vec2 _1100 = vec2(2.0) / _449.Grid.screenSize;
        vec2 _1128 = vec2(1.0) / _449.Grid.projScale;
        vec2 _1102 = vec2(_889.xy * uvec2(_449.Grid.tileSizePx));
        vec2 _1103 = vec2((_889.xy + uvec2(1u)) * uvec2(_449.Grid.tileSizePx));
        vec2 _1159 = vec2((_1102.x * _1100.x) - 1.0, 1.0 - (_1102.y * _1100.y)) * _1128;
        vec2 _1174 = vec2((_1103.x * _1100.x) - 1.0, 1.0 - (_1103.y * _1100.y)) * _1128;
        float _1248 = exp2((float(_794.z) - _449.Grid.sliceBias) / _449.Grid.sliceScale);
        float _1259 = exp2((float(_794.z + 1u) - _449.Grid.sliceBias) / _449.Grid.sliceScale);
        vec2 _1186 = _1159 * _1248;
        vec2 _1189 = _1159 * _1259;
        vec2 _1192 = _1174 * _1248;
        vec2 _1195 = _1174 * _1259;
        vec2 _1202 = min(min(_1186, _1189), min(_1192, _1195));
        float _1204 = -_1259;
        float _1205 = _1202.x;
        vec2 _1214 = max(max(_1186, _1189), max(_1192, _1195));
        float _1216 = -_1248;
        float _1217 = _1214.x;
        _1557 = vec4(_1205, _1202.y, _1204, length(vec3(_1217, _1214.y, _1216) - vec3(_1205, _1202.y, _1204)) * 0.5);
        _1552 = vec4(_1217, _1214.y, _1216, 0.0);
    }
    else
    {
        _1557 = vec4(0.0);
        _1552 = vec4(0.0);
    }
    uint _929 = _449.Grid.numPointLights + _449.Grid.numSpotLights;
    uint _1542;
    _1542 = 0u;
    uint _1571;
    for (uint _1541 = 0u; _1541 < _929; _1542 = _1571, _1541 += 64u)
    {
        uint _939 = _1541 + gl_LocalInvocationID.x;
        if (_939 < _929)
        {
            gs_Lights[gl_LocalInvocationID.x].boundCenter = Lights_1._data[_939].boundCenter;
            gs_Lights[gl_LocalInvocationID.x].boundRadius = Lights_1._data[_939].boundRadius;
            gs_Lights[gl_LocalInvocationID.x].apex = Lights_1._data[_939].apex;
            gs_Lights[gl_LocalInvocationID.x].range = Lights_1._data[_939].range;
            gs_Lights[gl_LocalInvocationID.x].dir = Lights_1._data[_939].dir;
            gs_Lights[gl_LocalInvocationID.x].cosOuter = Lights_1._data[_939].cosOuter;
            gs_Lights[gl_LocalInvocationID.x].sinOuter = Lights_1._data[_939].sinOuter;
            gs_Lights[gl_LocalInvocationID.x].kind = Lights_1._data[_939].kind;
            gs_Lights[gl_LocalInvocationID.x].sliceMin = Lights_1._data[_939].sliceMin;
            gs_Lights[gl_LocalInvocationID.x].sliceMax = Lights_1._data[_939].sliceMax;
            gs_Lights[gl_LocalInvocationID.x].tileRange = Lights_1._data[_939].tileRange;
        }
        barrier();
        if (_844 && (_1542 < _449.Grid.maxLightsPerCluster))
        {
            uint _983 = min(64u, (_929 - _1541));
            uint _1546;
            _1546 = _1542;
            uint _1572;
            for (uint _1545 = 0u; (_1545 < _983) && (_1546 < _449.Grid.maxLightsPerCluster); _1546 = _1572, _1545++)
            {
                ivec4 _1517 = gs_Lights[_1545].tileRange;
                ivec3 _1260 = ivec3(_889);
                if (!((((((_1260.z >= gs_Lights[_1545].sliceMin) && (_1260.z <= gs_Lights[_1545].sliceMax)) && (_1260.x >= _1517.x)) && (_1260.x <= _1517.z)) && (_1260.y >= _1517.y)) && (_1260.y <= _1517.w)))
                {
                    _1572 = _1546;
                    continue;
                }
                vec4 _1531 = _1557;
                bool _1560;
                do
                {
                    vec3 _1358 = max(_1557.xyz, min(gs_Lights[_1545].boundCenter, _1552.xyz)) - gs_Lights[_1545].boundCenter;
                    if (!(dot(_1358, _1358) <= (gs_Lights[_1545].boundRadius * gs_Lights[_1545].boundRadius)))
                    {
                        _1560 = false;
                        break;
                    }
                    if (gs_Lights[_1545].kind == 0u)
                    {
                        _1560 = true;
                        break;
                    }
                    bool _1559;
                    do
                    {
                        vec3 _1378 = ((_1557.xyz + _1552.xyz) * 0.5) - gs_Lights[_1545].apex;
                        float _1385 = dot(_1378, gs_Lights[_1545].dir);
                        if ((_1385 > (_1531.w + gs_Lights[_1545].range)) || (_1385 < (-_1531.w)))
                        {
                            _1559 = false;
                            break;
                        }
                        _1559 = ((gs_Lights[_1545].cosOuter * sqrt(max(dot(_1378, _1378) - (_1385 * _1385), 0.0))) - (_1385 * gs_Lights[_1545].sinOuter)) <= _1531.w;
                        break;
                    } while(false);
                    _1560 = _1559;
                    break;
                } while(false);
                uint _1573;
                if (_1560)
                {
                    uint _1010 = _854 + _1546;
                    if (_1010 < _449.Grid.maxIndices)
                    {
                        LightIndexList_1._data[_1010] = _1541 + _1545;
                    }
                    _1573 = _1546 + uint(1);
                }
                else
                {
                    _1573 = _1546;
                }
                _1572 = _1573;
            }
            _1571 = _1546;
        }
        else
        {
            _1571 = _1542;
        }
        barrier();
    }
    if (_844)
    {
        LightGrid_1._data[gl_GlobalInvocationID.x].offset = _854;
        LightGrid_1._data[gl_GlobalInvocationID.x].count = (_854 >= _449.Grid.maxIndices) ? 0u : min(_1542, (_449.Grid.maxIndices - _854));
    }
}

