#ifndef UNIFY_SHAPE_POWER_GLSL
#define UNIFY_SHAPE_POWER_GLSL

const float SHAPE_COORD_MAX = 1.25;
const uint SHAPE_EXPONENT_COUNT = 32u;

float shapePower(float s, float exponent) {
    if (exponent == 0.0) return sign(s);
    return sign(s) * pow(abs(s), exponent);
}

#endif