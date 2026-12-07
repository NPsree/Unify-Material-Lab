const uint DISTURBANCE_NONE = 0u;
const uint DISTURBANCE_VALUE_NOISE = 1u;
const uint DISTURBANCE_GRADIENT_NOISE = 2u;
const uint DISTURBANCE_MARBLE = 3u;

struct ElementGPU {
    vec2 position;
    vec2 size;
    vec4 colour;

    vec2 scale;
    uint hovered;
    uint opened;

    vec4 ripples[10];
    vec4 geometryLens;
    vec4 geometryProfile;

    uint surfaceID;
    uint surfaceType;

    vec4 rippleStrength;
    vec4 rippleSpatial;
    vec4 rippleDamping;
    vec4 rippleTiming;
    vec4 rippleEnvelope;

    vec4 disturbanceParams;
    float disturbanceSpeed;
    uint disturbanceType;
    uint disturbanceSeed;
};

layout(std430, set = 0, binding = 1) readonly buffer ElementBuffer {
    ElementGPU elements[];
};