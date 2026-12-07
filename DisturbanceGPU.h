#pragma once

struct alignas(16) DisturbanceGPU {
    glm::vec4 params;
    float speed;
    uint32_t type;
    uint32_t seed;
};

static_assert(sizeof(DisturbanceGPU) == 32);
static_assert(offsetof(DisturbanceGPU, params) == 0);
static_assert(offsetof(DisturbanceGPU, speed) == 16);
static_assert(offsetof(DisturbanceGPU, type) == 20);
static_assert(offsetof(DisturbanceGPU, seed) == 24);