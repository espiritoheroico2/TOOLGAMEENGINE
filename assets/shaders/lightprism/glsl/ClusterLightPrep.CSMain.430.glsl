#version 430
layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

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

struct PointLight
{
    vec3 position;
    float radius;
    vec3 color;
    float intensity;
    uint flags;
    uint layerMask;
    uint shadowIndex;
    float cullRadius;
};

struct SpotLight
{
    vec3 position;
    float radius;
    vec3 color;
    float intensity;
    vec3 direction;
    float spotScale;
    float spotOffset;
    uint flags;
    uint layerMask;
    uint shadowIndex;
};

layout(binding = 0, std140) uniform ClusterGridCB
{
    ClusterGrid Grid;
} _531;

layout(binding = 0, std430) buffer OutClusterLights
{
    ClusterLight _data[];
} OutClusterLights_1;

layout(binding = 0, std430) readonly buffer InPointLights
{
    PointLight _data[];
} InPointLights_1;

layout(binding = 1, std140) uniform ViewCB
{
    mat4 ViewMatrix;
} _565;

layout(binding = 1, std430) readonly buffer InSpotLights
{
    SpotLight _data[];
} InSpotLights_1;

void main()
{
    do
    {
        if (gl_GlobalInvocationID.x >= (_531.Grid.numPointLights + _531.Grid.numSpotLights))
        {
            break;
        }
        if (gl_GlobalInvocationID.x < _531.Grid.numPointLights)
        {
            vec3 _2352 = InPointLights_1._data[gl_GlobalInvocationID.x].position;
            float _2354 = InPointLights_1._data[gl_GlobalInvocationID.x].radius;
            float _2356 = InPointLights_1._data[gl_GlobalInvocationID.x].cullRadius;
            vec3 _969 = (vec4(_2352, 1.0) * _565.ViewMatrix).xyz;
            float _983 = ((_2356 > 0.0) && (_2356 < _2354)) ? _2356 : _2354;
            vec2 _2099 = _531.Grid.screenSize;
            vec3 _956 = _969;
            ivec4 _2291;
            int _2292;
            int _2293;
            do
            {
                float _1031 = (-_956.z) - _983;
                float _1036 = _983 - _956.z;
                if ((_1036 < _531.Grid.zNear) || (_1031 > _531.Grid.zFar))
                {
                    _2293 = 1;
                    _2292 = 0;
                    _2291 = ivec4(1, 1, 0, 0);
                    break;
                }
                int _1057 = int(uint(clamp(floor((log2(max(max(_1031, _531.Grid.zNear), _531.Grid.zNear)) * _531.Grid.sliceScale) + _531.Grid.sliceBias), 0.0, float(_531.Grid.gridZ - 1u))));
                int _1062 = int(uint(clamp(floor((log2(max(_1036, _531.Grid.zNear)) * _531.Grid.sliceScale) + _531.Grid.sliceBias), 0.0, float(_531.Grid.gridZ - 1u))));
                if (_1031 <= _531.Grid.zNear)
                {
                    _2293 = _1057;
                    _2292 = _1062;
                    _2291 = ivec4(0, 0, int(_531.Grid.gridX) - 1, int(_531.Grid.gridY) - 1);
                    break;
                }
                vec4 _1013 = vec4(_956.x - _983, _956.x - _983, _956.x + _983, _956.x + _983) / vec4(_1031, _1036, _1031, _1036);
                vec4 _1014 = vec4(_956.y - _983, _956.y - _983, _956.y + _983, _956.y + _983) / vec4(_1031, _1036, _1031, _1036);
                vec2 _1015 = vec2(min(min(_1013.x, _1013.y), min(_1013.z, _1013.w)), min(min(_1014.x, _1014.y), min(_1014.z, _1014.w))) * _531.Grid.projScale;
                vec2 _1016 = vec2(max(max(_1013.x, _1013.y), max(_1013.z, _1013.w)), max(max(_1014.x, _1014.y), max(_1014.z, _1014.w))) * _531.Grid.projScale;
                float _1185 = (((_1015.x * 0.5) + 0.5) * _2099.x) - 0.5;
                float _1193 = (((_1016.x * 0.5) + 0.5) * _2099.x) + 0.5;
                float _1201 = ((0.5 - (_1016.y * 0.5)) * _2099.y) - 0.5;
                float _1209 = ((0.5 - (_1015.y * 0.5)) * _2099.y) + 0.5;
                if ((((_1193 < 0.0) || (_1185 >= _2099.x)) || (_1209 < 0.0)) || (_1201 >= _2099.y))
                {
                    _2293 = 1;
                    _2292 = 0;
                    _2291 = ivec4(1, 1, 0, 0);
                    break;
                }
                float _1232 = float(_531.Grid.tileSizePx);
                float _1236 = float(_531.Grid.gridX - 1u);
                float _1240 = float(_531.Grid.gridY - 1u);
                _2293 = _1057;
                _2292 = _1062;
                _2291 = ivec4(int(clamp(floor(_1185 / _1232), 0.0, _1236)), int(clamp(floor(_1201 / _1232), 0.0, _1240)), int(clamp(floor(_1193 / _1232), 0.0, _1236)), int(clamp(floor(_1209 / _1232), 0.0, _1240)));
                break;
            } while(false);
            OutClusterLights_1._data[gl_GlobalInvocationID.x].boundCenter = _969;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].boundRadius = _983;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].apex = _969;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].range = _983;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].dir = vec3(0.0, 0.0, -1.0);
            OutClusterLights_1._data[gl_GlobalInvocationID.x].cosOuter = -1.0;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].sinOuter = 0.0;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].kind = 0u;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].sliceMin = _2293;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].sliceMax = _2292;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].tileRange = _2291;
        }
        else
        {
            uint _871 = gl_GlobalInvocationID.x - _531.Grid.numPointLights;
            vec3 _2303 = InSpotLights_1._data[_871].position;
            float _2305 = InSpotLights_1._data[_871].radius;
            vec3 _2308 = InSpotLights_1._data[_871].direction;
            float _2311 = InSpotLights_1._data[_871].spotScale;
            float _2314 = InSpotLights_1._data[_871].spotOffset;
            vec3 _1340 = (vec4(_2303, 1.0) * _565.ViewMatrix).xyz;
            vec3 _1356 = normalize(_2308 * mat3(_565.ViewMatrix[0].xyz, _565.ViewMatrix[1].xyz, _565.ViewMatrix[2].xyz));
            float _1364 = clamp((-_2314) / _2311, 0.0, 1.0);
            vec3 _2269;
            float _2270;
            if (_1364 > 0.5)
            {
                float _1385 = _2305 / (2.0 * _1364);
                _2270 = _1385;
                _2269 = _1340 + (_1356 * _1385);
            }
            else
            {
                _2270 = _2305;
                _2269 = _1340;
            }
            vec2 _1870 = _531.Grid.screenSize;
            vec3 _1327 = _2269;
            ivec4 _2280;
            int _2281;
            int _2282;
            do
            {
                float _1439 = (-_1327.z) - _2270;
                float _1444 = _2270 - _1327.z;
                if ((_1444 < _531.Grid.zNear) || (_1439 > _531.Grid.zFar))
                {
                    _2282 = 1;
                    _2281 = 0;
                    _2280 = ivec4(1, 1, 0, 0);
                    break;
                }
                int _1465 = int(uint(clamp(floor((log2(max(max(_1439, _531.Grid.zNear), _531.Grid.zNear)) * _531.Grid.sliceScale) + _531.Grid.sliceBias), 0.0, float(_531.Grid.gridZ - 1u))));
                int _1470 = int(uint(clamp(floor((log2(max(_1444, _531.Grid.zNear)) * _531.Grid.sliceScale) + _531.Grid.sliceBias), 0.0, float(_531.Grid.gridZ - 1u))));
                if (_1439 <= _531.Grid.zNear)
                {
                    _2282 = _1465;
                    _2281 = _1470;
                    _2280 = ivec4(0, 0, int(_531.Grid.gridX) - 1, int(_531.Grid.gridY) - 1);
                    break;
                }
                vec4 _1421 = vec4(_1327.x - _2270, _1327.x - _2270, _1327.x + _2270, _1327.x + _2270) / vec4(_1439, _1444, _1439, _1444);
                vec4 _1422 = vec4(_1327.y - _2270, _1327.y - _2270, _1327.y + _2270, _1327.y + _2270) / vec4(_1439, _1444, _1439, _1444);
                vec2 _1423 = vec2(min(min(_1421.x, _1421.y), min(_1421.z, _1421.w)), min(min(_1422.x, _1422.y), min(_1422.z, _1422.w))) * _531.Grid.projScale;
                vec2 _1424 = vec2(max(max(_1421.x, _1421.y), max(_1421.z, _1421.w)), max(max(_1422.x, _1422.y), max(_1422.z, _1422.w))) * _531.Grid.projScale;
                float _1593 = (((_1423.x * 0.5) + 0.5) * _1870.x) - 0.5;
                float _1601 = (((_1424.x * 0.5) + 0.5) * _1870.x) + 0.5;
                float _1609 = ((0.5 - (_1424.y * 0.5)) * _1870.y) - 0.5;
                float _1617 = ((0.5 - (_1423.y * 0.5)) * _1870.y) + 0.5;
                if ((((_1601 < 0.0) || (_1593 >= _1870.x)) || (_1617 < 0.0)) || (_1609 >= _1870.y))
                {
                    _2282 = 1;
                    _2281 = 0;
                    _2280 = ivec4(1, 1, 0, 0);
                    break;
                }
                float _1640 = float(_531.Grid.tileSizePx);
                float _1644 = float(_531.Grid.gridX - 1u);
                float _1648 = float(_531.Grid.gridY - 1u);
                _2282 = _1465;
                _2281 = _1470;
                _2280 = ivec4(int(clamp(floor(_1593 / _1640), 0.0, _1644)), int(clamp(floor(_1609 / _1640), 0.0, _1648)), int(clamp(floor(_1601 / _1640), 0.0, _1644)), int(clamp(floor(_1617 / _1640), 0.0, _1648)));
                break;
            } while(false);
            OutClusterLights_1._data[gl_GlobalInvocationID.x].boundCenter = _2269;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].boundRadius = _2270;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].apex = _1340;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].range = _2305;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].dir = _1356;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].cosOuter = _1364;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].sinOuter = sqrt(max(1.0 - (_1364 * _1364), 0.0));
            OutClusterLights_1._data[gl_GlobalInvocationID.x].kind = 1u;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].sliceMin = _2282;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].sliceMax = _2281;
            OutClusterLights_1._data[gl_GlobalInvocationID.x].tileRange = _2280;
        }
        break;
    } while(false);
}

