struct ElementRenderGPU {
    vec2 position;
    vec2 size;

    vec2 scale;
    uint opened;
    float rippleBound;

    vec4 geometryLens;
    vec4 geometryProfile;

    uvec2 surface;
    uvec2 rippleRange;

    vec4 rippleStrength;
    vec4 rippleSpatial;
    vec4 rippleDamping;
    vec4 rippleEnvelope;

    DisturbanceGPU disturbance;
};

layout(constant_id = 2) const uint ELEMENT_POOL_CAPACITY = 93u;

layout(std140, set = 0, binding = 19) uniform ElementPool {
    ElementRenderGPU elements[93];
} elementPool;

layout(std430, set = 0, binding = 1) readonly buffer ElementBuffer {
    ElementRenderGPU elementOverflow[];
};

ElementRenderGPU loadElement(uint id) {
    if (id < ELEMENT_POOL_CAPACITY) return elementPool.elements[id];

    return elementOverflow[id - ELEMENT_POOL_CAPACITY];
}

uvec2 loadElementSurface(uint id) {
    if (id < ELEMENT_POOL_CAPACITY) return elementPool.elements[id].surface;

    return elementOverflow[id - ELEMENT_POOL_CAPACITY].surface;
}

DisturbanceGPU loadElementDisturbance(uint id) {
    if (id < ELEMENT_POOL_CAPACITY) return elementPool.elements[id].disturbance;

    return elementOverflow[id - ELEMENT_POOL_CAPACITY].disturbance;
}