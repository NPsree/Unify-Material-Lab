#ifndef UNIFY_REFRACTION_GLSL
#define UNIFY_REFRACTION_GLSL

const float REFRACTION_ETA_MIN = 0.25;
const float REFRACTION_ETA_MAX = 0.95;

vec2 glassRayFactors(float cosI, float sin2, float eta) {
    float k = sqrt(max(1.0 - eta * eta * sin2, 0.0));
    float q = k - eta * cosI;
    float invD = 1.0 / (eta + q * cosI);

    return vec2(q * invD, invD);
}

#endif