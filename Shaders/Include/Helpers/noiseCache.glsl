#ifdef UNIFY_NOISE_CACHE

layout(std430, set = 0, binding = 14) readonly buffer NoiseCacheBuffer {
    ivec2 z;
    uint seed;
    uint enabled;
    vec4 corners[];
} noiseCache;

bool loadCachedCorners(ivec3 cell, uint seed, int slot, out vec4 lower, out vec4 upper) {
    if (slot < 0 || slot >= 2) return false;

    #ifdef UNIFY_PROFILE_NOISE
        profileCalls[7]++;
    #endif

    if (noiseCache.enabled == 0u || noiseCache.seed != seed) return false;

    if (cell.z != noiseCache.z[slot]) return false;

    int origin = slot == 0 ? -8 : 5;

    ivec2 p = cell.xy - ivec2(origin);

    if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, ivec2(16)))) return false;

    int index = (slot * 16 * 16 + p.y * 16 + p.x) * 2;

    lower = noiseCache.corners[index];
    upper = noiseCache.corners[index + 1];

    #ifdef UNIFY_PROFILE_NOISE
        profileTicks[7]++;
    #endif

    return true;
}

#endif