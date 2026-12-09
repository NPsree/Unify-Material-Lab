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

    DisturbanceGPU disturbance;

    #ifdef UNIFY_CPU_RIPPLES
        vec4 preparedRippleInfo;
        vec4 preparedRipples[10];
        vec2 preparedRippleFactors[10];
    #endif

};

layout(std430, set = 0, binding = 1) readonly buffer ElementBuffer {
    ElementGPU elements[];
};