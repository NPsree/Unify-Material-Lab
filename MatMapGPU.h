#pragma once

struct alignas(16) MatMapGPU {
    glm::uvec4 info;
};

static_assert(sizeof(MatMapGPU) == 16);