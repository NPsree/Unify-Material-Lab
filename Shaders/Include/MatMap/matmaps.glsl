const uint SURFACE_MATERIAL = 0u;
const uint SURFACE_MATMAP = 1u;

const uint MATMAP_COW = 0u;

struct MatMapGPU {
    uvec4 info;
    vec4 cow;
};

layout(std430, set = 0, binding = 9) readonly buffer MatMapBuffer {
    MatMapGPU matMaps[];
};