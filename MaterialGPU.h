#pragma once

struct alignas(16) MaterialGPU {
    glm::uvec4 info;
};

static_assert(sizeof(MaterialGPU) == 16);