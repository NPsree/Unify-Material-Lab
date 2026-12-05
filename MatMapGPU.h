#pragma once

struct alignas(16) MatMapGPU {
    glm::uvec4 info;
    glm::vec4 cow;
    glm::vec4 boundary;
};

static_assert(sizeof(MatMapGPU) == 48);
static_assert(offsetof(MatMapGPU, info) == 0);
static_assert(offsetof(MatMapGPU, cow) == 16);
static_assert(offsetof(MatMapGPU, boundary) == 32);