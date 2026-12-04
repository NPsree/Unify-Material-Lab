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
    uint32_t materialID;
};

static_assert(sizeof(ElementGPU) == 256);
static_assert(offsetof(ElementGPU, position) == 0);
static_assert(offsetof(ElementGPU, size) == 8);
static_assert(offsetof(ElementGPU, colour) == 16);
static_assert(offsetof(ElementGPU, scale) == 32);
static_assert(offsetof(ElementGPU, hovered) == 40);
static_assert(offsetof(ElementGPU, opened) == 44);
static_assert(offsetof(ElementGPU, geometryLens) == 208);
static_assert(offsetof(ElementGPU, geometryProfile) == 224);
static_assert(offsetof(ElementGPU, materialID) == 240);
