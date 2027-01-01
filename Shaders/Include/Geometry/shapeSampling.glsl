#include "../sceneSampling.glsl"
#ifndef UNIFY_SHAPE_SAMPLING_GLSL
#define UNIFY_SHAPE_SAMPLING_GLSL

#include "shapePower.glsl"

float resolveShapePower(float s, float exponent, vec2 extent) {
    float a = abs(s);

    if (SHAPE_CACHE_ENABLED == 0u || exponent != floor(exponent) || exponent >= float(SHAPE_EXPONENT_COUNT) || a > SHAPE_COORD_MAX) return shapePower(s, exponent);

    float u = (a / SHAPE_COORD_MAX * (extent.x - 1.0) + 0.5) / extent.x;
    float v = (exponent + 0.5) / extent.y;

    return sign(s) * textureLod(U_CACHE(shapeTexture), vec3(u, v, 0.0), 0.0).r;
}

#endif