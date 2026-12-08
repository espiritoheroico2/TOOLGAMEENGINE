#version 430
layout(local_size_x = 1024, local_size_y = 1, local_size_z = 1) in;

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
} _94;

layout(binding = 1, std430) buffer GroupSums
{
    uint _data[];
} GroupSums_1;

layout(binding = 2, std430) buffer Stats
{
    uint _data[];
} Stats_1;

shared uint gsScan[1024];

void main()
{
    uint _283 = (((_94.Grid.gridX * _94.Grid.gridY) * _94.Grid.gridZ) + 255u) / 256u;
    uint _287 = (_283 + 1023u) / 1024u;
    uint _290 = gl_LocalInvocationID.x * _287;
    uint _295 = min((_290 + _287), _283);
    uint _404;
    _404 = 0u;
    uint _307;
    for (uint _403 = _290; _403 < _295; _404 = _307, _403++)
    {
        _307 = _404 + GroupSums_1._data[_403];
    }
    gsScan[gl_LocalInvocationID.x] = _404;
    barrier();
    for (uint _405 = 1u; _405 < 1024u; _405 = _405 << uint(1))
    {
        bool _369 = gl_LocalInvocationID.x >= _405;
        uint _372 = gl_LocalInvocationID.x - _405;
        uint _374 = gsScan[_372];
        barrier();
        gsScan[gl_LocalInvocationID.x] += (_369 ? _374 : 0u);
        barrier();
    }
    uint _317 = gsScan[gl_LocalInvocationID.x] - _404;
    uint _333;
    for (uint _407 = _290, _408 = _317; _407 < _295; _408 = _333, _407++)
    {
        uint _327 = GroupSums_1._data[_407];
        GroupSums_1._data[_407] = _408;
        _333 = _408 + _327;
    }
    if (gl_LocalInvocationID.x == 1023u)
    {
        Stats_1._data[0] = gsScan[gl_LocalInvocationID.x];
    }
}

