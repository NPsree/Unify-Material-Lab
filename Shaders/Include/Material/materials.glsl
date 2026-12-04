const uint MATERIAL_GLASS = 0u;
const uint MATERIAL_METAL = 1u;

struct MaterialGPU {
    uvec4 info;
    vec4 glassRefraction;
    vec4 glassTint;
    vec4 surface;
    vec4 metalOptics;
    vec4 metalReflectance;
};

layout(std430, set = 0, binding = 8) readonly buffer MaterialBuffer {
    MaterialGPU materials[];
};