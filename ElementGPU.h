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
    alignas(16) glm::vec4 preparedRippleInfo;
    std::array<glm::vec4, 10> preparedRipples;
    std::array<glm::vec2, 10> preparedRippleFactors;

};


static_assert(sizeof(ElementGPU) == 624);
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
static_assert(offsetof(ElementGPU, preparedRippleInfo) == 368);
static_assert(offsetof(ElementGPU, preparedRipples) == 384);
static_assert(offsetof(ElementGPU, preparedRippleFactors) == 544);


struct alignas(16) ElementRenderGPU {
    glm::vec2 position;
    glm::vec2 size;

    glm::vec2 scale;
    uint32_t opened;
    float rippleBound;

    glm::vec4 geometryLens;
    glm::vec4 geometryProfile;

    glm::uvec2 surface;
    glm::uvec2 rippleRange;

    glm::vec4 rippleStrength;
    glm::vec4 rippleSpatial;
    glm::vec4 rippleDamping;
    glm::vec4 rippleEnvelope;

    DisturbanceGPU disturbance;
};

static_assert(sizeof(ElementRenderGPU) == 176);
static_assert(offsetof(ElementRenderGPU, position) == 0);
static_assert(offsetof(ElementRenderGPU, scale) == 16);
static_assert(offsetof(ElementRenderGPU, opened) == 24);
static_assert(offsetof(ElementRenderGPU, rippleBound) == 28);
static_assert(offsetof(ElementRenderGPU, geometryLens) == 32);
static_assert(offsetof(ElementRenderGPU, geometryProfile) == 48);
static_assert(offsetof(ElementRenderGPU, surface) == 64);
static_assert(offsetof(ElementRenderGPU, rippleRange) == 72);
static_assert(offsetof(ElementRenderGPU, rippleStrength) == 80);
static_assert(offsetof(ElementRenderGPU, rippleSpatial) == 96);
static_assert(offsetof(ElementRenderGPU, rippleDamping) == 112);
static_assert(offsetof(ElementRenderGPU, rippleEnvelope) == 128);
static_assert(offsetof(ElementRenderGPU, disturbance) == 144);

inline constexpr uint32_t MAX_POOLED_ELEMENTS = 93;
inline constexpr size_t ELEMENT_POOL_SIZE = MAX_POOLED_ELEMENTS * sizeof(ElementRenderGPU);

static_assert(ELEMENT_POOL_SIZE <= 16384);