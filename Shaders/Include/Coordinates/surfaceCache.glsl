#include "../sceneSampling.glsl"
#ifndef UNIFY_SURFACE_CACHE_GLSL
#define UNIFY_SURFACE_CACHE_GLSL

const float SURFACE_PROJECTION_PADDING = 50.0;

vec2 projectedSurfaceExtent(vec2 halfExtent) {
    return halfExtent + vec2(SURFACE_PROJECTION_PADDING);
}

vec2 surfaceCacheEncode(vec2 p) {
    return p;
}

vec2 surfaceCacheDecode(vec2 uv) {
    return uv;
}

vec2 surfaceCachePosition(ivec2 texel, ivec2 resolution, vec2 halfExtent) {
    vec2 uv = vec2(texel) / vec2(resolution - ivec2(1));

    return surfaceCacheDecode(uv) * halfExtent;
}

vec2 surfaceCacheUV(vec2 p, ivec2 resolution, vec2 halfExtent) {
    vec2 uv = clamp(abs(p) / halfExtent, vec2(0.0), vec2(1.0));

    uv = surfaceCacheEncode(uv);

    return (uv * vec2(resolution - ivec2(1)) + 0.5) / vec2(resolution);
}

vec2 cachedSurfacePosition(U_ARRAY cache, vec2 p, vec2 halfExtent, uint layer) {
    ivec2 resolution = textureSize(U_CACHE(cache), 0).xy;
    vec2 uv = surfaceCacheUV(p, resolution, halfExtent);
    vec2 displacement = textureLod(U_CACHE(cache), vec3(uv, float(layer)), 0.0).rg;

    return p + sign(p) * displacement;
}

#endif