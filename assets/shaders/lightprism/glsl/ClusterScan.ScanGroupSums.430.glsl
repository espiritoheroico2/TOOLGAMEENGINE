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
} _150;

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
    uint _339 = (((_150.Grid.gridX * _150.Grid.gridY) * _150.Grid.gridZ) + 255u) / 256u;
    uint _343 = (_339 + 1023u) / 1024u;
    uint _346 = gl_LocalInvocationID.x * _343;
    uint _351 = min((_346 + _343), _339);
    uint _516;
    _516 = 0u;
    uint _363;
    for (uint _515 = _346; _515 < _351; _516 = _363, _515++)
    {
        _363 = _516 + GroupSums_1._data[_515];
    }
    gsScan[gl_LocalInvocationID.x] = _516;
    for (uint _517 = 1u; _517 < 1024u; _517 = _517 << uint(1))
    {
        barrier();
        uint _431 = ((gl_LocalInvocationID.x + 1u) * (_517 << uint(1))) - 1u;
        if (_431 < 1024u)
        {
            gsScan[_431] += gsScan[_431 - _517];
        }
    }
    if (gl_LocalInvocationID.x == 0u)
    {
        gsScan[1023u] = 0u;
    }
    for (uint _518 = 512u; _518 > 0u; _518 = _518 >> uint(1))
    {
        barrier();
        uint _470 = ((gl_LocalInvocationID.x + 1u) * (_518 << uint(1))) - 1u;
        if (_470 < 1024u)
        {
            uint _479 = gsScan[_470 - _518];
            gsScan[_470 - _518] = gsScan[_470];
            gsScan[_470] += _479;
        }
    }
    barrier();
    uint _387;
    for (uint _519 = _346, _524 = gsScan[gl_LocalInvocationID.x]; _519 < _351; _524 = _387, _519++)
    {
        uint _381 = GroupSums_1._data[_519];
        GroupSums_1._data[_519] = _524;
        _387 = _524 + _381;
    }
    if (gl_LocalInvocationID.x == 1023u)
    {
        Stats_1._data[0] = gsScan[gl_LocalInvocationID.x] + _516;
    }
}

