#include "../sceneSampling.glsl"
#ifndef UNIFY_REFRACTION_SAMPLING_GLSL
#define UNIFY_REFRACTION_SAMPLING_GLSL

#include "refraction.glsl"

bool canSampleRefraction(float eta) {
    return REFRACTION_CACHE_ENABLED == 1u && eta >= REFRACTION_ETA_MIN && eta <= REFRACTION_ETA_MAX;
}

vec3 prepareRefractionLookup(float cosI) {
    vec2 extent = vec2(textureSize(U_CACHE(refractionTexture), 0).xy);

    float u = (cosI * (extent.x - 1.0) + 0.5) / extent.x;
    float scale = (extent.y - 1.0) / (extent.y * (REFRACTION_ETA_MAX - REFRACTION_ETA_MIN));
    float bias = 0.5 / extent.y - REFRACTION_ETA_MIN * scale;

    return vec3(u, scale, bias);
}

vec2 sampleRefractionFactors(float eta, vec3 lookup) {
    float v = fma(eta, lookup.y, lookup.z);

    return textureLod(U_CACHE(refractionTexture), vec3(lookup.x, v, 0.0), 0.0).rg;
}

#endif