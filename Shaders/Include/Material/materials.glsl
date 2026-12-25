const uint MATERIAL_GLASS = 0u;
const uint MATERIAL_METAL = 1u;
const uint MATERIAL_IRIDESCENT = 2u;
const uint MATERIAL_PAPER = 3u;
const uint MATERIAL_PLASTIC = 4u;

struct MaterialGPU {
    uvec4 info;
    vec4 glassRefraction;
    vec4 glassTint;
    vec4 surface;
    vec4 opticalA;
    vec4 opticalB;
    vec4 iridescentOptics;
    vec4 iridescentFilm;
    DisturbanceGPU disturbance;
};

const uint MAX_MATERIALS = 102u;

layout(constant_id = 0) const uint MATERIAL_POOL_CAPACITY = 102u;

layout(std140, set = 0, binding = 17) uniform MaterialPool {
    MaterialGPU materials[102];
} materialPool;

layout(std430, set = 0, binding = 8) readonly buffer MaterialBuffer {
    MaterialGPU materialOverflow[];
};

MaterialGPU loadMaterial(uint id) {
    if (id < MATERIAL_POOL_CAPACITY) return materialPool.materials[id];
    return materialOverflow[id - MATERIAL_POOL_CAPACITY];
}

DisturbanceGPU loadMaterialDisturbance(uint id) {
    if (id < MATERIAL_POOL_CAPACITY) return materialPool.materials[id].disturbance;
    return materialOverflow[id - MATERIAL_POOL_CAPACITY].disturbance;
}
