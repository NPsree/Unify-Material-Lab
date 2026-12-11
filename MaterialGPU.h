#pragma once

struct alignas(16) MaterialGPU {
    glm::uvec4 info;
    glm::vec4 glassRefraction;
    glm::vec4 glassTint;
    glm::vec4 surface;
    glm::vec4 metalFresnelA;
    glm::vec4 metalFresnelB;
    glm::vec4 iridescentOptics;
    glm::vec4 iridescentFilm;
    DisturbanceGPU disturbance;
};

static_assert(sizeof(MaterialGPU) == 160);
static_assert(offsetof(MaterialGPU, info) == 0);
static_assert(offsetof(MaterialGPU, glassRefraction) == 16);
static_assert(offsetof(MaterialGPU, glassTint) == 32);
static_assert(offsetof(MaterialGPU, surface) == 48);
static_assert(offsetof(MaterialGPU, metalFresnelA) == 64);
static_assert(offsetof(MaterialGPU, metalFresnelB) == 80);
static_assert(offsetof(MaterialGPU, iridescentOptics) == 96);
static_assert(offsetof(MaterialGPU, iridescentFilm) == 112);
static_assert(offsetof(MaterialGPU, disturbance) == 128);

inline constexpr uint32_t MAX_MATERIALS = 102;
inline constexpr size_t MATERIAL_POOL_SIZE = MAX_MATERIALS * sizeof(MaterialGPU);

static_assert(MATERIAL_POOL_SIZE <= 16384);
