#ifndef UNIFY_SHAPE_SAMPLING_GLSL
#define UNIFY_SHAPE_SAMPLING_GLSL

#include "shapePower.glsl"

float resolveShapePower(float s, uint exponent, vec2 extent) {
    float a = abs(s);

    if (SHAPE_CACHE_ENABLED == 0u || exponent >= SHAPE_EXPONENT_COUNT || a > SHAPE_COORD_MAX) return shapePower(s, exponent);

    float u = (a / SHAPE_COORD_MAX * (extent.x - 1.0) + 0.5) / extent.x;
    float v = (float(exponent) + 0.5) / extent.y;

    return sign(s) * textureLod(shapeTexture, vec3(u, v, 0.0), 0.0).r;
}

#endif