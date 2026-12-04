#pragma once

struct alignas(16) MaterialGPU {
    glm::uvec4 info;
    glm::vec4 glassRefraction;
    glm::vec4 glassTint;
    glm::vec4 surface;
    glm::vec4 metalOptics;
    glm::vec4 metalReflectance;
};

static_assert(sizeof(MaterialGPU) == 96);
static_assert(offsetof(MaterialGPU, info) == 0);
static_assert(offsetof(MaterialGPU, glassRefraction) == 16);
static_assert(offsetof(MaterialGPU, glassTint) == 32);
static_assert(offsetof(MaterialGPU, surface) == 48);
static_assert(offsetof(MaterialGPU, metalOptics) == 64);
static_assert(offsetof(MaterialGPU, metalReflectance) == 80);