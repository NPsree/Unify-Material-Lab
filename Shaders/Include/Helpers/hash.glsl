float hashFromKey(uint h) {
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;

    return float(h >> 8) * (1.0 / 16777216.0);
}

float hash3D(ivec3 cell, uint seed) {
    uvec3 p = uvec3(cell);

    uint h = (p.x * 0x8da6b343u) ^ (p.y * 0xd8163841u) ^ (p.z * 0xcb1ab31fu) ^ seed;

    return hashFromKey(h);
}

void hashCorners3D(ivec3 cell, uint seed, out vec4 lower, out vec4 upper) {
    const uint Cx = 0x8da6b343u;
    const uint Cy = 0xd8163841u;
    const uint Cz = 0xcb1ab31fu;

    uvec3 p = uvec3(cell);

    uint x = p.x * Cx;
    uint y = p.y * Cy;
    uint z = p.z * Cz;

    uint dx = x ^ (x + Cx);
    uint dy = y ^ (y + Cy);
    uint dz = z ^ (z + Cz);

    uint k000 = x ^ y ^ z ^ seed;
    uint k100 = k000 ^ dx;
    uint k010 = k000 ^ dy;
    uint k110 = k100 ^ dy;

    lower = vec4(hashFromKey(k000), hashFromKey(k100), hashFromKey(k010), hashFromKey(k110));

    upper = vec4(hashFromKey(k000 ^ dz), hashFromKey(k100 ^ dz), hashFromKey(k010 ^ dz), hashFromKey(k110 ^ dz));
}

vec3 hashGradient3D(ivec3 cell, uint seed) {
    NOISE_BEGIN(4);
    uint index = uint(hash3D(cell, seed) * 12.0);

    float s1 = (index & 1u) == 0u ? -1.0 : 1.0;
    float s2 = (index & 2u) == 0u ? -1.0 : 1.0;

    uint axis = index >> 2u;

    vec3 G;

    if (axis == 0u) G = vec3(0.0, s1, s2);
    else if (axis == 1u) G = vec3(s1, 0.0, s2);
    else G = vec3(s1, s2, 0.0);

    vec3 result = G * 0.70710678118;
    NOISE_END(4);

    return result;
}
