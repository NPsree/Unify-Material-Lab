#pragma once

struct GeometryProperties {
    float thickness = 40.0f;
    float heightExponent = 2.0f;

    uint32_t edgeSharpness = 1;
    uint32_t exponentX = 0;
    uint32_t exponentY = 0;

    float edgeInset = 2.0f;
    float edgeBlendWidth = 3.0f;
    float drawPadding = 40.0f;
};