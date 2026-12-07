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

inline DisturbanceGPU packDisturbance(const DisturbanceProperties& properties) {
    DisturbanceGPU data{};

    data.params = glm::vec4(properties.d_f, properties.d_o, properties.frequency, properties.turbulence);
    data.speed = properties.speed;
    data.type = static_cast<uint32_t>(properties.type);
    data.seed = properties.seed;

    return data;
}