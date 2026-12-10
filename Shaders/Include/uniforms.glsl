#ifdef UNIFY_RIPPLE_UBO
struct PreparedRippleUniform {
    vec4 info;
    vec4 parameters[10];
    vec4 factors[10];
};
#endif

layout(std140, set = 0, binding = 0) uniform FrameUniforms {
    vec2 resolution;
    float time;
    float brightness;
    uint testFlags;

#ifdef UNIFY_RIPPLE_UBO
    PreparedRippleUniform preparedRipples[32];
#endif
} frame;

const uint TEST_NO_EMBOSS = 1u;
const uint TEST_NO_MATERIAL_DISTURBANCE = 2u;
const uint TEST_NO_ELEMENT_DISTURBANCE = 4u;
const uint TEST_FORCE_GRADIENT = 8u;
const uint TEST_CHEAP_PATTERN = 16u;
const uint TEST_NO_FILM_NOISE = 32u;
const uint TEST_HARD_COVERAGE = 64u;
const uint TEST_HARD_DISTURBANCE = 128u;
const uint TEST_HARD_EMBOSS = 256u;

bool testEnabled(uint flag) {
    return (frame.testFlags & flag) != 0u;
}