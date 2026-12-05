float hash3D(ivec3 cell, uint seed) {
    uvec3 p = uvec3(cell);

    uint h = (p.x * 0x8da6b343u) ^ (p.y * 0xd8163841u) ^ (p.z * 0xcb1ab31fu) ^ seed;

    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;

    return float(h >> 8) * (1.0 / 16777216.0);
}

float valueNoise3D(vec3 point, uint seed) {
    ivec3 cell = ivec3(floor(point));
    vec3 u = fract(point);

    u = u * u * (3.0 - 2.0 * u);

    float n000 = hash3D(cell + ivec3(0, 0, 0), seed);
    float n100 = hash3D(cell + ivec3(1, 0, 0), seed);
    float n010 = hash3D(cell + ivec3(0, 1, 0), seed);
    float n110 = hash3D(cell + ivec3(1, 1, 0), seed);

    float n001 = hash3D(cell + ivec3(0, 0, 1), seed);
    float n101 = hash3D(cell + ivec3(1, 0, 1), seed);
    float n011 = hash3D(cell + ivec3(0, 1, 1), seed);
    float n111 = hash3D(cell + ivec3(1, 1, 1), seed);

    float lower = mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y);
    float upper = mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y);

    return mix(lower, upper, u.z);
}