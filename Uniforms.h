#pragma once

struct alignas(16) FrameUniforms {
    float width;
    float height;
    float time;
    float brightness;
};

static_assert(sizeof(FrameUniforms) == 16);