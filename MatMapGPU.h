#pragma once

struct alignas(16) MatMapGPU {
    glm::uvec4 info;
    glm::vec4 cow;
};

static_assert(sizeof(MatMapGPU) == 32);
static_assert(offsetof(MatMapGPU, info) == 0);
static_assert(offsetof(MatMapGPU, cow) == 16);