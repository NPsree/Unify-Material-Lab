const uint SURFACE_MATERIAL = 0u;
const uint SURFACE_MATMAP = 1u;

const uint MATMAP_COW = 0u;
const uint MATMAP_LADYBUG = 1u;
const uint MATMAP_MARBLE = 2u;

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

layout(std430, set = 0, binding = 9) readonly buffer MatMapBuffer {
    MatMapGPU matMaps[];
};

bool embossActive(vec4 properties) {
    return properties.x > 0.0 && (properties.y != 0.0 || properties.z != 0.0);
}
