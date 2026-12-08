#pragma once

struct alignas(16) FrameUniforms {
    float width;
    float height;
    float time;
    float brightness;
    uint32_t testFlags;
    uint32_t padding[3];
};

static_assert(sizeof(FrameUniforms) == 32);