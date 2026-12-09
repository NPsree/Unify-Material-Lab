#pragma once

struct alignas(16) ElementGPU {
    glm::vec2 position;
    glm::vec2 size;

    glm::vec4 colour;

    glm::vec2 scale;
    uint32_t hovered;
    uint32_t opened;
    std::array<glm::vec4, 10> ripples;
    glm::vec4 geometryLens;
    glm::vec4 geometryProfile;
    uint32_t surfaceID;
    uint32_t surfaceType;
    alignas(16) glm::vec4 rippleStrength;
    glm::vec4 rippleSpatial;
    glm::vec4 rippleDamping;
    glm::vec4 rippleTiming;
    glm::vec4 rippleEnvelope;
    DisturbanceGPU disturbance;

#ifdef UNIFY_CPU_RIPPLES
    alignas(16) glm::vec4 preparedRippleInfo;
    std::array<glm::vec4, 10> preparedRipples;
    std::array<glm::vec2, 10> preparedRippleFactors;
#endif
};

#ifdef UNIFY_CPU_RIPPLES
static_assert(sizeof(ElementGPU) == 624);
static_assert(offsetof(ElementGPU, preparedRippleInfo) == 368);
static_assert(offsetof(ElementGPU, preparedRipples) == 384);
static_assert(offsetof(ElementGPU, preparedRippleFactors) == 544);
#else
static_assert(sizeof(ElementGPU) == 368);
#endif
static_assert(offsetof(ElementGPU, position) == 0);
static_assert(offsetof(ElementGPU, size) == 8);
static_assert(offsetof(ElementGPU, colour) == 16);
static_assert(offsetof(ElementGPU, scale) == 32);
static_assert(offsetof(ElementGPU, hovered) == 40);
static_assert(offsetof(ElementGPU, opened) == 44);
static_assert(offsetof(ElementGPU, geometryLens) == 208);
static_assert(offsetof(ElementGPU, geometryProfile) == 224);
static_assert(offsetof(ElementGPU, surfaceID) == 240);
static_assert(offsetof(ElementGPU, surfaceType) == 244);
static_assert(offsetof(ElementGPU, rippleStrength) == 256);
static_assert(offsetof(ElementGPU, rippleSpatial) == 272);
static_assert(offsetof(ElementGPU, rippleDamping) == 288);
static_assert(offsetof(ElementGPU, rippleTiming) == 304);
static_assert(offsetof(ElementGPU, rippleEnvelope) == 320);
static_assert(offsetof(ElementGPU, disturbance) == 336);
