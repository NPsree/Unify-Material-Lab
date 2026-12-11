const uint SURFACE_MATERIAL = 0u;
const uint SURFACE_MATMAP = 1u;

const uint MATMAP_COW = 0u;
const uint MATMAP_LADYBUG = 1u;
const uint MATMAP_MARBLE = 2u;

const uint MAX_MATMAPS = 256u;

struct MatMapGPU {
    uvec4 info;
    vec4 pattern;
    vec4 boundary;
    vec4 emboss;
};

struct MatMapSample {
    uint baseMaterial;
    uint patchMaterial;

    Function field;

    float boundaryBlendWidth;
    float disturbanceBlendWidth;
    vec4 emboss;
};

layout(constant_id = 1) const uint MATMAP_POOL_CAPACITY = 256u;

layout(std140, set = 0, binding = 18) uniform MatMapPool {
    MatMapGPU maps[256];
} matMapPool;

layout(std430, set = 0, binding = 9) readonly buffer MatMapBuffer {
    MatMapGPU matMapOverflow[];
};

MatMapGPU loadMatMap(uint id) {
    if (id < MATMAP_POOL_CAPACITY) return matMapPool.maps[id];

    return matMapOverflow[id - MATMAP_POOL_CAPACITY];
}

vec4 loadMatMapEmboss(uint id) {
    if (id < MATMAP_POOL_CAPACITY) return matMapPool.maps[id].emboss;

    return matMapOverflow[id - MATMAP_POOL_CAPACITY].emboss;
}

bool embossActive(vec4 properties) {
    return properties.x > 0.0 && (properties.y != 0.0 || properties.z != 0.0);
}
