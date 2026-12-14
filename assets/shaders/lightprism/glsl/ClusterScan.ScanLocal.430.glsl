#version 430
layout(local_size_x = 256, local_size_y = 1, local_size_z = 1) in;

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
} _149;

layout(binding = 0, std430) buffer ClusterCounts
{
    uint _data[];
} ClusterCounts_1;

layout(binding = 1, std430) buffer GroupSums
{
    uint _data[];
} GroupSums_1;

shared uint gsScan[1024];

void main()
{
    uint _341 = (_149.Grid.gridX * _149.Grid.gridY) * _149.Grid.gridZ;
    uint _307 = ClusterCounts_1._data[gl_GlobalInvocationID.x];
    uint _308 = (gl_GlobalInvocationID.x < _341) ? _307 : 0u;
    gsScan[gl_LocalInvocationID.x] = _308;
    for (uint _447 = 1u; _447 < 256u; _447 = _447 << uint(1))
    {
        barrier();
        uint _363 = ((gl_LocalInvocationID.x + 1u) * (_447 << uint(1))) - 1u;
        if (_363 < 256u)
        {
            gsScan[_363] += gsScan[_363 - _447];
        }
    }
    if (gl_LocalInvocationID.x == 0u)
    {
        gsScan[255u] = 0u;
    }
    for (uint _448 = 128u; _448 > 0u; _448 = _448 >> uint(1))
    {
        barrier();
        uint _402 = ((gl_LocalInvocationID.x + 1u) * (_448 << uint(1))) - 1u;
        if (_402 < 256u)
        {
            uint _411 = gsScan[_402 - _448];
            gsScan[_402 - _448] = gsScan[_402];
            gsScan[_402] += _411;
        }
    }
    barrier();
    if (gl_GlobalInvocationID.x < _341)
    {
        ClusterCounts_1._data[gl_GlobalInvocationID.x] = gsScan[gl_LocalInvocationID.x];
    }
    if (gl_LocalInvocationID.x == 255u)
    {
        GroupSums_1._data[gl_WorkGroupID.x] = gsScan[gl_LocalInvocationID.x] + _308;
    }
}

