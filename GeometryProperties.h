#pragma once

struct GeometryProperties {
    float thickness = 40.0f;
    float heightExponent = 2.0f;

    uint32_t edgeSharpness = 1;
    float exponentX = 0;
    float exponentY = 0;

    float edgeInset = 2.0f;
    float edgeBlendWidth = 3.0f;
    float curvature = 1.0f;
};