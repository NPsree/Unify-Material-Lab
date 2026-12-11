#pragma once

struct alignas(16) MatMapGPU {
    glm::uvec4 info;
    glm::vec4 pattern;
    glm::vec4 boundary;
    glm::vec4 emboss;
};

static_assert(sizeof(MatMapGPU) == 64);
static_assert(offsetof(MatMapGPU, info) == 0);
static_assert(offsetof(MatMapGPU, pattern) == 16);
static_assert(offsetof(MatMapGPU, boundary) == 32);
static_assert(offsetof(MatMapGPU, emboss) == 48);

inline constexpr uint32_t MAX_MATMAPS = 256;
inline constexpr size_t MATMAP_POOL_SIZE = MAX_MATMAPS * sizeof(MatMapGPU);
static_assert(MATMAP_POOL_SIZE <= 16384);